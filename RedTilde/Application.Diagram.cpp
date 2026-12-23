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
    }
    void Reset() noexcept
    {
        SetDrawing({}, nullptr);
        _camera       = {};
        _inlineCamera = {};
        _drag.reset();
        _full = false;
    }
    void SetFrame(D2D1_RECT_F placed, D2D1_RECT_F visible, bool full) noexcept
    {
        if (full != _full)
        {
            _drag.reset();
            if (full)
            {
                _inlineCamera = _camera;
                Fit();
            }
            else
                _camera = _inlineCamera;
            _full = full;
        }
        _placed = placed;
        SetBounds(visible);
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
        _camera = Camera{.fit = true};
    }
    void Zoom(float step, std::optional<D2D1_POINT_2F> position = std::nullopt) noexcept
    {
        const auto bounds = DrawingBounds();
        const auto anchor = position.value_or(Center(bounds));
        const auto prior  = DrawCenter();
        const auto zoom   = std::clamp(_camera.zoom * step, .25f, 16.0f);
        const auto ratio  = zoom / _camera.zoom;
        _camera.zoom      = zoom;
        MoveCenter({anchor.x + (prior.x - anchor.x) * ratio, anchor.y + (prior.y - anchor.y) * ratio});
    }
    D2D1::Matrix3x2F Transform() const noexcept
    {
        const auto scale  = Scale();
        const auto center = DrawCenter();
        const auto x      = center.x - _drawing.size.width * scale / 2.0f;
        const auto y      = center.y - _drawing.size.height * scale / 2.0f;
        return D2D1::Matrix3x2F::Scale(scale, scale) * D2D1::Matrix3x2F::Translation(x, y);
    }
    void Paint(DxUi::ControlHost& host) const override
    {
        Surface::Paint(host);
        auto* context = host.GetDeviceContext();
        if (! HasDrawing(context))
            return;
        D2D1_MATRIX_3X2_F previous{};
        context->GetTransform(&previous);
        context->PushAxisAlignedClip(DrawingBounds(), D2D1_ANTIALIAS_MODE_ALIASED);
        const auto restore = wil::scope_exit([&]() noexcept
        {
            context->SetTransform(previous);
            context->PopAxisAlignedClip();
        });
        context->SetTransform(Transform() * previous);
        context->DrawImage(_drawing.content.get());
    }
    DxUi::WindowHostCursorKind ResolveCursorKind(DxUi::ControlHost&, D2D1_POINT_2F point) const noexcept override
    {
        const auto overflow = Overflow();
        return (_drag || Contains(DrawingBounds(), point)) && (overflow.x > 0.0f || overflow.y > 0.0f) ? DxUi::WindowHostCursorKind::Hand
                                                                                                       : DxUi::WindowHostCursorKind::Default;
    }
    bool OnMouseDown(DxUi::ControlHost& host, D2D1_POINT_2F point, bool rightButton, UINT) override
    {
        if (rightButton || ! Contains(DrawingBounds(), point))
            return false;
        if (ResolveCursorKind(host, point) == DxUi::WindowHostCursorKind::Hand)
        {
            _drag = point;
            host.CaptureMouse(this);
        }
        return true;
    }
    bool OnMouseMove(DxUi::ControlHost& host, D2D1_POINT_2F point, UINT modifiers) override
    {
        if (! _drag)
            return false;
        if ((modifiers & MK_LBUTTON) == 0u)
        {
            EndDrag(host);
            return false;
        }
        const auto prior    = _drag.value();
        const auto center   = DrawCenter();
        const auto overflow = Overflow();
        MoveCenter({center.x + (overflow.x > 0.0f ? point.x - prior.x : 0.0f), center.y + (overflow.y > 0.0f ? point.y - prior.y : 0.0f)});
        _drag = point;
        Invalidate(host);
        return true;
    }
    bool OnMouseUp(DxUi::ControlHost& host, D2D1_POINT_2F, bool rightButton, UINT) override
    {
        if (rightButton || ! _drag)
            return false;
        EndDrag(host);
        return true;
    }
    void OnCaptureLost(DxUi::ControlHost&) override
    {
        _drag.reset();
    }
    bool OnMouseWheel(DxUi::ControlHost& host, D2D1_POINT_2F point, float delta, UINT) override
    {
        if (! Contains(DrawingBounds(), point))
            return false;
        Zoom(std::pow(1.25f, delta / static_cast<float>(WHEEL_DELTA)), point);
        Invalidate(host);
        return true;
    }

