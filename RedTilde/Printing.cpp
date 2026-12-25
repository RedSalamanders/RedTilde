#include "Printing.h"
#include "Common/NativeCalls.h"
#include "Common/ProcessWork.h"
#include "Common/Storage.h"
#include "Common/TextUtilities.h"
#include "PaperProfile.h"
// delayimp.h requires the Windows declarations first.
// clang-format off
#include <windows.h>
#include <delayimp.h>
// clang-format on
#include <DxUi/Embedded.h>
#include <DxUi/Failure.h>
#include <DxUi/RichSemanticDocument.h>
#include <DxUi/RichTextExport.h>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstring>
#include <d3d11.h>
#include <documenttarget.h>
#include <format>
#include <limits>
#include <mutex>
#include <objbase.h>
#include <ocidl.h>
#include <prntvpt.h>
#include <shlwapi.h>
#include <span>
#include <wil/com.h>
#include <wil/result.h>
#include <wincodec.h>
#include <winspool.h>

namespace RedTilde::Printing
{
bool SamePrintName(std::wstring_view left, std::wstring_view right) noexcept
{
    return EqualOrdinalIgnoreCase(left, right);
}

bool IsFilePort(std::wstring_view port) noexcept
{
    return SamePrintName(port, L"PORTPROMPT:") || SamePrintName(port, L"FILE:");
}

namespace
{
constexpr unsigned MaximumPages         = static_cast<unsigned>(DxUi::RichText::Document::MaximumUnits) + 1u;
constexpr std::size_t MaximumPageRanges = 32u;
constexpr float MaximumPreviewEdge      = 1600.f;
constexpr std::size_t MaximumImageBytes = 64u * 1024u * 1024u;
constexpr HRESULT Cancelled             = HRESULT_FROM_WIN32(ERROR_CANCELLED);

HRESULT LoadPrintImports(const char* library) noexcept
{
    // Keep print-only DLLs out of ordinary editor startup. Convert the two
    // delay-loader failures to checked job errors at first use.
    __try
    {
        return __HrLoadAllImportsForDll(library);
    }
    __except ((GetExceptionCode() == VcppException(ERROR_SEVERITY_ERROR, ERROR_MOD_NOT_FOUND) ||
               GetExceptionCode() == VcppException(ERROR_SEVERITY_ERROR, ERROR_PROC_NOT_FOUND))
                  ? EXCEPTION_EXECUTE_HANDLER
                  : EXCEPTION_CONTINUE_SEARCH)
    {
        return HRESULT_FROM_WIN32(GetExceptionCode() & 0xffffu);
    }
}

bool ValidPaper(const Paper& paper) noexcept
{
    const auto& size = paper.size;
    const auto& area = paper.printable;
    return std::isfinite(size.width) && std::isfinite(size.height) && size.width > 0.f && size.height > 0.f && size.width <= 16384.f &&
           size.height <= 16384.f && std::isfinite(area.left) && std::isfinite(area.top) && std::isfinite(area.right) && std::isfinite(area.bottom) &&
           area.left >= 0.f && area.top >= 0.f && area.right <= size.width && area.bottom <= size.height && area.right - area.left >= 1.f &&
           area.bottom - area.top >= 1.f;
}

struct Band
{
    float top{}, bottom{};
    bool keepWithNext{};
};

struct Page
{
    float top{}, height{}, scale = 1.f;
};

void MergeBands(std::vector<Band>& bands)
{
    std::ranges::sort(bands, {}, &Band::top);
    std::size_t count{};
    for (const auto band : bands)
    {
        if (count && band.top < bands[count - 1].bottom)
        {
            bands[count - 1].bottom       = std::max(bands[count - 1].bottom, band.bottom);
            bands[count - 1].keepWithNext = bands[count - 1].keepWithNext || band.keepWithNext;
        }
        else
            bands[count++] = band;
    }
    bands.resize(count);
}

class Pages
{
public:
    Pages()                        = default;
    Pages(const Pages&)            = delete;
    Pages& operator=(const Pages&) = delete;
    HRESULT Initialize(const Document& document, const Paper& paper, IWICImagingFactory* wic, const std::atomic_bool& cancel);
    HRESULT SetPaper(const Paper& paper, const std::atomic_bool& cancel);
    HRESULT Preview(unsigned number, PreviewPage& output);
    HRESULT Record(unsigned number, ID2D1CommandList** output);
    [[nodiscard]] bool Supports(const Paper& driver) const noexcept;
    [[nodiscard]] D2D1_SIZE_F PhysicalSize(const Paper& driver) const noexcept;
    [[nodiscard]] bool HasFixedPaperSize() const noexcept
    {
        return _scientificAppearance.has_value();
    }
    ID2D1DeviceContext& Context() const noexcept
    {
        return *_host.Controls().GetDeviceContext();
    }
    [[nodiscard]] unsigned Count() const noexcept
    {
        return static_cast<unsigned>(_pages.size());
    }

private:
    HRESULT UpdateGeometry(const Paper& paper) noexcept;
    HRESULT FinishPreparation(const std::atomic_bool& cancel);
    HRESULT ResolveImages(const Document& document, IWICImagingFactory* wic, const std::atomic_bool& cancel);
    HRESULT Paginate(const std::atomic_bool& cancel);
    std::optional<Band> SourceBand(DxUi::RichText::MarkdownRange source) const;

