#include "Application.h"
#include "Common/FileOps.h"
#include "Common/Resources.h"
#include "res/Resource.h"
#if defined(ENABLE_TESTS)
#include "Tests/Application.Tests.DiagramClipboard.h"
#endif
#include <algorithm>
#include <cmath>
#include <cstring>
#include <string_view>

namespace RedTilde
{
namespace
{
constexpr float barHeight = 40.0f;
constexpr float barInset  = 8.0f;

std::wstring DiagramSourceText(const DxUi::RichText::SemanticDocument& document, std::size_t element)
{
    const auto& syntax = *document.Syntax();
    const auto nodes   = syntax.Nodes();
    const auto index   = document.Elements()[element].syntaxNode;
    if (index >= nodes.size() || nodes[index].block.kind != DxUi::RichText::MarkdownBlockKind::FencedCode)
        return {};

    std::wstring text;
    for (const auto line : nodes[index].lines)
    {
        auto source      = syntax.SliceInBlock(line.source);
        const bool ended = source.ends_with(L'\r') || source.ends_with(L'\n');
        if (source.ends_with(L'\n'))
            source.remove_suffix(1u);
        if (source.ends_with(L'\r'))
            source.remove_suffix(1u);
        text.append(line.leadingSpaces, L' ');
        text.append(source);
        if (ended)
            text.append(L"\r\n");
    }
    return text;
}

bool Contains(D2D1_RECT_F bounds, D2D1_POINT_2F point) noexcept
{
    return point.x >= bounds.left && point.x < bounds.right && point.y >= bounds.top && point.y < bounds.bottom;
}

HRESULT PutDiagramOnClipboard(HWND owner, bool svg, std::string_view bytes) noexcept
{
    if (! owner || bytes.empty())
        return E_INVALIDARG;
    const auto failure = []() noexcept
    {
        const auto error = GetLastError();
        return error ? HRESULT_FROM_WIN32(error) : E_FAIL;
    };
    const UINT format = RegisterClipboardFormatW(svg ? L"image/svg+xml" : L"PNG");
    if (! format)
        return failure();
    wil::unique_hglobal memory(GlobalAlloc(GMEM_MOVEABLE | GMEM_ZEROINIT, bytes.size() + (svg ? 1u : 0u)));
    if (! memory)
        return E_OUTOFMEMORY;
    auto* data = GlobalLock(memory.get());
    if (! data)
        return failure();
    std::memcpy(data, bytes.data(), bytes.size());
    (void)GlobalUnlock(memory.get());
    if (! OpenClipboard(owner))
        return failure();
    const auto close = wil::scope_exit([]() noexcept { (void)CloseClipboard(); });
    if (! EmptyClipboard() || ! SetClipboardData(format, memory.get()))
        return failure();
    (void)memory.release();
    return S_OK;
}
} // namespace

class DiagramViewport final : public Surface
{
public:
    DiagramViewport() : Surface(Kind::Canvas)
    {
    }
    DiagramViewport(const DiagramViewport&)            = delete;
    DiagramViewport& operator=(const DiagramViewport&) = delete;
    void SetDrawing(DxUi::RichText::DiagramDrawing drawing, ID2D1DeviceContext* owner) noexcept
    {
        _drawing = std::move(drawing);
        _owner   = owner;
        _drag.reset();
        Fit();
    }
    const DxUi::RichText::DiagramDrawing& Drawing() const noexcept
    {
        return _drawing;
    }
    bool HasDrawing(ID2D1DeviceContext* owner) const noexcept
    {
        return _drawing.content && owner && owner == _owner;
    }
    void Fit() noexcept
    {
        _zoom = 1.0f;
        _pan  = {};
    }
    void Zoom(float step, D2D1_POINT_2F anchor) noexcept
    {
        const auto bounds = DrawingBounds();
        const auto oldPan = Pan(bounds, Scale(bounds));
        const auto staged = std::clamp(_zoom * step, .25f, 16.0f);
        const auto ratio  = staged / _zoom;
        const auto x      = anchor.x - (bounds.left + bounds.right) * .5f;
        const auto y      = anchor.y - (bounds.top + bounds.bottom) * .5f;
        _pan              = {x + (oldPan.x - x) * ratio, y + (oldPan.y - y) * ratio};
        _zoom             = staged;
        _pan              = Pan(bounds, Scale(bounds));
    }
    void Paint(DxUi::ControlHost& host) const override
    {
        Surface::Paint(host);
        auto* context = host.GetDeviceContext();
        if (! HasDrawing(context))
            return;
        const auto bounds = DrawingBounds();
        const auto scale  = Scale(bounds);
        const auto pan    = Pan(bounds, scale);
        const auto x      = (bounds.left + bounds.right - _drawing.size.width * scale) * .5f + pan.x;
        const auto y      = (bounds.top + bounds.bottom - _drawing.size.height * scale) * .5f + pan.y;
        D2D1_MATRIX_3X2_F previous{};
        context->GetTransform(&previous);
        context->PushAxisAlignedClip(bounds, D2D1_ANTIALIAS_MODE_ALIASED);
        const auto restore = wil::scope_exit([&]() noexcept
        {
            context->SetTransform(previous);
            context->PopAxisAlignedClip();
        });
        context->SetTransform(D2D1::Matrix3x2F::Scale(scale, scale) * D2D1::Matrix3x2F::Translation(x, y) * previous);
        context->DrawImage(_drawing.content.get());
    }
    bool OnMouseDown(DxUi::ControlHost& host, D2D1_POINT_2F point, bool rightButton, UINT) override
    {
        if (rightButton)
            return false;
        _drag = point;
        host.CaptureMouse(this);
        return true;
    }
    bool OnMouseMove(DxUi::ControlHost& host, D2D1_POINT_2F point, UINT modifiers) override
    {
        if (! _drag || (modifiers & MK_LBUTTON) == 0u)
        {
            _drag.reset();
            return false;
        }
        const auto prior  = _drag.value();
        const auto bounds = DrawingBounds();
        _pan.x += point.x - prior.x;
        _pan.y += point.y - prior.y;
        _pan  = Pan(bounds, Scale(bounds));
        _drag = point;
        host.Invalidate();
        return true;
    }
    bool OnMouseUp(DxUi::ControlHost& host, D2D1_POINT_2F, bool rightButton, UINT) override
    {
        if (rightButton)
            return false;
        _drag.reset();
        host.ReleaseMouseCapture();
        return true;
    }
    bool OnMouseWheel(DxUi::ControlHost& host, D2D1_POINT_2F point, float delta, UINT) override
    {
        Zoom(std::pow(1.25f, delta / static_cast<float>(WHEEL_DELTA)), point);
        host.Invalidate();
        return true;
    }

private:
    D2D1_RECT_F DrawingBounds() const noexcept
    {
        auto bounds = GetBounds();
        bounds.top  = std::min(bounds.top + barInset + barHeight, bounds.bottom);
        return bounds;
    }
    float Scale(D2D1_RECT_F bounds) const noexcept
    {
        const auto width  = std::max(1.0f, bounds.right - bounds.left - 20.0f);
        const auto height = std::max(1.0f, bounds.bottom - bounds.top - 20.0f);
        return _drawing.content ? _zoom * std::min(width / _drawing.size.width, height / _drawing.size.height) : 1.0f;
    }
    D2D1_POINT_2F Pan(D2D1_RECT_F bounds, float scale) const noexcept
    {
        const auto x = std::max(0.0f, (_drawing.size.width * scale - (bounds.right - bounds.left) + 20.0f) * .5f);
        const auto y = std::max(0.0f, (_drawing.size.height * scale - (bounds.bottom - bounds.top) + 20.0f) * .5f);
        return {std::clamp(_pan.x, -x, x), std::clamp(_pan.y, -y, y)};
    }
    DxUi::RichText::DiagramDrawing _drawing;
    ID2D1DeviceContext* _owner{};
    std::optional<D2D1_POINT_2F> _drag;
    D2D1_POINT_2F _pan{};
    float _zoom{1.0f};
};

void Application::BuildDiagramTools()
{
    _diagramViewport = _root->AddChild<DiagramViewport>();
    _diagramViewport->SetVisible(false);
    _diagramViewport->SetAccessibleName(Resource(IDS_DIAGRAM_VIEW));
    _diagramToolbar = _root->AddChild<Surface>(Surface::Kind::Floating);
    _diagramToolbar->SetVisible(false);
    _diagramToolbar->SetAccessibleName(Resource(IDS_DIAGRAM_TOOLS));
    _diagramToolbar->SetAccessibleAutomationId(L"RedTilde.DiagramTools");
    _diagramCopyDivider = _diagramToolbar->AddChild<DxUi::Separator>();
    _diagramCopyDivider->SetOrientation(DxUi::SeparatorOrientation::Vertical);
    constexpr std::array<unsigned, 6u> labels{
        IDS_DIAGRAM_ZOOM_OUT, IDS_DIAGRAM_ZOOM_IN, IDS_DIAGRAM_FIT, IDS_DIAGRAM_FULL_SCREEN, IDS_DIAGRAM_COPY, IDS_DIAGRAM_CLOSE};
    constexpr std::array glyphs{L"\xE71F", L"\xE8A3", L"\xE9A6", L"\xE740", L"\xE8C8", L"\xE711"};
    for (std::size_t i = 0u; i < _diagramButtons.size(); ++i)
    {
        const auto action = static_cast<DiagramAction>(i);
        auto* button      = _diagramToolbar->AddChild<DxUi::Button>();
        button->SetAppearance(DxUi::ButtonAppearance::Subtle);
        button->SetAccessibleName(Resource(labels[i]));
        button->SetTooltipText(Resource(labels[i]));
        if (action == DiagramAction::Copy)
        {
            button->SetVariant(DxUi::ButtonVariant::DropDown);
            button->SetLeadingIcon(glyphs[i]);
            button->SetOnDropDownClick([this] { RunUiAction([&] { ShowDiagramCopyMenu(); }); });
        }
        else
        {
            button->SetVariant(DxUi::ButtonVariant::IconOnly);
            button->SetText(glyphs[i]);
            THROW_IF_FAILED(button->SetContentFontSizeDip(18.f));
            button->SetOnClick([this, action] { RunUiAction([&] { DiagramCommand(action); }); });
        }
        _diagramButtons[i] = button;
    }
    _diagramButtons.back()->SetVisible(false);
}

void Application::PositionDiagramTools()
{
    if (! _diagramOwner || ! _diagramToolbar->IsVisible())
        return;
    auto area = _diagramOwner->GetBounds();
    if (_diagramFullscreen)
    {
        RECT client{};
        if (! GetClientRect(_window.get(), &client))
            return;
        const float scale = 96.0f / _host.GetDpi();
        area              = D2D1::RectF(0.0f, 0.0f, static_cast<float>(client.right) * scale, static_cast<float>(client.bottom) * scale);
    }
    constexpr float buttonWidth = 34.0f;
    constexpr float copyWidth   = 50.0f;
    constexpr float padding     = 4.0f;
    constexpr float groupGap    = 8.0f;
    constexpr auto copyIndex    = static_cast<std::size_t>(DiagramAction::Copy);
    const bool viewing          = _diagramViewport->IsVisible();
    const auto count            = viewing ? _diagramButtons.size() : _diagramButtons.size() - 1u;
    const float naturalWidth    = 2.0f * padding + static_cast<float>(count - 1u) * buttonWidth + copyWidth + groupGap;
    const auto width            = std::max(1.0f, std::min(naturalWidth, area.right - area.left));
    D2D1_RECT_F bar{};
    if (viewing)
    {
        _diagramViewport->SetBounds(D2D1::RectF(area.left, area.top, area.right, area.bottom));
        const auto right = std::max(area.left + width, area.right - barInset);
        const auto top   = area.top + barInset;
        bar              = D2D1::RectF(right - width, top, right, top + barHeight);
    }
    else
    {
        const auto bounds = _diagramOwner->GetSemanticElementBounds(_host, _diagramElement);
        if (! bounds)
        {
            HideDiagramTools();
            return;
        }
        const auto right     = std::clamp(bounds->right, area.left + width, std::max(area.left + width, area.right));
        const auto preferred = bounds->top - barHeight >= area.top ? bounds->top - barHeight : bounds->top;
        const auto top       = std::clamp(preferred, area.top, std::max(area.top, area.bottom - barHeight));
        bar                  = D2D1::RectF(right - width, top, right, top + barHeight);
    }
    _diagramToolbar->SetBounds(bar);
    const float scale = width / naturalWidth;
    float left        = bar.left + padding * scale;
    for (std::size_t i = 0u; i < count; ++i)
    {
        const bool copy = i == copyIndex;
        if (copy)
        {
            const auto divider = left + groupGap * scale * .5f;
            _diagramCopyDivider->SetBounds(D2D1::RectF(divider, bar.top + 10.f, divider + 1.0f, bar.bottom - 10.f));
            left += groupGap * scale;
        }
        const float step = (copy ? copyWidth : buttonWidth) * scale;
        _diagramButtons[i]->SetBounds(D2D1::RectF(left + scale, bar.top + padding, left + step - scale, bar.bottom - padding));
        left += step;
    }
    auto* fullScreen = _diagramButtons[static_cast<std::size_t>(DiagramAction::FullScreen)];
    const auto glyph = _diagramFullscreen ? L"\xE73F" : L"\xE740";
    if (fullScreen->GetText() != glyph)
    {
        const auto label = Resource(_diagramFullscreen ? IDS_DIAGRAM_EXIT_FULL_SCREEN : IDS_DIAGRAM_FULL_SCREEN);
        fullScreen->SetText(glyph);
        fullScreen->SetAccessibleName(label);
        fullScreen->SetTooltipText(label);
    }
}

void Application::UpdateDiagramHover(D2D1_POINT_2F point, bool inside)
{
    if (! _diagramToolbar || _diagramViewport->IsVisible())
        return;
    if (std::ranges::find(_diagramButtons, _host.GetFocusControl()) != _diagramButtons.end())
        return;
    if (_diagramToolbar->IsVisible() && inside && Contains(_diagramToolbar->GetBounds(), point) && _diagramOwner &&
        _diagramOwner->GetAcknowledgedSemanticDocument(_host) == _diagramDocument)
        return;
    if (! inside || HasActiveModalUi() || IsClosing() || _printPreview)
    {
        HideDiagramTools();
        return;
    }
    for (auto* editor : {_editor, _mirror})
    {
        if (! editor || ! editor->IsVisible() || ! Contains(editor->GetBounds(), point))
            continue;
        const auto hit = editor->HitTestNativeDiagram(_host, point);
        if (hit && ShowDiagramTools(*editor, hit.value()))
            return;
    }
    HideDiagramTools();
}

bool Application::ShowDiagramTools(DxUi::RichTextEditor& editor, std::size_t element)
{
    const auto document = editor.GetAcknowledgedSemanticDocument(_host);
    if (! document || ! _diagramToolbar || element >= document->Elements().size() ||
        document->Elements()[element].role != DxUi::RichText::SemanticRole::Diagram || ! editor.GetSemanticElementBounds(_host, element))
        return false;
    if (_diagramOwner != &editor || _diagramElement != element || _diagramDocument != document)
    {
        _diagramViewport->SetDrawing({}, nullptr);
        _diagramOwner    = &editor;
        _diagramElement  = element;
        _diagramDocument = document;
        _diagramSource   = editor.Snapshot();
    }
    _diagramToolbar->SetVisible(true);
    PositionDiagramTools();
    return true;
}

void Application::HideDiagramTools()
{
    if (! _diagramToolbar || ! _diagramToolbar->IsVisible())
        return;
    const auto focus       = _host.GetFocusControl();
    const auto returnFocus = std::ranges::find(_diagramButtons, focus) != _diagramButtons.end() || focus == _diagramViewport;
    auto* editor           = _diagramOwner;
    if (_host.GetCapturedControl() == _diagramViewport)
        _host.ReleaseMouseCapture();
    _diagramOwner = nullptr;
    _diagramDocument.reset();
    _diagramToolbar->SetVisible(false);
    _diagramViewport->SetVisible(false);
    _diagramViewport->SetDrawing({}, nullptr);
    _diagramButtons.back()->SetVisible(false);
    (void)SetDiagramFullScreen(false);
    if (returnFocus && editor && editor->IsVisible() && IsUiAttached() && ! IsClosing())
        _host.SetFocusControl(editor, MayRequestNativeFocus());
}

bool Application::SetDiagramFullScreen(bool full)
{
    if (full == _diagramFullscreen.has_value())
        return true;
    if (! full)
    {
        const auto saved = std::exchange(_diagramFullscreen, std::nullopt).value();
        (void)SetWindowLongPtrW(_window.get(), GWL_STYLE, saved.style);
        (void)SetWindowPlacement(_window.get(), &saved.placement);
        (void)SetWindowPos(_window.get(), nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
        return true;
    }
    DiagramFullscreen saved{};
    saved.placement.length = sizeof(saved.placement);
    saved.style            = GetWindowLongPtrW(_window.get(), GWL_STYLE);
    MONITORINFO monitor{sizeof(MONITORINFO)};
    if (! saved.style || ! GetWindowPlacement(_window.get(), &saved.placement) ||
        ! GetMonitorInfoW(MonitorFromWindow(_window.get(), MONITOR_DEFAULTTONEAREST), &monitor))
        return false;
    if (! IsWindowVisible(_window.get()))
        saved.placement.showCmd = SW_HIDE;
    _diagramFullscreen = saved;
    SetLastError(ERROR_SUCCESS);
    const auto old = SetWindowLongPtrW(_window.get(), GWL_STYLE, (saved.style & ~static_cast<LONG_PTR>(WS_OVERLAPPEDWINDOW)) | WS_POPUP);
    if ((! old && GetLastError() != ERROR_SUCCESS) || ! SetWindowPos(_window.get(),
                                                                     nullptr,
                                                                     monitor.rcMonitor.left,
                                                                     monitor.rcMonitor.top,
                                                                     monitor.rcMonitor.right - monitor.rcMonitor.left,
                                                                     monitor.rcMonitor.bottom - monitor.rcMonitor.top,
                                                                     SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED))
    {
        (void)SetDiagramFullScreen(false);
        return false;
    }
    return true;
}

void Application::ShowDiagramCopyMenu()
{
    if (! _diagramOwner || ! _diagramDocument || ! _diagramToolbar->IsVisible() || HasActiveModalUi() || IsClosing())
        return;

    struct Choice
    {
        DiagramCopyFormat format;
        unsigned label, accessibleName;
        const wchar_t* icon;
    };
    constexpr std::array<Choice, 3u> choices{{
        {DiagramCopyFormat::MermaidText, IDS_DIAGRAM_FORMAT_TEXT, IDS_DIAGRAM_COPY_TEXT, L"\xE943"},
        {DiagramCopyFormat::Svg, IDS_DIAGRAM_FORMAT_SVG, IDS_DIAGRAM_COPY_SVG, L"\xE8A5"},
        {DiagramCopyFormat::Png, IDS_DIAGRAM_FORMAT_PNG, IDS_DIAGRAM_COPY_PNG, L"\xEB9F"},
    }};
    std::array<DxUi::MenuFlyoutItem, choices.size()> items;
    for (std::size_t i = 0u; i < items.size(); ++i)
    {
        items[i].text           = Resource(choices[i].label);
        items[i].accessibleName = Resource(choices[i].accessibleName);
        items[i].iconGlyph      = choices[i].icon;
        items[i].commandId      = static_cast<int>(choices[i].format);
    }

    auto* const button = _diagramButtons[static_cast<std::size_t>(DiagramAction::Copy)];
    auto onClosed      = [this, button, owner = _diagramOwner, document = _diagramDocument, element = _diagramElement](std::optional<int> selected) noexcept
    {
        RunUiAction([&]
        {
            if (! IsUiAttached() || IsClosing() || IsSessionEnding() || HasActiveModalUi() || _diagramOwner != owner || _diagramDocument != document ||
                _diagramElement != element || ! _diagramSource.IsSameRevision(owner->Snapshot()))
                return;
            if (selected && *selected >= static_cast<int>(DiagramCopyFormat::MermaidText) && *selected <= static_cast<int>(DiagramCopyFormat::Png))
                CopyDiagram(static_cast<DiagramCopyFormat>(*selected));
            if (_diagramToolbar->IsVisible() && CanAcceptCommand())
                _host.SetFocusControl(button, MayRequestNativeFocus());
        });
    };
#if defined(ENABLE_TESTS)
    if (_options.headless && _options.diagramCopyMenuForTest)
    {
        _options.diagramCopyMenuForTest(items, std::move(onClosed));
        return;
    }
#endif
    if (_options.headless)
        return;

    const auto bounds = button->GetBounds();
    const auto scale  = _host.GetDpi() / 96.0f;
    POINT anchor{static_cast<LONG>(std::lround(bounds.right * scale)), static_cast<LONG>(std::lround((bounds.bottom + 5.0f) * scale))};
    if (! ClientToScreen(_window.get(), &anchor))
        return;

    static_cast<void>(_host.ClearTooltip());
    DxUi::ContextMenuSessionCallbacks callbacks;
    callbacks.rootHorizontalAlignment = DxUi::ContextMenuRootHorizontalAlignment::End;
    callbacks.focusFirstNavigableItem = _host.IsKeyboardFocusVisible();
    callbacks.minRootWidthDip         = 176.0f;
    (void)DxUi::ContextMenu::ShowAsync(_window.get(), anchor, items, _host.GetTheme(), std::move(onClosed), callbacks);
}

bool Application::PrepareDiagramDrawing()
{
    auto* context = _host.GetDeviceContext();
    if (! _diagramOwner || ! _diagramSource.IsSameRevision(_diagramOwner->Snapshot()) || ! context)
    {
        HideDiagramTools();
        return false;
    }
    if (! _diagramViewport->HasDrawing(context))
    {
        const auto& theme = _host.GetTheme();
        DxUi::RichText::DiagramDrawing drawing;
        const DxUi::RichText::DiagramColors colors{theme.text, theme.text, theme.windowBackground};
        if (FAILED(_diagramOwner->RecordNativeDiagram(_host, _diagramDocument, _diagramElement, colors, drawing)))
        {
            Status(IDS_DIAGRAM_UNAVAILABLE);
            HideDiagramTools();
            return false;
        }
        _diagramViewport->SetDrawing(std::move(drawing), context);
    }
    return true;
}

void Application::CopyDiagram(DiagramCopyFormat format)
{
    bool mayWriteClipboard = ! _options.headless;
#if defined(ENABLE_TESTS)
    mayWriteClipboard = mayWriteClipboard || Tests::DiagramClipboardStation::Active();
#endif
    if (format == DiagramCopyFormat::MermaidText)
    {
        const auto text = DiagramSourceText(*_diagramDocument, _diagramElement);
        if (text.empty() || text.contains(L'\0'))
        {
            Status(IDS_DIAGRAM_COPY_FAILED);
            return;
        }
#if defined(ENABLE_TESTS)
        if (_options.clipboardWriterForTest)
        {
            Status(SUCCEEDED(_options.clipboardWriterForTest(text)) ? IDS_DIAGRAM_COPIED : IDS_DIAGRAM_COPY_FAILED);
            return;
        }
#endif
        Status(mayWriteClipboard && SUCCEEDED(WriteUnicodeTextToClipboard(_window.get(), text)) ? IDS_DIAGRAM_COPIED : IDS_DIAGRAM_COPY_FAILED);
        return;
    }

    if (! PrepareDiagramDrawing())
        return;
    const bool svg = format == DiagramCopyFormat::Svg;
    std::string bytes;
    const auto& drawing = _diagramViewport->Drawing();
    const auto result   = svg ? DxUi::RichText::EncodeDiagramSvg(drawing, bytes) : DxUi::RichText::EncodeDiagramPng(_host.GetDeviceContext(), drawing, bytes);
    if (FAILED(result))
    {
        Status(IDS_DIAGRAM_COPY_FAILED);
        return;
    }
#if defined(ENABLE_TESTS)
    if (_options.diagramClipboardForTest)
    {
        Status(SUCCEEDED(_options.diagramClipboardForTest(svg, bytes)) ? IDS_DIAGRAM_COPIED : IDS_DIAGRAM_COPY_FAILED);
        return;
    }
#endif
    Status(mayWriteClipboard && SUCCEEDED(PutDiagramOnClipboard(_window.get(), svg, bytes)) ? IDS_DIAGRAM_COPIED : IDS_DIAGRAM_COPY_FAILED);
}

void Application::DiagramCommand(DiagramAction action)
{
    if (action == DiagramAction::Close)
    {
        HideDiagramTools();
        return;
    }
    if (! PrepareDiagramDrawing())
        return;
    _diagramViewport->SetVisible(true);
    _diagramButtons.back()->SetVisible(true);
    if (action == DiagramAction::FullScreen)
    {
        if (! SetDiagramFullScreen(! _diagramFullscreen.has_value()))
            Status(IDS_DIAGRAM_UNAVAILABLE);
        _diagramViewport->Fit();
    }
    PositionDiagramTools();
    const auto bounds = _diagramViewport->GetBounds();
    const auto center = D2D1::Point2F((bounds.left + bounds.right) * .5f, (bounds.top + bounds.bottom) * .5f);
    if (action == DiagramAction::Fit)
        _diagramViewport->Fit();
    else if (action == DiagramAction::ZoomIn || action == DiagramAction::ZoomOut)
        _diagramViewport->Zoom(action == DiagramAction::ZoomIn ? 1.25f : .8f, center);
    _host.Invalidate();
}

bool Application::RouteDiagramShortcut(UINT key, bool ctrl, bool shift, bool alt)
{
    if (! _diagramToolbar)
        return false;
    if (key == VK_ESCAPE && _diagramToolbar->IsVisible())
    {
        HideDiagramTools();
        return true;
    }
    if (key == VK_TAB && ! ctrl && ! alt && _diagramToolbar->IsVisible())
    {
        const auto focus   = std::ranges::find(_diagramButtons, _host.GetFocusControl());
        const bool viewing = _diagramViewport->IsVisible();
        if (viewing || focus != _diagramButtons.end())
        {
            const auto count = viewing ? _diagramButtons.size() : _diagramButtons.size() - 1u;
            const auto index = focus == _diagramButtons.end() ? (shift ? count - 1u : 0u)
                                                              : (static_cast<std::size_t>(focus - _diagramButtons.begin()) + (shift ? count - 1u : 1u)) % count;
            _host.SetFocusControl(_diagramButtons[index], MayRequestNativeFocus());
            return true;
        }
    }
    if (key != 'D' || ! ctrl || ! shift || alt || HasActiveModalUi())
        return false;
    auto* editor        = ActiveEditor();
    const auto semantic = editor ? editor->GetAcknowledgedSemanticDocument(_host) : nullptr;
    if (semantic)
    {
        const auto caret = editor->GetSelection().caret;
        for (std::size_t i = 0u; i < semantic->Elements().size(); ++i)
        {
            const auto element = semantic->Elements()[i];
            if (element.role == DxUi::RichText::SemanticRole::Diagram && element.source.first <= caret && caret <= element.source.last &&
                ShowDiagramTools(*editor, i))
            {
                _host.SetFocusControl(_diagramButtons.front(), MayRequestNativeFocus());
                return true;
            }
        }
    }
    Status(IDS_DIAGRAM_UNAVAILABLE);
    return true;
}

bool Application::DiagramTakesWheel() const noexcept
{
    return _diagramViewport && _diagramViewport->IsVisible();
}
} // namespace RedTilde