private:
    struct Camera
    {
        D2D1_POINT_2F offset{};
        float zoom{1.0f};
        bool fit{};
    };

    static D2D1_POINT_2F Center(D2D1_RECT_F bounds) noexcept
    {
        return {(bounds.left + bounds.right) / 2.0f, (bounds.top + bounds.bottom) / 2.0f};
    }
    D2D1_RECT_F DrawingBounds() const noexcept
    {
        auto bounds = GetBounds();
        if (_full)
        {
            const auto insetX = std::min(10.0f, (bounds.right - bounds.left) / 4.0f);
            bounds.left += insetX;
            bounds.right -= insetX;
            bounds.top = std::min(bounds.top + barInset + barHeight, bounds.bottom - 1.0f);
        }
        return bounds;
    }
    float Scale() const noexcept
    {
        if (! _drawing.content)
            return 1.0f;
        const auto fitted = _full || _camera.fit ? DrawingBounds() : _placed;
        const auto width  = std::max(1.0f, fitted.right - fitted.left);
        const auto height = std::max(1.0f, fitted.bottom - fitted.top);
        return _camera.zoom * std::min(width / _drawing.size.width, height / _drawing.size.height);
    }
    D2D1_POINT_2F Overflow() const noexcept
    {
        const auto bounds = DrawingBounds();
        const auto scale  = Scale();
        return {(_drawing.size.width * scale - (bounds.right - bounds.left)) / 2.0f, (_drawing.size.height * scale - (bounds.bottom - bounds.top)) / 2.0f};
    }
    D2D1_POINT_2F BaseCenter() const noexcept
    {
        const auto visible = Center(DrawingBounds());
        if (_full || _camera.fit)
            return visible;
        const auto placed = Center(_placed);
        return {visible.x + (placed.x - visible.x) * _camera.zoom, visible.y + (placed.y - visible.y) * _camera.zoom};
    }
    D2D1_POINT_2F DrawCenter() const noexcept
    {
        const auto base = BaseCenter();
        return LimitCenter({base.x + _camera.offset.x, base.y + _camera.offset.y});
    }
    D2D1_POINT_2F LimitCenter(D2D1_POINT_2F point) const noexcept
    {
        const auto visible  = Center(DrawingBounds());
        const auto overflow = Overflow();
        const auto limitX = std::abs(overflow.x), limitY = std::abs(overflow.y);
        return {std::clamp(point.x, visible.x - limitX, visible.x + limitX), std::clamp(point.y, visible.y - limitY, visible.y + limitY)};
    }
    void MoveCenter(D2D1_POINT_2F point) noexcept
    {
        const auto base    = BaseCenter();
        const auto limited = LimitCenter(point);
        _camera.offset     = {limited.x - base.x, limited.y - base.y};
    }
    void EndDrag(DxUi::ControlHost& host) noexcept
    {
        _drag.reset();
        if (host.GetCapturedControl() == this)
            host.ReleaseMouseCapture();
    }

    DxUi::RichText::DiagramDrawing _drawing;
    ID2D1DeviceContext* _owner{};
    std::optional<D2D1_POINT_2F> _drag;
    Camera _camera, _inlineCamera;
    D2D1_RECT_F _placed{};
    bool _full{};
};