    DxUi::EmbeddedHost _host;
    DxUi::RichTextEditor* _editor{};
    UINT _width{}, _height{};
    Paper _paper{};
    float _recordWidth{};
    std::optional<DxUi::RichTextEditorAppearance> _scientificAppearance;
    D2D1_RECT_F _content{};
    std::vector<Page> _pages;
    unsigned _previewed{};
    wil::com_ptr<ID2D1CommandList> _previewCommands;
};

HRESULT Pages::FinishPreparation(const std::atomic_bool& cancel)
{
    for (unsigned step = 0; step < 4096u; ++step)
    {
        if (cancel.load())
            return Cancelled;
        RETURN_IF_FAILED(_host.Prepare(_width, _height, 96.f));
        if (! _host.NeedsPreparation())
            return S_OK;
    }
    return HRESULT_FROM_WIN32(ERROR_TIMEOUT);
}

HRESULT Pages::ResolveImages(const Document& document, IWICImagingFactory* wic, const std::atomic_bool& cancel)
{
    using namespace DxUi::RichText;
    std::vector<RichImageRequest> requests;
    _editor->TakePendingImageRequests(requests);
    std::size_t retained{};
    for (const auto& request : requests)
    {
        if (cancel.load())
            return Cancelled;
        std::shared_ptr<const RichImage> pixels;
        if (request.SourceKind() == RichImageSourceKind::LocalFile)
            (void)LoadLocalDocumentImage(wic, request.FilePath(), pixels, &cancel);
        else
        {
            const auto ready = std::ranges::find_if(document.networkImages, [&](const auto& image) {
                return image.request.SourceKind() == request.SourceKind() && image.request.Source() == request.Source();
            });
            if (ready != document.networkImages.end())
                pixels = ready->pixels;
        }
        if (pixels && pixels->RetainedBytes() > MaximumImageBytes - retained)
            pixels.reset();
        if (pixels)
            retained += pixels->RetainedBytes();
        (void)_editor->CompleteImageRequest(request, std::move(pixels));
    }
    return requests.empty() ? S_OK : FinishPreparation(cancel);
}

HRESULT Pages::UpdateGeometry(const Paper& paper) noexcept
{
    constexpr float margin = 72.f;
    if (! ValidPaper(paper))
        return E_INVALIDARG;
    if (_scientificAppearance)
    {
        const auto& layout = *_scientificAppearance->paper;
        const auto width = layout.widthDip, height = layout.heightDip;
        _paper       = {{width, height}, {layout.leftDip, layout.topDip, width - layout.rightDip, height - layout.bottomDip}};
        _content     = {0.f, 0.f, width, height};
        _width       = static_cast<UINT>(std::ceil(width));
        _height      = static_cast<UINT>(std::clamp(std::ceil(height), 1.f, 512.f));
        _recordWidth = width;
        return S_OK;
    }
    _paper             = paper;
    const auto& area   = paper.printable;
    const float insetX = std::min(margin, paper.size.width / 4.f), insetY = std::min(margin, paper.size.height / 4.f);
    _content = {std::max(area.left, insetX),
                std::max(area.top, insetY),
                std::min(area.right, paper.size.width - insetX),
                std::min(area.bottom, paper.size.height - insetY)};
    if (_content.right - _content.left < 1.f || _content.bottom - _content.top < 1.f)
        _content = area;
    _width       = static_cast<UINT>(_content.right - _content.left);
    _recordWidth = static_cast<float>(_width);
    // The persistent surface is used only to prepare native resources. The
    // document extent and the recorded page lists are independent of its height.
    _height = static_cast<UINT>(std::clamp(_content.bottom - _content.top, 1.f, 512.f));
    return S_OK;
}
bool Pages::Supports(const Paper& driver) const noexcept
{
    if (_scientificAppearance)
    {
        // The printer's device-pixel dimensions can round the sheet and
        // printable-area offsets by a fraction of a DIP.
        constexpr float tolerance = .75f;
        return std::abs(driver.size.width - _paper.size.width) <= tolerance && std::abs(driver.size.height - _paper.size.height) <= tolerance &&
               driver.printable.left <= _paper.printable.left + tolerance && driver.printable.top <= _paper.printable.top + tolerance &&
               driver.printable.right >= _paper.printable.right - tolerance && driver.printable.bottom >= _paper.printable.bottom - tolerance;
    }
    return ValidPaper(driver);
}
D2D1_SIZE_F Pages::PhysicalSize(const Paper& driver) const noexcept
{
    if (_scientificAppearance)
        return _paper.size;
    return driver.size;
}

HRESULT ResolvePendingPaperProfile(const Document& document,
                                   IDWriteFactory* factory,
                                   const std::atomic_bool& cancel,
                                   std::optional<DxUi::RichTextEditorAppearance>& appearance)
{
    using namespace DxUi::RichText;
    const auto& source = document.source;
    const auto start   = source.UnitAt(0u) == L'\ufeff' ? 1u : 0u;
    if (source.UnitAt(start) != L'-' || source.UnitAt(start + 1u) != L'-' || source.UnitAt(start + 2u) != L'-')
        return S_OK;
    const auto lineEnd = source.UnitAt(start + 3u);
    if (lineEnd != L'\r' && lineEnd != L'\n')
        return S_OK;

    MarkdownParser parser;
    if (parser.TryBegin(source, 1u, MarkdownProfile::RichMarkdown, document.extensions) != MarkdownResult::Success)
        return E_INVALIDARG;
    while (parser.HasPendingPreparation())
    {
        if (cancel.load())
            return Cancelled;
        if (parser.Advance().status == MarkdownPreparationStatus::Failed)
            return E_INVALIDARG;
    }
    const auto syntax = parser.Published();
    if (! syntax)
        return E_UNEXPECTED;
    std::optional<PaperProfile> profile;
    MarkdownRange issue{};
    const auto status = ReadPaperProfile(*syntax, profile, issue);
    if (status == SourceResult::InvalidArgument)
        return HRESULT_FROM_WIN32(ERROR_INVALID_DATA);
    if (profile)
    {
        if (document.allowBibliography)
        {
            HRESULT bibError    = S_OK;
            profile->references = LoadPaperBibliography(document.path, *profile, &bibError);
            if (FAILED(bibError))
                return BibliographyUnavailable;
        }
        appearance = BuildPaperAppearance(*profile, factory, {});
    }
    return S_OK;
}

HRESULT Pages::Initialize(const Document& document, const Paper& paper, IWICImagingFactory* wic, const std::atomic_bool& cancel)
{
    wil::com_ptr<ID3D11Device> device;
    RETURN_IF_FAILED(DxUi::Failure::InvokeNative(&D3D11CreateDevice,
                                                 static_cast<IDXGIAdapter*>(nullptr),
                                                 D3D_DRIVER_TYPE_WARP,
                                                 static_cast<HMODULE>(nullptr),
                                                 static_cast<UINT>(D3D11_CREATE_DEVICE_BGRA_SUPPORT),
                                                 static_cast<const D3D_FEATURE_LEVEL*>(nullptr),
                                                 0u,
                                                 static_cast<UINT>(D3D11_SDK_VERSION),
                                                 device.put(),
                                                 static_cast<D3D_FEATURE_LEVEL*>(nullptr),
                                                 static_cast<ID3D11DeviceContext**>(nullptr)));
    std::shared_ptr<DxUi::GraphicsDevice> graphics;
    RETURN_IF_FAILED(DxUi::GraphicsDevice::Create(device.get(), graphics));
    const DxUi::EmbeddedCallbacks embeddedCallbacks{
        .context            = nullptr,
        .requestPreparation = nullptr,
        .nowTickMs          = [](void*) noexcept -> std::uint64_t { return static_cast<std::uint64_t>(::GetTickCount64()); },
    };
    RETURN_IF_FAILED(_host.Attach(std::move(graphics), embeddedCallbacks));
    if (document.paperAppearance && document.paperAppearance->paper)
        _scientificAppearance = document.paperAppearance;
    else if (document.paperProfilePending)
        RETURN_IF_FAILED(ResolvePendingPaperProfile(document, _host.Controls().GetWriteFactory(), cancel, _scientificAppearance));
    RETURN_IF_FAILED(UpdateGeometry(paper));
    using namespace DxUi::RichText;
    auto editor = std::make_unique<DxUi::RichTextEditor>(document.source.Text());
    if (editor->TrySetMarkdownAnalysisProfile(MarkdownProfile::RichMarkdown) != SourceResult::Success ||
        editor->TrySetMarkdownAnalysisExtensions(document.extensions) != SourceResult::Success ||
        editor->TrySetMarkdownRenderingEnabled(true) != SourceResult::Success || editor->TrySetViewMode(ViewMode::Rich) != SourceResult::Success ||
        editor->TrySetDocumentFilePath(document.path.native()) != SourceResult::Success)
        return E_INVALIDARG;
    editor->SetReadOnly(true);
    editor->SetRemoteImagesEnabled(document.allowRemoteImages);
    editor->SetSvgImagesEnabled(true);
    DxUi::RichTextEditorAppearance appearance;
    appearance.drawBorder = appearance.drawFocusIndicator = false;
    appearance.paddingDip                                 = 0.f;
    appearance.bodyFontSizeDip                            = 14.f;
    appearance.codeFontSizeDip                            = 13.f;
    appearance.autoParagraphDirection                     = true;
    appearance.strikeCompletedTasks                       = document.strikeCompletedTasks;
    appearance.markdownPresentation                       = MarkdownPresentationStyle::Subtle;
    if (_scientificAppearance)
    {
        ApplyPaperAppearance(*_scientificAppearance, appearance);
        appearance.paper->titleUnderline = document.underlinePaperTitle;
        appearance.paper->viewScale      = 1.f;
        appearance.maximumTextWidthDip   = 0.f;
    }
    editor->SetAppearance(appearance);
    _editor = editor.get();
    _host.Controls().SetRoot(std::move(editor));
    RETURN_IF_FAILED(FinishPreparation(cancel));
    RETURN_IF_FAILED(ResolveImages(document, wic, cancel));
    return Paginate(cancel);
}

HRESULT Pages::SetPaper(const Paper& paper, const std::atomic_bool& cancel)
{
    if (! _editor)
        return E_UNEXPECTED;
    if (! ValidPaper(paper))
        return E_INVALIDARG;
    if (_scientificAppearance && ! _pages.empty())
        return S_OK; // A printer selection never repaginates a manuscript.
    if (paper == _paper && ! _pages.empty())
        return S_OK;
    RETURN_IF_FAILED(UpdateGeometry(paper));
    _pages.clear();
    _previewed = 0u;
    _previewCommands.reset();
    RETURN_IF_FAILED(FinishPreparation(cancel));
    return Paginate(cancel);
}

std::optional<Band> Pages::SourceBand(DxUi::RichText::MarkdownRange source) const
{
    const auto rectangles = _editor->TryGetTextInputRangeRects(_host.Controls(), source.first, source.last);
    if (! rectangles || rectangles->empty())
        return std::nullopt;
    Band band{rectangles->front().top, rectangles->front().bottom};
    for (const auto rectangle : rectangles.value())
    {
        band.top    = std::min(band.top, rectangle.top);
        band.bottom = std::max(band.bottom, rectangle.bottom);
    }
    return band;
}

HRESULT Pages::Paginate(const std::atomic_bool& cancel)
{
    using DxUi::RichText::SemanticRole;
    if (_scientificAppearance)
    {
        const auto pages = _editor->TryGetPreparedPaperPages(_host.Controls());
        if (! pages || ! pages->count || pages->count > MaximumPages || std::abs(pages->widthDip - _recordWidth) > .01f)
            return E_UNEXPECTED;
        _pages.reserve(pages->count);
        for (std::size_t page = 0u; page < pages->count; ++page)
        {
            if (cancel.load())
                return Cancelled;
            _pages.push_back({static_cast<float>(page) * pages->strideDip, pages->heightDip});
        }
        return S_OK;
    }
    const auto scroll   = _editor->GetScrollInfo();
    const auto viewport = _editor->TryGetTextInputViewportRect();
    if (! scroll || ! viewport || scroll->offsetDip != 0.f || std::abs(viewport->right - viewport->left - static_cast<float>(_width)) > 0.01f)
        return E_UNEXPECTED;
    const auto rectangles = _editor->TryGetTextInputRangeRects(_host.Controls(), 0, _editor->Snapshot().Length());
    if (! rectangles)
        return E_UNEXPECTED;
    const float pageHeight = _content.bottom - _content.top;
    std::vector<Band> bands;
    bands.reserve(rectangles->size());
    for (const auto rectangle : rectangles.value())
        if (rectangle.bottom > rectangle.top && rectangle.right > rectangle.left)
            bands.push_back({std::max(0.f, rectangle.top - viewport->top), rectangle.bottom - viewport->top});
    MergeBands(bands);

    // The source rectangles give physical text lines. Add whole rows and
    // rendered objects where possible, and attach headings to the next line.
    std::vector<Band> keepTogether;
    if (const auto semantic = _editor->GetAcknowledgedSemanticDocument(_host.Controls()))
        for (const auto& element : semantic->Elements())
        {
            if (cancel.load())
                return Cancelled;
            const auto role = element.role;
            if (role != SemanticRole::Heading && role != SemanticRole::Row && role != SemanticRole::Image && role != SemanticRole::Diagram &&
                role != SemanticRole::Math)
                continue;
            auto bounds = SourceBand(element.source);
            if (! bounds)
                continue;
            bounds->top = std::max(0.f, bounds->top - viewport->top);
            bounds->bottom -= viewport->top;
            if (role == SemanticRole::Heading)
                bounds->keepWithNext = bounds->bottom - bounds->top <= pageHeight;
            if (role != SemanticRole::Row || bounds->bottom - bounds->top <= pageHeight)
                keepTogether.push_back(bounds.value());
        }
    bands.insert(bands.end(), keepTogether.begin(), keepTogether.end());
    MergeBands(bands);

    float top        = 0.f;
    float lastBottom = 0.f;
    for (std::size_t index = 0u; index < bands.size(); ++index)
    {
        if (cancel.load())
            return Cancelled;
        const auto band = bands[index];
        if (band.keepWithNext && lastBottom > top && index + 1u < bands.size())
        {
            const auto& next = bands[index + 1u];
            if (next.bottom - top > pageHeight && next.bottom - band.top <= pageHeight)
            {
                const float end = std::min(band.top, top + pageHeight);
                _pages.push_back({top, end - top});
                top = end;
            }
        }
        if (band.bottom - top > pageHeight && lastBottom > top)
        {
            const float end = std::min(band.top, top + pageHeight);
            _pages.push_back({top, end - top});
            top = end;
        }
        if (band.bottom - top > pageHeight)
            top = band.top;
        if (band.bottom - band.top > pageHeight)
        {
            const float height = band.bottom - band.top;
            _pages.push_back({band.top, height, pageHeight / height});
            top = band.bottom;
        }
        lastBottom = band.bottom;
        if (_pages.size() >= MaximumPages)
            return HRESULT_FROM_WIN32(ERROR_BUFFER_OVERFLOW);
    }
    if (lastBottom > top || _pages.empty())
        _pages.push_back({top, std::max(1.f, std::min(pageHeight, scroll->contentHeightDip - top))});
    return S_OK;
}

HRESULT Pages::Record(unsigned number, ID2D1CommandList** output)
{
    if (number == _previewed)
    {
        _previewCommands.copy_to(output);
        return S_OK;
    }
    const auto& page = _pages[number - 1u];
    auto& context    = Context();
    wil::com_ptr<ID2D1CommandList> commands;
    RETURN_IF_FAILED(context.CreateCommandList(commands.put()));
    wil::com_ptr<ID2D1SolidColorBrush> ink, rule, paperFill, shade;
    RETURN_IF_FAILED(context.CreateSolidColorBrush(D2D1::ColorF(D2D1::ColorF::Black), ink.put()));
    RETURN_IF_FAILED(context.CreateSolidColorBrush(D2D1::ColorF(0.33f, 0.33f, 0.33f), rule.put()));
    RETURN_IF_FAILED(context.CreateSolidColorBrush(D2D1::ColorF(D2D1::ColorF::White), paperFill.put()));
    RETURN_IF_FAILED(context.CreateSolidColorBrush(D2D1::ColorF(0.95f, 0.95f, 0.95f), shade.put()));
    wil::com_ptr<ID2D1Image> previous;
    context.GetTarget(previous.put());
    const auto restore = wil::scope_exit([&] noexcept
    {
        context.SetTarget(previous.get());
        context.SetTransform(D2D1::Matrix3x2F::Identity());
    });
    context.SetTarget(commands.get());
    context.SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
    context.SetTransform(D2D1::Matrix3x2F::Scale(page.scale, page.scale) * D2D1::Matrix3x2F::Translation(_content.left, _content.top));
    context.BeginDraw();
    // Diagram shapes can cover a large area, such as a subgraph around the entire graph.
    // Their backing follows the paper instead of the shaded code and quote surface.
    const DxUi::RichText::ExportDrawing drawing{
        .text = ink.get(), .decoration = rule.get(), .fill = paperFill.get(), .quoteFill = shade.get(), .underlineLinks = false};
    const bool drawn = _editor->TryDrawPreparedPage(_host.Controls(), {0.f, 0.f, _recordWidth, page.height}, page.top, drawing);
    RETURN_IF_FAILED(InvokeNativeMethod(&context, &ID2D1DeviceContext::EndDraw, static_cast<D2D1_TAG*>(nullptr), static_cast<D2D1_TAG*>(nullptr)));
    if (! drawn)
        return E_FAIL;
    context.SetTarget(nullptr);
    RETURN_IF_FAILED(InvokeNativeMethod(commands.get(), &ID2D1CommandList::Close));
    *output = commands.detach();
    return S_OK;
}

HRESULT Pages::Preview(unsigned number, PreviewPage& output)
{
    wil::com_ptr<ID2D1CommandList> commands;
    RETURN_IF_FAILED(Record(number, commands.put()));
    auto& context     = Context();
    const float scale = std::min(1.5f, MaximumPreviewEdge / std::max(_paper.size.width, _paper.size.height));
    const auto extent = [scale](float size) { return static_cast<UINT>(std::clamp(std::ceil(size * scale), 1.f, MaximumPreviewEdge)); };
    const auto width  = extent(_paper.size.width);
    const auto height = extent(_paper.size.height);
    const auto format = D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED);
    const auto props  = D2D1::BitmapProperties1(D2D1_BITMAP_OPTIONS_TARGET, format, 96.f, 96.f);
    wil::com_ptr<ID2D1Bitmap1> target, readback;
    RETURN_IF_FAILED(context.CreateBitmap({width, height}, nullptr, 0, props, target.put()));
    {
        wil::com_ptr<ID2D1Image> previous;
        context.GetTarget(previous.put());
        const auto restore = wil::scope_exit([&] noexcept
        {
            context.SetTarget(previous.get());
            context.SetTransform(D2D1::Matrix3x2F::Identity());
        });
        context.SetTarget(target.get());
        context.SetTransform(D2D1::Matrix3x2F::Scale(scale, scale));
        context.BeginDraw();
        context.Clear(D2D1::ColorF(D2D1::ColorF::White));
        context.DrawImage(commands.get());
        RETURN_IF_FAILED(InvokeNativeMethod(&context, &ID2D1DeviceContext::EndDraw, static_cast<D2D1_TAG*>(nullptr), static_cast<D2D1_TAG*>(nullptr)));
    }
    const auto cpuProps = D2D1::BitmapProperties1(D2D1_BITMAP_OPTIONS_CPU_READ | D2D1_BITMAP_OPTIONS_CANNOT_DRAW, format, 96.f, 96.f);
    RETURN_IF_FAILED(context.CreateBitmap({width, height}, nullptr, 0, cpuProps, readback.put()));
    RETURN_IF_FAILED(readback->CopyFromBitmap(nullptr, target.get(), nullptr));
    const auto rowBytes = width * 4u;
    output.bgra.resize(static_cast<std::size_t>(rowBytes) * height);
    D2D1_MAPPED_RECT mapped{};
    RETURN_IF_FAILED(readback->Map(D2D1_MAP_OPTIONS_READ, &mapped));
    const auto unmap = wil::scope_exit([&] noexcept { (void)readback->Unmap(); });
    for (std::size_t y = 0; y < height; ++y)
        std::memcpy(output.bgra.data() + y * rowBytes, mapped.bits + y * mapped.pitch, rowBytes);
    output.paper     = _paper;
    output.count     = Count();
    output.number    = number;
    output.width     = width;
    output.height    = height;
    _previewCommands = std::move(commands);
    _previewed       = number;
    return S_OK;
}

std::wstring DefaultPrinterName()
{
    DWORD length{};
    (void)DxUi::Failure::InvokeNative(&GetDefaultPrinterW, static_cast<LPWSTR>(nullptr), &length);
    if (! length || length > 32768u)
        return {};
    std::wstring name(length, L'\0');
    if (! DxUi::Failure::InvokeNative(&GetDefaultPrinterW, name.data(), &length) || length == 0u || length > name.size())
        return {};
    name.resize(length - 1u);
    return name;
}

Destinations ListDestinations(std::wstring_view preferred)
{
    Destinations result;
    if (FAILED(DxUi::Failure::InvokeNative(&LoadPrintImports, "WINSPOOL.DRV")))
        return result;
    constexpr DWORD flags = PRINTER_ENUM_LOCAL | PRINTER_ENUM_CONNECTIONS;
    DWORD bytes{}, count{};
    (void)DxUi::Failure::InvokeNative(&EnumPrintersW, flags, static_cast<LPWSTR>(nullptr), 4u, static_cast<LPBYTE>(nullptr), 0u, &bytes, &count);
    for (unsigned attempt = 0; attempt < 2u && bytes >= sizeof(PRINTER_INFO_4W) && bytes <= 4u * 1024u * 1024u; ++attempt)
    {
        std::vector<BYTE> buffer(bytes);
        if (! DxUi::Failure::InvokeNative(
                &EnumPrintersW, flags, static_cast<LPWSTR>(nullptr), 4u, buffer.data(), static_cast<DWORD>(buffer.size()), &bytes, &count))
        {
            if (GetLastError() == ERROR_INSUFFICIENT_BUFFER)
                continue;
            break;
        }
        if (count > buffer.size() / sizeof(PRINTER_INFO_4W))
            break;
        const auto printers = std::span(reinterpret_cast<const PRINTER_INFO_4W*>(buffer.data()), count);
        for (const auto& printer : printers)
            if (printer.pPrinterName && printer.pPrinterName[0] != L'\0')
                result.names.emplace_back(printer.pPrinterName);
        break;
    }
    const auto defaultPrinter = DefaultPrinterName();
    if (! defaultPrinter.empty() && std::ranges::none_of(result.names, [&](const auto& name) { return SamePrintName(name, defaultPrinter); }))
        result.names.push_back(defaultPrinter);
    std::ranges::sort(result.names, [](const std::wstring& left, const std::wstring& right) { return LessOrdinalIgnoreCase(left, right); });
    result.names.erase(std::unique(result.names.begin(), result.names.end(), SamePrintName), result.names.end());
    const auto select = [&](std::wstring_view name)
    { return std::ranges::find_if(result.names, [&](const auto& candidate) { return SamePrintName(candidate, name); }); };
    auto chosen = select(preferred);
    if (chosen == result.names.end())
        chosen = select(defaultPrinter);
    if (chosen != result.names.end())
        result.selected = *chosen;
    else if (! result.names.empty())
        result.selected = result.names.front();
    return result;
}

using Printer                      = wil::unique_any<HANDLE, decltype(&ClosePrinter), ClosePrinter>;
constexpr DWORD MaximumDriverBytes = 1024u * 1024u;

struct PrinterForm
{
    std::wstring name;
    WORD paperSize{};
};

HRESULT ReadPrinterInfo(HANDLE printer, std::vector<BYTE>& bytes)
{
    DWORD needed{};
    if (! GetPrinterW(printer, 2, nullptr, 0, &needed))
    {
        const auto error = GetLastError();
        if (error != ERROR_INSUFFICIENT_BUFFER)
            return HRESULT_FROM_WIN32(error ? error : ERROR_INVALID_DATA);
    }
    if (needed < sizeof(PRINTER_INFO_2W) || needed > MaximumDriverBytes)
        return HRESULT_FROM_WIN32(ERROR_INVALID_DATA);
    bytes.resize(needed);
    RETURN_IF_WIN32_BOOL_FALSE(GetPrinterW(printer, 2, bytes.data(), needed, &needed));
    return S_OK;
}

std::vector<PrinterForm> ListPrinterForms(HANDLE printer, const std::wstring& name, const std::wstring& port, const DEVMODEW* mode)
{
    std::vector<PrinterForm> forms;
    constexpr int maximumCapabilities = 4096;
    const int nameCount               = DeviceCapabilitiesW(name.c_str(), port.c_str(), DC_PAPERNAMES, nullptr, mode);
    if (nameCount > 0 && nameCount <= maximumCapabilities)
    {
        std::vector<wchar_t> namesBuffer(static_cast<std::size_t>(nameCount) * 64u, L'\0');
        const int readNames = DeviceCapabilitiesW(name.c_str(), port.c_str(), DC_PAPERNAMES, namesBuffer.data(), mode);
        if (readNames > 0 && readNames <= nameCount)
        {
            std::vector<WORD> paperIds;
            const int idCount = DeviceCapabilitiesW(name.c_str(), port.c_str(), DC_PAPERS, nullptr, mode);
            if (idCount == readNames)
            {
                paperIds.resize(static_cast<std::size_t>(idCount));
                if (DeviceCapabilitiesW(name.c_str(), port.c_str(), DC_PAPERS, reinterpret_cast<LPWSTR>(paperIds.data()), mode) != idCount)
                    paperIds.clear();
            }
            forms.reserve(static_cast<std::size_t>(readNames));
            for (int index = 0; index < readNames; ++index)
            {
                const wchar_t* slot      = namesBuffer.data() + static_cast<std::size_t>(index) * 64u;
                const std::size_t length = wcsnlen_s(slot, 64u);
                if (length == 0u)
                    continue;
                std::wstring formName(slot, length);
                if (std::ranges::any_of(forms, [&](const auto& existing) { return SamePrintName(existing.name, formName); }))
                    continue;
                const WORD paperId = index < static_cast<int>(paperIds.size()) ? paperIds[static_cast<std::size_t>(index)] : 0u;
                forms.push_back({std::move(formName), paperId});
            }
            if (! forms.empty())
                return forms;
        }
    }

    DWORD bytes{}, count{};
    (void)EnumFormsW(printer, 1u, nullptr, 0u, &bytes, &count);
    if (bytes < sizeof(FORM_INFO_1W) || bytes > MaximumDriverBytes)
        return {};
    std::vector<BYTE> storage(bytes);
    if (! EnumFormsW(printer, 1u, storage.data(), bytes, &bytes, &count) || count > storage.size() / sizeof(FORM_INFO_1W))
        return {};
    for (const auto& form : std::span(reinterpret_cast<const FORM_INFO_1W*>(storage.data()), count))
        if (form.pName && form.pName[0] != L'\0' && wcsnlen_s(form.pName, CCHFORMNAME) < CCHFORMNAME)
            if (std::ranges::none_of(forms, [&](const auto& existing) { return SamePrintName(existing.name, form.pName); }))
                forms.push_back({form.pName, 0u});
    return forms;
}

const DEVMODEW* CheckedDeviceMode(std::span<const std::byte> bytes) noexcept
{
    if (bytes.size() < sizeof(DEVMODEW))
        return nullptr;
    const auto* const mode = reinterpret_cast<const DEVMODEW*>(bytes.data());
    return mode->dmSize >= sizeof(DEVMODEW) && static_cast<size_t>(mode->dmSize) + mode->dmDriverExtra <= bytes.size() ? mode : nullptr;
}

PrinterSettings SettingsFrom(const DEVMODEW& mode, std::span<const PrinterForm> forms = {})
{
    PrinterSettings settings;
    if (mode.dmFields & DM_FORMNAME)
        settings.form.assign(mode.dmFormName, wcsnlen_s(mode.dmFormName, CCHFORMNAME));
    if (settings.form.empty() && (mode.dmFields & DM_PAPERSIZE) && mode.dmPaperSize > 0)
    {
        const WORD targetPaper = static_cast<WORD>(mode.dmPaperSize);
        const auto match       = std::ranges::find_if(forms, [targetPaper](const auto& form) { return form.paperSize == targetPaper; });
        if (match != forms.end())
            settings.form = match->name;
    }
    if (mode.dmFields & DM_ORIENTATION)
        settings.orientation = mode.dmOrientation == DMORIENT_LANDSCAPE ? Orientation::Landscape : Orientation::Portrait;
    if (mode.dmFields & DM_DUPLEX)
        settings.duplex = mode.dmDuplex == DMDUP_VERTICAL ? Duplex::LongEdge : mode.dmDuplex == DMDUP_HORIZONTAL ? Duplex::ShortEdge : Duplex::OneSided;
    if (mode.dmFields & DM_COLLATE)
        settings.collate = mode.dmCollate == DMCOLLATE_TRUE;
    if (mode.dmFields & DM_COPIES)
        settings.copies = static_cast<unsigned>(std::max<short>(1, mode.dmCopies));
    return settings;
}

HRESULT MergeDeviceMode(HANDLE printer, Selection& selection, const PrinterSettings& requested, std::span<const PrinterForm> forms = {})
{
    const auto* const current = CheckedDeviceMode(selection.deviceMode);
    RETURN_HR_IF(HRESULT_FROM_WIN32(ERROR_INVALID_DATA), ! current);
    const auto existing = SettingsFrom(*current, forms);
    if (SamePrintName(requested.form, existing.form) && requested.orientation == existing.orientation && requested.duplex == existing.duplex &&
        requested.collate == existing.collate && requested.copies == existing.copies)
        return S_OK;

    std::vector<std::byte> inputBytes = selection.deviceMode;
    auto* const inputMode             = reinterpret_cast<DEVMODEW*>(inputBytes.data());
    std::optional<WORD> requestedPaperSize;
    if (! requested.form.empty() && ! SamePrintName(requested.form, existing.form))
    {
        const auto formIt = std::ranges::find_if(forms, [&](const auto& entry) { return SamePrintName(entry.name, requested.form); });
        if (formIt != forms.end() && formIt->paperSize != 0u)
        {
            requestedPaperSize     = formIt->paperSize;
            inputMode->dmFields    = (inputMode->dmFields & ~(DM_PAPERWIDTH | DM_PAPERLENGTH | DM_FORMNAME)) | DM_PAPERSIZE;
            inputMode->dmPaperSize = static_cast<short>(formIt->paperSize);
            std::ranges::fill(inputMode->dmFormName, L'\0');
        }
        else
        {
            RETURN_HR_IF(E_INVALIDARG, requested.form.size() >= CCHFORMNAME);
            inputMode->dmFields = (inputMode->dmFields & ~(DM_PAPERSIZE | DM_PAPERWIDTH | DM_PAPERLENGTH)) | DM_FORMNAME;
            std::ranges::fill(inputMode->dmFormName, L'\0');
            std::ranges::copy(requested.form, inputMode->dmFormName);
        }
    }
    if (requested.orientation)
    {
        inputMode->dmFields |= DM_ORIENTATION;
        inputMode->dmOrientation = requested.orientation.value() == Orientation::Landscape ? DMORIENT_LANDSCAPE : DMORIENT_PORTRAIT;
    }
    if (requested.duplex)
    {
        const auto duplex = requested.duplex.value();
        inputMode->dmFields |= DM_DUPLEX;
        inputMode->dmDuplex = duplex == Duplex::LongEdge ? DMDUP_VERTICAL : duplex == Duplex::ShortEdge ? DMDUP_HORIZONTAL : DMDUP_SIMPLEX;
    }
    if (requested.collate)
    {
        inputMode->dmFields |= DM_COLLATE;
        inputMode->dmCollate = requested.collate.value() ? DMCOLLATE_TRUE : DMCOLLATE_FALSE;
    }
    if (requested.copies != existing.copies)
    {
        RETURN_HR_IF(E_INVALIDARG, requested.copies < 1u || requested.copies > static_cast<unsigned>((std::numeric_limits<short>::max)()));
        inputMode->dmFields |= DM_COPIES;
        inputMode->dmCopies = static_cast<short>(requested.copies);
    }
    const LONG needed = DocumentPropertiesW(nullptr, printer, selection.printer.data(), nullptr, nullptr, 0);
    if (needed < static_cast<LONG>(sizeof(DEVMODEW)) || needed > static_cast<LONG>(MaximumDriverBytes))
        return HRESULT_FROM_WIN32(ERROR_INVALID_DATA);
    std::vector<std::byte> outputBytes(static_cast<size_t>(needed));
    auto* const outputMode = reinterpret_cast<DEVMODEW*>(outputBytes.data());
    if (DocumentPropertiesW(nullptr, printer, selection.printer.data(), outputMode, inputMode, DM_IN_BUFFER | DM_OUT_BUFFER) != IDOK ||
        ! CheckedDeviceMode(outputBytes))
        return HRESULT_FROM_WIN32(ERROR_INVALID_DATA);
    const auto applied = SettingsFrom(*outputMode, forms);
    const bool formMatch =
        requested.form.empty() || SamePrintName(applied.form, requested.form) ||
        (requestedPaperSize && (outputMode->dmFields & DM_PAPERSIZE) && outputMode->dmPaperSize == static_cast<short>(requestedPaperSize.value()));
    if (! formMatch || (requested.orientation && applied.orientation != requested.orientation) || (requested.duplex && applied.duplex != requested.duplex) ||
        (requested.collate && applied.collate != requested.collate) || applied.copies != requested.copies)
        return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
    selection.deviceMode = std::move(outputBytes);
    return S_OK;
}

HRESULT PaperForSelection(Selection& selection, Paper& paper) noexcept
{
    const auto* mode = CheckedDeviceMode(selection.deviceMode);
    RETURN_HR_IF(HRESULT_FROM_WIN32(ERROR_INVALID_DATA), ! mode);
    const wil::unique_hdc dc(CreateICW(L"WINSPOOL", selection.printer.c_str(), nullptr, mode));
    return ReadPaper(dc.get(), paper);
}

HRESULT ApplyJobOptions(Selection& selection)
{
    auto* const mode = CheckedDeviceMode(selection.deviceMode);
    RETURN_HR_IF(HRESULT_FROM_WIN32(ERROR_INVALID_DATA), ! mode);
    auto desired = SettingsFrom(*mode);
    if (selection.copies.value_or(desired.copies) == desired.copies && (! selection.collate || selection.collate == desired.collate))
        return S_OK;
    desired.copies = selection.copies.value_or(desired.copies);
    if (selection.collate)
        desired.collate = selection.collate;
    Printer printer;
    RETURN_IF_WIN32_BOOL_FALSE(OpenPrinterW(selection.printer.data(), printer.put(), nullptr));
    RETURN_IF_FAILED(MergeDeviceMode(printer.get(), selection, desired));
    Paper paper;
    RETURN_IF_FAILED(PaperForSelection(selection, paper));
    if (paper != selection.paper)
        return HRESULT_FROM_WIN32(ERROR_INVALID_DATA);
    return S_OK;
}

HRESULT Ticket(Selection& selection, IStream** ticket)
{
    RETURN_IF_FAILED(LoadPrintImports("prntvpt.dll"));
    using Provider = wil::unique_any<HPTPROVIDER, decltype(&PTCloseProvider), PTCloseProvider>;
    Provider provider;
    RETURN_IF_FAILED(PTOpenProvider(selection.printer.c_str(), 1, provider.put()));
    wil::com_ptr<IStream> stream;
    RETURN_IF_FAILED(CreateStreamOnHGlobal(nullptr, TRUE, stream.put()));
    RETURN_IF_FAILED(PTConvertDevModeToPrintTicket(
        provider.get(), static_cast<ULONG>(selection.deviceMode.size()), reinterpret_cast<DEVMODEW*>(selection.deviceMode.data()), kPTJobScope, stream.get()));
    RETURN_IF_FAILED(stream->Seek({}, STREAM_SEEK_SET, nullptr));
    *ticket = stream.detach();
    return S_OK;
}

HRESULT DestinationFormat(Selection& selection, FileFormat& format)
{
    RETURN_IF_FAILED(LoadPrintImports("WINSPOOL.DRV"));
    Printer printer;
    RETURN_IF_WIN32_BOOL_FALSE(OpenPrinterW(selection.printer.data(), printer.put(), nullptr));
    std::vector<BYTE> bytes;
    RETURN_IF_FAILED(ReadPrinterInfo(printer.get(), bytes));
    const auto name = reinterpret_cast<const PRINTER_INFO_2W*>(bytes.data())->pDriverName;
    if (name && SamePrintName(name, L"Microsoft Print To PDF"))
        format = FileFormat::Pdf;
    else if (name && (SamePrintName(name, L"Microsoft XPS Document Writer v4") || SamePrintName(name, L"Microsoft XPS Document Writer")))
        format = FileFormat::OpenXps;
    else
        format = FileFormat::DriverDefined;
    return S_OK;
}

struct OutputIdentity
{
    bool hasFileId{};
    FILE_ID_INFO id{};
    FILE_BASIC_INFO basic{};
    FILE_STANDARD_INFO standard{};

