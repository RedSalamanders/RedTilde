#include "Application.Tests.DesignInteractive.h"
#include "RedTilde/Application.h"
#include <objbase.h>

#include <UIAutomation.h>
#include <algorithm>
#include <array>
#include <chrono>
#include <format>
#include <future>
#include <initializer_list>
#include <new>
#include <stdexcept>
#include <string>
#include <thread>
#include <tlhelp32.h>
#include <vector>

namespace RedTilde
{
namespace
{
void Require(bool condition, const char* message)
{
    if (! condition)
        throw std::runtime_error(message);
}
std::string JsonString(std::string_view value)
{
    std::string result = "\"";
    for (const char unit : value)
    {
        const auto c = static_cast<unsigned char>(unit);
        if (c == '\\' || c == '"')
        {
            result += '\\';
            result += static_cast<char>(c);
        }
        else if (c < 0x20)
            result += std::format("\\u{:04x}", c);
        else
            result += static_cast<char>(c);
    }
    result += '"';
    return result;
}
DWORD ParentProcess() noexcept
{
    wil::unique_handle snapshot(CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0));
    if (! snapshot || snapshot.get() == INVALID_HANDLE_VALUE)
        return 0;
    PROCESSENTRY32W process{sizeof(process)};
    if (Process32FirstW(snapshot.get(), &process))
        do
        {
            if (process.th32ProcessID == GetCurrentProcessId())
                return process.th32ParentProcessID;
        } while (Process32NextW(snapshot.get(), &process));
    return 0;
}
} // namespace

bool DesignInteractiveLeaseOwnsParent() noexcept
{
    // Reuse the canonical executable/protocol, not a consumer-local warning or
    // restoration implementation. A manual child launch must remain harmless.
    const DWORD parent = ParentProcess();
    const HWND warning = FindWindowW(L"DxUi.InteractiveLease.Warning", nullptr);
    DWORD warningProcess{};
    if (! parent || ! warning || ! IsWindowVisible(warning) || ! GetWindowThreadProcessId(warning, &warningProcess) || warningProcess != parent)
        return false;
    wil::unique_handle process(OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, parent));
    std::array<wchar_t, 32768> name{};
    DWORD length = static_cast<DWORD>(name.size());
    if (! process || ! QueryFullProcessImageNameW(process.get(), 0, name.data(), &length))
        return false;
    const std::wstring_view path(name.data(), length);
    const auto separator                 = path.find_last_of(L"\\/");
    const auto executable                = separator == path.npos ? path : path.substr(separator + 1);
    constexpr std::wstring_view expected = L"DxUi.InteractiveLease.exe";
    if (CompareStringOrdinal(executable.data(), static_cast<int>(executable.size()), expected.data(), static_cast<int>(expected.size()), TRUE) != CSTR_EQUAL)
        return false;
    wil::unique_handle mutex(OpenMutexW(SYNCHRONIZE | MUTEX_MODIFY_STATE, FALSE, L"Local\\DxUi.InteractiveTestRun.v1"));
    if (! mutex)
        return false;
    const DWORD wait = WaitForSingleObject(mutex.get(), 0);
    if (wait == WAIT_OBJECT_0 || wait == WAIT_ABANDONED)
    {
        // Ownership was unexpectedly available; release that acquired mutex and
        // refuse before showing or activating any consumer window.
        const auto release = wil::scope_exit([&] { (void)ReleaseMutex(mutex.get()); });
        return false;
    }
    return wait == WAIT_TIMEOUT;
}

namespace
{
void RequireUiaSpellingAnnotation()
{
    Require(SUCCEEDED(CoInitializeEx(nullptr, COINIT_MULTITHREADED)), "initialize the Windows UI Automation client on its own thread");
    const auto uninitialize = wil::scope_exit([] { CoUninitialize(); });
    wil::com_ptr_nothrow<IUIAutomation2> automation;
    Require(SUCCEEDED(CoCreateInstance(__uuidof(CUIAutomation8), nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(automation.put()))) &&
                SUCCEEDED(automation->put_ConnectionTimeout(2000)) && SUCCEEDED(automation->put_TransactionTimeout(2000)),
            "create the Windows UI Automation client with bounded calls");

    wil::com_ptr_nothrow<IUIAutomationElement> editor;
    wil::unique_bstr name;
    Require(SUCCEEDED(automation->GetFocusedElement(editor.put())) && editor && SUCCEEDED(editor->get_CurrentName(name.put())) && name &&
                std::wstring_view(name.get()) == L"Markdown document",
            "Windows UI Automation did not report focus on the Markdown document");
    wil::com_ptr_nothrow<IUIAutomationTextPattern> text;
    wil::com_ptr_nothrow<IUIAutomationTextRange> document;
    Require(SUCCEEDED(editor->GetCurrentPatternAs(UIA_TextPatternId, IID_PPV_ARGS(text.put()))) && text && SUCCEEDED(text->get_DocumentRange(document.put())) &&
                document,
            "the focused Markdown document has no Windows UI Automation Text pattern");

    const auto hasSpellingAnnotation = [&](const wchar_t* word)
    {
        const auto search = wil::make_bstr_nothrow(word);
        wil::com_ptr_nothrow<IUIAutomationTextRange> match;
        wil::unique_variant types;
        Require(search && SUCCEEDED(document->FindText(search.get(), FALSE, FALSE, match.put())) && match &&
                    SUCCEEDED(match->GetAttributeValue(UIA_AnnotationTypesAttributeId, &types)),
                "Windows UI Automation could not read annotation types for the fixture word");
        if (types.vt != (VT_ARRAY | VT_I4) || ! types.parray)
            return false;
        LONG first{}, last{};
        Require(SafeArrayGetDim(types.parray) == 1 && SUCCEEDED(SafeArrayGetLBound(types.parray, 1, &first)) &&
                    SUCCEEDED(SafeArrayGetUBound(types.parray, 1, &last)),
                "Windows UI Automation returned malformed annotation types");
        for (LONG index = first; index <= last; ++index)
        {
            LONG value{};
            Require(SUCCEEDED(SafeArrayGetElement(types.parray, &index, &value)), "read one Windows UI Automation annotation type");
            if (value == AnnotationType_SpellingError)
                return true;
        }
        return false;
    };
    Require(hasSpellingAnnotation(L"recommnd") && ! hasSpellingAnnotation(L"careful"),
            "the UI Automation client did not distinguish the annotated typo from correctly spelled prose");
}
} // namespace