void Application::BuildDiagramTools()
{
    _diagramViewport = _root->AddChild<DiagramViewport>();
    _diagramViewport->SetVisible(false);
    _diagramViewport->SetAccessibleName(Resource(IDS_DIAGRAM_VIEW));
    _diagramTriggerSurface = _root->AddChild<Surface>(Surface::Kind::Floating);
    _diagramTriggerSurface->SetVisible(false);
    _diagramTriggerSurface->SetAccessibleName(Resource(IDS_DIAGRAM_OPEN_TOOLS));
    _diagramTriggerSurface->SetAccessibleAutomationId(L"RedTilde.DiagramTrigger");
    _diagramTrigger = _diagramTriggerSurface->AddChild<DxUi::Button>();
    _diagramTrigger->SetAppearance(DxUi::ButtonAppearance::Subtle);
    _diagramTrigger->SetVariant(DxUi::ButtonVariant::IconOnly);
    _diagramTrigger->SetText(L"\xE712");
    THROW_IF_FAILED(_diagramTrigger->SetContentFontSizeDip(16.f));
    _diagramTrigger->SetAccessibleName(Resource(IDS_DIAGRAM_OPEN_TOOLS));
    _diagramTrigger->SetAccessibleAutomationId(L"RedTilde.DiagramTriggerButton");
    _diagramTrigger->SetTooltipText(Resource(IDS_DIAGRAM_OPEN_TOOLS));
    _diagramTrigger->SetOnClick([this]
    {
        RunUiAction([&]
        {
            if (_diagramOwner && _diagramDocument)
                (void)ShowDiagramTools(*_diagramOwner, _diagramElement);
        });
    });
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
    _diagramToolsNeedPlacement = false;
    const bool triggerVisible  = _diagramTriggerSurface && _diagramTriggerSurface->IsVisible();
    const bool toolbarVisible  = _diagramToolbar && _diagramToolbar->IsVisible();
    if (! _diagramOwner || (! toolbarVisible && ! triggerVisible))
        return;
    auto area = _diagramOwner->GetBounds();
    std::optional<D2D1_RECT_F> placement, visible;
    if (_diagramFullscreen)
    {
        RECT client{};
        if (! GetClientRect(_window.get(), &client))
            return;
        const float scale = 96.0f / _host.GetDpi();
        area              = D2D1::RectF(0.0f, 0.0f, static_cast<float>(client.right) * scale, static_cast<float>(client.bottom) * scale);
    }
    else
    {
        if (! _diagramOwner->IsVisible() || ! _diagramSource.IsSameRevision(_diagramOwner->Snapshot()))
        {
            HideDiagramTools();
            return;
        }
        // Resize schedules geometry for the next prepared frame. Preserve the
        // existing camera until the view has accepted the new placement.
        const auto current = _diagramOwner->GetAcknowledgedSemanticDocument(_host);
        if (! current)
        {
            _diagramToolsNeedPlacement = true;
            return;
        }
        placement = _diagramOwner->GetSemanticElementBounds(_host, _diagramElement, false);
        visible   = _diagramOwner->GetSemanticElementBounds(_host, _diagramElement);
        if (current != _diagramDocument || ! placement || ! visible)
        {
            HideDiagramTools();
            return;
        }
    }
    if (triggerVisible && ! toolbarVisible)
    {
        constexpr float triggerSize = 32.0f;
        constexpr float inset       = 8.0f;
        const auto bounds           = visible.value();
        const float right           = std::clamp(bounds.right - inset, area.left + triggerSize, std::max(area.left + triggerSize, area.right));
        const float top             = std::clamp(bounds.top + inset, area.top, std::max(area.top, area.bottom - triggerSize));
        _diagramTriggerSurface->SetBounds(D2D1::RectF(right - triggerSize, top, right, top + triggerSize));
        _diagramTrigger->SetBounds(D2D1::RectF(right - triggerSize, top, right, top + triggerSize));
        return;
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
    if (viewing)
    {
        if (! _diagramViewport->HasDrawing(_host.GetDeviceContext()) && ! PrepareDiagramDrawing())
            return;
        _diagramViewport->SetFrame(placement.value_or(area), visible.value_or(area), _diagramFullscreen.has_value());
    }
    D2D1_RECT_F bar{};
    if (_diagramFullscreen)
    {
        const auto right = std::max(area.left + width, area.right - barInset);
        const auto top   = area.top + barInset;
        bar              = D2D1::RectF(right - width, top, right, top + barHeight);
    }
    else
    {
        const auto bounds    = visible.value();
        const auto right     = std::clamp(bounds.right, area.left + width, std::max(area.left + width, area.right));
        const auto preferred = bounds.top - barHeight >= area.top ? bounds.top - barHeight : bounds.top;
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

void Application::UpdateDiagramHover(D2D1_POINT_2F point, std::optional<POINT> clientPointer)
{
    if (! _diagramToolbar || ! _diagramTriggerSurface)
        return;
    if (clientPointer)
    {
        auto screen = clientPointer.value();
        if (! ClientToScreen(_window.get(), &screen))
            return;
        // Windows can resend a mouse move when the frame changes under a stationary pointer.
        if (_diagramPointer && _diagramPointer->dismissed && _diagramPointer->screen.x == screen.x && _diagramPointer->screen.y == screen.y)
            return;
        _diagramPointer = DiagramPointer{screen};
    }
    if (_diagramViewport->IsVisible())
        return;
    if (std::ranges::find(_diagramButtons, _host.GetFocusControl()) != _diagramButtons.end() || _host.GetFocusControl() == _diagramTrigger)
        return;
    if (_diagramToolbar->IsVisible())
    {
        if (clientPointer && Contains(_diagramToolbar->GetBounds(), point) && _diagramOwner &&
            _diagramOwner->GetAcknowledgedSemanticDocument(_host) == _diagramDocument)
            return;
        if (! clientPointer || HasActiveModalUi() || IsClosing() || _printPreview)
        {
            HideDiagramTools();
            return;
        }
        for (auto* editor : {_editor, _mirror})
        {
            if (! editor || ! editor->IsVisible() || ! Contains(editor->GetBounds(), point))
                continue;
            const auto hit = editor->HitTestNativeDiagram(_host, point);
            if (hit && _diagramOwner == editor && _diagramElement == *hit)
                return;
        }
        HideDiagramTools();
        return;
    }
    if (_diagramTriggerSurface->IsVisible() && clientPointer && Contains(_diagramTriggerSurface->GetBounds(), point) && _diagramOwner &&
        _diagramOwner->GetAcknowledgedSemanticDocument(_host) == _diagramDocument)
        return;
    if (! clientPointer || HasActiveModalUi() || IsClosing() || _printPreview)
    {
        HideDiagramTools();
        return;
    }
    for (auto* editor : {_editor, _mirror})
    {
        if (! editor || ! editor->IsVisible() || ! Contains(editor->GetBounds(), point))
            continue;
        const auto hit = editor->HitTestNativeDiagram(_host, point);
        if (hit && ShowDiagramTrigger(*editor, hit.value()))
            return;
    }
    HideDiagramTools();
}

bool Application::ShowDiagramTrigger(DxUi::RichTextEditor& editor, std::size_t element)
{
    const auto document = editor.GetAcknowledgedSemanticDocument(_host);
    if (! document || ! _diagramTriggerSurface || element >= document->Elements().size() ||
        document->Elements()[element].role != DxUi::RichText::SemanticRole::Diagram || ! editor.GetSemanticElementBounds(_host, element))
        return false;
    if (_diagramOwner != &editor || _diagramElement != element || _diagramDocument != document)
    {
        _diagramViewport->Reset();
        _diagramOwner    = &editor;
        _diagramElement  = element;
        _diagramDocument = document;
        _diagramSource   = editor.Snapshot();
    }
    _diagramToolbar->SetVisible(false);
    _diagramTriggerSurface->SetVisible(true);
    PositionDiagramTools();
    return true;
}

bool Application::ShowDiagramTools(DxUi::RichTextEditor& editor, std::size_t element)
{
    const auto document = editor.GetAcknowledgedSemanticDocument(_host);
    if (! document || ! _diagramToolbar || element >= document->Elements().size() ||
        document->Elements()[element].role != DxUi::RichText::SemanticRole::Diagram || ! editor.GetSemanticElementBounds(_host, element))
        return false;
    if (_diagramOwner != &editor || _diagramElement != element || _diagramDocument != document)
    {
        _diagramViewport->Reset();
        _diagramOwner    = &editor;
        _diagramElement  = element;
        _diagramDocument = document;
        _diagramSource   = editor.Snapshot();
    }
    if (_diagramTriggerSurface)
        _diagramTriggerSurface->SetVisible(false);
    _diagramToolbar->SetVisible(true);
    PositionDiagramTools();
    return true;
}

void Application::DismissDiagramTools()
{
    if (! _diagramPointer)
    {
        POINT screen{};
        if (GetCursorPos(&screen))
            _diagramPointer = DiagramPointer{screen};
    }
    if (_diagramPointer)
        _diagramPointer->dismissed = true;
    HideDiagramTools();
}

void Application::HideDiagramTools()
{
    const bool triggerShown = _diagramTriggerSurface && _diagramTriggerSurface->IsVisible();
    const bool toolbarShown = _diagramToolbar && _diagramToolbar->IsVisible();
    if (! triggerShown && ! toolbarShown)
        return;
    const auto focus       = _host.GetFocusControl();
    const auto returnFocus = std::ranges::find(_diagramButtons, focus) != _diagramButtons.end() || focus == _diagramViewport || focus == _diagramTrigger;
    auto* editor           = _diagramOwner;
    if (_host.GetCapturedControl() == _diagramViewport)
        _host.ReleaseMouseCapture();
    _diagramOwner              = nullptr;
    _diagramToolsNeedPlacement = false;
    _diagramDocument.reset();
    if (_diagramTriggerSurface)
        _diagramTriggerSurface->SetVisible(false);
    _diagramToolbar->SetVisible(false);
    _diagramViewport->SetVisible(false);
    _diagramViewport->Reset();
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
        if (_diagramSavedComposeScroll)
            _pendingComposeScrollRestore = std::exchange(_diagramSavedComposeScroll, std::nullopt);
        if (_diagramSavedSourceScroll)
            _pendingSourceScrollRestore = std::exchange(_diagramSavedSourceScroll, std::nullopt);
        if ((_pendingComposeScrollRestore || _pendingSourceScrollRestore) && _window && ! _postPreparePosted)
            _postPreparePosted = PostMessageW(_window.get(), PostPreparePlacement, 0, 0) != FALSE;
        return true;
    }
    _diagramSavedComposeScroll.reset();
    _diagramSavedSourceScroll.reset();
    if (_editor)
        if (const auto scroll = _editor->GetScrollInfo())
            _diagramSavedComposeScroll = scroll->offsetDip;
    if (_settings.view == EditorView::Split && _mirror)
        if (const auto scroll = _mirror->GetScrollInfo())
            _diagramSavedSourceScroll = scroll->offsetDip;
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

void Application::InvalidateDiagramColors() noexcept
{
    // Drop only the recorded brushes and draw operations. The next layout or
    // copy records the current palette without resetting zoom, pan or focus.
    if (_diagramViewport)
        _diagramViewport->SetDrawing({}, nullptr);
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
        const DxUi::RichText::DiagramColors colors{theme.text, theme.text, theme.cardBackground};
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
        DismissDiagramTools();
        return;
    }
    if (! PrepareDiagramDrawing())
        return;
    _diagramViewport->SetVisible(true);
    _diagramButtons.back()->SetVisible(true);
    if (action == DiagramAction::FullScreen)
    {
        if (DiagramHasCapture())
            _host.ReleaseMouseCapture();
        if (! SetDiagramFullScreen(! _diagramFullscreen.has_value()))
            Status(IDS_DIAGRAM_UNAVAILABLE);
    }
    PositionDiagramTools();
    if (action == DiagramAction::Fit)
        _diagramViewport->Fit();
    else if (action == DiagramAction::ZoomIn || action == DiagramAction::ZoomOut)
        _diagramViewport->Zoom(action == DiagramAction::ZoomIn ? 1.25f : .8f);
    _host.Invalidate();
}

bool Application::RouteDiagramShortcut(UINT key, bool ctrl, bool shift, bool alt)
{
    if (! _diagramToolbar)
        return false;
    if (key == VK_ESCAPE && (_diagramToolbar->IsVisible() || (_diagramTriggerSurface && _diagramTriggerSurface->IsVisible())))
    {
        DismissDiagramTools();
        return true;
    }
    if (key == VK_TAB && ! ctrl && ! alt && _diagramToolbar->IsVisible())
    {
        const auto focus   = std::ranges::find(_diagramButtons, _host.GetFocusControl());
        const bool viewing = _diagramViewport->IsVisible();
        if (_diagramFullscreen || focus != _diagramButtons.end())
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

bool Application::DiagramTakesWheel(POINT screen) const noexcept
{
    const auto scale = 96.0f / _host.GetDpi();
    return DiagramTakesWheel() && ScreenToClient(_window.get(), &screen) &&
           Contains(_diagramViewport->GetBounds(), {static_cast<float>(screen.x) * scale, static_cast<float>(screen.y) * scale});
}

bool Application::DiagramOwnsPointer(D2D1_POINT_2F point) const noexcept
{
    return (_diagramToolbar && _diagramToolbar->IsVisible() && Contains(_diagramToolbar->GetBounds(), point)) ||
           (_diagramTriggerSurface && _diagramTriggerSurface->IsVisible() && Contains(_diagramTriggerSurface->GetBounds(), point)) ||
           (DiagramTakesWheel() && Contains(_diagramViewport->GetBounds(), point));
}

bool Application::DiagramHasCapture() const noexcept
{
    return _diagramViewport && _host.GetCapturedControl() == _diagramViewport;
}

#if defined(ENABLE_TESTS)
std::optional<D2D1_MATRIX_3X2_F> Application::DiagramTransformForTest() const noexcept
{
    if (! DiagramTakesWheel() || ! _diagramViewport->HasDrawing(_host.GetDeviceContext()))
        return std::nullopt;
    return _diagramViewport->Transform();
}
#endif
} // namespace RedTilde