    bool operator==(const OutputIdentity& other) const noexcept
    {
        if (hasFileId != other.hasFileId)
            return false;
        if (hasFileId && (id.VolumeSerialNumber != other.id.VolumeSerialNumber || ! std::ranges::equal(id.FileId.Identifier, other.id.FileId.Identifier)))
            return false;
        return basic.LastWriteTime.QuadPart == other.basic.LastWriteTime.QuadPart && basic.ChangeTime.QuadPart == other.basic.ChangeTime.QuadPart &&
               standard.EndOfFile.QuadPart == other.standard.EndOfFile.QuadPart;
    }
};

HRESULT IdentifyOutput(const std::filesystem::path& path, std::optional<OutputIdentity>& identity)
{
    wil::unique_handle file(CreateFileW(path.c_str(),
                                        FILE_READ_ATTRIBUTES,
                                        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                                        nullptr,
                                        OPEN_EXISTING,
                                        FILE_FLAG_OPEN_REPARSE_POINT,
                                        nullptr));
    if (! file)
    {
        const auto error = GetLastError();
        if (error != ERROR_FILE_NOT_FOUND)
            return HRESULT_FROM_WIN32(error);
        identity.reset();
        return S_OK;
    }
    OutputIdentity facts;
    RETURN_IF_WIN32_BOOL_FALSE(GetFileInformationByHandleEx(file.get(), FileBasicInfo, &facts.basic, sizeof(facts.basic)));
    if ((facts.basic.FileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0u)
        return E_ACCESSDENIED;
    if ((facts.basic.FileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0u)
    {
        FILE_ATTRIBUTE_TAG_INFO tag{};
        RETURN_IF_WIN32_BOOL_FALSE(GetFileInformationByHandleEx(file.get(), FileAttributeTagInfo, &tag, sizeof(tag)));
        if (IsReparseTagNameSurrogate(tag.ReparseTag))
            return E_ACCESSDENIED;
    }
    if (GetFileInformationByHandleEx(file.get(), FileIdInfo, &facts.id, sizeof(facts.id)))
    {
        facts.hasFileId = true;
    }
    else
    {
        const DWORD error = GetLastError();
        if (error != ERROR_INVALID_PARAMETER && error != ERROR_NOT_SUPPORTED && error != ERROR_INVALID_FUNCTION)
            return HRESULT_FROM_WIN32(error);
    }
    RETURN_IF_WIN32_BOOL_FALSE(GetFileInformationByHandleEx(file.get(), FileStandardInfo, &facts.standard, sizeof(facts.standard)));
    identity = facts;
    return S_OK;
}

// Hold the new sibling against replacement until the driver closes its stream.
// Publish the chosen filename only after successful spooling and stream commit.
class FileOutput
{
public:
    FileOutput()                             = default;
    FileOutput(const FileOutput&)            = delete;
    FileOutput& operator=(const FileOutput&) = delete;
    ~FileOutput()
    {
        stream.reset();
        _lease.reset();
        if (! _staged.empty())
            (void)DeleteFileW(_staged.c_str());
    }

    HRESULT Open(const std::filesystem::path& path, const std::filesystem::path& source)
    {
        if (! path.is_absolute())
            return E_INVALIDARG;
        RETURN_IF_FAILED(IdentifyOutput(path, _expected));
        std::error_code error;
        if (! source.empty() && (SamePrintName(path.native(), source.native()) || (_expected && std::filesystem::equivalent(path, source, error))))
            return E_ACCESSDENIED;
        GUID id{};
        RETURN_IF_FAILED(CoCreateGuid(&id));
        wchar_t leaf[40]{};
        if (! StringFromGUID2(id, leaf, static_cast<int>(std::size(leaf))))
            return E_FAIL;
        auto staged = path.parent_path() / std::format(L".redtilde-print-{}.tmp", leaf);
        _lease.reset(CreateFileW(staged.c_str(), 0, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr));
        RETURN_LAST_ERROR_IF(! _lease);
        _staged.swap(staged);
        return SHCreateStreamOnFileEx(_staged.c_str(), STGM_READWRITE | STGM_SHARE_DENY_WRITE, FILE_ATTRIBUTE_NORMAL, FALSE, nullptr, stream.put());
    }

    HRESULT Publish(const std::filesystem::path& path, const std::atomic_bool& cancel, std::atomic_bool& publicationClosed)
    {
        if (cancel.load())
            return Cancelled;
        RETURN_IF_FAILED(stream->Commit(STGC_DEFAULT));
        STATSTG facts{};
        RETURN_IF_FAILED(stream->Stat(&facts, STATFLAG_NONAME));
        if (! facts.cbSize.QuadPart)
            return HRESULT_FROM_WIN32(ERROR_WRITE_FAULT);
        stream.reset();
        if (cancel.load())
            return Cancelled;
        {
            const wil::unique_handle flushHandle(CreateFileW(_staged.c_str(),
                                                             GENERIC_WRITE,
                                                             FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                                                             nullptr,
                                                             OPEN_EXISTING,
                                                             FILE_ATTRIBUTE_NORMAL,
                                                             nullptr));
            RETURN_LAST_ERROR_IF(! flushHandle);
            RETURN_IF_WIN32_BOOL_FALSE(FlushFileBuffers(flushHandle.get()));
        }
        std::optional<OutputIdentity> current;
        RETURN_IF_FAILED(IdentifyOutput(path, current));
        if (current != _expected)
            return HRESULT_FROM_WIN32(ERROR_REVISION_MISMATCH);
        ProcessWorkLease publication;
        RETURN_IF_FAILED(ProcessWork::Acquire(publication));
        bool open = false;
        if (cancel.load() || ! publicationClosed.compare_exchange_strong(open, true))
            return Cancelled;
        _lease.reset();
        if (_expected)
        {
            if (! ReplaceFileW(path.c_str(), _staged.c_str(), nullptr, 0, nullptr, nullptr))
            {
                const DWORD error = GetLastError();
                if (error != ERROR_NOT_SUPPORTED && error != ERROR_INVALID_FUNCTION && error != ERROR_CALL_NOT_IMPLEMENTED)
                    return HRESULT_FROM_WIN32(error);
                RETURN_IF_WIN32_BOOL_FALSE(MoveFileExW(_staged.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH));
            }
        }
        else
        {
            RETURN_IF_WIN32_BOOL_FALSE(MoveFileExW(_staged.c_str(), path.c_str(), MOVEFILE_WRITE_THROUGH));
        }
        _staged.clear();
        return S_OK;
    }

    wil::com_ptr<IStream> stream;

private:
    std::filesystem::path _staged;
    wil::unique_handle _lease;
    std::optional<OutputIdentity> _expected;
};
} // namespace

bool Paper::operator==(const Paper& other) const noexcept
{
    return size.width == other.size.width && size.height == other.size.height && printable.left == other.printable.left &&
           printable.top == other.printable.top && printable.right == other.printable.right && printable.bottom == other.printable.bottom;
}

namespace
{
std::wstring_view TrimPageInput(std::wstring_view text) noexcept
{
    constexpr std::wstring_view space = L" \t\r\n";
    const auto first                  = text.find_first_not_of(space);
    return first == text.npos ? std::wstring_view{} : text.substr(first, text.find_last_not_of(space) - first + 1u);
}
} // namespace

std::optional<unsigned> ParsePageNumber(std::wstring_view text, unsigned pageCount) noexcept
{
    if (text.size() > 512u)
        return std::nullopt;
    unsigned page{};
    for (const auto character : TrimPageInput(text))
    {
        if (character < L'0' || character > L'9')
            return std::nullopt;
        const auto digit = static_cast<unsigned>(character - L'0');
        if (page > pageCount / 10u || (page == pageCount / 10u && digit > pageCount % 10u))
            return std::nullopt;
        page = page * 10u + digit;
    }
    return page ? std::optional{page} : std::nullopt;
}

std::optional<std::vector<PageRange>> ParsePageRanges(std::wstring_view text, unsigned pageCount)
{
    if (text.size() > 512u)
        return std::nullopt;
    std::vector<PageRange> ranges;
    if (TrimPageInput(text).empty())
        return ranges;
    for (;;)
    {
        const auto separator = text.find(L',');
        const auto span      = text.substr(0, separator);
        const auto dash      = span.find_first_of(L"-–");
        const auto first     = ParsePageNumber(span.substr(0, dash), pageCount);
        const auto last      = dash == span.npos ? first : ParsePageNumber(span.substr(dash + 1u), pageCount);
        if (! first || ! last || first.value() > last.value() || ranges.size() == MaximumPageRanges)
            return std::nullopt;
        ranges.push_back({first.value(), last.value()});
        if (separator == text.npos)
            return ranges;
        text.remove_prefix(separator + 1u);
    }
}

bool PageRangesFit(std::span<const PageRange> ranges, unsigned pageCount) noexcept
{
    return std::ranges::all_of(ranges, [pageCount](const auto& range) { return range.first && range.last >= range.first && range.last <= pageCount; });
}

HRESULT ReadPaper(HDC dc, Paper& paper) noexcept
{
    if (! dc)
        return E_HANDLE;
    const int xDpi = GetDeviceCaps(dc, LOGPIXELSX), yDpi = GetDeviceCaps(dc, LOGPIXELSY);
    if (xDpi <= 0 || yDpi <= 0)
        return E_INVALIDARG;
    const float x = 96.f / static_cast<float>(xDpi), y = 96.f / static_cast<float>(yDpi);
    Paper selected;
    selected.size    = {static_cast<float>(GetDeviceCaps(dc, PHYSICALWIDTH)) * x, static_cast<float>(GetDeviceCaps(dc, PHYSICALHEIGHT)) * y};
    const float left = static_cast<float>(GetDeviceCaps(dc, PHYSICALOFFSETX)) * x, top = static_cast<float>(GetDeviceCaps(dc, PHYSICALOFFSETY)) * y;
    selected.printable = {std::max(0.f, left),
                          std::max(0.f, top),
                          std::min(selected.size.width, left + static_cast<float>(GetDeviceCaps(dc, HORZRES)) * x),
                          std::min(selected.size.height, top + static_cast<float>(GetDeviceCaps(dc, VERTRES)) * y)};
    if (! ValidPaper(selected))
        return E_INVALIDARG;
    paper = selected;
    return S_OK;
}

HRESULT ConfigurePrinter(const std::wstring& name, const std::optional<PrinterSettings>& requested, PrinterConfiguration& result)
{
    RETURN_HR_IF(HRESULT_FROM_WIN32(ERROR_PRINTER_NOT_FOUND), name.empty());
    RETURN_IF_FAILED(LoadPrintImports("WINSPOOL.DRV"));
    PrinterConfiguration configured;
    auto& selection   = configured.selection;
    selection.printer = name;
    Printer printer;
    RETURN_IF_WIN32_BOOL_FALSE(OpenPrinterW(selection.printer.data(), printer.put(), nullptr));
    std::vector<BYTE> info;
    RETURN_IF_FAILED(ReadPrinterInfo(printer.get(), info));
    const auto port = reinterpret_cast<const PRINTER_INFO_2W*>(info.data())->pPortName;
    RETURN_HR_IF(HRESULT_FROM_WIN32(ERROR_INVALID_DATA), ! port || port[0] == L'\0');
    selection.port    = port;
    const LONG needed = DocumentPropertiesW(nullptr, printer.get(), selection.printer.data(), nullptr, nullptr, 0);
    if (needed < static_cast<LONG>(sizeof(DEVMODEW)) || needed > static_cast<LONG>(MaximumDriverBytes))
        return HRESULT_FROM_WIN32(ERROR_INVALID_DATA);
    selection.deviceMode.resize(static_cast<size_t>(needed));
    auto* const initialMode = reinterpret_cast<DEVMODEW*>(selection.deviceMode.data());
    if (DocumentPropertiesW(nullptr, printer.get(), selection.printer.data(), initialMode, nullptr, DM_OUT_BUFFER) != IDOK ||
        ! CheckedDeviceMode(selection.deviceMode))
        return HRESULT_FROM_WIN32(ERROR_INVALID_DATA);
    const auto printerForms = ListPrinterForms(printer.get(), name, port, initialMode);
    if (requested)
        RETURN_IF_FAILED(MergeDeviceMode(printer.get(), selection, requested.value(), printerForms));
    RETURN_IF_FAILED(PaperForSelection(selection, selection.paper));
    const auto* const mode = CheckedDeviceMode(selection.deviceMode);
    RETURN_HR_IF(HRESULT_FROM_WIN32(ERROR_INVALID_DATA), ! mode);
    configured.settings = SettingsFrom(*mode, printerForms);
    configured.forms.reserve(printerForms.size() + 1u);
    for (const auto& form : printerForms)
        configured.forms.push_back(form.name);
    if (! configured.settings.form.empty() &&
        std::ranges::none_of(configured.forms, [&](const auto& form) { return SamePrintName(form, configured.settings.form); }))
        configured.forms.insert(configured.forms.begin(), configured.settings.form);
    if (mode->dmFields & DM_COPIES)
    {
        const auto copies        = DeviceCapabilitiesW(name.c_str(), port, DC_COPIES, nullptr, mode);
        configured.maximumCopies = static_cast<unsigned>(std::clamp(copies, 1, static_cast<int>((std::numeric_limits<short>::max)())));
    }
    configured.settings.copies = std::min(configured.settings.copies, configured.maximumCopies);
    if (configured.settings.duplex && DeviceCapabilitiesW(name.c_str(), port, DC_DUPLEX, nullptr, mode) != 1)
        configured.settings.duplex.reset();
    if (configured.settings.collate && DeviceCapabilitiesW(name.c_str(), port, DC_COLLATE, nullptr, mode) != 1)
        configured.settings.collate.reset();
    result = std::move(configured);
    return S_OK;
}

namespace
{
constexpr DWORD DefaultPrinterConfigurationTimeoutMs = 1500u;
constexpr std::size_t MaximumSpoolerProbes           = 8u;
constexpr std::size_t MaximumSpoolerSubmits          = 4u;
std::atomic_size_t activeSpoolerProbes{0u};
std::atomic_size_t activeSpoolerSubmits{0u};
static_assert(std::is_trivially_destructible_v<std::atomic_size_t>);

struct Request
{
    std::uint64_t id{};
    std::uint64_t printerEpoch = 1u;
    unsigned page              = 1u;
    std::optional<std::wstring> printer;
    std::optional<PrinterSettings> settings;
    std::optional<Selection> selection;
};

enum class PostResult
{
    Posted,
    Superseded,
    Cancelled
};
} // namespace

struct Operation
{
    Operation()                            = default;
    Operation(const Operation&)            = delete;
    Operation& operator=(const Operation&) = delete;
    std::mutex mutex;
    HWND window{};
    UINT message{};
    wil::unique_event_nothrow requested, fileChosen, cancelled;
    std::atomic_bool cancel{};
    std::atomic_bool publicationClosed{};
    std::uint64_t activeRequestId    = 1u;
    std::uint64_t activePrinterEpoch = 1u;
    std::optional<Notice> notice;
    std::optional<Notice> pendingConfig;
    std::optional<Request> request;
    HRESULT fileStatus = Cancelled;
    std::filesystem::path destination;

    PostResult Post(Notice next) noexcept
    {
        const std::lock_guard lock(mutex);
        if (! window || cancel.load())
            return PostResult::Cancelled;
        if (next.kind == Notice::Kind::Preview)
        {
            if (next.printerEpoch != activePrinterEpoch)
                return PostResult::Superseded;
            if (next.requestId != activeRequestId)
            {
                if (next.stage == Stage::ConfigurePrinter)
                {
                    pendingConfig = Notice{.kind           = Notice::Kind::Preview,
                                           .result         = next.result,
                                           .stage          = next.stage,
                                           .printerEpoch   = next.printerEpoch,
                                           .printerPending = next.printerPending,
                                           .printer        = std::move(next.printer),
                                           .configuration  = std::move(next.configuration)};
                }
                return PostResult::Superseded;
            }
            if (pendingConfig && pendingConfig->printerEpoch == activePrinterEpoch && next.stage != Stage::ConfigurePrinter)
            {
                next.stage          = pendingConfig->stage;
                next.result         = pendingConfig->result;
                next.printer        = std::move(pendingConfig->printer);
                next.printerPending = pendingConfig->printerPending;
                next.configuration  = std::move(pendingConfig->configuration);
                pendingConfig.reset();
            }
            else if (next.stage == Stage::ConfigurePrinter)
            {
                pendingConfig.reset();
            }
        }
        if (notice && notice->destinations && ! next.destinations)
            next.destinations = std::move(notice->destinations);
        notice = std::move(next);
        return PostMessageW(window, message, 0, 0) != FALSE ? PostResult::Posted : PostResult::Cancelled;
    }
};

namespace
{
struct Work
{
    Work()                       = default;
    Work(const Work&)            = delete;
    Work& operator=(const Work&) = delete;
    ProcessWorkLease lease;
    std::shared_ptr<Operation> operation;
    Job job;
    bool driverActive{};
};

struct PrinterConfigProbe final
{
    PrinterConfigProbe()                                     = default;
    ~PrinterConfigProbe()                                    = default;
    PrinterConfigProbe(const PrinterConfigProbe&)            = delete;
    PrinterConfigProbe& operator=(const PrinterConfigProbe&) = delete;
    PrinterConfigProbe(PrinterConfigProbe&&)                 = delete;
    PrinterConfigProbe& operator=(PrinterConfigProbe&&)      = delete;

    std::uint64_t printerEpoch = 1u;
    std::wstring printer;
    std::optional<PrinterSettings> requested;
    bool retryWithoutSettings{};
    std::atomic_bool abandoned{};
    wil::unique_event_nothrow done;
    HRESULT result = E_FAIL;
    std::optional<PrinterConfiguration> configuration;
#if defined(ENABLE_TESTS)
    bool useTestPrinter{};
    std::function<HRESULT(const std::wstring&, const std::optional<PrinterSettings>&, PrinterConfiguration&)> printerForTest;
    ProcessWorkLease testLease;
#endif
};

DWORD WINAPI RunPrinterConfigProbe(void* context) noexcept
{
    const std::unique_ptr<std::shared_ptr<PrinterConfigProbe>> holder(static_cast<std::shared_ptr<PrinterConfigProbe>*>(context));
    const auto probe = *holder;
#if defined(ENABLE_TESTS)
    // Release any test callback lease only after clearing the test callback and signaling completion.
    ProcessWorkLease testLease = std::move(probe->testLease);
#endif
    const auto cleanup = wil::scope_exit([&]() noexcept
    {
        activeSpoolerProbes.fetch_sub(1u, std::memory_order_acq_rel);
        (void)probe->done.SetEvent();
    });
    try
    {
        const HRESULT com = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
        if (FAILED(com) && com != RPC_E_CHANGED_MODE)
        {
            probe->result = com;
            return 0u;
        }
        const wil::unique_call<decltype(&CoUninitialize), CoUninitialize> apartment(SUCCEEDED(com));
        PrinterConfiguration configured;
#if defined(ENABLE_TESTS)
        const auto releaseCallback = wil::scope_exit([&]() noexcept { probe->printerForTest = {}; });
        if (probe->useTestPrinter)
        {
            HRESULT hr = probe->printerForTest ? probe->printerForTest(probe->printer, probe->requested, configured) : E_INVALIDARG;
            if (FAILED(hr) && probe->retryWithoutSettings && probe->requested && ! probe->abandoned.load(std::memory_order_acquire))
                hr = probe->printerForTest ? probe->printerForTest(probe->printer, std::nullopt, configured) : E_INVALIDARG;
            probe->result = hr;
            if (SUCCEEDED(hr))
                probe->configuration = std::move(configured);
            return 0u;
        }
#endif
        HRESULT hr = ConfigurePrinter(probe->printer, probe->requested, configured);
        if (FAILED(hr) && probe->retryWithoutSettings && probe->requested && ! probe->abandoned.load(std::memory_order_acquire))
            hr = ConfigurePrinter(probe->printer, std::nullopt, configured);
        probe->result = hr;
        if (SUCCEEDED(hr))
            probe->configuration = std::move(configured);
    }
    catch (const std::bad_alloc&)
    {
        DxUi::Failure::FailAllocation();
    }
    catch (const std::exception&)
    {
        DxUi::Failure::FailUnexpected();
    }
    return 0u;
}

HRESULT StartPrinterConfigProbe([[maybe_unused]] const Work& work,
                                std::uint64_t printerEpoch,
                                bool retryWithoutSettings,
                                std::wstring printer,
                                std::optional<PrinterSettings> requested,
                                std::shared_ptr<PrinterConfigProbe>& outProbe)
{
    outProbe.reset();
#if defined(ENABLE_TESTS)
    const bool useTestPrinter = work.job.destinationsForTest.has_value() && ! work.job.nativePrinterConfigurationForTest;
    if (! useTestPrinter)
        RETURN_IF_FAILED(DxUi::Failure::InvokeNative(&LoadPrintImports, "WINSPOOL.DRV"));
#else
    RETURN_IF_FAILED(DxUi::Failure::InvokeNative(&LoadPrintImports, "WINSPOOL.DRV"));
#endif
    auto probe = std::make_shared<PrinterConfigProbe>();
    RETURN_IF_FAILED(probe->done.create(wil::EventOptions::ManualReset));
    probe->printerEpoch         = printerEpoch;
    probe->printer              = std::move(printer);
    probe->requested            = std::move(requested);
    probe->retryWithoutSettings = retryWithoutSettings;
#if defined(ENABLE_TESTS)
    probe->useTestPrinter = useTestPrinter;
    if (useTestPrinter)
    {
        probe->printerForTest = work.job.printerForTest;
        RETURN_IF_FAILED(ProcessWork::Acquire(probe->testLease));
    }
#endif
    std::size_t current = activeSpoolerProbes.load(std::memory_order_acquire);
    for (;;)
    {
        if (current >= MaximumSpoolerProbes)
            return HRESULT_FROM_WIN32(ERROR_BUSY);
        if (activeSpoolerProbes.compare_exchange_weak(current, current + 1u, std::memory_order_acq_rel))
            break;
    }
    auto holder = std::make_unique<std::shared_ptr<PrinterConfigProbe>>(probe);
    const wil::unique_handle thread(CreateThread(nullptr, 0u, RunPrinterConfigProbe, holder.get(), 0u, nullptr));
    if (! thread)
    {
        const DWORD error = GetLastError();
        activeSpoolerProbes.fetch_sub(1u, std::memory_order_acq_rel);
        return HRESULT_FROM_WIN32(error);
    }
    (void)holder.release();
    outProbe = std::move(probe);
    return S_OK;
}

// The preview's DxUi factory is single-threaded. Submit on that same worker
// so recording, driver consumption and all resource release have one owner.
HRESULT SubmitOnPrintWorker(Work& work, Selection& selection, Pages& pages, Notice& finished)
{
    auto& operation = *work.operation;
    if (operation.cancel.load())
        return Cancelled;

    std::size_t active = activeSpoolerSubmits.load(std::memory_order_acquire);
    for (;;)
    {
        if (active >= MaximumSpoolerSubmits)
            return HRESULT_FROM_WIN32(ERROR_BUSY);
        if (activeSpoolerSubmits.compare_exchange_weak(active, active + 1u, std::memory_order_acq_rel))
            break;
    }
    work.driverActive = true;
    // From here the driver owns its stream, renderer and COM apartment. All
    // callbacks/outputs use operation cancellation and no longer pin UI drain.
    work.lease.Reset();

    wil::com_ptr<IWICImagingFactory> wic;
    RETURN_IF_FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(wic.put())));
    finished.stage = Stage::ConfigurePrinter;
#if defined(ENABLE_TESTS)
    if (! work.job.fileDriverForTest)
#endif
        RETURN_IF_FAILED(ApplyJobOptions(selection));
    std::filesystem::path destination;
    if (IsFilePort(selection.port))
    {
        finished.stage = Stage::ChooseFile;
        FileFormat format{};
#if defined(ENABLE_TESTS)
        if (work.job.fileDriverForTest)
            format = FileFormat::Pdf;
        else
#endif
        {
            RETURN_IF_FAILED(DestinationFormat(selection, format));
        }
        if (operation.Post({.kind = Notice::Kind::ChooseFile, .format = format}) != PostResult::Posted)
            return Cancelled;
        const HANDLE waitHandles[2]{operation.cancelled.get(), operation.fileChosen.get()};
        if (WaitForMultipleObjects(2u, waitHandles, FALSE, INFINITE) != WAIT_OBJECT_0 + 1u || operation.cancel.load())
            return Cancelled;
        const std::lock_guard lock(operation.mutex);
        RETURN_IF_FAILED(operation.fileStatus);
        destination = std::move(operation.destination);
        if (! destination.is_absolute())
            return E_INVALIDARG;
    }
    if (operation.cancel.load())
        return Cancelled;

    FileOutput output;
    if (! destination.empty())
    {
        finished.stage = Stage::SaveFile;
        RETURN_IF_FAILED(output.Open(destination, work.job.document.path));
    }
#if defined(ENABLE_TESTS)
    if (work.job.fileDriverForTest)
    {
        if (! output.stream)
            return E_INVALIDARG;
        RETURN_IF_FAILED(work.job.fileDriverForTest(*output.stream));
        RETURN_IF_FAILED(output.Publish(destination, operation.cancel, operation.publicationClosed));
        finished.savedFile = true;
        return S_OK;
    }
#endif
    finished.stage = Stage::PrepareJob;
    wil::com_ptr<IStream> ticket;
    RETURN_IF_FAILED(Ticket(selection, ticket.put()));
    wil::com_ptr<IPrintDocumentPackageTargetFactory> factory;
    RETURN_IF_FAILED(CoCreateInstance(__uuidof(PrintDocumentPackageTargetFactory), nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(factory.put())));
    wil::com_ptr<IPrintDocumentPackageTarget> target;
    RETURN_IF_FAILED(factory->CreateDocumentPackageTargetForPrintJob(
        selection.printer.c_str(), work.job.document.title.c_str(), output.stream.get(), ticket.get(), target.put()));
    struct PackageStatusSink final : IPrintDocumentPackageStatusEvent
    {
        PackageStatusSink()                                    = default;
        PackageStatusSink(const PackageStatusSink&)            = delete;
        PackageStatusSink& operator=(const PackageStatusSink&) = delete;
        PackageStatusSink(PackageStatusSink&&)                 = delete;
        PackageStatusSink& operator=(PackageStatusSink&&)      = delete;

        std::atomic_ulong _refs{1u};
        wil::unique_handle _done;
        std::atomic<PrintDocumentPackageCompletion> _completion{PrintDocumentPackageCompletion_InProgress};
        std::atomic<HRESULT> _packageStatus{S_OK};

        HRESULT Initialize() noexcept
        {
            _done.reset(CreateEventW(nullptr, TRUE, FALSE, nullptr));
            return _done ? S_OK : HRESULT_FROM_WIN32(GetLastError());
        }
        HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void** out) noexcept override
        {
            if (! out)
                return E_POINTER;
            *out = nullptr;
            if (iid == IID_IUnknown || iid == IID_IDispatch || iid == __uuidof(IPrintDocumentPackageStatusEvent))
            {
                *out = static_cast<IPrintDocumentPackageStatusEvent*>(this);
                AddRef();
                return S_OK;
            }
            return E_NOINTERFACE;
        }
        ULONG STDMETHODCALLTYPE AddRef() noexcept override
        {
            return _refs.fetch_add(1u, std::memory_order_relaxed) + 1u;
        }
        ULONG STDMETHODCALLTYPE Release() noexcept override
        {
            const ULONG remaining = _refs.fetch_sub(1u, std::memory_order_acq_rel) - 1u;
            if (remaining == 0u)
                delete this;
            return remaining;
        }
        HRESULT STDMETHODCALLTYPE GetTypeInfoCount(UINT* pctinfo) noexcept override
        {
            if (pctinfo)
                *pctinfo = 0u;
            return S_OK;
        }
        HRESULT STDMETHODCALLTYPE GetTypeInfo(UINT, LCID, ITypeInfo** out) noexcept override
        {
            if (out)
                *out = nullptr;
            return E_NOTIMPL;
        }
        HRESULT STDMETHODCALLTYPE GetIDsOfNames(REFIID, LPOLESTR*, UINT, LCID, DISPID*) noexcept override
        {
            return E_NOTIMPL;
        }
        HRESULT STDMETHODCALLTYPE Invoke(DISPID, REFIID, LCID, WORD, DISPPARAMS*, VARIANT*, EXCEPINFO*, UINT*) noexcept override
        {
            return E_NOTIMPL;
        }
        HRESULT STDMETHODCALLTYPE PackageStatusUpdated(PrintDocumentPackageStatus* packageStatus) noexcept override
        {
            if (packageStatus && packageStatus->Completion != PrintDocumentPackageCompletion_InProgress)
            {
                _packageStatus.store(packageStatus->PackageStatus, std::memory_order_release);
                _completion.store(packageStatus->Completion, std::memory_order_release);
                if (_done)
                    (void)SetEvent(_done.get());
            }
            return S_OK;
        }
    };
    wil::com_ptr<PackageStatusSink> statusSink;
    wil::com_ptr<IConnectionPoint> connectionPoint;
    DWORD statusCookie{};
    if (! destination.empty())
    {
        wil::com_ptr<IConnectionPointContainer> container;
        if (SUCCEEDED(target->QueryInterface(IID_PPV_ARGS(container.put()))) &&
            SUCCEEDED(container->FindConnectionPoint(__uuidof(IPrintDocumentPackageStatusEvent), connectionPoint.put())))
        {
            statusSink.attach(new (std::nothrow) PackageStatusSink());
            if (statusSink && SUCCEEDED(statusSink->Initialize()))
            {
                if (FAILED(connectionPoint->Advise(statusSink.get(), &statusCookie)))
                {
                    statusCookie = 0u;
                    statusSink.reset();
                    connectionPoint.reset();
                }
            }
            else
            {
                statusSink.reset();
                connectionPoint.reset();
            }
        }
    }
    const auto unadvise = wil::scope_exit([&]() noexcept
    {
        if (connectionPoint && statusCookie != 0u)
            (void)connectionPoint->Unadvise(statusCookie);
    });
    wil::com_ptr<ID2D1Device> device;
    pages.Context().GetDevice(device.put());
    wil::com_ptr<ID2D1PrintControl> print;
    auto cancelTarget = wil::scope_exit([&]() noexcept
    {
        // Cancel target before releasing print control so downstream filters abort promptly.
        if (target)
            (void)target->Cancel();
        print.reset();
    });
    RETURN_IF_FAILED(device->CreatePrintControl(wic.get(), target.get(), nullptr, print.put()));
    for (unsigned page = 1u; page <= pages.Count(); ++page)
    {
        if (operation.cancel.load())
            return Cancelled;
        if (! selection.ranges.empty() &&
            std::ranges::none_of(selection.ranges, [page](const auto& range) { return page >= range.first && page <= range.last; }))
            continue;
        finished.stage      = Stage::Page;
        finished.failedPage = page;
        wil::com_ptr<ID2D1CommandList> commands;
        RETURN_IF_FAILED(pages.Record(page, commands.put()));
        if (operation.cancel.load())
            return Cancelled;
        RETURN_IF_FAILED(print->AddPage(commands.get(), pages.PhysicalSize(selection.paper), nullptr));
    }
    if (operation.cancel.load())
        return Cancelled;
    finished.stage = Stage::FinishJob;
    RETURN_IF_FAILED(print->Close());
    if (statusSink && statusSink->_done)
    {
        while (statusSink->_completion.load(std::memory_order_acquire) == PrintDocumentPackageCompletion_InProgress)
        {
            if (operation.cancel.load())
                return Cancelled;
            const DWORD waited = WaitForSingleObject(statusSink->_done.get(), 100u);
            if (waited == WAIT_OBJECT_0)
                break;
            if (waited == WAIT_FAILED)
                return HRESULT_FROM_WIN32(GetLastError());
        }
        const auto completion = statusSink->_completion.load(std::memory_order_acquire);
        if (completion == PrintDocumentPackageCompletion_Canceled)
            return Cancelled;
        if (completion == PrintDocumentPackageCompletion_Failed)
        {
            const HRESULT pkgHr = statusSink->_packageStatus.load(std::memory_order_acquire);
            return FAILED(pkgHr) ? pkgHr : E_FAIL;
        }
    }
    cancelTarget.release();
    print.reset();
    target.reset();
    if (! destination.empty())
    {
        finished.stage = Stage::SaveFile;
        RETURN_IF_FAILED(output.Publish(destination, operation.cancel, operation.publicationClosed));
        finished.savedFile = true;
    }
    return S_OK;
}