// Existing identity/RAII/reference traits intentionally delete these implicit operations.
// Preserve aggregate and overload behavior. Owner: repository maintainers; review: 2027-01-31.
#pragma warning(push)
#pragma warning(disable : 4626 5027)
class DesignInteractiveProbe final
{
    struct Outcome
    {
        std::string name;
        bool passed{};
        std::string error;
    };
    Application& _app;
    const LaunchOptions& _options;
    std::vector<Outcome> _outcomes;
    std::array<bool, 256> _attemptedKeys{};
    std::wstring _baseline;
    bool _leaseGuarded{}, _shuttingDown{};
    std::uint64_t _injectedEvents{};
    [[nodiscard]] bool OwnedForeground() const noexcept
    {
        DWORD process{};
        const HWND foreground = GetForegroundWindow();
        return foreground && GetWindowThreadProcessId(foreground, &process) && process == GetCurrentProcessId();
    }
    [[nodiscard]] bool NativeFocusInside() const noexcept
    {
        const HWND focus = GetFocus();
        return OwnedForeground() && focus && (focus == _app.Window() || IsChild(_app.Window(), focus));
    }
    [[nodiscard]] bool EditorFocused() const noexcept
    {
        DxUi::NativeTextInputState native;
        const auto selection = _app.Document().GetSelection();
        return _app.Host().GetFocusControl() == &_app.Document() && NativeFocusInside() && _app.Host().HasActiveNativeTextInputSession() &&
               _app.Host().TryReadNativeTextInputState(&_app.Document(), native) && native.text == _app.Document().GetText() &&
               native.caretIndex == selection.caret && native.selectionAnchorIndex.value_or(native.caretIndex) == selection.anchor && native.multiline &&
               ! native.masked && native.readOnly == _app.Document().IsReadOnly();
    }
    void Pump()
    {
        MSG message{};
        unsigned processed{};
        while (processed++ < 128 && PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE))
        {
            if (message.message == WM_QUIT)
            {
                Require(_shuttingDown, "The interactive window quit before the close case");
                break;
            }
            if (! _app.RouteShortcut(message) && ! _app.Host().DispatchKeyboardMessage(message))
            {
                TranslateMessage(&message);
                DispatchMessageW(&message);
            }
        }
        if (_app.IsClosing())
        {
            _app.FinishClose();
            return;
        }
        if (_app.Host().GetHwnd())
        {
            (void)_app.Host().RenderInitialFrameForShow();
            _app.ServiceImages();
            _app.FolderCompleted();
            _app.RecoveryCompleted();
            if (_app._files.Busy())
                _app.FileCompleted();
        }
    }
    template <class Predicate> void Await(Predicate&& complete, const char* message, DWORD timeout = 5000)
    {
        const auto deadline = GetTickCount64() + timeout;
        do
        {
            Pump();
            Require(_shuttingDown || ! _app.IsClosing(), "The owned application began closing before its close stage");
            if (complete())
                return;
            (void)MsgWaitForMultipleObjectsEx(0, nullptr, 10, QS_ALLINPUT, MWMO_INPUTAVAILABLE);
        } while (GetTickCount64() < deadline);
        Require(complete(), message);
    }
    void Send(std::span<INPUT> events)
    {
        Require(_leaseGuarded && OwnedForeground(), "Input refused because the owned test process does not hold foreground");
        const UINT count = static_cast<UINT>(events.size());
        const UINT sent  = SendInput(count, events.data(), sizeof(INPUT));
        _injectedEvents += sent;
        Require(sent == count, "Windows refused part of the owned input sequence");
    }
    static INPUT KeyEvent(WORD key, bool up = false) noexcept
    {
        INPUT input{};
        input.type       = INPUT_KEYBOARD;
        input.ki.wVk     = key;
        input.ki.dwFlags = up ? KEYEVENTF_KEYUP : 0;
        if (key == VK_LEFT || key == VK_RIGHT || key == VK_UP || key == VK_DOWN || key == VK_HOME || key == VK_END || key == VK_DELETE)
            input.ki.dwFlags |= KEYEVENTF_EXTENDEDKEY;
        return input;
    }
    void Key(WORD key, std::initializer_list<WORD> modifiers = {})
    {
        std::array<INPUT, 10> events{};
        std::size_t count{};
        Require(modifiers.size() <= 4, "The bounded chord has too many modifiers");
        for (const auto modifier : modifiers)
        {
            events[count++]          = KeyEvent(modifier);
            _attemptedKeys[modifier] = true;
        }
        _attemptedKeys[key] = true;
        events[count++]     = KeyEvent(key);
        events[count++]     = KeyEvent(key, true);
        for (auto modifier = modifiers.end(); modifier != modifiers.begin();)
            events[count++] = KeyEvent(*--modifier, true);
        Send(std::span(events).first(count));
    }
    void Type(std::wstring_view text)
    {
        for (const wchar_t character : text)
        {
            std::array<INPUT, 2> events{};
            for (auto& input : events)
            {
                input.type       = INPUT_KEYBOARD;
                input.ki.wScan   = character;
                input.ki.dwFlags = KEYEVENTF_UNICODE;
            }
            events[1].ki.dwFlags |= KEYEVENTF_KEYUP;
            Send(events);
        }
    }
    void ReleaseKeys() noexcept
    {
        std::array<INPUT, 256> events{};
        unsigned count{};
        for (unsigned key = 0; key < _attemptedKeys.size(); ++key)
            if (_attemptedKeys[key] && (GetAsyncKeyState(static_cast<int>(key)) & 0x8000))
                events[count++] = KeyEvent(static_cast<WORD>(key), true);
        // Cleanup releases only keys this child pressed, even if foreground was
        // lost. It never inserts text or presses a key into another application.
        if (count)
            (void)SendInput(count, events.data(), sizeof(INPUT));
    }
    template <class Test> void Case(std::string name, Test&& test)
    {
        _outcomes.push_back({std::move(name), false, {}});
        test();
        _outcomes.back().passed = true;
    }
    void Setup()
    {
        Require(! _options.headless && ! _options.designInteractive.empty() && DesignInteractiveLeaseOwnsParent(),
                "The probe requires its visible canonical DxUi desktop-lease parent");
        _leaseGuarded = true;
        for (const int key : {VK_CONTROL, VK_SHIFT, VK_MENU, VK_LWIN, VK_RWIN})
            Require((GetAsyncKeyState(key) & 0x8000) == 0, "The approved desktop hand-over still has a held modifier");
        const auto directory = std::filesystem::absolute(_options.dataDirectory) / L"DesignInteractiveFixture/Writing";
        std::filesystem::create_directories(directory / L"Drafts");
        Require(SUCCEEDED(WriteBytesAtomic(directory / L"Drafts/Chapter2.md", "# A next chapter\n")) &&
                    SUCCEEDED(WriteBytesAtomic(directory / L"Outline.md", "# An invented outline\n")),
                "Cannot seed the owned interaction fixture");
        _baseline       = L"# Ideas in progress\n\nA careful sentence and **strong words**.\n\n## Next steps\n\n"
                          L"Read the notes and make a plan. Keep useful notes nearby.\n\nInline $a_i^2$ stays exact.\n\nPlease recommnd this. Review missng now.\n";
        const auto path = directory / L"Ideas.md";
        FileStamp identity;
        Require(SUCCEEDED(SaveDocument(path, _baseline, false, nullptr, identity)), "Cannot stage the owned interaction document");
        _app.SetDocument(_baseline, path, false, identity);
        _app.SetView(EditorView::Compose);
        (void)_app.Host().PrimeForShow();
        ShowWindow(_app.Window(), SW_SHOWNORMAL);
        UpdateWindow(_app.Window());
        (void)SetForegroundWindow(_app.Window());
        _app.Host().SetFocusControl(&_app.Document(), true);
        Await([&] { return EditorFocused(); }, "Windows refused the foreground grant from the canonical lease");
    }
    void Execute()
    {
        Case("NativeEditor.KeyboardTextAndUndo",
             [&]
        {
            Key('2', {VK_CONTROL});
            Await([&] { return _app.Preferences().view == EditorView::Source && EditorFocused(); }, "Ctrl+2 did not route to Source");
            const auto at = _baseline.find(L"A careful");
            _app.Document().SetSelection({at, at});
            _app.Host().SetFocusControl(&_app.Document(), true);
            Type(L"x");
            Await([&] { return _app.Document().GetText() == _baseline.substr(0, at) + L"x" + _baseline.substr(at); },
                  "Real keyboard text did not reach the authoritative source");
            Key('Z', {VK_CONTROL});
            Await([&] { return _app.Document().GetText() == _baseline && ! _app.Dirty(); }, "Ctrl+Z did not undo the real keyboard edit");
            Key('1', {VK_CONTROL});
            Await([&] { return _app.Preferences().view == EditorView::Compose; }, "Ctrl+1 did not route back to Compose");
        });
        Case("Files.ShortcutFocusAndEscape",
             [&]
        {
            const auto at = _baseline.find(L"A careful");
            _app.Document().SetSelection({at, at + 5});
            _app.SelectionChanged();
            const auto selection = _app.Document().GetSelection();
            Key('E', {VK_CONTROL, VK_SHIFT});
            Await([&] { return _app._settings.showFiles && _app._folderSnapshot && _app.Host().GetFocusControl() == _app._filesTree && NativeFocusInside(); },
                  "Ctrl+Shift+E did not open and natively focus the Files tree");
            Key(VK_ESCAPE);
            Await([&] { return ! _app._settings.showFiles && EditorFocused(); }, "Escape did not close Files and restore native editor focus");
            Require(_app.Document().GetText() == _baseline && _app.Document().GetSelection() == selection,
                    "Files routing changed source or the preserved source selection");
        });
        Case("Find.TypedQueryTraversalAndEscape",
             [&]
        {
            Key('F', {VK_CONTROL});
            Await([&] { return _app._findBar->IsVisible() && _app.Host().GetFocusControl() == _app._findText && NativeFocusInside(); },
                  "Ctrl+F did not focus the real Find field");
            Key('A', {VK_CONTROL});
            Type(L"notes");
            Await([&] { return _app._findText->GetText() == L"notes" && _app._find.table.matches.size() == 2; },
                  "Native Find input did not update exact matches");
            Key(VK_F3);
            Await([&] { return _app.Document().GetSelection().Start() == _baseline.find(L"notes"); }, "F3 did not select the first source match");
            Key(VK_F3);
            Await([&] { return _app.Document().GetSelection().Start() == _baseline.rfind(L"notes"); }, "F3 did not advance to the next source match");
            Key(VK_F3, {VK_SHIFT});
            Await([&] { return _app.Document().GetSelection().Start() == _baseline.find(L"notes"); }, "Shift+F3 did not select the previous source match");
            const auto selection = _app.Document().GetSelection();
            Key(VK_ESCAPE);
            Await([&] { return ! _app._findBar->IsVisible() && EditorFocused(); }, "Escape did not restore editor focus from Find");
            Require(_app.Document().GetText() == _baseline && _app.Document().GetSelection() == selection,
                    "Find changed source or lost its selection on close");
        });
        Case("Settings.KeyboardDrawerAndEscape",
             [&]
        {
            Key(VK_OEM_COMMA, {VK_CONTROL});
            Await([&] { return _app._drawer->IsVisible() && NativeFocusInside(); }, "Ctrl+comma did not open Settings with native focus");
            const auto* first = _app.Host().GetFocusControl();
            Key(VK_TAB);
            Await([&] { return _app.Host().GetFocusControl() != first; }, "Tab did not navigate actual Settings controls");
            Key(VK_RETURN);
            Await([&] { return _app._settings.appearance == Appearance::Light; }, "Enter did not invoke the next real theme tile");
            Key(VK_ESCAPE);
            Await([&] { return ! _app._drawer->IsVisible() && EditorFocused(); }, "Escape did not restore native editor focus from Settings");
            Require(_app.Document().GetText() == _baseline && ! _app.Dirty(), "Live Settings changed document source/history");
        });
        Case("Focus.KeyboardToggleAndEscape",
             [&]
        {
            Key(VK_F11);
            Await([&] { return _app._settings.focusMode && _app._exitFocus->IsVisible(); }, "F11 did not enter Focus mode");
            Key(VK_ESCAPE);
            Await([&] { return ! _app._settings.focusMode && EditorFocused(); }, "Escape did not leave Focus mode with native editor routing");
            Require(_app.Document().GetText() == _baseline && ! _app.Dirty(), "Focus mode changed source/history");
        });
        Case("SelectionToolbar.AltF10TabEnterEscape",
             [&]
        {
            Key('2', {VK_CONTROL});
            Await([&] { return _app._settings.view == EditorView::Source; }, "Source preparation did not preserve real shortcut routing");
            const auto at = _baseline.find(L"A careful");
            _app.Document().SetSelection({at, at});
            _app.Host().SetFocusControl(&_app.Document(), true);
            for (unsigned index = 0; index < 5; ++index)
            {
                Key(VK_RIGHT, {VK_SHIFT});
                Await([&] { return _app.Document().GetSelection().End() == at + index + 1; }, "Shift+Right did not extend the source selection");
            }
            const auto selection = _app.Document().GetSelection();
            Key('1', {VK_CONTROL});
            Await([&] { return _app._settings.view == EditorView::Compose && _app.Document().GetSelection() == selection; },
                  "Compose lost the actual keyboard selection");
            Key(VK_F10, {VK_MENU});
            Await([&] { return _app._floating->IsVisible() && _app.Host().GetFocusControl() == _app._floatingActions[0] && NativeFocusInside(); },
                  "Alt+F10 did not focus selected-text tools");
            Key(VK_TAB);
            Await([&] { return _app.Host().GetFocusControl() == _app._floatingActions[1]; }, "Tab did not navigate the actual floating toolbar");
            Key(VK_RETURN);
            auto formatted = _baseline;
            formatted.replace(at, 5, L"**A car**");
            Await([&] { return _app.Document().GetText() == formatted && _app.Dirty() && EditorFocused(); },
                  "Enter did not invoke formatting on the retained source selection");
            Key('Z', {VK_CONTROL});
            Await([&] { return _app.Document().GetText() == _baseline && ! _app.Dirty(); }, "One undo did not restore the actual formatting transaction");
            Key(VK_F10, {VK_MENU});
            Await([&] { return _app._floating->IsVisible() && _app.Host().GetFocusControl() == _app._floatingActions[0] && NativeFocusInside(); },
                  "Selected tools could not reopen with first-action focus after undo");
            const auto retained = _app.Document().GetSelection();
            Key(VK_ESCAPE);
            Await([&] { return ! _app._floating->IsVisible() && EditorFocused(); }, "Escape did not close selected tools and restore native editor focus");
            Require(_app.Document().GetSelection() == retained && _app.Document().GetText() == _baseline,
                    "Toolbar Escape discarded the preserved source selection");
        });
        Case("Equation.F2InPlaceEditUndoAndExit",
             [&]
        {
            const auto caret = _baseline.find(L"a_i^2");
            _app.Document().SetSelection({caret, caret});
            _app.SelectionChanged();
            const auto retainedSource   = _app.Document().Snapshot();
            const auto retainedRevision = _app.Document().Revision();
            const bool retainedUndo = _app.Document().CanUndo(), retainedRedo = _app.Document().CanRedo();
            const auto awaitEquationFrame = [&]
            {
                Await([&] { return _app.Document().GetAcknowledgedSemanticDocument(_app.Host()) != nullptr && EditorFocused(); },
                      "The rendered equation and its native editing focus were not ready for F2");
            };
            awaitEquationFrame();
            Key(VK_F2);
            Await([&] { return _app.Document().GetSemanticSourceRegion().has_value() && ! _app.HasBlockDraft() && EditorFocused(); },
                  "F2 did not show the exact equation source in place with native editor focus");
            Key(VK_ESCAPE);
            Await([&] { return ! _app.Document().GetSemanticSourceRegion() && EditorFocused(); }, "Escape did not leave unedited in-place equation source");
            Require(_app.Document().GetText() == _baseline && ! _app.Dirty() && _app.Document().Snapshot().IsSameRevision(retainedSource) &&
                        _app.Document().Revision() == retainedRevision && _app.Document().CanUndo() == retainedUndo &&
                        _app.Document().CanRedo() == retainedRedo,
                    "Leaving unedited equation source mutated authoritative source, revision or undo/redo history");
            _app.Document().SetSelection({caret, caret});
            _app.SelectionChanged();
            // Leaving in-place source invalidates the acknowledged geometry.
            // Wait for DxUi to acknowledge the rendered equation again.
            awaitEquationFrame();
            Key(VK_F2);
            Await([&] { return _app.Document().GetSemanticSourceRegion().has_value() && EditorFocused(); }, "F2 could not reenter equation source");
            const auto digit = _baseline.find(L"2$", caret);
            _app.Document().SetSelection({digit, digit + 1});
            Type(L"3");
            auto edited = _baseline;
            edited.replace(digit, 1, L"3");
            Await([&] { return _app.Document().GetText() == edited && _app.Dirty(); }, "Native typing did not edit the in-place equation source");
            Key(VK_RETURN, {VK_CONTROL});
            Await([&] { return ! _app.Document().GetSemanticSourceRegion() && _app.Document().GetText() == edited && EditorFocused(); },
                  "Ctrl+Enter did not return to the rendered equation with the edit and native focus");
            Key('Z', {VK_CONTROL});
            Await([&] { return _app.Document().GetText() == _baseline && ! _app.Dirty(); }, "One undo did not restore the equation source");
        });
        Case("FileMenu.KeyboardOpenAndDismiss",
             [&]
        {
            const auto selection = _app.Document().GetSelection();
            _app.Host().SetFocusControl(_app._fileMenu, true);
            Key(VK_RETURN);
            Await(
                [&]
            {
                DWORD process{};
                const HWND capture = GetCapture();
                return capture && capture != _app.Window() && GetWindowThreadProcessId(capture, &process) && process == GetCurrentProcessId();
            },
                "Enter did not open the real app-owned File menu");
            Key(VK_ESCAPE);
            Await([&] { return GetCapture() == nullptr && EditorFocused(); }, "Escape did not dismiss the native File menu and restore native focus");
            Require(_app.Document().GetText() == _baseline && _app.Document().GetSelection() == selection, "Native menu dismissal changed source/selection");
        });
        Case("Spelling.F7ReviewKeyboardAndFocus",
             [&]
        {
            auto provider = std::make_shared<FakeSpellProvider>();
            provider->SetLanguageAvailability(L"en-US", ProviderAvailability::Ready);
            provider->AddKnownWords(L"en-US", {L"Ideas",  L"in",     L"progress", L"A",     L"careful", L"sentence", L"and",    L"strong", L"words",
                                               L"Next",   L"steps",  L"Read",     L"the",   L"notes",   L"make",     L"plan",   L"Keep",   L"useful",
                                               L"nearby", L"Inline", L"stays",    L"exact", L"Please",  L"this",     L"Review", L"now"});
            provider->SetSuggestions(L"en-US", L"recommnd", {L"recommend"});
            _app._spellService.SetProviderForTest(std::move(provider));
            _app._settings.spelling.languages = {L"en-US"};
            ++_app._spell.languageConfigVersion;
            const auto typo = _baseline.find(L"recommnd");
            _app.Document().SetSelection({typo, typo});
            _app.ScheduleSpellCheck(true);
            Await([&] { return _app.HasCurrentSpellResults(_app.Document()) && _app.Document().GetDecorations().size() == 2; },
                  "the two interactive fixture spelling decorations did not settle");

            const auto& review = _app._proofing;
            Key(VK_F7);
            Await(
                [&]
            {
                return review.pane->IsVisible() && NativeFocusInside() && _app.Host().GetFocusControl() == review.close &&
                       review.word->GetText() == L"recommnd" && review.suggestions->GetSelectedValue() == L"recommend";
            },
                "F7 did not focus Proofing with the expected spelling issue and suggestion");
            Key(VK_TAB);
            Await([&] { return NativeFocusInside() && _app.Host().GetFocusControl() == review.next; }, "Tab did not reach the enabled Next issue button");
            Key(VK_RETURN);
            Await([&] { return review.word->GetText() == L"missng"; }, "Enter on Next issue did not select the following typo");
            Key(VK_ESCAPE);
            Await([&] { return ! review.pane->IsVisible() && EditorFocused(); }, "Escape did not close Proofing and restore native editor focus");
            const auto nextTypo = _baseline.find(L"missng");
            Require(_app.Document().GetText() == _baseline && ! _app.Dirty() &&
                        _app.Document().GetSelection() == DxUi::RichText::Selection{nextTypo, nextTypo + 6},
                    "closing Proofing must keep the reviewed issue selected and the original source clean");
        });
        Case("Spelling.WindowsUiaAnnotation",
             [&]
        {
            Await([&] { return EditorFocused() && _app.Document().GetAcknowledgedSemanticDocument(_app.Host()) != nullptr; },
                  "the rendered document was not ready for the UI Automation client");
            std::promise<void> result;
            auto observation = result.get_future();
            std::jthread client([&]
            {
                try
                {
                    RequireUiaSpellingAnnotation();
                    result.set_value();
                }
                catch (const std::bad_alloc&)
                {
                    std::terminate();
                }
                catch (const std::exception&)
                {
                    result.set_exception(std::current_exception());
                }
            });
            Await([&] {
                return observation.wait_for(std::chrono::milliseconds(0)) == std::future_status::ready;
            }, "the Windows UI Automation client did not finish in time", 15000);
            observation.get();
        });
        Case("Spelling.NativeContextMenuAndFocus",
             [&]
        {
            const auto typo = _baseline.find(L"recommnd");
            _app.Document().SetSelection({typo, typo});
            Await([&] { return EditorFocused() && _app.Document().GetAcknowledgedSemanticDocument(_app.Host()) != nullptr; },
                  "the rendered document was not ready for its spelling context menu");
            const auto spellingMenuOpen = [&]
            {
                DWORD process{};
                const HWND capture = GetCapture();
                const auto& target = _app._spell.pendingMenu;
                return capture && capture != _app.Window() && GetWindowThreadProcessId(capture, &process) && process == GetCurrentProcessId() && target &&
                       target->issue.word == L"recommnd" && target->suggestions == std::vector<std::wstring>{L"recommend"};
            };
            Key(VK_F10, {VK_SHIFT});
            Await(spellingMenuOpen, "Shift+F10 did not open the native spelling menu with the expected suggestion");
            Key(VK_ESCAPE);
            Await([&] { return GetCapture() == nullptr && EditorFocused(); }, "Escape did not dismiss the keyboard spelling menu and restore focus");

            const auto rects = _app.Document().TryGetTextInputRangeRects(_app.Host(), typo, typo + 8);
            Require(rects && ! rects->empty(), "read the rendered spelling issue's screen position");
            const auto rect = rects->front();
            const D2D1_POINT_2F center{(rect.left + rect.right) * 0.5f, (rect.top + rect.bottom) * 0.5f};
            const auto hit = _app.Document().TryHitTestTextInputPoint(_app.Host(), center);
            Require(hit && hit.value() >= typo && hit.value() < typo + 8, "right-click target must hit the fixture typo");
            const auto point  = _app.Host().DipPointToScreenPoint(center);
            const HWND target = WindowFromPoint(point);
            Require(_leaseGuarded && OwnedForeground() && (target == _app.Window() || IsChild(_app.Window(), target)) && SetCursorPos(point.x, point.y),
                    "right-click target is outside the foreground window owned by the lease");
            std::array<INPUT, 2> click{};
            click[0].type = click[1].type = INPUT_MOUSE;
            click[0].mi.dwFlags           = MOUSEEVENTF_RIGHTDOWN;
            click[1].mi.dwFlags           = MOUSEEVENTF_RIGHTUP;
            Send(click);
            Await(spellingMenuOpen, "right-click did not open the native spelling menu on the issue");
            Key(VK_ESCAPE);
            Await([&] { return GetCapture() == nullptr && EditorFocused(); }, "Escape did not dismiss the pointer spelling menu and restore focus");
            Require(_app.Document().GetText() == _baseline && ! _app.Dirty(), "dismissing the native spelling menus changed the clean source");
        });
        Case("Diagram.ToolbarKeyboardAndFocus",
             [&]
        {
            const std::wstring source = L"# Diagram\n\n```mermaid\nflowchart LR\nA --> B\n```\n";
            _app.SetDocument(source);
            const auto body = source.find(L"flowchart");
            _app.Document().SetSelection({body, body});
            Await(
                [&]
            {
                const auto semantic = _app.Document().GetAcknowledgedSemanticDocument(_app.Host());
                return EditorFocused() && semantic &&
                       std::ranges::any_of(semantic->Elements(), [](const auto& element) { return element.role == DxUi::RichText::SemanticRole::Diagram; });
            },
                "the native diagram did not settle with editor focus");
            const auto selection = _app.Document().GetSelection();
            const auto style     = GetWindowLongPtrW(_app.Window(), GWL_STYLE);
            RECT frame{};
            Require(GetWindowRect(_app.Window(), &frame) != FALSE, "read the original window frame");
            const auto focused = [&](Application::DiagramAction action)
            {
                return _app._diagramToolbar->IsVisible() && NativeFocusInside() &&
                       _app.Host().GetFocusControl() == _app._diagramButtons[static_cast<std::size_t>(action)];
            };

            Key('D', {VK_CONTROL, VK_SHIFT});
            Await([&] { return focused(Application::DiagramAction::ZoomOut); }, "Ctrl+Shift+D did not focus the diagram toolbar");
            Key(VK_TAB, {VK_SHIFT});
            Await([&] { return focused(Application::DiagramAction::Copy); }, "Shift+Tab did not reach the Copy dropdown");
            Key(VK_RETURN);
            Await(
                [&]
            {
                DWORD process{};
                const HWND capture = GetCapture();
                return capture && capture != _app.Window() && GetWindowThreadProcessId(capture, &process) && process == GetCurrentProcessId();
            },
                "Enter did not open the app-owned native Copy menu");
            Key(VK_ESCAPE);
            Await([&] { return GetCapture() == nullptr && focused(Application::DiagramAction::Copy); },
                  "Escape did not dismiss Copy and restore toolbar focus");
            Key(VK_TAB);
            Key(VK_TAB);
            Await([&] { return focused(Application::DiagramAction::ZoomIn); }, "Tab did not reach Zoom in");
            Key(VK_RETURN);
            Await([&] { return _app.DiagramTransformForTest().has_value(); }, "Zoom did not present the inline diagram");
            const auto before   = _app.DiagramTransformForTest().value();
            const auto document = _app.Document().GetAcknowledgedSemanticDocument(_app.Host());
            Require(document != nullptr, "read the interactive diagram publication");
            const auto item = std::ranges::find(document->Elements(), DxUi::RichText::SemanticRole::Diagram, &DxUi::RichText::SemanticElement::role);
            Require(item != document->Elements().end(), "find the interactive diagram element");
            const auto clip = _app.Document().GetSemanticElementBounds(_app.Host(), static_cast<std::size_t>(item - document->Elements().begin()));
            Require(clip.has_value(), "read the visible diagram before native panning");
            const auto bounds = clip.value();
            const D2D1_POINT_2F center{(bounds.left + bounds.right) / 2.0f, (bounds.top + bounds.bottom) / 2.0f};
            const auto move = [&](D2D1_POINT_2F position)
            {
                const auto point  = _app.Host().DipPointToScreenPoint(position);
                const auto target = WindowFromPoint(point);
                Require(_leaseGuarded && OwnedForeground() && (target == _app.Window() || IsChild(_app.Window(), target)) && SetCursorPos(point.x, point.y),
                        "pan target must stay in the lease-owned foreground window");
            };
            Require((GetAsyncKeyState(VK_LBUTTON) & 0x8000) == 0, "the native pan begins with the mouse released");
            move(center);
            INPUT press{.type = INPUT_MOUSE}, release{.type = INPUT_MOUSE};
            press.mi.dwFlags   = MOUSEEVENTF_LEFTDOWN;
            release.mi.dwFlags = MOUSEEVENTF_LEFTUP;
            auto lift          = wil::scope_exit([&]() noexcept
            {
                if (GetAsyncKeyState(VK_LBUTTON) & 0x8000)
                    (void)SendInput(1u, &release, sizeof(INPUT));
            });
            Send(std::span(&press, 1u));
            Await([&] { return _app.DiagramHasCapture() && GetCapture() == _app.Window(); }, "the diagram did not take native drag capture");
            move({center.x + 12.0f, center.y});
            Await(
                [&]
            {
                const auto camera = _app.DiagramTransformForTest();
                return camera && camera->_31 > before._31 + 1.0f && camera->_11 == before._11;
            },
                "physical mouse movement did not pan at the same zoom");
            Send(std::span(&release, 1u));
            Await([&] { return ! _app.DiagramHasCapture() && GetCapture() == nullptr; }, "mouse release did not end diagram capture");
            lift.release();
            Key('D', {VK_CONTROL, VK_SHIFT});
            Await([&] { return focused(Application::DiagramAction::ZoomOut); }, "the toolbar did not regain keyboard focus after panning");
            Key(VK_TAB);
            Key(VK_TAB);
            Key(VK_TAB);
            Await([&] { return focused(Application::DiagramAction::FullScreen); }, "Tab did not reach Full screen");
            Key(VK_RETURN);
            Await([&] { return _app._diagramFullscreen && focused(Application::DiagramAction::FullScreen); },
                  "Enter did not expand the diagram while retaining toolbar focus");
            Key(VK_ESCAPE);
            Await([&] { return ! _app._diagramFullscreen && EditorFocused(); }, "Escape did not restore the editor from full-screen diagram mode");
            Require(! _app._diagramToolbar->IsVisible(), "the diagram toolbar reopened beneath the stationary pointer after Escape");
            RECT restored{};
            Require(GetWindowRect(_app.Window(), &restored) && EqualRect(&frame, &restored) && GetWindowLongPtrW(_app.Window(), GWL_STYLE) == style &&
                        _app.Document().GetText() == source && _app.Document().GetSelection() == selection && ! _app.Document().CanUndo() && ! _app.Dirty(),
                    "exiting the viewer must restore the window frame and preserve source, selection and history");
        });
        Case("Window.AltF4AsyncClose",
             [&]
        {
            Require(! _app.Dirty() && EditorFocused(), "Close setup must preserve the clean owned document");
            _shuttingDown = true;
            Key(VK_F4, {VK_MENU});
            Await([&] { return _app.Window() == nullptr; }, "Alt+F4 did not complete asynchronous app-owned shutdown", 10000);
            Require(_app.IsClosing() && _app.Host().GetHwnd() == nullptr && ! _app._folderFiles.TakeResult(),
                    "Shutdown retained a live UI binding or directory publication");
        });
    }
    int WriteResult()
    {
        const bool passed = ! _outcomes.empty() && std::ranges::all_of(_outcomes, [](const auto& outcome) { return outcome.passed; });
        std::string json  = std::format("{{\n  \"schemaVersion\": 1,\n  \"probe\": \"design-interaction\",\n  \"leaseGuarded\": {},\n"
                                        "  \"realKeyboardInput\": {},\n  \"injectedEvents\": {},\n  \"clipboardTouched\": false,\n"
                                        "  \"physicalImeOrAtQualified\": false,\n  \"tests\": [\n",
                                        _leaseGuarded ? "true" : "false",
                                        _injectedEvents ? "true" : "false",
                                        _injectedEvents);
        for (std::size_t index = 0; index < _outcomes.size(); ++index)
        {
            const auto& outcome = _outcomes[index];
            json += std::format("    {{\"name\": {}, \"passed\": {}, \"error\": {}}}{}\n",
                                JsonString(outcome.name),
                                outcome.passed ? "true" : "false",
                                JsonString(outcome.error),
                                index + 1 == _outcomes.size() ? "" : ",");
        }
        json += std::format("  ],\n  \"passed\": {},\n  \"restoration\": \"Verified separately by the canonical parent desktop lease\"\n}}\n",
                            passed ? "true" : "false");
        return SUCCEEDED(WriteBytesAtomic(_options.designInteractive, json)) ? passed ? 0 : 1 : 3;
    }

