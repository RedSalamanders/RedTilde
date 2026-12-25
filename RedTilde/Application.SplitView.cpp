#include "Application.h"
#include "res/Resource.h"
#include <algorithm>
#include <utility>

namespace RedTilde
{
namespace
{
void ClearEditorCallbacks(Editor* target)
{
    if (! target)
        return;
    target->SetOnTextChanged({});
    target->SetOnSelectionChanged({});
    target->SetBitmapPasteHandler({});
    target->SetOnContextMenu({});
    target->SetOnLinkActivated({});
    target->SetOnHeadingLinkNavigated({});
}

bool ExchangeEditorsWithoutCallbacks(Editor& from, Editor& to)
{
    ClearEditorCallbacks(&from);
    ClearEditorCallbacks(&to);
    DxUi::RichText::Document staging;
    to.SetReadOnly(false);
    if (! from.ExchangeDocumentState(staging))
    {
        to.SetReadOnly(true);
        return false;
    }
    if (! to.ExchangeDocumentState(staging))
    {
        (void)from.ExchangeDocumentState(staging);
        to.SetReadOnly(true);
        return false;
    }
    from.SetReadOnly(true);
    return true;
}
} // namespace

Editor* Application::ActiveEditor() const noexcept
{
    return _settings.view == EditorView::Split && _splitActivePane == SplitActivePane::Source && _mirror ? _mirror : _editor;
}

Editor* Application::MirrorEditor() const noexcept
{
    return _settings.view == EditorView::Split && _splitActivePane == SplitActivePane::Source && _editor ? _editor : _mirror;
}

bool Application::SynchronizeMirror(bool coalesceRich, std::optional<float> queuedScroll)
{
    if (IsClosing())
        return false;
    if (_settings.view != EditorView::Split)
        return true;
    if (! _root || _host.GetRoot() != _root)
        return false;
    auto* const primary = ActiveEditor();
    auto* const target  = MirrorEditor();
    auto* const owner   = _root;
    const auto source   = primary->Snapshot();
    if (_derivedCaches.mirroredSource && _derivedCaches.mirroredSource->IsSameRevision(source))
        return true;
    const auto selection       = primary->GetSelection();
    const auto revision        = primary->Revision();
    const auto primaryLifetime = GetControlLifetimeToken(*primary);
    const auto targetLifetime  = GetControlLifetimeToken(*target);
    const auto ownerLifetime   = GetControlLifetimeToken(*owner);
    const auto current         = [&]
    {
        if (IsClosing() || primaryLifetime.expired() || targetLifetime.expired() || ownerLifetime.expired() || ActiveEditor() != primary ||
            MirrorEditor() != target || _root != owner || _host.GetRoot() != owner || _settings.view != EditorView::Split)
            return false;
        // These app-owned controls are never reparented independently of the
        // root; its host ownership and all three weak identities were checked.
        return primary->Snapshot().IsSameRevision(source) && primary->Revision() == revision && primary->GetSelection() == selection;
    };
    if (target->SynchronizeReadOnlySourceSnapshot(source, selection))
    {
        if (! current() || ! target->Snapshot().IsSameRevision(source) || target->GetSelection() != selection)
            return false;
    }
    else
    {
        if (! current())
            return false;
        // The API-5 fast snapshot path cannot feed a Rich follower. Coalesce only
        // that full-copy path across edits already queued on the UI owner.
        if (coalesceRich && _splitActivePane == SplitActivePane::Source && _window && ! IsInitializing())
        {
            if (_pendingRichMirror || PostMessageW(_window.get(), SplitMirrorReady, 0, 0))
            {
                if (! _pendingRichMirror)
                    _pendingRichMirror.emplace();
                _pendingRichMirror->source = source;
                if (! _settings.splitScrollSync)
                {
                    if (const auto scroll = target->GetScrollInfo())
                        _pendingRichMirror->scrollDip = scroll->offsetDip;
                }
                return true;
            }
        }
        const auto savedTargetScroll = target->GetScrollInfo();
        // Retain exact SetText fallback for an incompatible mirror profile or Rich-preview mirror.
        // Own this spelling across callbacks instead of borrowing a mutable app cache.
        const auto text = source.Text();
        if (! AcceptSourceResult(target->TrySetDocumentFilePath(_session.path.native())) || ! current())
            return false;
        target->SetRemoteImagesEnabled(_settings.allowRemoteImages || _session.remoteImagesAllowed);
        if (! AcceptSourceResult(target->TrySetText(text)))
            return false;
        if (! current() || target->GetText() != text)
            return false;
        if (target->GetSelection() != selection)
        {
            if (! AcceptSourceResult(target->TrySetSelection(selection)))
                return false;
            if (! current())
                return false;
        }
        if (! _settings.splitScrollSync && (savedTargetScroll || queuedScroll))
        {
            auto& restore = target == _mirror ? _pendingSourceScrollRestore : _pendingComposeScrollRestore;
            if (! restore)
                restore = queuedScroll ? queuedScroll : std::optional{savedTargetScroll->offsetDip};
            if (_window && ! _postPreparePosted)
                _postPreparePosted = PostMessageW(_window.get(), PostPreparePlacement, 0, 0) != FALSE;
        }
        else if (_settings.splitScrollSync)
        {
            if (const auto driverScroll = primary->GetScrollInfo())
            {
                _pendingSplitScroll    = PendingSplitScroll{primary, driverScroll->offsetDip};
                _pendingSplitCaretSync = primary;
                if (_window && ! _postPreparePosted)
                    _postPreparePosted = PostMessageW(_window.get(), PostPreparePlacement, 0, 0) != FALSE;
            }
        }
    }
    // A nested synchronization may already have published this same source.
    if (! _derivedCaches.mirroredSource || ! _derivedCaches.mirroredSource->IsSameRevision(source))
    {
        _derivedCaches.mirroredSource = source;
        ++_activity.mirrorResets;
    }
    return true;
}

bool Application::SplitPanesShareSource() const noexcept
{
    const auto* const active  = ActiveEditor();
    const auto* const passive = MirrorEditor();
    if (! active || ! passive || _pendingRichMirror)
        return false;
    const auto source   = active->Snapshot();
    const auto follower = passive->Snapshot();
    // A read-only Source follower adopts the snapshot. A Rich follower holds an exact text copy with its own identity,
    // and SynchronizeMirror records the authoritative snapshot only after confirming that copy.
    return source.IsSameRevision(follower) ||
           (_derivedCaches.mirroredSource && _derivedCaches.mirroredSource->IsSameRevision(source) && follower.Length() == source.Length());
}

void Application::BindEditorCallbacks()
{
    auto* const active  = ActiveEditor();
    auto* const passive = MirrorEditor();
    ClearEditorCallbacks(passive);
    if (active)
    {
        active->SetOnTextChanged([this] { RunUiAction([&] { Changed(); }); });
        active->SetOnSelectionChanged([this] { RunUiAction([&] { SelectionChanged(); }); });
        active->SetBitmapPasteHandler([this](std::span<const std::byte> dib, bool v5) -> std::optional<std::wstring>
        {
            std::optional<std::wstring> accepted;
            RunUiAction([&] { accepted = BeginBitmapPaste(dib, v5); });
            return accepted;
        });
        active->SetOnContextMenu([this](POINT point, bool keyboard) { RunUiAction([&] { Menu(point, false, false, keyboard); }); });
        active->SetOnLinkActivated([this](const DxUi::RichTextLinkActivation& activation) { RunUiAction([&] { RequestOpenLink(activation); }); });
        active->SetOnHeadingLinkNavigated([this](auto selection, float scrollDip) { RunUiAction([&] { RememberAnchorOrigin(selection, scrollDip); }); });
    }
}

bool Application::EnsurePrimaryEditorAuthoritative()
{
    if (_splitActivePane == SplitActivePane::Compose)
        return true;
    _splitScrollSyncInProgress = true;
    const auto resetSync       = wil::scope_exit([&] { _splitScrollSyncInProgress = false; });
    if (_editor && _mirror)
    {
        if (! ExchangeEditorsWithoutCallbacks(*_mirror, *_editor))
        {
            BindEditorCallbacks();
            return false;
        }
        _editor->SetReadOnly(false);
        _mirror->SetReadOnly(true);
    }
    _splitActivePane = SplitActivePane::Compose;
    BindEditorCallbacks();
    _derivedCaches.mirroredSource.reset();
    _derivedCaches.dirtyFact.reset();
    _derivedCaches.selectionFactsSource.reset();
    ClearPendingSplitScroll();
    UpdateSplitHeaders();
    return true;
}

void Application::SwitchSplitActivePane(SplitActivePane target, bool moveFocus, std::optional<DxUi::RichText::Selection> overrideSelection)
{
    if (IsClosing() || ! IsUiAttached() || _settings.view != EditorView::Split || target == _splitActivePane)
        return;
    if (! CanAcceptCommand() || HasActiveModalPrompt() || _files.Busy() || _switchingDocument)
    {
        Status(IDS_BUSY);
        return;
    }
    if (HasBlockDraft())
    {
        Status(IDS_BLOCKPENDING);
        return;
    }
    DxUi::NativeTextInputState native;
    if (_host.TryReadNativeTextInputState(_host.GetFocusControl(), native) && native.compositionStartIndex)
        return;
    auto* const oldActive = ActiveEditor();
    auto* const newActive = MirrorEditor();
    if (! oldActive || ! newActive || oldActive->GetSemanticSourceRegion() || newActive->GetSemanticSourceRegion())
    {
        Status(IDS_BUSY);
        return;
    }
    const auto oldScroll       = oldActive->GetScrollInfo();
    const auto newScroll       = newActive->GetScrollInfo();
    _splitScrollSyncInProgress = true;
    const auto resetSync       = wil::scope_exit([&] { _splitScrollSyncInProgress = false; });
    if (! ExchangeEditorsWithoutCallbacks(*oldActive, *newActive))
    {
        BindEditorCallbacks();
        Status(IDS_BUSY);
        return;
    }
    CloseComposePopup(false);
    ClearPendingSplitScroll();
    _splitActivePane = target;
    ++_activity.splitPaneSwitches;
    (void)AcceptSourceResult(newActive->TrySetDocumentFilePath(_session.path.native()));
    newActive->SetRemoteImagesEnabled(_settings.allowRemoteImages || _session.remoteImagesAllowed);
    BindEditorCallbacks();
    if (overrideSelection)
    {
        const auto snap = newActive->Snapshot();
        const auto& sel = overrideSelection.value();
        if (sel.anchor <= snap.Length() && sel.caret <= snap.Length() && snap.IsBoundary(sel.anchor) && snap.IsBoundary(sel.caret))
            (void)AcceptSourceResult(newActive->TrySetSelection(sel));
    }
    _derivedCaches.mirroredSource.reset();
    _derivedCaches.dirtyFact.reset();
    _derivedCaches.selectionFactsSource.reset();
    (void)SynchronizeMirror();
    _pendingSplitScroll.reset();
    _pendingSplitCaretSync = nullptr;
    if (oldScroll)
    {
        if (oldActive == _editor)
            _pendingComposeScrollRestore = oldScroll->offsetDip;
        else
            _pendingSourceScrollRestore = oldScroll->offsetDip;
    }
    if (newScroll)
    {
        if (newActive == _editor)
            _pendingComposeScrollRestore = newScroll->offsetDip;
        else
            _pendingSourceScrollRestore = newScroll->offsetDip;
    }
    if ((_pendingComposeScrollRestore || _pendingSourceScrollRestore) && _window && ! _postPreparePosted)
        _postPreparePosted = PostMessageW(_window.get(), PostPreparePlacement, 0, 0) != FALSE;
    if (_activeOverlay == OverlayKind::FindBar)
    {
        oldActive->ClearSourceHighlights();
        _find.projections.highlightsNeedRefresh = true;
        RefreshFind();
    }
    if (_activeOverlay == OverlayKind::FloatingSelectionTools && _splitActivePane == SplitActivePane::Source)
        SetActiveOverlay(OverlayKind::None);
    _spell.appliedKey.reset();
    _spell.issues.clear();
    _spell.suppressedTypingWord.reset();
    _spell.typingSuppressionActive = false;
    ProjectVisibleSpellDecorations();
    _spell.pendingMenu.reset();
    _spell.pendingLeftClick.reset();
    _spell.leftDownArmed = false;
    Layout();
    SelectionChanged();
    ScheduleSpellCheck(true);
    if (moveFocus)
        _host.SetFocusControl(newActive, MayRequestNativeFocus());
}

void Application::OnSplitPaneScrolled(Editor* sourcePane, float scrollDip)
{
    // Preparing either pane can transiently reveal its old caret or reset its
    // offset during authority handoff. Do not copy that intermediate scroll
    // into the other pane before both offsets settle.
    if (_pendingFormattingSelection || _pendingComposeScrollRestore || _pendingSourceScrollRestore)
        return;
    if (! _splitScrollSyncInProgress)
        _formattingUndo.reset();
    if (_splitScrollSyncInProgress || ! _settings.splitScrollSync || _settings.view != EditorView::Split || IsClosing() || ! sourcePane)
        return;
    if (! sourcePane->IsVisible())
        return;
    ApplySplitScrollSync(sourcePane, scrollDip, true);
}

namespace
{
struct DocSpan
{
    float top{};
    float bottom{};
};

std::size_t ClampToSourceBoundary(const DxUi::RichText::SourceSnapshot& snapshot, std::size_t offset) noexcept
{
    const auto len = snapshot.Length();
    if (offset > len)
        offset = len;
    if (offset > 0u && ! snapshot.IsBoundary(offset))
        --offset;
    return offset;
}

std::optional<DocSpan> CaretDocSpan(
    DxUi::ControlHost& host, Editor& pane, const DxUi::RichText::SourceSnapshot& snapshot, float viewportTop, float scrollDip, std::size_t offset) noexcept
{
    const auto clamped = ClampToSourceBoundary(snapshot, offset);
    const auto rect    = pane.TryGetTextInputCaretRect(host, clamped);
    if (! rect)
        return std::nullopt;
    return DocSpan{rect->top - viewportTop + scrollDip, rect->bottom - viewportTop + scrollDip};
}

std::optional<DocSpan> AtomicComposeElementDocSpan(DxUi::ControlHost& host,
                                                   Editor& compose,
                                                   const DxUi::RichText::SemanticDocument& semantic,
                                                   float viewportTop,
                                                   float scrollDip,
                                                   const DxUi::RichText::MarkdownNode& node) noexcept
{
    using Role          = DxUi::RichText::SemanticRole;
    using Kind          = DxUi::RichText::MarkdownBlockKind;
    const auto elements = semantic.Elements();
    if (elements.empty())
        return std::nullopt;
    const auto start = node.block.source.first;
    const auto end   = node.block.source.last;
    auto it          = std::lower_bound(
        elements.begin(), elements.end(), start, [](const DxUi::RichText::SemanticElement& elem, std::size_t pos) noexcept { return elem.source.first < pos; });
    for (; it != elements.end() && it->source.first <= end; ++it)
    {
        const bool isDiagram = it->role == Role::Diagram && it->source.first == start;
        const bool isImage   = it->role == Role::Image && it->source.first >= start && it->source.last <= end &&
                               (node.block.kind == Kind::Paragraph || node.block.kind == Kind::FencedCode);
        const bool isMath    = it->role == Role::Math && node.block.kind == Kind::FencedCode && it->source.first == start;
        if (! isDiagram && ! isImage && ! isMath)
            continue;
        if (const auto bounds = compose.GetSemanticElementBounds(host, static_cast<std::size_t>(it - elements.begin()), false))
            return DocSpan{bounds->top - viewportTop + scrollDip, bounds->bottom - viewportTop + scrollDip};
    }
    return std::nullopt;
}

float LerpSpan(float value, float inStart, float inEnd, float outStart, float outEnd) noexcept
{
    if (outEnd < outStart)
        outEnd = outStart;
    const float span = inEnd - inStart;
    if (span <= 0.5f)
        return (outStart + outEnd) * 0.5f;
    const float t = std::clamp((value - inStart) / span, 0.f, 1.f);
    return outStart + t * (outEnd - outStart);
}
} // namespace

void Application::ApplySplitScrollSync(Editor* sourcePane, float scrollDip, bool allowDefer)
{
    if (_splitScrollSyncInProgress || ! _settings.splitScrollSync || _settings.view != EditorView::Split || IsClosing() || ! sourcePane)
        return;
    Editor* const follower = sourcePane == _editor ? _mirror : sourcePane == _mirror ? _editor : nullptr;
    if (! follower || ! follower->IsVisible())
        return;
    const auto driverInfo   = sourcePane->GetScrollInfo();
    const auto followerInfo = follower->GetScrollInfo();
    if (! driverInfo || ! followerInfo)
    {
        if (allowDefer)
        {
            _pendingSplitScroll = PendingSplitScroll{sourcePane, scrollDip};
            if (_window && ! _postPreparePosted)
                _postPreparePosted = PostMessageW(_window.get(), PostPreparePlacement, 0, 0) != FALSE;
        }
        return;
    }
    _splitScrollSyncInProgress = true;
    const auto resetSync       = wil::scope_exit([&] { _splitScrollSyncInProgress = false; });
    const float driverMax      = std::max(0.f, driverInfo->contentHeightDip - driverInfo->viewportHeightDip);
    const float followerMax    = std::max(0.f, followerInfo->contentHeightDip - followerInfo->viewportHeightDip);
    if (scrollDip <= 0.5f || driverMax <= 1.0f)
    {
        (void)follower->SetScrollOffsetDip(0.0f);
        ++_activity.splitScrollSyncs;
        return;
    }
    if (scrollDip >= driverMax - 0.5f)
    {
        (void)follower->SetScrollOffsetDip(followerMax);
        ++_activity.splitScrollSyncs;
        return;
    }

    // Use progressive-focal piecewise block-span + physical-line interpolation for
    // single-column Split views so tall diagrams, images, equations, and asymmetric
    // margins scroll smoothly face-to-face. Keep TryGetScrollAnchor for multi-column
    // manuscript layouts or pending syntax/geometry.
    const auto driverSnapshot   = sourcePane->Snapshot();
    const auto followerSnapshot = follower->Snapshot();
    const auto driverViewport   = sourcePane->TryGetTextInputViewportRect();
    const auto followerViewport = follower->TryGetTextInputViewportRect();
    const auto syntax           = _editor ? _editor->GetMarkdownSyntax() : nullptr;
    if (! _paperAppearance && syntax && SplitPanesShareSource() && driverViewport && followerViewport)
    {
        EnsureSyntaxLookupCache(syntax);
        const auto& topLevel = _derivedCaches.syntaxCache.topLevelBlocks;
        const auto nodes     = syntax->Nodes();
        if (! topLevel.empty() && driverSnapshot.Length() > 0u)
        {
            const float p              = std::clamp(scrollDip / driverMax, 0.f, 1.f);
            const float driverFocalY   = p * driverInfo->viewportHeightDip;
            const float followerFocalY = p * followerInfo->viewportHeightDip;
            const float driverTargetY  = scrollDip + driverFocalY;
            const auto composeSemantic = _editor ? _editor->GetAcknowledgedSemanticDocument(_host) : nullptr;
            const bool driverIsCompose = sourcePane == _editor;
            const auto driverSpanAt    = [&](std::size_t off) noexcept
            { return CaretDocSpan(_host, *sourcePane, driverSnapshot, driverViewport->top, driverInfo->offsetDip, off); };
            const auto followerSpanAt = [&](std::size_t off) noexcept
            { return CaretDocSpan(_host, *follower, followerSnapshot, followerViewport->top, followerInfo->offsetDip, off); };
            const auto driverTopFor = [&](std::uint32_t nodeIdx) noexcept -> std::optional<float>
            {
                const auto& node = nodes[nodeIdx];
                auto dStart      = driverSpanAt(node.block.source.first);
                if (! dStart)
                    return std::nullopt;
                float top = dStart->top;
                if (driverIsCompose && composeSemantic)
                {
                    if (const auto atomic = AtomicComposeElementDocSpan(_host, *_editor, *composeSemantic, driverViewport->top, driverInfo->offsetDip, node))
                        top = std::min(top, atomic->top);
                }
                return top;
            };
            const auto blockSpanFor = [&](std::uint32_t nodeIdx, bool& isAtomic) noexcept -> std::optional<std::pair<DocSpan, DocSpan>>
            {
                const auto& node = nodes[nodeIdx];
                isAtomic         = false;
                auto dStart      = driverSpanAt(node.block.source.first);
                auto dEnd        = driverSpanAt(node.block.source.last > node.block.source.first ? node.block.source.last : node.block.source.first);
                auto fStart      = followerSpanAt(node.block.source.first);
                auto fEnd        = followerSpanAt(node.block.source.last > node.block.source.first ? node.block.source.last : node.block.source.first);
                if (! dStart || ! dEnd || ! fStart || ! fEnd)
                    return std::nullopt;
                DocSpan dSpan{std::min(dStart->top, dEnd->top), std::max(dStart->bottom, dEnd->bottom)};
                DocSpan fSpan{std::min(fStart->top, fEnd->top), std::max(fStart->bottom, fEnd->bottom)};
                if (composeSemantic)
                {
                    if (const auto atomic = AtomicComposeElementDocSpan(_host,
                                                                        *_editor,
                                                                        *composeSemantic,
                                                                        driverIsCompose ? driverViewport->top : followerViewport->top,
                                                                        driverIsCompose ? driverInfo->offsetDip : followerInfo->offsetDip,
                                                                        node))
                    {
                        isAtomic = true;
                        if (driverIsCompose)
                            dSpan = {std::min(dSpan.top, atomic->top), std::max(dSpan.bottom, atomic->bottom)};
                        else
                            fSpan = {std::min(fSpan.top, atomic->top), std::max(fSpan.bottom, atomic->bottom)};
                    }
                }
                return std::pair{dSpan, fSpan};
            };

            bool resolved      = false;
            bool searchAborted = false;
            float followerTargetY{};
            // Binary search the last top-level block whose driver top <= driverTargetY.
            std::size_t lo = 0u, hi = topLevel.size();
            while (lo < hi)
            {
                const std::size_t mid = lo + (hi - lo) / 2u;
                const auto midTop     = driverTopFor(topLevel[mid]);
                if (! midTop)
                {
                    searchAborted = true;
                    break;
                }
                if (*midTop <= driverTargetY)
                    lo = mid + 1u;
                else
                    hi = mid;
            }
            if (! searchAborted && lo == 0u)
            {
                bool dummyAtomic{};
                if (const auto first = blockSpanFor(topLevel.front(), dummyAtomic))
                {
                    followerTargetY = LerpSpan(driverTargetY, 0.f, first->first.top, 0.f, first->second.top);
                    resolved        = true;
                }
            }
            else if (! searchAborted)
            {
                const std::size_t idx = lo - 1u;
                bool isAtomic{};
                if (const auto curr = blockSpanFor(topLevel[idx], isAtomic))
                {
                    if (driverTargetY <= curr->first.bottom)
                    {
                        if (! isAtomic && ! _documentInfo.lineIndex.empty())
                        {
                            const auto& block = nodes[topLevel[idx]].block;
                            const auto firstLineIt =
                                std::lower_bound(_documentInfo.lineIndex.begin(),
                                                 _documentInfo.lineIndex.end(),
                                                 block.source.first,
                                                 [](const DocumentLine& line, std::size_t pos) noexcept { return line.offset + line.length < pos; });
                            const auto lastLineIt = std::upper_bound(firstLineIt,
                                                                     _documentInfo.lineIndex.end(),
                                                                     block.source.last,
                                                                     [](std::size_t pos, const DocumentLine& line) noexcept { return pos < line.offset; });
                            const auto lineCount  = static_cast<std::size_t>(lastLineIt - firstLineIt);
                            if (lineCount >= 2u)
                            {
                                bool lineSearchAborted = false;
                                std::size_t lLo = 0u, lHi = lineCount;
                                while (lLo < lHi)
                                {
                                    const std::size_t lMid = lLo + (lHi - lLo) / 2u;
                                    const auto ls          = driverSpanAt((firstLineIt + static_cast<std::ptrdiff_t>(lMid))->offset);
                                    if (! ls)
                                    {
                                        lineSearchAborted = true;
                                        break;
                                    }
                                    if (ls->top <= driverTargetY)
                                        lLo = lMid + 1u;
                                    else
                                        lHi = lMid;
                                }
                                if (! lineSearchAborted)
                                {
                                    const std::size_t lineAIdx = lLo > 0u ? lLo - 1u : 0u;
                                    const std::size_t lineBIdx = std::min(lineAIdx + 1u, lineCount - 1u);
                                    const auto lineAOff        = (firstLineIt + static_cast<std::ptrdiff_t>(lineAIdx))->offset;
                                    const auto lineBOff        = (firstLineIt + static_cast<std::ptrdiff_t>(lineBIdx))->offset;
                                    const auto dA              = driverSpanAt(lineAOff);
                                    const auto dB              = driverSpanAt(lineBOff);
                                    const auto fA              = followerSpanAt(lineAOff);
                                    const auto fB              = followerSpanAt(lineBOff);
                                    if (dA && dB && fA && fB)
                                    {
                                        if (lineAIdx == lineBIdx || dB->top <= dA->top + 0.5f)
                                            followerTargetY = LerpSpan(driverTargetY, dA->top, dA->bottom, fA->top, fA->bottom);
                                        else
                                            followerTargetY = LerpSpan(driverTargetY, dA->top, dB->top, fA->top, fB->top);
                                        resolved = true;
                                    }
                                }
                            }
                        }
                        if (! resolved)
                        {
                            followerTargetY = LerpSpan(driverTargetY, curr->first.top, curr->first.bottom, curr->second.top, curr->second.bottom);
                            resolved        = true;
                        }
                    }
                    else if (idx + 1u < topLevel.size())
                    {
                        bool nextAtomic{};
                        if (const auto next = blockSpanFor(topLevel[idx + 1u], nextAtomic))
                        {
                            followerTargetY = LerpSpan(driverTargetY, curr->first.bottom, next->first.top, curr->second.bottom, next->second.top);
                            resolved        = true;
                        }
                    }
                    else
                    {
                        followerTargetY =
                            LerpSpan(driverTargetY, curr->first.bottom, driverInfo->contentHeightDip, curr->second.bottom, followerInfo->contentHeightDip);
                        resolved = true;
                    }
                }
            }
            if (resolved && std::isfinite(followerTargetY))
            {
                const float followerScroll = std::clamp(followerTargetY - followerFocalY, 0.f, followerMax);
                (void)follower->SetScrollOffsetDip(followerScroll);
                ++_activity.splitScrollSyncs;
                return;
            }
        }
    }

    const auto anchor = sourcePane->TryGetScrollAnchor(_host);
    if (anchor && follower->TryApplyScrollAnchor(_host, *anchor))
    {
        ++_activity.splitScrollSyncs;
        return;
    }
    if (allowDefer)
    {
        _pendingSplitScroll = PendingSplitScroll{sourcePane, scrollDip};
        if (_window && ! _postPreparePosted)
            _postPreparePosted = PostMessageW(_window.get(), PostPreparePlacement, 0, 0) != FALSE;
        return;
    }
    const float ratio = std::clamp(scrollDip / driverMax, 0.f, 1.f);
    (void)follower->SetScrollOffsetDip(ratio * followerMax);
    ++_activity.splitScrollSyncs;
}

void Application::SyncSplitToCaret(Editor* driver, bool allowDefer)
{
    if (_splitScrollSyncInProgress || ! _settings.splitScrollSync || _settings.view != EditorView::Split || IsClosing() || ! driver ||
        _pendingComposeScrollRestore || _pendingSourceScrollRestore || _pendingFormattingSelection)
        return;
    Editor* const follower = driver == _editor ? _mirror : driver == _mirror ? _editor : nullptr;
    if (! follower || ! driver->IsVisible() || ! follower->IsVisible())
        return;
    const auto defer = [&]
    {
        if (allowDefer)
        {
            _pendingSplitCaretSync = driver;
            if (_window && ! _postPreparePosted)
                _postPreparePosted = PostMessageW(_window.get(), PostPreparePlacement, 0, 0) != FALSE;
        }
    };
    const auto driverInfo       = driver->GetScrollInfo();
    const auto followerInfo     = follower->GetScrollInfo();
    const auto driverViewport   = driver->TryGetTextInputViewportRect();
    const auto followerViewport = follower->TryGetTextInputViewportRect();
    if (! driverInfo || ! followerInfo || ! driverViewport || ! followerViewport)
    {
        defer();
        return;
    }
    const auto driverSnapshot = driver->Snapshot();
    if (! SplitPanesShareSource())
    {
        defer();
        return;
    }
    const auto caret       = ClampToSourceBoundary(driverSnapshot, driver->GetSelection().caret);
    const auto driverCaret = driver->TryGetTextInputCaretRect(_host, caret);
    if (! driverCaret)
    {
        defer();
        return;
    }
    // Only align face-to-face when the driver's caret is actually visible in its viewport.
    if (driverCaret->bottom <= driverViewport->top || driverCaret->top >= driverViewport->bottom)
        return;
    const float caretViewportCenterY = (driverCaret->top + driverCaret->bottom) * 0.5f - driverViewport->top;
    std::optional<float> followerDocCenterY;
    const bool driverIsSource  = driver == _mirror;
    const auto composeSemantic = _editor ? _editor->GetAcknowledgedSemanticDocument(_host) : nullptr;
    const auto syntax          = _editor ? _editor->GetMarkdownSyntax() : nullptr;
    if (driverIsSource && composeSemantic && syntax && ! _paperAppearance)
    {
        EnsureSyntaxLookupCache(syntax);
        const auto& topLevel = _derivedCaches.syntaxCache.topLevelBlocks;
        const auto nodes     = syntax->Nodes();
        auto it              = std::upper_bound(
            topLevel.begin(), topLevel.end(), caret, [&](std::size_t pos, std::uint32_t idx) noexcept { return pos < nodes[idx].block.source.first; });
        if (it != topLevel.begin())
        {
            --it;
            const auto& node = nodes[*it];
            if (caret >= node.block.source.first && caret <= node.block.source.last)
            {
                if (const auto atomic = AtomicComposeElementDocSpan(_host, *_editor, *composeSemantic, followerViewport->top, followerInfo->offsetDip, node))
                {
                    const auto srcStart = CaretDocSpan(_host, *driver, driverSnapshot, driverViewport->top, driverInfo->offsetDip, node.block.source.first);
                    const auto srcEnd   = CaretDocSpan(_host, *driver, driverSnapshot, driverViewport->top, driverInfo->offsetDip, node.block.source.last);
                    const float caretDocCenterY = (driverCaret->top + driverCaret->bottom) * 0.5f - driverViewport->top + driverInfo->offsetDip;
                    if (srcStart && srcEnd)
                        followerDocCenterY = LerpSpan(caretDocCenterY, srcStart->top, srcEnd->bottom, atomic->top, atomic->bottom);
                }
            }
        }
    }
    if (! followerDocCenterY)
    {
        if (const auto fCaret = follower->TryGetTextInputCaretRect(_host, caret))
            followerDocCenterY = (fCaret->top + fCaret->bottom) * 0.5f - followerViewport->top + followerInfo->offsetDip;
    }
    if (! followerDocCenterY)
    {
        defer(); // The follower has the text but has not laid it out yet.
        return;
    }
    if (! std::isfinite(*followerDocCenterY))
        return;
    const float followerMax    = std::max(0.f, followerInfo->contentHeightDip - followerInfo->viewportHeightDip);
    const float followerScroll = std::clamp(*followerDocCenterY - caretViewportCenterY, 0.f, followerMax);
    _pendingSplitCaretSync     = nullptr;
    _splitScrollSyncInProgress = true;
    const auto resetSync       = wil::scope_exit([&] { _splitScrollSyncInProgress = false; });
    (void)follower->SetScrollOffsetDip(followerScroll);
    ++_activity.splitScrollSyncs;
}
} // namespace RedTilde