HRESULT Submit(Work& work, Selection& selection, Pages& pages, Notice& finished)
{
    auto& operation = *work.operation;
    if (operation.cancel.load())
        return Cancelled;
    if (! pages.Supports(selection.paper))
    {
        finished.stage = Stage::PrepareJob;
        return HRESULT_FROM_WIN32(ERROR_INVALID_FORM_NAME);
    }
    const auto count   = pages.Count();
    const auto& ranges = selection.ranges;
    if (! PageRangesFit(ranges, count))
    {
        finished.invalidRangePageCount = count;
        return E_INVALIDARG;
    }
#if defined(ENABLE_TESTS)
    auto& job = work.job;
    if (job.pageForTest)
    {
        if (job.submissionForTest)
            job.submissionForTest(selection);
        for (unsigned page = 1u; page <= count; ++page)
        {
            if (operation.cancel.load())
                return Cancelled;
            if (! ranges.empty() && std::ranges::none_of(ranges, [page](const auto& range) { return page >= range.first && page <= range.last; }))
                continue;
            finished.stage      = Stage::Page;
            finished.failedPage = page;
            wil::com_ptr<ID2D1CommandList> commands;
            RETURN_IF_FAILED(pages.Record(page, commands.put()));
            RETURN_IF_FAILED(job.pageForTest(page, *commands));
        }
        finished.stage = Stage::FinishJob;
        return job.finishForTest ? job.finishForTest() : S_OK;
    }
#endif
    return SubmitOnPrintWorker(work, selection, pages, finished);
}