public:
    DesignInteractiveProbe(Application& application, const LaunchOptions& launch) : _app(application), _options(launch)
    {
    }
    int Run()
    {
        const auto release = wil::scope_exit([&] { ReleaseKeys(); });
        try
        {
            Setup();
            Execute();
        }
        catch (const std::bad_alloc&)
        {
            std::terminate(); // Application-test boundary: allocation failure is fatal.
        }
        catch (const std::exception& error)
        {
            // Harness boundary: retain the exact failed stage, stop all further
            // input and retire only this child's app before the parent restores.
            if (_outcomes.empty() || _outcomes.back().passed)
                _outcomes.push_back({"Lease.Setup", false, error.what()});
            else
                _outcomes.back().error = error.what();
            if (! _app.IsClosing() && _app.Host().GetRoot())
            {
                const auto text = _app.Document().GetText();
                std::string units;
                for (const wchar_t unit : text)
                    units += std::format("{:04x} ", static_cast<unsigned>(unit));
                const auto selection = _app.Document().GetSelection();
                _outcomes.back().error += std::format(
                    "; sourceUtf16=[{}]; selection={}/{}; dirty={}; editorFocused={}", units, selection.anchor, selection.caret, _app.Dirty(), EditorFocused());
            }
            OutputDebugStringW(L"RedTilde design interaction failed; see the retained probe JSON.\n");
            ReleaseKeys();
            if (_leaseGuarded && _app.Window())
            {
                _shuttingDown = true;
                try
                {
                    if (! _app.IsClosing())
                        _app.BeginClose();
                    Await([&] { return _app.Window() == nullptr; }, "Failure cleanup did not retire its owned HWND", 10000);
                }
                catch (const std::bad_alloc&)
                {
                    std::terminate(); // Cleanup must retain fatal allocation behavior.
                }
                catch (const std::exception& cleanup)
                {
                    // Keep the original failure and its cleanup outcome; the
                    // canonical parent job/watchdog still owns final retirement.
                    _outcomes.back().error += std::string("; cleanup: ") + cleanup.what();
                }
            }
        }
        return WriteResult();
    }
};
#pragma warning(pop)

int RunDesignInteractiveProbe(Application& app, const LaunchOptions& options)
{
    DesignInteractiveProbe probe(app, options);
    return probe.Run();
}
} // namespace RedTilde
