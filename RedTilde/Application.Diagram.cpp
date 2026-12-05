#include "Application.h"
#include "Common/Resources.h"
#include "res/Resource.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <string_view>

namespace RedTilde
{
namespace
{
constexpr float barHeight = 34.0f;
constexpr float barWidth  = 264.0f;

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
        bounds.top  = std::min(bounds.top + barHeight, bounds.bottom);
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
    constexpr std::array<unsigned, 7u> labels{
        IDS_DIAGRAM_ZOOM_OUT, IDS_DIAGRAM_ZOOM_IN, IDS_DIAGRAM_FIT, IDS_DIAGRAM_FULL_SCREEN, IDS_DIAGRAM_COPY_SVG, IDS_DIAGRAM_COPY_PNG, IDS_CLOSE};
    constexpr std::array<unsigned, 7u> captions{IDS_DIAGRAM_MINUS,
                                                IDS_DIAGRAM_PLUS,
                                                IDS_DIAGRAM_FIT_SHORT,
                                                IDS_DIAGRAM_FULL_SHORT,
                                                IDS_DIAGRAM_SVG_SHORT,
                                                IDS_DIAGRAM_PNG_SHORT,
                                                IDS_DIAGRAM_CLOSE_SHORT};
    for (std::size_t i = 0u; i < _diagramButtons.size(); ++i)
    {
        auto* button = _diagramToolbar->AddChild<DxUi::Button>(Resource(captions[i]));
        button->SetAppearance(DxUi::ButtonAppearance::Subtle);
        button->SetAccessibleName(Resource(labels[i]));
        button->SetTooltipText(Resource(labels[i]));
        button->SetOnClick([this, i] { RunUiAction([&] { DiagramCommand(static_cast<DiagramAction>(i)); }); });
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
    const auto width = std::max(1.0f, std::min(barWidth, area.right - area.left));
    D2D1_RECT_F bar{};
    if (_diagramViewport->IsVisible())
    {
        _diagramViewport->SetBounds(D2D1::RectF(area.left, area.top, area.right, area.bottom));
        bar = D2D1::RectF(area.right - width, area.top, area.right, area.top + barHeight);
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
    const auto count = _diagramViewport->IsVisible() ? _diagramButtons.size() : _diagramButtons.size() - 1u;
    const auto step  = width / static_cast<float>(count);
    for (std::size_t i = 0u; i < count; ++i)
    {
        const auto left = bar.left + static_cast<float>(i) * step;
        _diagramButtons[i]->SetBounds(D2D1::RectF(left + 1.0f, bar.top + 2.0f, left + step - 1.0f, bar.bottom - 2.0f));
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

void Application::DiagramCommand(DiagramAction action)
{
    if (action == DiagramAction::Close)
    {
        HideDiagramTools();
        return;
    }
    auto* context = _host.GetDeviceContext();
    if (! _diagramOwner || ! _diagramSource.IsSameRevision(_diagramOwner->Snapshot()) || ! context)
    {
        HideDiagramTools();
        return;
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
            return;
        }
        _diagramViewport->SetDrawing(std::move(drawing), context);
    }
    if (action == DiagramAction::Svg || action == DiagramAction::Png)
    {
        const bool svg = action == DiagramAction::Svg;
        std::string bytes;
        const auto& drawing = _diagramViewport->Drawing();
        const auto result   = svg ? DxUi::RichText::EncodeDiagramSvg(drawing, bytes) : DxUi::RichText::EncodeDiagramPng(context, drawing, bytes);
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
        Status(! _options.headless && SUCCEEDED(PutDiagramOnClipboard(_window.get(), svg, bytes)) ? IDS_DIAGRAM_COPIED : IDS_DIAGRAM_COPY_FAILED);
        return;
    }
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
    if (key == VK_TAB && _diagramViewport->IsVisible())
    {
        const auto focus = std::ranges::find(_diagramButtons, _host.GetFocusControl());
        const auto index =
            focus == _diagramButtons.end()
                ? (shift ? _diagramButtons.size() - 1u : 0u)
                : (static_cast<std::size_t>(focus - _diagramButtons.begin()) + _diagramButtons.size() + (shift ? _diagramButtons.size() - 1u : 1u)) %
                      _diagramButtons.size();
        _host.SetFocusControl(_diagramButtons[index], MayRequestNativeFocus());
        return true;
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