constexpr Paper FallbackLetterPaper{{816.f, 1056.f}, {0.f, 0.f, 816.f, 1056.f}};

std::optional<Request> DequeueRequest(Operation& operation) noexcept
{
    const std::lock_guard lock(operation.mutex);
    return std::exchange(operation.request, std::nullopt);
}

void ResetUnconfiguredPaper(std::wstring& configuredPrinter, std::wstring_view targetPrinter, Paper& desired) noexcept
{
    if (! SamePrintName(configuredPrinter, targetPrinter))
    {
        configuredPrinter.clear();
        desired = FallbackLetterPaper;
    }
}

HRESULT UpdateAndPostPreview(std::unique_ptr<Pages>& pages,
                             const Document& document,
                             IWICImagingFactory* wic,
                             Operation& operation,
                             Paper& currentPaper,
                             const Paper& desiredPaper,
                             bool fallbackPaper,
                             unsigned page,
                             Notice& notice)
{
    if (! pages)
    {
        auto staged = std::make_unique<Pages>();
        RETURN_IF_FAILED(staged->Initialize(document, desiredPaper, wic, operation.cancel));
        pages        = std::move(staged);
        currentPaper = desiredPaper;
    }
    else if (desiredPaper != currentPaper)
    {
        RETURN_IF_FAILED(pages->SetPaper(desiredPaper, operation.cancel));
        currentPaper = desiredPaper;
    }
    notice.preview.emplace();
    notice.preview->fallbackPaper = fallbackPaper && ! pages->HasFixedPaperSize();
    RETURN_IF_FAILED(pages->Preview(std::clamp(page, 1u, pages->Count()), notice.preview.value()));
    return operation.Post(std::move(notice)) == PostResult::Cancelled ? Cancelled : S_OK;
}

HRESULT WaitForPrinterProbe(Operation& operation,
                            const std::shared_ptr<PrinterConfigProbe>& probe,
                            DWORD timeoutMs,
                            std::uint64_t currentEpoch,
                            std::uint64_t& currentRequestId,
                            unsigned& currentPage,
                            std::wstring& configuredPrinter,
                            std::wstring_view activePrinter,
                            Paper& desired,
                            Notice& notice,
                            std::shared_ptr<PrinterConfigProbe>& pendingProbe,
                            Request& request,
                            bool& switchRequest)
{
    switchRequest            = false;
    const ULONGLONG deadline = GetTickCount64() + timeoutMs;
    for (;;)
    {
        const ULONGLONG now   = GetTickCount64();
        const DWORD remaining = now >= deadline ? 0u : static_cast<DWORD>(deadline - now);
        const HANDLE waitHandles[2]{operation.requested.get(), probe->done.get()};
        const DWORD waited = WaitForMultipleObjects(2u, waitHandles, FALSE, remaining);
        if (waited == WAIT_OBJECT_0)
        {
            if (operation.cancel.load())
            {
                probe->abandoned.store(true, std::memory_order_release);
                return Cancelled;
            }
            auto next = DequeueRequest(operation);
            if (! next)
                continue;
            if (! next->selection && ! next->printer && next->printerEpoch == currentEpoch)
            {
                currentRequestId = next->id;
                notice.requestId = currentRequestId;
                currentPage      = next->page;
                continue;
            }
            probe->abandoned.store(true, std::memory_order_release);
            request       = std::move(*next);
            switchRequest = true;
            return S_OK;
        }
        if (waited == WAIT_OBJECT_0 + 1u)
        {
            if (operation.cancel.load())
                return Cancelled;
            notice.result = probe->result;
            if (SUCCEEDED(probe->result) && probe->configuration)
            {
                configuredPrinter    = probe->configuration->selection.printer;
                desired              = probe->configuration->selection.paper;
                notice.configuration = std::move(probe->configuration);
            }
            else
                ResetUnconfiguredPaper(configuredPrinter, activePrinter, desired);
            return S_OK;
        }
        if (waited == WAIT_TIMEOUT)
        {
            if (operation.cancel.load())
            {
                probe->abandoned.store(true, std::memory_order_release);
                return Cancelled;
            }
            pendingProbe          = probe;
            notice.printerPending = true;
            notice.result         = S_OK;
            ResetUnconfiguredPaper(configuredPrinter, activePrinter, desired);
            return S_OK;
        }
        probe->abandoned.store(true, std::memory_order_release);
        return HRESULT_FROM_WIN32(GetLastError());
    }
}

HRESULT RunSession(Work& work, Notice& finished)
{
    auto& operation = *work.operation;
    if (operation.cancel.load())
        return Cancelled;
    wil::com_ptr<IWICImagingFactory> wic;
    RETURN_IF_FAILED(DxUi::Failure::InvokeNative(&CoCreateInstance,
                                                 CLSID_WICImagingFactory,
                                                 nullptr,
                                                 static_cast<DWORD>(CLSCTX_INPROC_SERVER),
                                                 __uuidof(IWICImagingFactory),
                                                 reinterpret_cast<void**>(wic.put())));
    auto& job = work.job;
    const DWORD timeoutMs =
#if defined(ENABLE_TESTS)
        job.printerTimeoutMsForTest.value_or(DefaultPrinterConfigurationTimeoutMs);
#else
        DefaultPrinterConfigurationTimeoutMs;
#endif
    auto destinations =
#if defined(ENABLE_TESTS)
        job.destinationsForTest ? std::move(job.destinationsForTest.value()) :
#endif
                                ListDestinations(job.initialPrinter);
    const auto selectedPrinter = destinations.selected;
    if (operation.Post({.kind = Notice::Kind::Destinations, .printer = selectedPrinter, .destinations = std::move(destinations)}) == PostResult::Cancelled)
        return Cancelled;

    auto paper = FallbackLetterPaper;
    std::wstring configuredPrinter;
    std::unique_ptr<Pages> pages;
    Request request{.id           = 1u,
                    .printerEpoch = 1u,
                    .printer      = selectedPrinter,
                    .settings     = SamePrintName(job.initialPrinter, selectedPrinter) ? std::move(job.initialSettings) : std::nullopt};
    bool initialRequest            = true;
    std::uint64_t currentRequestId = 1u;
    std::uint64_t currentEpoch     = 1u;
    unsigned currentPage           = 1u;
    std::wstring activePrinter     = selectedPrinter;
    std::shared_ptr<PrinterConfigProbe> pendingProbe;
    const auto abandonPending = wil::scope_exit([&]() noexcept
    {
        if (pendingProbe)
            pendingProbe->abandoned.store(true, std::memory_order_release);
    });

    for (;;)
    {
        if (operation.cancel.load())
            return Cancelled;
        if (request.selection)
        {
            if (pendingProbe)
            {
                pendingProbe->abandoned.store(true, std::memory_order_release);
                pendingProbe.reset();
            }
            finished.stage   = Stage::PrepareJob;
            finished.printer = request.selection.value().printer;
            if (! pages || configuredPrinter.empty() || ! SamePrintName(configuredPrinter, request.selection->printer) || request.selection->paper != paper)
                return E_INVALIDARG;
            return Submit(work, request.selection.value(), *pages, finished);
        }

        currentRequestId = request.id;
        currentEpoch     = request.printerEpoch;
        currentPage      = request.page;
        Notice notice{.kind = Notice::Kind::Preview, .requestId = currentRequestId, .printerEpoch = currentEpoch};
        auto desired = paper;
        if (request.printer)
        {
            if (pendingProbe)
            {
                pendingProbe->abandoned.store(true, std::memory_order_release);
                pendingProbe.reset();
            }
            activePrinter    = request.printer.value();
            const bool retry = std::exchange(initialRequest, false) && request.settings.has_value();
            if (! activePrinter.empty())
            {
                notice.stage   = Stage::ConfigurePrinter;
                notice.printer = activePrinter;
                std::shared_ptr<PrinterConfigProbe> probe;
                const HRESULT started = StartPrinterConfigProbe(work, currentEpoch, retry, activePrinter, std::move(request.settings), probe);
                if (FAILED(started))
                {
                    notice.result = started;
                    ResetUnconfiguredPaper(configuredPrinter, activePrinter, desired);
                }
                else
                {
                    bool switchRequest{};
                    RETURN_IF_FAILED(WaitForPrinterProbe(operation,
                                                         probe,
                                                         timeoutMs,
                                                         currentEpoch,
                                                         currentRequestId,
                                                         currentPage,
                                                         configuredPrinter,
                                                         activePrinter,
                                                         desired,
                                                         notice,
                                                         pendingProbe,
                                                         request,
                                                         switchRequest));
                    if (switchRequest)
                        continue;
                }
            }
            else
            {
                configuredPrinter.clear();
                desired = FallbackLetterPaper;
            }
        }
        else
        {
            initialRequest        = false;
            notice.printer        = activePrinter;
            notice.printerPending = (pendingProbe != nullptr);
        }

        RETURN_IF_FAILED(UpdateAndPostPreview(pages, job.document, wic.get(), operation, paper, desired, configuredPrinter.empty(), currentPage, notice));

        for (;;)
        {
            if (operation.cancel.load())
                return Cancelled;
            if (! pendingProbe)
            {
                if (! operation.requested.wait())
                    return E_FAIL;
                if (operation.cancel.load())
                    return Cancelled;
                auto next = DequeueRequest(operation);
                if (! next)
                    continue;
                request = std::move(*next);
                break;
            }
            const HANDLE waitHandles[2]{operation.requested.get(), pendingProbe->done.get()};
            const DWORD waited = WaitForMultipleObjects(2u, waitHandles, FALSE, INFINITE);
            if (waited == WAIT_OBJECT_0)
            {
                if (operation.cancel.load())
                    return Cancelled;
                auto next = DequeueRequest(operation);
                if (! next)
                    continue;
                request = std::move(*next);
                break;
            }
            if (waited == WAIT_OBJECT_0 + 1u)
            {
                if (operation.cancel.load())
                    return Cancelled;
                const auto completed = std::move(pendingProbe);
                if (completed->printerEpoch != currentEpoch)
                    continue;
                Notice resolved{.kind           = Notice::Kind::Preview,
                                .result         = completed->result,
                                .stage          = Stage::ConfigurePrinter,
                                .requestId      = currentRequestId,
                                .printerEpoch   = completed->printerEpoch,
                                .printerPending = false,
                                .printer        = completed->printer};
                auto resolvedDesired = paper;
                if (SUCCEEDED(completed->result) && completed->configuration)
                {
                    configuredPrinter      = completed->configuration->selection.printer;
                    resolvedDesired        = completed->configuration->selection.paper;
                    resolved.configuration = std::move(completed->configuration);
                }
                else
                    ResetUnconfiguredPaper(configuredPrinter, completed->printer, resolvedDesired);
                RETURN_IF_FAILED(
                    UpdateAndPostPreview(pages, job.document, wic.get(), operation, paper, resolvedDesired, configuredPrinter.empty(), currentPage, resolved));
                continue;
            }
            return HRESULT_FROM_WIN32(GetLastError());
        }
    }
}

void CALLBACK RunPrint(PTP_CALLBACK_INSTANCE instance, void* context) noexcept
{
    if (instance)
        (void)CallbackMayRunLong(instance);
    std::unique_ptr<Work> work(static_cast<Work*>(context));
    const auto retireDriver = wil::scope_exit([&]() noexcept
    {
        const bool active = work->driverActive;
        work.reset();
        if (active)
            activeSpoolerSubmits.fetch_sub(1u, std::memory_order_acq_rel);
    });
    Notice finished{.kind = Notice::Kind::Finished};
    try
    {
        const HRESULT com = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
        if (SUCCEEDED(com) || com == RPC_E_CHANGED_MODE)
        {
            const wil::unique_call<decltype(&CoUninitialize), CoUninitialize> apartment(SUCCEEDED(com));
            const DxUi::Failure::Scope failureScope;
            finished.result = RunSession(*work, finished);
        }
        else
            finished.result = com;
    }
    catch (const std::bad_alloc&)
    {
        DxUi::Failure::FailAllocation();
    }
    catch (const std::exception&)
    {
        DxUi::Failure::FailUnexpected();
    }
    work->job = Job{};
    (void)work->operation->Post(std::move(finished));
}
} // namespace

HRESULT Start(HWND owner, UINT message, Job job, std::shared_ptr<Operation>& operation)
{
    auto staged = std::make_shared<Operation>();
    RETURN_IF_FAILED(staged->requested.create(wil::EventOptions::None));
    RETURN_IF_FAILED(staged->fileChosen.create(wil::EventOptions::ManualReset));
    RETURN_IF_FAILED(staged->cancelled.create(wil::EventOptions::ManualReset));
    staged->window  = owner;
    staged->message = message;
    auto work       = std::make_unique<Work>();
    RETURN_IF_FAILED(ProcessWork::Acquire(work->lease));
    work->operation = staged;
    work->job       = std::move(job);
    auto* admitted  = work.release();
    if (! TrySubmitThreadpoolCallback(RunPrint, admitted, nullptr))
    {
        const DWORD error = GetLastError();
        work.reset(admitted);
        return HRESULT_FROM_WIN32(error);
    }
    operation = std::move(staged);
    return S_OK;
}

std::optional<Notice> TakeNotice(const std::shared_ptr<Operation>& operation)
{
    if (! operation)
        return std::nullopt;
    const std::lock_guard lock(operation->mutex);
    return std::exchange(operation->notice, std::nullopt);
}

void RequestPreview(Operation& operation, unsigned page) noexcept
{
    const std::lock_guard lock(operation.mutex);
    ++operation.activeRequestId;
    if (operation.notice && operation.notice->kind == Notice::Kind::Preview)
    {
        std::optional<Notice> preservedDestinations;
        if (operation.notice->stage == Stage::ConfigurePrinter && operation.notice->printerEpoch == operation.activePrinterEpoch)
        {
            operation.pendingConfig = Notice{.kind           = Notice::Kind::Preview,
                                             .result         = operation.notice->result,
                                             .stage          = operation.notice->stage,
                                             .printerEpoch   = operation.notice->printerEpoch,
                                             .printerPending = operation.notice->printerPending,
                                             .printer        = std::move(operation.notice->printer),
                                             .configuration  = std::move(operation.notice->configuration)};
        }
        if (operation.notice->destinations)
        {
            preservedDestinations = Notice{.kind         = Notice::Kind::Destinations,
                                           .printer      = operation.pendingConfig ? std::wstring{} : std::move(operation.notice->printer),
                                           .destinations = std::move(operation.notice->destinations)};
        }
        operation.notice = std::move(preservedDestinations);
    }
    std::optional<std::wstring> pendingPrinter;
    std::optional<PrinterSettings> pendingSettings;
    if (operation.request && operation.request->printerEpoch == operation.activePrinterEpoch)
    {
        pendingPrinter  = std::move(operation.request->printer);
        pendingSettings = std::move(operation.request->settings);
    }
    operation.request.emplace(Request{.id           = operation.activeRequestId,
                                      .printerEpoch = operation.activePrinterEpoch,
                                      .page         = page,
                                      .printer      = std::move(pendingPrinter),
                                      .settings     = std::move(pendingSettings)});
    operation.requested.SetEvent();
}

void RequestPrinter(Operation& operation, unsigned page, std::wstring printer, std::optional<PrinterSettings> settings) noexcept
{
    const std::lock_guard lock(operation.mutex);
    ++operation.activeRequestId;
    ++operation.activePrinterEpoch;
    operation.pendingConfig.reset();
    if (operation.notice && operation.notice->kind == Notice::Kind::Preview)
    {
        if (operation.notice->destinations)
            operation.notice = Notice{.kind = Notice::Kind::Destinations, .destinations = std::move(operation.notice->destinations)};
        else
            operation.notice.reset();
    }
    operation.request.emplace(Request{.id           = operation.activeRequestId,
                                      .printerEpoch = operation.activePrinterEpoch,
                                      .page         = page,
                                      .printer      = std::move(printer),
                                      .settings     = std::move(settings)});
    operation.requested.SetEvent();
}

void RequestPrint(Operation& operation, Selection selection) noexcept
{
    const std::lock_guard lock(operation.mutex);
    ++operation.activeRequestId;
    operation.pendingConfig.reset();
    if (operation.notice && operation.notice->kind == Notice::Kind::Preview)
        operation.notice.reset();
    operation.request.emplace(Request{.id = operation.activeRequestId, .printerEpoch = operation.activePrinterEpoch, .selection = std::move(selection)});
    operation.requested.SetEvent();
}

void ChooseFile(const std::shared_ptr<Operation>& operation, HRESULT result, std::filesystem::path destination) noexcept
{
    const std::lock_guard lock(operation->mutex);
    operation->fileStatus = result;
    operation->destination.swap(destination);
    operation->fileChosen.SetEvent();
}

void Stop(std::shared_ptr<Operation>& operation) noexcept
{
    if (const auto job = std::exchange(operation, nullptr))
    {
        const std::lock_guard lock(job->mutex);
        job->window = nullptr;
        job->publicationClosed.store(true);
        job->cancel.store(true);
        job->cancelled.SetEvent();
        job->requested.SetEvent();
        job->fileChosen.SetEvent();
    }
}
bool DriverWorkActive() noexcept
{
    return activeSpoolerSubmits.load(std::memory_order_acquire) != 0u;
}
} // namespace RedTilde::Printing
