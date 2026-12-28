#include "Application.Tests.SplitEditing.h"
#include "Application.Tests.DiagramClipboard.h"
#include "Common/Resources.h"
#include "Common/Settings.h"
#include "Common/Storage.h"
#include "RedTilde/Application.h"
#include "RedTilde/KeyboardState.h"
#include "Support/Support.Tests.Foreground.h"
#include "res/Resource.h"
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <format>
#include <stdexcept>
#include <string>
#include <string_view>

namespace RedTilde
{
namespace
{
void Require(bool condition, std::string_view message)
{
    if (! condition)
        throw std::runtime_error(std::string(message));
}
void Success(HRESULT result, std::string_view message)
{
    Require(SUCCEEDED(result), message);
}
std::wstring LongMarkdownSections(unsigned count)
{
    std::wstring doc = L"# Split Document\n\n";
    for (unsigned i = 1; i <= count; ++i)
        doc += std::format(L"## Section {}\n\nParagraph {} keeps writing calm, readable, and consistent across long multi-section drafts.\n\n", i, i);
    return doc;
}
} // namespace

class SplitEditingProbe final
{
    static LaunchOptions Options(const std::filesystem::path& root, std::wstring_view name, bool watchSettings = false)
    {
        LaunchOptions options;
        options.headless             = true;
        options.dataDirectory        = root / name;
        options.scenario             = L"compose-light";
        options.watchSettingsForTest = watchSettings;
        return options;
    }

    static void Resize(Application& app, unsigned width, unsigned height, UINT requestedDpi = 0u)
    {
        RECT rect{};
        Require(GetWindowRect(app.Window(), &rect) != FALSE, "read hidden split test frame");
        const UINT dpi = requestedDpi ? requestedDpi : GetDpiForWindow(app.Window());
        rect.right     = rect.left + MulDiv(static_cast<int>(width), static_cast<int>(dpi), 96);
        rect.bottom    = rect.top + MulDiv(static_cast<int>(height), static_cast<int>(dpi), 96);
        if (requestedDpi)
            (void)SendMessageW(app.Window(), WM_DPICHANGED, MAKEWPARAM(dpi, dpi), reinterpret_cast<LPARAM>(&rect));
        Require(SetWindowPos(app.Window(),
                             nullptr,
                             rect.left,
                             rect.top,
                             rect.right - rect.left,
                             rect.bottom - rect.top,
                             SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOSENDCHANGING) != FALSE,
                "size hidden split test window");
        app.Layout();
        app.Prepare(128);
        Require(! requestedDpi || app.Host().GetDpi() == static_cast<float>(dpi), "the hidden editor uses the requested logical DPI");
    }

    static void PressF6(Application& app)
    {
        KeyboardState::ScopedSynthetic synthetic;
        constexpr std::array<BYTE, 256> cleanKeys{};
        KeyboardState::Write(cleanKeys);
        MSG msg{};
        msg.hwnd    = app.Window();
        msg.message = WM_KEYDOWN;
        msg.wParam  = VK_F6;
        Require(app.RouteShortcut(msg), "F6 shortcut routes Command::SwitchSplitPane");
    }

    static void ScientificPaperHeader(const std::filesystem::path& directory)
    {
        using namespace DxUi::RichText;
        Testing::ForegroundOwnershipObserver foreground;
        Application app(Options(directory.parent_path(), directory.filename().native()));
        Success(app.Initialize(), "initialize hidden scientific manuscript");
        Resize(app, 1400, 900);
        std::wstring source     = L"---\r\ntitle: \"Sampling intervals\"\r\nauthor:\r\n  - name: \"Mira Vale\"\r\npaper: {columns: 2}\r\n"
                                  L"fonts: {body: Consolas}\r\n---\r\n\r\n## Abstract\r\n\r\nThe *formatted* abstract retains **all** its markup.\r\n\r\n"
                                  L"## Introduction\r\n\r\n";
        const auto introduction = source.find(L"## Introduction");
        for (unsigned index = 0u; index < 130u; ++index)
            source += L"Reconstruction error was measured on the original sampling grid before and after the adjustment.\r\n\r\n";
        Require(app.SetDocument(source), "open the authored paper and body");
        app.SetView(EditorView::Compose);
        app.Prepare(256);
        auto& rich           = app.Document();
        const auto published = rich.GetAcknowledgedSemanticDocument(app.Host());
        Require(published && rich.GetText() == source, "scientific metadata keeps the same authoritative Markdown source");
        const auto paper   = rich.GetAppearance().paper;
        const auto metrics = rich.TryGetPreparedPaperPages(app.Host());
        Require(paper && paper->columns == 2u && paper->wideUntil == introduction && metrics && metrics->count > 1u &&
                    rich.GetAppearance().bodyFontFamily == L"Consolas",
                "the YAML header controls the acknowledged native columns, body font and full-width abstract");
        Require(published->Map().Display().find(L"Sampling intervals\nMira Vale\n") != std::wstring_view::npos &&
                    published->Map().Display().find(L"The formatted abstract retains all its markup.") != std::wstring_view::npos,
                "native rich text displays authored header fields and a separately formatted body abstract");
        app.SetView(EditorView::Split);
        app.Prepare(256);
        const auto split = rich.TryGetPreparedPaperPages(app.Host());
        Require(split && split->count == metrics->count && app.SourceMirror().GetText() == source,
                "Split fits the same physical pages and keeps the original Markdown on its source side");
        const auto verifyLink = [&](Editor& driver, Editor& follower)
        {
            const auto info = driver.GetScrollInfo();
            Require(info && driver.SetScrollOffsetDip((info->contentHeightDip - info->viewportHeightDip) * .41f),
                    "move the driving manuscript pane into the middle of the paper");
            app.Prepare(256);
            const auto anchor = driver.TryGetScrollAnchor(app.Host());
            const auto range  = follower.GetVisibleSourceRange(app.Host());
            Require(anchor && range && range->first <= anchor->source && anchor->source <= range->second,
                    "the linked pane reveals the current source line across paper and source projections");
        };
        verifyLink(rich, *app._mirror);
        Require(rich.SetScrollOffsetDip(0.f), "return both linked panes to the initial page");
        verifyLink(*app._mirror, rich);
        app.SetView(EditorView::Source);
        const auto columns = source.find(L"columns: 2") + std::wstring_view(L"columns: ").size();
        rich.SetSelection({columns, columns + 1u});
        Require(rich.ReplaceSelection(L"1"), "update the column setting through the ordinary source editor");
        app.SetView(EditorView::Compose);
        app.Prepare(256);
        Require(rich.GetAppearance().paper && rich.GetAppearance().paper->columns == 1u && rich.TryGetPreparedPaperPages(app.Host()),
                "switching back to Compose shows the edited header's one-column geometry");
        app.Execute(Command::Undo);
        app.Prepare(256);
        Require(rich.GetText() == source && rich.GetAppearance().paper && rich.GetAppearance().paper->columns == 2u,
                "Undo restores both the two-column layout and the exact source");
        Require(foreground.NeverAcquiredForeground(), "paper layout coverage stays on the hidden application surface");
    }

    static void ScientificPaperReferences(const std::filesystem::path& directory)
    {
        using namespace DxUi::RichText;
        Testing::ForegroundOwnershipObserver foreground;
        Application app(Options(directory.parent_path(), directory.filename().native()));
        Success(app.Initialize(), "initialize hidden scientific references fixture");
        Resize(app, 1400, 900);
        std::filesystem::create_directories(directory);
        const auto publication = directory / L"manuscript.md";
        const std::string bib  = "@article{tile_key, author={Vale, Mira and Rhee, Sun}, title={Measured Results}, year={2026}, journal={Signals}}";
        FileStamp saved;
        Success(WriteNewBytesDurable(directory / L"references.bib", bib, saved, 4096u), "write a locally owned BibTeX file");
        const std::string svg =
            R"svg(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 96 40"><path fill="none" stroke="#15487f" d="M2 32 L46 4 L94 32"/></svg>)svg";
        Success(WriteNewBytesDurable(directory / L"trace.svg", svg, saved, 4096u), "write a locally owned vector figure");
        const std::wstring source =
            L"---\ntitle: Measurements\nauthor:\n  - name: Mira Vale\n    affiliations: [Signal Lab]\n    email: mira@example.test\n"
            L"  - name: Sun Rhee\n    affiliations: [Signal Lab, Methods Group]\npaper: {columns: 2}\nbibliography: references.bib\ncsl: apa\n---\n\n"
            L"## Abstract\n\nThe **first** result.\n\n## Results\n\nAs @tile_key describe, see \\ref:{fig:trace} [@tile_key].[^1]\n\n"
            L"![Measured trace \\label{fig:trace}](<trace.svg>)\n\n"
            L"> [!NOTE]\n> Repeat the measurement.\n\n> [!INFO]\n> The grid is public.\n\n"
            L"> [!WARNING]\n> Read the axis.\n\n> [!STOP]\n> Stop the current run.\n\n"
            L"## Discussion\n\nA prose section after the note.\n\n[^1]: The sample contains 342 measurements.\n";
        const auto settle = [&]
        {
            std::shared_ptr<const SemanticDocument> result;
            const auto deadline = GetTickCount64() + 10000u;
            do
            {
                app.Prepare(256);
                static_cast<void>(app.ReconcilePostPreparePlacement());
                result            = app.Document().GetAcknowledgedSemanticDocument(app.Host());
                const auto images = app.Document().GetImageResourceStatistics();
                if (result && ! app._paperBibliography.Pending() && ! images.pendingSources && ! app._images.HasActiveOrResults() &&
                    ! app.Host().HasPendingContentPreparation())
                    return result;
                MSG message{};
                if (PeekMessageW(&message, app.Window(), 0, 0, PM_REMOVE))
                    DispatchMessageW(&message);
                else
                    (void)MsgWaitForMultipleObjectsEx(0u, nullptr, 10u, QS_POSTMESSAGE, 0u);
            } while (GetTickCount64() < deadline);
            throw std::runtime_error("scientific bibliography and vector preparation timed out");
        };
        Require(app.SetDocument(source, publication), "open scientific Markdown with local assets");
        app.SetView(EditorView::Compose);
        auto document      = settle();
        const auto display = document->Map().Display();
        Require(app.Document().GetText() == source && display.find(L"Mira Vale\u00b9*, Sun Rhee\u00b9,\u00b2") != display.npos &&
                    display.find(L"\u00b9 Signal Lab") < display.find(L"mira@example.test"),
                "compose displays a compact byline and deduplicated affiliation and correspondence lines");
        Require(display.find(L"Vale & Rhee (2026)") != display.npos && display.find(L"(Vale & Rhee, 2026)") != display.npos &&
                    display.find(L"Measured Results.") != display.npos && display.find(L"Figure 1. Measured trace") != display.npos &&
                    display.find(L"see Figure 1") != display.npos,
                "native display resolves both citation forms, a generated References entry and the linked figure");
        Require(display.find(L"The sample contains 342 measurements.") < display.find(L"Discussion") && display.find(L"\u25cb Note") != display.npos &&
                    display.find(L"\u24d8 Information") != display.npos && display.find(L"! Warning") != display.npos &&
                    display.find(L"\u2298 Stop") != display.npos,
                "footnotes sit before the next section and the four callouts own distinct labels");
        Require(app.Document().GetImageResourceStatistics().readySources == 1u, "the native SVG figure reached a ready image slot");
        const auto verifyPanelColors = [&](Command theme, std::wstring_view image, std::string_view name)
        {
            app.Execute(theme);
            static_cast<void>(settle());
            Require(app.Capture(directory / image), "capture the actual typeset manuscript on the hidden native host");
            DxUi::WindowHostBitmapCapture capture;
            Require(app.Host().DebugCaptureBitmap(capture, true), "read the themed manuscript pixels");
            // Both cards have a large, flat fill. Count hue over the whole captured page so
            // the check also works when pagination, zoom or DPI moves a card.
            std::size_t green{}, blue{};
            std::array<std::uint64_t, 3> greenTotal{};
            for (std::size_t pixel = 0u; pixel + 3u < capture.bgraPixels.size(); pixel += 4u)
            {
                const int b = capture.bgraPixels[pixel];
                const int g = capture.bgraPixels[pixel + 1u];
                const int r = capture.bgraPixels[pixel + 2u];
                if (g > r + 6 && g > b + 6)
                {
                    ++green;
                    greenTotal[0] += static_cast<unsigned>(r);
                    greenTotal[1] += static_cast<unsigned>(g);
                    greenTotal[2] += static_cast<unsigned>(b);
                }
                if (b > r + 6 && b > g + 6)
                    ++blue;
            }
            Require(green >= 1024u && blue >= 1024u,
                    std::format("{} Information and Note fills should cover whole cards ({} green pixels and {} blue)", name, green, blue));
            return std::array{greenTotal[0] / green, greenTotal[1] / green, greenTotal[2] / green};
        };
        if (! app.Host().GetTheme().highContrast)
        {
            const auto light     = verifyPanelColors(Command::ThemeLight, L"manuscript-light.png", "Light");
            const auto paperFill = verifyPanelColors(Command::ThemePaper, L"manuscript-paper.png", "Paper");
            const auto dark      = verifyPanelColors(Command::ThemeDark, L"manuscript-typesetting.png", "Dark");
            Require(dark[1] < light[1] && paperFill != light, "the green fill follows the dark and paper surfaces");
        }
        else
            Require(app.Capture(directory / L"manuscript-typesetting.png"), "capture the manuscript with high-contrast system colors");
        auto paper = app.Document().GetAppearance().paper;
        Require(paper && paper->columns == 2u && paper->justifyText && paper->pageNumbers && ! paper->titleUnderline,
                "the default manuscript enables page numbers and justified text with no title underline");
        app.Execute(Command::UnderlinePaperTitle);
        Require(app.Document().GetAppearance().paper->titleUnderline && app.Document().GetText() == source && ! app.Document().CanUndo(),
                "the global setting reflows the title without changing Markdown or history");

        auto numeric = source;
        numeric.replace(numeric.find(L"columns: 2"), 10u, L"columns: 2, page-numbers: false, justify: false");
        numeric.replace(numeric.find(L"csl: apa"), 8u, L"csl: ieee");
        Require(app.SetDocument(numeric, publication), "open a revision with explicitly overridden paper options");
        document = settle();
        paper    = app.Document().GetAppearance().paper;
        Require(paper && ! paper->justifyText && ! paper->pageNumbers && paper->titleUnderline &&
                    document->Map().Display().find(L"As [1] describe, see Figure 1 [1].") != display.npos,
                "IEEE reuses a citation number and document-level overrides do not change the global setting");
        numeric.replace(numeric.find(L"csl: ieee"), 9u, L"csl: vancouver");
        Require(app.SetDocument(numeric, publication), "request Vancouver formatting for the same source");
        document = settle();
        Require(document->Map().Display().find(L"As (1) describe, see Figure 1 (1).") != display.npos, "Vancouver issues parenthesized numeric references");
        numeric.replace(numeric.find(L"csl: vancouver"), 14u, L"csl: none");
        Require(app.SetDocument(numeric, publication), "turn citation resolution off in the YAML");
        document = settle();
        Require(document->Map().Display().find(L"As @tile_key describe, see Figure 1 [@tile_key].") != display.npos,
                "the none preset keeps citation syntax visible and still resolves the figure");
        Require(foreground.NeverAcquiredForeground(), "manuscript asset preparation stays hidden");
    }

    static void HeadingBackspace(const std::filesystem::path& directory, EditorView view)
    {
        using namespace DxUi::RichText;
        Testing::ForegroundOwnershipObserver foreground;
        KeyboardState::ScopedSynthetic keyboard;
        constexpr std::array<BYTE, 256> cleanKeys{};
        KeyboardState::Write(cleanKeys);
        Application app(Options(directory.parent_path(), directory.filename().native()));
        Success(app.Initialize(), "initialize the hidden heading document");
        Resize(app, 1440, 900);
        const std::wstring source = L"Before\r\n\r\n# Title\r\n\r\nAfter\r\n";
        Require(app.SetDocument(source), "seed a title between two paragraphs");
        app.SetView(view);
        app.Prepare(256);
        auto& editor = app.Document();
        app.Host().SetFocusControl(&editor, false);
        const auto semantic = editor.GetAcknowledgedSemanticDocument(app.Host());
        Require(semantic && std::ranges::count(semantic->Elements(), SemanticRole::Heading, &SemanticElement::role) == 1,
                "the active editor presents a native heading before editing");
        const auto title = source.find(L"Title");
        editor.SetSelection({title + 1u, title + 1u});
        const auto backspace = [&]
        {
            SendMessageW(app.Window(), WM_KEYDOWN, VK_BACK, 0);
            SendMessageW(app.Window(), WM_KEYUP, VK_BACK, 0);
        };
        backspace();
        const std::wstring afterGrapheme = L"Before\r\n\r\n# itle\r\n\r\nAfter\r\n";
        Require(editor.GetText() == afterGrapheme && editor.GetSelection() == Selection{title, title},
                "the first Backspace removes the first visible grapheme");
        Require(! editor.GetAcknowledgedSemanticDocument(app.Host()), "the next key arrives while the edited heading is still preparing");
        backspace();
        const std::wstring demoted = L"Before\r\n\r\nitle\r\n\r\nAfter\r\n";
        Require(editor.GetText() == demoted && editor.GetSelection() == Selection{title - 2u, title - 2u},
                std::format("the next Backspace removes the heading marker at its visible start (actual '{}', caret {})",
                            EncodeUtf8(editor.GetText()),
                            editor.GetSelection().caret));
        app.Prepare(256);
        const auto paragraph = editor.GetAcknowledgedSemanticDocument(app.Host());
        Require(paragraph && std::ranges::none_of(paragraph->Elements(), [](const auto& element) { return element.role == SemanticRole::Heading; }),
                "fresh Compose geometry presents the demoted heading as a paragraph");
        if (view == EditorView::Split)
            Require(app.SourceMirror().GetText() == demoted && app.ActiveSplitPane() == SplitActivePane::Compose,
                    "Split mirrors the demoted source and preserves Compose input ownership");
        app.Execute(Command::Undo);
        Require(editor.GetText() == afterGrapheme && editor.GetSelection() == Selection{title, title}, "one Undo restores the heading marker and caret");
        app.Execute(Command::Undo);
        Require(editor.GetText() == source && ! editor.CanUndo() && ! app.Dirty(), "the prior character deletion is a separate undoable edit");

        Require(app.SetDocument(L"# X\r\n\r\nBody\r\n"), "seed a final grapheme in the title");
        app.Prepare(256);
        app.Host().SetFocusControl(&editor, false);
        editor.SetSelection({3u, 3u});
        backspace();
        app.Prepare(256);
        const auto erasedHeading = editor.GetAcknowledgedSemanticDocument(app.Host());
        Require(editor.GetText() == L"\r\n\r\nBody\r\n" && editor.GetSelection() == Selection{0u, 0u} && erasedHeading &&
                    erasedHeading->Map().Display().find(L'#') == std::wstring_view::npos,
                "deleting the last title grapheme removes the title markers and leaves an editable line");
        app.Execute(Command::Undo);
        Require(editor.GetText() == L"# X\r\n\r\nBody\r\n" && editor.GetSelection() == Selection{3u, 3u}, "Undo restores the last title grapheme and caret");

        const std::wstring abstract = L"## **Abstract** ##\r\n\r\nA *formatted* paragraph with $x^2$.\r\n";
        const auto first = abstract.find(L"Abstract"), last = first + std::wstring_view(L"Abstract").size();
        const auto key = [&](UINT pressed)
        {
            SendMessageW(app.Window(), WM_KEYDOWN, pressed, 0);
            SendMessageW(app.Window(), WM_KEYUP, pressed, 0);
        };
        for (const bool backwards : {false, true})
        {
            Require(app.SetDocument(abstract), "seed a formatted abstract heading");
            app.Prepare(256);
            app.Host().SetFocusControl(&editor, false);
            editor.SetSelection({first, first});
            key(backwards ? VK_END : VK_HOME);
            auto shift      = cleanKeys;
            shift[VK_SHIFT] = 0x80u;
            KeyboardState::Write(shift);
            SendMessageW(app.Window(), WM_KEYDOWN, VK_SHIFT, 0);
            key(backwards ? VK_HOME : VK_END);
            KeyboardState::Write(cleanKeys);
            SendMessageW(app.Window(), WM_KEYUP, VK_SHIFT, 0);
            const auto selected = editor.GetSelection();
            Require(selected.Start() <= first && selected.End() >= last && (selected.anchor > selected.caret) == backwards,
                    "Shift+Home and Shift+End extend to the visible heading edge in either direction");
            key(backwards ? VK_BACK : VK_DELETE);
            app.Prepare(256);
            constexpr std::wstring_view remainder = L"\r\n\r\nA *formatted* paragraph with $x^2$.\r\n";
            const auto erased                     = editor.GetAcknowledgedSemanticDocument(app.Host());
            Require(editor.GetText() == remainder && editor.GetSelection() == Selection{0u, 0u} && erased &&
                        erased->Map().Display().find(L'#') == std::wstring_view::npos,
                    "native erase removes only the heading and its hidden syntax");
            if (view == EditorView::Split)
                Require(app.SourceMirror().GetText() == remainder && app.ActiveSplitPane() == SplitActivePane::Compose,
                        "the source side mirrors the edit while Compose retains keyboard navigation");
            app.Execute(Command::Undo);
            Require(editor.GetText() == abstract && editor.GetSelection() == selected, "Undo preserves the exact directed selection and formatted Markdown");
        }

        Require(app.SetDocument(source), "seed a title followed by prose");
        app.Prepare(256);
        app.Host().SetFocusControl(&editor, false);
        const auto end = title + 5u;
        editor.SetSelection({end, end});
        SendMessageW(app.Window(), WM_KEYDOWN, VK_RETURN, 0);
        SendMessageW(app.Window(), WM_CHAR, L'\r', 0);
        SendMessageW(app.Window(), WM_KEYUP, VK_RETURN, 0);
        const auto separated = L"Before\r\n\r\n# Title\r\n\r\n\r\nAfter\r\n";
        Require(editor.GetText() == separated && editor.GetSelection() == Selection{end + 2u, end + 2u},
                "Enter after a title starts a fresh line with the original CRLF convention");
        app.Prepare(256);
        if (view == EditorView::Split)
            Require(app.SourceMirror().GetText() == separated && app.ActiveSplitPane() == SplitActivePane::Compose, "Split mirrors the new line in Compose");
        app.Execute(Command::Undo);
        Require(editor.GetText() == source && editor.GetSelection() == Selection{end, end} && ! editor.CanUndo(),
                "one Undo rejoins the title boundary and restores the original caret");
        Require(foreground.NeverAcquiredForeground(), "the hidden heading replay preserves desktop foreground");
    }

    static void ComposeStyleAndTablePickers(const std::filesystem::path& directory)
    {
        using namespace DxUi::RichText;
        Testing::ForegroundOwnershipObserver foreground;
        KeyboardState::ScopedSynthetic keyboard;
        constexpr std::array<BYTE, 256> cleanKeys{};
        KeyboardState::Write(cleanKeys);
        Application app(Options(directory.parent_path(), directory.filename().native()));
        Success(app.Initialize(), "initialize hidden Compose pickers");
        Resize(app, 1440, 900);
        const std::wstring source = L"# Title\r\n\r\nBody\r\n";
        const auto key            = [&](WPARAM value)
        {
            SendMessageW(app.Window(), WM_KEYDOWN, value, 0);
            SendMessageW(app.Window(), WM_KEYUP, value, 0);
        };
        for (const auto view : {EditorView::Compose, EditorView::Split})
        {
            Require(app.SetDocument(source), "seed the heading picker");
            app.SetView(view);
            app.Prepare(256);
            auto& editor = app.Document();
            editor.SetSelection({2u, 2u});
            app.SelectionChanged();
            Require(app._tools[2u]->GetText() == Resource(IDS_H1), "the format control names the heading under the caret");
            app.Execute(Command::Heading);
            Require(app._composePopupSession && app._composePopup->IsVisible() && app.Host().GetFocusControl() == app._composeStyleChoices[1u] &&
                        editor.GetText() == source,
                    "the visible gallery focuses the current heading and preserves source");
            if (view == EditorView::Compose)
                Require(app.Capture(directory / L"style-gallery.png"), "capture the actual Compose style gallery");
            key(VK_DOWN);
            key(VK_ESCAPE);
            Require(! app._composePopupSession && app.Host().GetFocusControl() == &editor && editor.GetText() == source && ! editor.CanUndo(),
                    "cancelling the gallery returns focus and preserves history");
            app.Execute(Command::Heading);
            key(VK_DOWN);
            key(VK_RETURN);
            Require(! app._composePopupSession && app.Host().GetFocusControl() == &editor && editor.GetText() == L"## Title\r\n\r\nBody\r\n",
                    "keyboard activation applies one heading style without inserting an extra character");
            app.Execute(Command::Undo);
            Require(editor.GetText() == source && ! editor.CanUndo(), "Undo restores the exact original heading");

            app.Prepare(256);
            const auto bounds = app.Host().GetClientBoundsDip();
            const auto corner = D2D1::RectF(bounds.right - 4.f, bounds.bottom - 4.f, bounds.right, bounds.bottom);
            app.ShowComposePopup(false, nullptr, corner);
            const auto gallery = app._composePopup->GetBounds();
            Require(gallery.right <= bounds.right - 8.f && gallery.bottom < corner.top && gallery.left >= 8.f && gallery.top >= 8.f,
                    "a lower-right context menu anchor opens inward and above the invocation");
            key(VK_NEXT);
            Require(app.Host().GetFocusControl() == app._composeStyleChoices.back(), "Page Down reaches Heading 6");
            key(VK_TAB);
            Require(app.Host().GetFocusControl() == app._composeStyleChoices.front(), "Tab wraps to Paragraph");
            key(VK_END);
            key(VK_PRIOR);
            key(VK_DOWN);
            key(VK_DOWN);
            Require(editor.GetText() == source && ! editor.CanUndo() && editor.CanRedo(), "preview movement leaves redo and source intact");
            key(VK_SPACE);
            Require(editor.GetText() == L"## Title\r\n\r\nBody\r\n" && app.Host().GetFocusControl() == &editor,
                    "Space applies exactly the focused style and returns to the same editor");
            app.Execute(Command::Undo);
            app.Prepare(256);
            app.Execute(Command::Heading);
            editor.SetSelection({source.find(L"Body"), source.find(L"Body")});
            app.ApplyComposePopupChoice(3u);
            Require(! app._composePopupSession && editor.GetText() == source && ! editor.CanUndo() && app.Host().GetFocusControl() == &editor,
                    "a stale style choice cannot edit the newly selected paragraph");

            app.Prepare(256);
            editor.SetSelection({2u, source.find(L"Body") + 4u});
            app.Execute(Command::Heading);
            Require(app._composePopupTitle->GetText() == Resource(IDS_MIXED_STYLES) &&
                        std::ranges::none_of(app._composeStyleChoices, [](const auto* button) { return button->GetToggleState() == true; }),
                    "a title and paragraph selected together show mixed styles");
            key(VK_ESCAPE);
            const std::wstring sameStyle = L"## First\r\n\r\n## Second\r\n";
            Require(app.SetDocument(sameStyle), "seed two headings of the same style");
            app.Prepare(256);
            editor.SetSelection({3u, sameStyle.find(L"Second") + 6u});
            app.Execute(Command::Heading);
            Require(app._composeStyleChoices[2u]->GetToggleState() == true && app._composePopupTitle->GetText() == Resource(IDS_HEADING),
                    "a range of headings at the same level still shows its current style");
            key(VK_ESCAPE);

            const auto unavailable = [&](const std::wstring& text, unsigned reason)
            {
                Require(app.SetDocument(text), "seed an unavailable style context");
                app.Prepare(256);
                const auto at = text.find(L"target");
                editor.SetSelection({at, at});
                app.Execute(Command::Heading);
                Require(app._composePopupSession && app._composePopupTitle->GetText() == Resource(reason) && app.Host().GetFocusControl() == &editor &&
                            std::ranges::all_of(app._composeStyleChoices,
                                                [&](const auto* choice)
                { return ! choice->IsEnabled() && choice->GetAccessibleHelpText() == Resource(reason); }),
                        "disabled styles explain the block context and leave keyboard focus in the editor");
                Require(! app.RouteComposePopupKey(VK_RIGHT, false) && ! app._composePopupSession && editor.GetText() == text && ! editor.CanUndo(),
                        "an unavailable gallery dismisses without consuming document navigation");
            };
            unavailable(L"| Header |\r\n| --- |\r\n| target |\r\n", IDS_STYLE_TABLE);
            unavailable(L"```text\r\ntarget\r\n```\r\n", IDS_STYLE_CODE);
            Require(app.SetDocument(L"\r\n"), "seed an empty insertion line");
            app.Prepare(256);
            app.Execute(Command::Table);
            Require(app._composePopupSession && app._composePopupSession->table, "Insert Table opens the graphical size picker");
            key(VK_RIGHT);
            key(VK_RIGHT);
            key(VK_DOWN);
            key(VK_DOWN);
            Require(app._composePopupTitle->GetText() == FormatStringResource(nullptr, IDS_TABLE_SIZE, 3u, 3u),
                    "keyboard motion previews three columns and three rows");
            Require(app._composeTableChoices[2u * Application::TablePickerColumns + 2u]->GetToggleState() == true &&
                        app._composeTableChoices[3u * Application::TablePickerColumns + 2u]->GetToggleState() == false,
                    "the selected rectangle includes the header and exactly two body rows");
            if (view == EditorView::Compose)
                Require(app.Capture(directory / L"table-picker.png"), "capture the actual table-size picker");
            key(VK_RETURN);
            app.Prepare(256);
            const auto semantic = editor.GetAcknowledgedSemanticDocument(app.Host());
            Require(! app._composePopupSession && app.Host().GetFocusControl() == &editor && semantic &&
                        std::ranges::count(semantic->Elements(), SemanticRole::Table, &SemanticElement::role) == 1,
                    "the size choice inserts a rendered table and returns to Compose");
            app.SelectionChanged();
            const auto insertedTable = editor.GetText();
            Require(! app._floating->IsVisible() && app._inspectorTableActions[3u]->IsVisible() && app._inspectorTableActions[3u]->Invoke(app.Host(), false) &&
                        editor.GetText() != insertedTable,
                    "clicking into a table keeps floating tools hidden and exposes the contextual inspector row action");
            app.Execute(Command::Undo);
            Require(editor.GetText() == insertedTable, "Undo of the contextual row action preserves the original inserted table");
            app.Execute(Command::Undo);
            Require(editor.GetText() == L"\r\n" && ! editor.CanUndo(), "table insertion is one source transaction");
        }
        Require(foreground.NeverAcquiredForeground(), "picker checks leave desktop foreground untouched");
    }

    static void InlineCaretBoundaries(const std::filesystem::path& directory)
    {
        using namespace DxUi::RichText;
        Testing::ForegroundOwnershipObserver foreground;
        KeyboardState::ScopedSynthetic keyboard;
        constexpr std::array<BYTE, 256> cleanKeys{};
        KeyboardState::Write(cleanKeys);
        Application app(Options(directory.parent_path(), directory.filename().native()));
        Success(app.Initialize(), "initialize hidden caret-boundary document");
        Resize(app, 1440, 900);

        for (const auto view : {EditorView::Compose, EditorView::Split})
        {
            app.SetView(view);
            for (const auto& [open, close] : {std::pair{L"**", L"**"}, std::pair{L"`", L"`"}, std::pair{L"[", L"](#target)"}})
            {
                const std::wstring prefix = std::wstring(L"Before ") + open;
                const std::wstring suffix = std::wstring(close) + L" after\r\n";
                const auto source         = prefix + L"ab" + suffix;
                Require(app.SetDocument(source), "seed text with hidden delimiters");
                app.Prepare(256);
                auto& editor = app.Document();
                app.Host().SetFocusControl(&editor, false);
                const auto caret = prefix.size() + 2u;
                editor.SetSelection({caret, caret});
                SendMessageW(app.Window(), WM_KEYDOWN, VK_BACK, 0);
                SendMessageW(app.Window(), WM_KEYUP, VK_BACK, 0);
                Require(editor.GetText() == prefix + L"a" + suffix && ! editor.GetAcknowledgedSemanticDocument(app.Host()),
                        "the second Backspace is sent while the first edit is preparing");
                SendMessageW(app.Window(), WM_KEYDOWN, VK_BACK, 0);
                SendMessageW(app.Window(), WM_KEYUP, VK_BACK, 0);
                Require(editor.GetText() == L"Before  after\r\n" && editor.GetSelection() == Selection{7u, 7u},
                        "rapid erasure leaves no hidden delimiters in source and stops at the original wrapper boundary");
                if (view == EditorView::Split)
                    Require(app.SourceMirror().GetText() == editor.GetText() && app.ActiveSplitPane() == SplitActivePane::Compose,
                            "the Split Source pane reflects the edit and Compose still owns input");
                app.Execute(Command::Undo);
                Require(editor.GetText() == prefix + L"a" + suffix, "one Undo restores the inline object with its single remaining grapheme");
                app.Execute(Command::Redo);
                Require(editor.GetText() == L"Before  after\r\n" && editor.GetSelection() == Selection{7u, 7u},
                        "Redo restores the complete structural erasure and caret");
            }
        }
        Require(foreground.NeverAcquiredForeground(), "caret-boundary checks leave desktop foreground untouched");
    }

    struct BoundaryReplay
    {
        std::wstring_view source, first, final;
        std::size_t start, afterFirst, afterSecond;
        UINT firstKey, secondKey;
        UINT secondModifiers{};
    };

    static void PressBoundaryKey(Application& app, UINT key, UINT modifiers = 0u)
    {
        constexpr std::array pairs{std::pair<UINT, UINT>{VK_CONTROL, MK_CONTROL}, std::pair<UINT, UINT>{VK_SHIFT, MK_SHIFT}};
        std::array<BYTE, 256> keys{};
        for (const auto [virtualKey, flag] : pairs)
            if (modifiers & flag)
                keys[virtualKey] = 0x80u;
        KeyboardState::Write(keys);
        for (const auto [virtualKey, flag] : pairs)
            if (modifiers & flag)
                SendMessageW(app.Window(), WM_KEYDOWN, virtualKey, 0);
        SendMessageW(app.Window(), WM_KEYDOWN, key, 0);
        SendMessageW(app.Window(), WM_KEYUP, key, 0);
        KeyboardState::Write({});
        for (const auto [virtualKey, flag] : pairs)
            if (modifiers & flag)
                SendMessageW(app.Window(), WM_KEYUP, virtualKey, 0);
    }

    static void ReplayCaretBoundary(const std::filesystem::path& directory, const BoundaryReplay& replay, UINT dpi = 0u)
    {
        using namespace DxUi::RichText;
        Testing::ForegroundOwnershipObserver foreground;
        KeyboardState::ScopedSynthetic keyboard;
        constexpr std::array<BYTE, 256> cleanKeys{};
        KeyboardState::Write(cleanKeys);
        Application app(Options(directory.parent_path(), directory.filename().native()));
        Success(app.Initialize(), "initialize hidden structural caret fixture");
        Resize(app, 1440, 900, dpi);

        for (const auto view : {EditorView::Compose, EditorView::Split})
        {
            Require(app.SetDocument(std::wstring(replay.source)), "seed the exact Markdown boundary");
            app.SetView(view);
            app.Prepare(256);
            auto& editor = app.Document();
            app.Host().SetFocusControl(&editor, false);
            editor.SetSelection({replay.start, replay.start});
            const auto expect = [&](std::wstring_view source, std::size_t caret)
            {
                const auto actual = editor.GetText();
                Require(actual == source && editor.GetSelection() == Selection{caret, caret},
                        std::format("exact source and caret in view {} (actual '{}', caret {}; expected '{}', caret {})",
                                    static_cast<unsigned>(view),
                                    EncodeUtf8(actual),
                                    editor.GetSelection().caret,
                                    EncodeUtf8(source),
                                    caret));
                if (view == EditorView::Split)
                    Require(app.SourceMirror().GetText() == source && app.ActiveSplitPane() == SplitActivePane::Compose,
                            "Split mirrors the source exactly and Compose retains input ownership");
            };
            PressBoundaryKey(app, replay.firstKey);
            expect(replay.first, replay.afterFirst);
            Require(! editor.GetAcknowledgedSemanticDocument(app.Host()), "the next boundary action arrives before preparation");
            PressBoundaryKey(app, replay.secondKey, replay.secondModifiers);
            expect(replay.final, replay.afterSecond);
            app.Prepare(256);
            Require(editor.GetAcknowledgedSemanticDocument(app.Host()) && editor.TryGetTextInputCaretRect(app.Host(), replay.afterSecond),
                    "the result publishes a visible caret in the prepared editor");
            if (replay.first != replay.final)
            {
                app.Execute(Command::Undo);
                expect(replay.first, replay.afterFirst);
                app.Execute(Command::Redo);
                expect(replay.final, replay.afterSecond);
                app.Execute(Command::Undo);
            }
            app.Execute(Command::Undo);
            expect(replay.source, replay.start);
            Require(! editor.CanUndo() && ! app.Dirty(), "a refused edit adds no history and Undo restores the original saved state");
        }
        Require(foreground.NeverAcquiredForeground(), "boundary replays preserve desktop foreground");
    }

    static void QuotedHeadingBoundary(const std::filesystem::path& directory)
    {
        ReplayCaretBoundary(directory,
                            {L"> ## e\u0301lan\r\n>\r\n> Body\n", L"> ## lan\r\n>\r\n> Body\n", L"> lan\r\n>\r\n> Body\n", 7u, 5u, 2u, VK_BACK, VK_BACK});
    }

    static void TaskSiblingBoundary(const std::filesystem::path& directory)
    {
        ReplayCaretBoundary(directory / L"task",
                            {L"- [x] first\r\n- [ ] Xa\r\n\r\nAfter\n",
                             L"- [x] first\r\n- [ ] a\r\n\r\nAfter\n",
                             L"- [x] first a\r\n\r\nAfter\n",
                             20u,
                             19u,
                             11u,
                             VK_BACK,
                             VK_BACK});
        for (const UINT dpi : {96u, 144u})
        {
            ReplayCaretBoundary(
                directory / std::format(L"nested-bullets-{}", dpi),
                {L"- parent\n  - one\r\n  - e\u0301two\n", L"- parent\n  - one\r\n  - two\n", L"- parent\n  - one two\n", 24u, 22u, 16u, VK_BACK, VK_BACK},
                dpi);
            ReplayCaretBoundary(directory / std::format(L"mixed-indent-{}", dpi),
                                {L"10. Parent\n    - first\r\n\t- Xtwo\n",
                                 L"10. Parent\n    - first\r\n\t- two\n",
                                 L"10. Parent\n    - first two\n",
                                 28u,
                                 27u,
                                 22u,
                                 VK_BACK,
                                 VK_BACK},
                                dpi);
            ReplayCaretBoundary(directory / std::format(L"numbered-forward-{}", dpi),
                                {L"1. Parent\r\n   1. firstX\r\n   2.\tsecond\n",
                                 L"1. Parent\r\n   1. first\r\n   2.\tsecond\n",
                                 L"1. Parent\r\n   1. first second\n",
                                 22u,
                                 22u,
                                 22u,
                                 VK_DELETE,
                                 VK_DELETE},
                                dpi);
        }
        ReplayCaretBoundary(directory / L"outdent",
                            {L"- parent\n  - Xchild\r\n", L"- parent\n  - child\r\n", L"- parent\n- child\r\n", 14u, 13u, 11u, VK_BACK, VK_BACK});
    }

    static void ForwardLinkBoundary(const std::filesystem::path& directory)
    {
        ReplayCaretBoundary(directory / L"combining",
                            {L"Before [e\u0301b](#result) after\r\n\r\n# Result\n",
                             L"Before [b](#result) after\r\n\r\n# Result\n",
                             L"Before  after\r\n\r\n# Result\n",
                             8u,
                             8u,
                             7u,
                             VK_DELETE,
                             VK_DELETE});
        ReplayCaretBoundary(directory / L"backward-word",
                            {L"Before [caf\u00e9!](#result) after\r\n\r\n# Result\n",
                             L"Before [caf\u00e9](#result) after\r\n\r\n# Result\n",
                             L"Before  after\r\n\r\n# Result\n",
                             13u,
                             12u,
                             7u,
                             VK_BACK,
                             VK_BACK,
                             MK_CONTROL});
        ReplayCaretBoundary(directory / L"forward-word", {L"**!caf\u00e9**\r\n", L"**caf\u00e9**\r\n", L"\r\n", 2u, 2u, 0u, VK_DELETE, VK_DELETE, MK_CONTROL});
    }

    static void EmptyTableCellBoundary(const std::filesystem::path& directory)
    {
        constexpr std::wstring_view source  = L"|h|x|\r\n|---|---|\r\n|e\u0301|keep|\r\n";
        constexpr std::wstring_view cleared = L"|h|x|\r\n|---|---|\r\n||keep|\r\n";
        const auto cell                     = source.find(L"e\u0301");
        ReplayCaretBoundary(directory, {source, cleared, cleared, cell + 2u, cell, cell, VK_BACK, VK_BACK});
    }

    static void MathMatrixCellLimit(const std::filesystem::path& directory)
    {
        using namespace DxUi::RichText;
        Testing::ForegroundOwnershipObserver foreground;
        KeyboardState::ScopedSynthetic keyboard;
        constexpr std::array<BYTE, 256> cleanKeys{};
        KeyboardState::Write(cleanKeys);
        auto options      = Options(directory.parent_path(), directory.filename().native());
        options.forceWarp = true;
        Application app(std::move(options));
        Success(app.Initialize(), "initialize hidden matrix capacity checks");
        Resize(app, 960, 860);

        const auto matrix = [](unsigned rows, unsigned columns)
        {
            std::wstring body = L"\\begin{matrix}";
            for (unsigned row = 0u; row < rows; ++row)
            {
                if (row)
                    body += L"\\\\";
                for (unsigned column = 0u; column < columns; ++column)
                {
                    if (column)
                        body += L'&';
                    body += L'x';
                }
            }
            return body + L"\\end{matrix}";
        };
        // The rejected case has 1,025 cells and stays within the separate
        // row and column limits. The admitted case has exactly 1,024 cells.
        const std::wstring prefix   = L"Before $q^2$ [Result](#result).\r\n\r\n# Result\r\n\r\n";
        const std::wstring admitted = L"$$\r\n" + matrix(64u, 16u) + L"\r\n$$\r\n\r\n";
        const auto rejectedBody     = matrix(25u, 41u);
        const auto rejectedStart    = prefix.size() + admitted.size();
        const auto source           = prefix + admitted + L"$$\r\n" + rejectedBody + L"\r\n$$";
        const MarkdownRange refusal{rejectedStart, source.size()};
        const auto bodyStart = source.find(rejectedBody, rejectedStart);
        const auto rowStart  = bodyStart + rejectedBody.rfind(L"\\\\");
        const auto rowEnd    = bodyStart + rejectedBody.rfind(L"\\end{matrix}");
        auto repaired        = source;
        repaired.erase(rowStart, rowEnd - rowStart);

        for (const auto view : {EditorView::Compose, EditorView::Split})
        {
            Require(app.SetDocument(source), "seed exact matrix capacity and a one-cell overflow");
            app.SetView(view);
            app.Prepare(2048);
            auto& editor = app.Document();
            app.Host().SetFocusControl(&editor, false);
            const auto verify = [&](std::wstring_view expected, bool capacity)
            {
                const auto semantic = editor.GetAcknowledgedSemanticDocument(app.Host());
                Require(semantic && editor.GetText() == expected && ! editor.GetSemanticSourceRegion(), "acknowledged math uses the current exact source");
                const auto elements    = semantic->Elements();
                const auto nativeCount = std::ranges::count_if(elements,
                                                               [&](const auto& element)
                {
                    return element.role == SemanticRole::Math && element.display.last == element.display.first + 1u &&
                           semantic->Map().Display()[element.display.first] == L'\ufffc';
                });
                Require(nativeCount == (capacity ? 2 : 3), "the neighboring formula and exact-limit matrix remain native");
                const auto fullMatrix = std::ranges::find_if(
                    elements, [&](const auto& element) { return element.role == SemanticRole::Math && element.source.first == prefix.size(); });
                Require(fullMatrix != elements.end() && fullMatrix->display.last == fullMatrix->display.first + 1u,
                        "the exact matrix limit occupies one native display object");
                const auto bounds = editor.GetSemanticElementBounds(app.Host(), static_cast<std::size_t>(fullMatrix - elements.begin()), false);
                Require(bounds && std::isfinite(bounds->right) && std::isfinite(bounds->bottom) && bounds->right > bounds->left && bounds->bottom > bounds->top,
                        "the exact matrix limit has finite measured native ink bounds");
                const auto diagnostics = semantic->Diagnostics();
                Require(capacity ? diagnostics.size() == 1u && diagnostics.front().kind == SemanticDiagnosticKind::MathCapacity &&
                                       diagnostics.front().source == refusal && semantic->Map().Display().find(rejectedBody) != std::wstring_view::npos
                                 : diagnostics.empty(),
                        "matrix overflow preserves only its exact source and the typed capacity diagnostic");
                Require(
                    std::ranges::any_of(elements, [](const auto& element) { return element.role == SemanticRole::Link && element.destination == L"#result"; }),
                    "the adjacent heading link survives matrix overflow and repair");
                if (view == EditorView::Split)
                    Require(app.SourceMirror().GetText() == expected && app.ActiveSplitPane() == SplitActivePane::Compose,
                            "Split mirrors the exact capacity fixture and retains Compose input");
            };
            const auto f2 = [&]
            {
                MSG key{};
                key.hwnd    = app.Window();
                key.message = WM_KEYDOWN;
                key.wParam  = VK_F2;
                Require(app.RouteShortcut(key), "F2 routes through the normal application shortcut");
            };

            verify(source, true);
            editor.SetSelection({bodyStart, bodyStart});
            f2();
            const auto region = editor.GetSemanticSourceRegion();
            Require(region && region->source == refusal && ! app.HasBlockDraft() && editor.GetText() == source, "F2 opens the exact overflow envelope");
            editor.SetSelection({rowStart, rowEnd});
            Require(editor.ReplaceSelection(L""), "remove the last overflowing matrix row in the local source region");
            f2();
            app.Prepare(2048);
            verify(repaired, false);
            app.Execute(Command::Undo);
            app.Prepare(2048);
            verify(source, true);
            Require(! app.Dirty() && ! editor.CanUndo(), "Undo retrieves the exact original capacity fixture in one step");
        }
        Require(foreground.NeverAcquiredForeground(), "capacity checks keep the desktop foreground untouched");
    }
    static void EncodedDuplicateHeadingAnchor(const std::filesystem::path& directory)
    {
        Testing::ForegroundOwnershipObserver foreground;
        Application app(Options(directory.parent_path(), directory.filename().native()));
        Success(app.Initialize(), "initialize hidden anchor navigation");
        Resize(app, 1440, 900);
        std::wstring source = L"# Parent\r\n\r\n[Second](#caf%C3%A9-1) and [Missing](#absent)\r\n\r\n";
        for (unsigned i = 0u; i != 48u; ++i)
            source += L"Paragraph between the link and its destination.\r\n\r\n";
        source += L"## Caf\u00e9\r\n\r\n## Caf\u00e9\r\n";
        const auto link         = source.find(L"Second") + 1u;
        const auto target       = source.rfind(L"Caf\u00e9");
        const auto returnToLink = [&]
        {
            KeyboardState::ScopedSynthetic keyboard;
            std::array<BYTE, 256> keys{};
            keys[VK_MENU] = 0x80;
            KeyboardState::Write(keys);
            MSG msg{};
            msg.hwnd    = app.Window();
            msg.message = WM_SYSKEYDOWN;
            msg.wParam  = VK_LEFT;
            return app.RouteShortcut(msg);
        };
        for (const auto view : {EditorView::Compose, EditorView::Split})
        {
            Require(app.SetDocument(source), "seed duplicate Unicode headings and their encoded link");
            app.SetView(view);
            app.Prepare(256);
            auto& editor = app.Document();
            app.Host().SetFocusControl(&editor, false);
            const DxUi::RichText::Selection origin{link + 2u, link};
            editor.SetSelection(origin);
            (void)editor.SetScrollOffsetDip(0.f);
            app.SelectionChanged();
            app._session.collapsedHeadings.insert(1u);
            app.RefreshOutline();
            app.Execute(Command::OpenLink);
            app.Prepare(256);
            app.SelectionChanged();
            Require(editor.GetSelection() == DxUi::RichText::Selection{target, target + 4u}, "the encoded duplicate link lands at the second visible title");
            Require(! app._session.collapsedHeadings.contains(1u), "navigation reveals the linked title under its collapsed outline ancestor");
            Require(editor.GetScrollInfo() && editor.GetScrollInfo()->offsetDip > 200.f, "jump to a distant heading scrolls Compose");
            if (view == EditorView::Split)
            {
                PressF6(app);
                Require(app.ActiveSplitPane() == SplitActivePane::Source, "switch to the Source pane before returning");
                app.Prepare(256);
            }
            Require(returnToLink(), "Alt+Left returns from the heading jump");
            app.Prepare(256);
            Require(app.ActiveSplitPane() == SplitActivePane::Compose && app.Host().GetFocusControl() == &editor && editor.GetSelection() == origin &&
                        editor.GetScrollInfo() && editor.GetScrollInfo()->offsetDip < 1.f && editor.GetText() == source && ! editor.CanUndo(),
                    "return restores Compose focus, scroll, and reversed selection without a text edit");
            Require(! returnToLink(), "the return location is used only once");
            const auto missing = source.find(L"Missing") + 1u;
            editor.SetSelection({missing, missing});
            app.Execute(Command::OpenLink);
            Require(editor.GetSelection() == DxUi::RichText::Selection{missing, missing} && editor.GetText() == source && ! editor.CanUndo(),
                    "a missing anchor preserves its text, caret and history");
            Require(! returnToLink(), "a missing anchor creates no return location");

            auto renamed = source;
            renamed.replace(target, 4u, L"Renamed");
            editor.SetSelection(origin);
            app.Execute(Command::OpenLink);
            app.Prepare(256);
            Require(editor.GetSelection() == DxUi::RichText::Selection{target, target + 4u}, "follow the link before renaming its heading");
            Require(editor.ReplaceSelection(L"Renamed") && editor.GetText() == renamed && ! returnToLink(),
                    "renaming the target retires the old return and preserves its heading delimiters");
            app.Prepare(256);
            editor.SetSelection(origin);
            app.Execute(Command::OpenLink);
            Require(editor.GetSelection() == origin && ! returnToLink(), "the original fragment is missing after its target is renamed");
            app.Execute(Command::Undo);
            app.Prepare(256);
            Require(editor.GetText() == source && ! app.Dirty() && ! returnToLink(), "Undo restores source without resurrecting the retired return");

            editor.SetSelection(origin);
            app.Execute(Command::OpenLink);
            app.Prepare(256);
            Require(editor.GetSelection() == DxUi::RichText::Selection{target, target + 4u} && returnToLink(),
                    "the restored target creates a fresh return to the current source revision");
            app.Prepare(256);
            Require(editor.GetSelection() == origin && app.Host().GetFocusControl() == &editor && editor.GetText() == source,
                    "the fresh return restores the reversed selection and Compose focus");
            if (view == EditorView::Split)
                Require(app.SourceMirror().GetText() == source && app.ActiveSplitPane() == SplitActivePane::Compose,
                        "anchor undo and return preserve the live Source mirror");
        }
        Require(foreground.NeverAcquiredForeground(), "anchor checks leave desktop foreground untouched");
    }

    static void GraphicalTableRange(const std::filesystem::path& directory)
    {
        using namespace DxUi::RichText;
        Testing::ForegroundOwnershipObserver foreground;
        KeyboardState::ScopedSynthetic keyboard;
        std::array<BYTE, 256> keys{};
        Application app(Options(directory.parent_path(), directory.filename().native()));
        Success(app.Initialize(), "initialize hidden graphical table editing");
        const std::wstring source  = L"| A | B | C |\r\n| --- | :---: | --- |\r\n| keep | Birch | Oak |\r\n| left | Pine | Elm |\r\n\r\nTail.\r\n";
        const std::wstring cleared = L"| A | B | C |\r\n| --- | :---: | --- |\r\n| keep |  |  |\r\n| left |  |  |\r\n\r\nTail.\r\n";
        const auto press           = [&](UINT key, bool shift = false)
        {
            keys[VK_SHIFT] = shift ? 0x80u : 0u;
            KeyboardState::Write(keys);
            if (shift)
                SendMessageW(app.Window(), WM_KEYDOWN, VK_SHIFT, 0);
            SendMessageW(app.Window(), WM_KEYDOWN, key, 0);
            SendMessageW(app.Window(), WM_KEYUP, key, 0);
            if (shift)
            {
                keys[VK_SHIFT] = 0u;
                KeyboardState::Write(keys);
                SendMessageW(app.Window(), WM_KEYUP, VK_SHIFT, 0);
            }
        };
        for (const auto view : {EditorView::Compose, EditorView::Split})
        {
            Resize(app, 1440, 900);
            Require(app.SetDocument(source), "seed the editable table and unaffected neighbors");
            app.SetView(view);
            app.Prepare(256);
            auto& editor = app.Document();
            app.Host().SetFocusControl(&editor, false);
            const auto first = source.find(L"Birch");
            editor.SetSelection({first, first});
            press(VK_DOWN, true);
            press(VK_RIGHT, true);
            app.Prepare(256);
            const auto range = editor.GetTableCellRange();
            Require(range.has_value(), "Shift+Arrow activates table range selection through normal window input");
            Require(range->firstRow == 1u && range->lastRow == 2u && range->firstColumn == 1u && range->lastColumn == 2u,
                    "Shift+Down and Shift+Right select the intended rows and columns");
            Require(editor.DebugGetState().preparedSelectionRectangles == 1u, "the two by two range paints as a cell rectangle");
            Require(editor.GetText() == source && ! app.Dirty(), "the range does not change Markdown or dirty the document");
            press(VK_DELETE);
            Require(editor.GetText() == cleared && ! editor.GetTableCellRange() && app.Host().GetFocusControl() == &editor,
                    "Delete clears only the selected cells as one edit and preserves Compose focus");
            if (view == EditorView::Split)
                Require(app.SourceMirror().GetText() == cleared && app.ActiveSplitPane() == SplitActivePane::Compose,
                        "the Source pane shows exact updated table delimiters and alignment");
            app.Execute(Command::Undo);
            Require(editor.GetText() == source && ! app.Dirty() && ! editor.CanUndo(), "Undo restores the whole table in one step");
            app.Execute(Command::Redo);
            Require(editor.GetText() == cleared && editor.CanUndo(), "Redo reapplies only the cell contents change");

            app.Execute(Command::Undo);
            app.Prepare(256);
            editor.SetSelection({first, first});
            press(VK_DOWN, true);
            press(VK_RIGHT, true);
            app.Prepare(256);
            Require(editor.GetTableCellRange() == range, "select the same rectangle through the editor before reflow");
            Resize(app, 980, 900);
            Require(editor.GetTableCellRange() == range && editor.DebugGetState().preparedSelectionRectangles == 1u,
                    "reflow keeps the logical rectangular selection and draws its new bounds");
            press(VK_ESCAPE);
            Require(! editor.GetTableCellRange() && editor.GetText() == source && ! editor.CanUndo() && app.Host().GetFocusControl() == &editor,
                    "Escape dismisses the range and keeps the table editable without changing history");
            const auto endOfCell = first + std::wstring_view(L"Birch").size();
            editor.SetSelection({endOfCell, endOfCell});
            SendMessageW(app.Window(), WM_CHAR, L'!', 0);
            constexpr std::wstring_view typed = L"| A | B | C |\r\n| --- | :---: | --- |\r\n| keep | Birch! | Oak |\r\n| left | Pine | Elm |\r\n\r\nTail.\r\n";
            Require(editor.GetText() == typed && editor.GetSelection() == Selection{endOfCell + 1u, endOfCell + 1u},
                    "typing in the visual cell changes only its own contents and advances the caret");
            app.Prepare(256);
            app.SelectionChanged();
            constexpr std::wstring_view withRow =
                L"| A | B | C |\r\n| --- | :---: | --- |\r\n| keep | Birch! | Oak |\r\n| | | |\r\n| left | Pine | Elm |\r\n\r\nTail.\r\n";
            Require(! app._floating->IsVisible() && app._inspectorTableActions[3u]->IsVisible() && app._inspectorTableActions[3u]->Invoke(app.Host(), false) &&
                        editor.GetText() == withRow,
                    "the contextual inspector row action inserts a blank row after the active cell without auto-popping floating chrome");
            app.Execute(Command::Undo);
            Require(editor.GetText() == typed, "Undo removes only the inserted row");
            app.Execute(Command::Undo);
            Require(editor.GetText() == source && ! app.Dirty() && ! editor.CanUndo(), "one more Undo restores the original rectangle");
            app.Execute(Command::Redo);
            app.Execute(Command::Redo);
            app.Prepare(256);
            Require(editor.GetText() == withRow && app.Host().GetFocusControl() == &editor, "Redo restores typing and row insertion with Compose focus");
            if (view == EditorView::Split)
                Require(app.SourceMirror().GetText() == withRow && app.ActiveSplitPane() == SplitActivePane::Compose,
                        "Split stays on Compose and mirrors both edits");

            const auto waitForFile = [](Application& owner, const std::filesystem::path& path)
            {
                const auto until = GetTickCount64() + 10000u;
                do
                {
                    owner.Prepare(32);
                    if (! owner._files.Busy() && owner._session.path == path)
                        return;
                    (void)MsgWaitForMultipleObjects(0u, nullptr, FALSE, 10u, QS_ALLINPUT);
                } while (GetTickCount64() < until);
                throw std::runtime_error("graphical table file operation did not settle");
            };
            const auto name = view == EditorView::Compose ? L"compose" : L"split";
            const auto path = directory / std::format(L"table-{}.md", name);
            app.Save(true, nullptr, path);
            waitForFile(app, path);
            StoredDocument saved;
            Success(LoadDocument(path, saved), "read the actual saved table");
            Require(saved.text == withRow && ! saved.bom && ! app.Dirty(), "save preserves exact table source, CRLF and clean state");
            Application reopened(Options(directory, std::format(L"reopen-{}", name)));
            Success(reopened.Initialize(), "initialize a fresh hidden editor for reopening the saved table");
            reopened.SetView(view);
            reopened.OpenPath(path);
            waitForFile(reopened, path);
            reopened.Prepare(256);
            auto& restored      = reopened.Document();
            const auto semantic = restored.GetAcknowledgedSemanticDocument(reopened.Host());
            Require(semantic && std::ranges::count(semantic->Elements(), SemanticRole::Table, &SemanticElement::role) == 1 && restored.GetText() == withRow &&
                        ! reopened.Dirty() && ! restored.CanUndo(),
                    "the saved table reopens as one native grid with exact source and empty history");
            if (view == EditorView::Split)
                Require(reopened.SourceMirror().GetText() == withRow, "the reopened table retains the matching Split Source mirror");
        }
        Require(foreground.NeverAcquiredForeground(), "table checks leave desktop foreground untouched");
    }

    static void GraphicalKeyboardAndCodeCopy(const std::filesystem::path& directory)
    {
        using namespace DxUi::RichText;
        Testing::ForegroundOwnershipObserver foreground;
        KeyboardState::ScopedSynthetic keyboard;
        Application app(Options(directory.parent_path(), directory.filename().native()));
        Success(app.Initialize(), "initialize hidden graphical keyboard checks");
        Resize(app, 1040, 900);

        const std::wstring source = L"# Keys\r\n\r\nFirst **word** in a paragraph with enough ordinary words to wrap the graphical line. "
                                    L"The final phrase is still part of the same paragraph. Additional text makes the displayed paragraph span several lines "
                                    L"so Up, Down and the remembered horizontal position have a stable visual target.\r\n\r\n"
                                    L"> Second paragraph.\r\n\r\n```cpp\r\nint copy_this = 7;\r\n```\r\n";
        const auto first = source.find(L"First"), inside = source.find(L"ordinary"), second = source.find(L"Second");
        const auto word  = source.find(L"word");
        const auto press = [&](UINT key, UINT modifiers = 0u) { PressBoundaryKey(app, key, modifiers); };
        for (const auto view : {EditorView::Compose, EditorView::Split})
        {
            Require(app.SetDocument(source), "publish the graphical keyboard and code fixture");
            app.SetView(view);
            app.Prepare(256);
            auto& editor = app.Document();
            app.Host().SetFocusControl(&editor, false);

            editor.SetSelection({first, first});
            press(VK_RIGHT);
            Require(editor.GetSelection() == Selection{first + 1u, first + 1u}, "Right advances by one visible grapheme");
            press(VK_LEFT);
            Require(editor.GetSelection() == Selection{first, first}, "Left returns across the same visible grapheme");
            editor.SetSelection({first, first});
            press(VK_RIGHT, MK_SHIFT);
            Require(editor.GetSelection() == Selection{first, first + 1u}, "Shift+Right extends by one visible grapheme and retains its anchor");
            press(VK_LEFT, MK_SHIFT);
            Require(editor.GetSelection() == Selection{first, first}, "Shift+Left contracts the visible selection to its anchor");
            editor.SetSelection({first + 1u, first + 1u});
            press(VK_LEFT, MK_SHIFT);
            Require(editor.GetSelection() == Selection{first + 1u, first}, "Shift+Left extends backward without swapping the anchor");
            press(VK_RIGHT, MK_SHIFT);
            Require(editor.GetSelection() == Selection{first + 1u, first + 1u}, "Shift+Right contracts a backward selection to its anchor");

            const std::wstring unicodeText = L"Cafe\u0301 **word**\r\n";
            Require(app.SetDocument(unicodeText), "publish a combining-mark grapheme fixture");
            app.Prepare(256);
            editor.SetSelection({3u, 3u});
            press(VK_RIGHT);
            Require(editor.GetSelection() == Selection{5u, 5u}, "Right crosses the base letter and combining mark as one grapheme");
            press(VK_LEFT);
            Require(editor.GetSelection() == Selection{3u, 3u}, "Left returns across the same combining-mark grapheme");
            Require(app.SetDocument(source), "restore the keyboard fixture after Unicode movement");
            app.Prepare(256);
            editor.SetSelection({first, first});
            press(VK_RIGHT, MK_CONTROL);
            Require(editor.GetSelection() == Selection{word, word},
                    std::format("Ctrl+Right reaches the next word past the space and bold opener (expected {}, got {})", word, editor.GetSelection().caret));
            press(VK_LEFT, MK_CONTROL);
            Require(editor.GetSelection() == Selection{first, first}, "Ctrl+Left returns to the visible word start");
            editor.SetSelection({first + 1u, first + 1u});
            press(VK_RIGHT, MK_CONTROL | MK_SHIFT);
            Require(editor.GetSelection() == Selection{first + 1u, word}, "Ctrl+Shift+Right extends to the next visible word and keeps its anchor");
            press(VK_LEFT, MK_CONTROL | MK_SHIFT);
            Require(editor.GetSelection() == Selection{first + 1u, first}, "Ctrl+Shift+Left reverses the word selection without losing its anchor");

            const auto preserveBold = source.substr(0u, first) + source.substr(word - 2u);
            for (const bool backwards : {false, true})
            {
                const Selection extended = backwards ? Selection{word, first} : Selection{first, word};
                editor.SetSelection({extended.anchor, extended.anchor});
                press(backwards ? VK_LEFT : VK_RIGHT, MK_CONTROL | MK_SHIFT);
                Require(editor.GetSelection() == extended, "the directional selection stops inside the next word's bold opener");
                press(backwards ? VK_BACK : VK_DELETE);
                Require(editor.GetText() == preserveBold && editor.GetSelection() == Selection{first, first},
                        "deleting the selected word and space preserves both markers of the following bold word");
                if (view == EditorView::Split)
                    Require(app.SourceMirror().GetText() == preserveBold && app.ActiveSplitPane() == SplitActivePane::Compose,
                            "Split mirrors the preserved formatting without moving editing focus");
                app.Execute(Command::Undo);
                Require(editor.GetText() == source && editor.GetSelection() == extended && ! app.Dirty(),
                        "Undo restores the source and directional selection together");
                app.Execute(Command::Redo);
                Require(editor.GetText() == preserveBold && editor.GetSelection() == Selection{first, first},
                        "Redo restores the deletion without consuming the next word's formatting");
                app.Execute(Command::Undo);
                app.Prepare(256);
                Require(editor.GetText() == source && ! app.Dirty() && ! editor.CanUndo(), "selection replay restores the clean history");
            }

            editor.SetSelection({inside, inside});
            press(VK_HOME, MK_CONTROL | MK_SHIFT);
            Require(editor.GetSelection() == Selection{inside, 0u}, "Ctrl+Shift+Home extends to the exact source start");
            editor.SetSelection({inside, inside});
            press(VK_END, MK_CONTROL | MK_SHIFT);
            Require(editor.GetSelection() == Selection{inside, source.size()}, "Ctrl+Shift+End extends to the exact source end");
            press(VK_HOME, MK_CONTROL);
            Require(editor.GetSelection() == Selection{2u, 2u}, "Ctrl+Home moves to the first graphical insertion site");
            press(VK_END, MK_CONTROL);
            Require(editor.GetSelection() == Selection{source.size(), source.size()}, "Ctrl+End moves to the document end");

            // Find a source caret on a later rendered line of this paragraph
            // through the published caret geometry, then verify the saved X
            // returns to that exact source boundary after Up and Down.
            const auto firstLine = editor.TryGetTextInputCaretRect(app.Host(), first);
            std::size_t lowerLine{};
            for (auto position = first + 1u; position < source.find(L"\r\n", first); ++position)
                if (const auto rect = editor.TryGetTextInputCaretRect(app.Host(), position); firstLine && rect && rect->top > firstLine->top + .5f)
                {
                    lowerLine = position;
                    break;
                }
            Require(lowerLine != 0u, "the keyboard fixture has a later visual line to navigate");
            if (lowerLine != 0u)
            {
                editor.SetSelection({lowerLine, lowerLine});
                const auto beforeUp = editor.TryGetTextInputCaretRect(app.Host(), lowerLine);
                press(VK_UP);
                const auto afterUp = editor.TryGetTextInputCaretRect(app.Host(), editor.GetSelection().caret);
                Require(beforeUp && afterUp && afterUp->top < beforeUp->top && editor.GetSelection().caret < lowerLine,
                        "Up moves to the preceding visual line");
                press(VK_DOWN);
                Require(editor.GetSelection() == Selection{lowerLine, lowerLine}, "Down restores the original caret using its preferred horizontal position");

                editor.SetSelection({lowerLine, lowerLine});
                const auto beforeShiftUp = editor.TryGetTextInputCaretRect(app.Host(), lowerLine);
                press(VK_UP, MK_SHIFT);
                const auto shiftedUp     = editor.GetSelection();
                const auto shiftedUpRect = editor.TryGetTextInputCaretRect(app.Host(), shiftedUp.caret);
                Require(shiftedUp.anchor == lowerLine && shiftedUp.caret < lowerLine && beforeShiftUp && shiftedUpRect &&
                            shiftedUpRect->top < beforeShiftUp->top,
                        "Shift+Up extends to the preceding visual line while keeping the original caret as anchor");
                press(VK_DOWN, MK_SHIFT);
                Require(editor.GetSelection() == Selection{lowerLine, lowerLine}, "Shift+Down contracts the visual-line selection back to its anchor");
            }

            std::wstring pageSource = L"# Paging\r\n\r\n";
            for (unsigned line = 0u; line < 80u; ++line)
                pageSource += std::format(L"Page entry {:03} keeps the viewport navigation deterministic.\r\n\r\n", line);
            const auto pageStart = pageSource.find(L"Page entry");
            Require(app.SetDocument(pageSource), "publish a document taller than one editor viewport");
            app.Prepare(512);
            editor.SetSelection({pageStart, pageStart});
            const auto beforePage = editor.TryGetTextInputCaretRect(app.Host(), pageStart);
            press(VK_NEXT);
            const auto pageDown = editor.GetSelection();
            Require(beforePage && pageDown.caret > pageStart + 500u && editor.TryGetTextInputCaretRect(app.Host(), pageDown.caret),
                    "Page Down advances by a viewport through the long graphical document");
            press(VK_PRIOR);
            const auto pageUp = editor.GetSelection();
            Require(pageUp.caret < pageDown.caret && editor.TryGetTextInputCaretRect(app.Host(), pageUp.caret) && editor.GetText() == pageSource &&
                        ! editor.CanUndo(),
                    "Page Up moves back through the same document without editing source or history");
            editor.SetSelection({pageStart, pageStart});
            press(VK_NEXT, MK_SHIFT);
            const auto shiftedPageDown = editor.GetSelection();
            Require(shiftedPageDown.anchor == pageStart && shiftedPageDown.caret > pageStart + 500u &&
                        editor.TryGetTextInputCaretRect(app.Host(), shiftedPageDown.caret),
                    "Shift+Page Down extends from the original anchor by a viewport");
            press(VK_PRIOR, MK_SHIFT);
            const auto shiftedPageUp = editor.GetSelection();
            Require(shiftedPageUp.anchor == pageStart && shiftedPageUp.caret < shiftedPageDown.caret && shiftedPageUp.caret >= pageStart &&
                        editor.TryGetTextInputCaretRect(app.Host(), shiftedPageUp.caret) && editor.GetText() == pageSource && ! editor.CanUndo(),
                    "Shift+Page Up contracts the viewport selection without editing the document");
            Require(app.SetDocument(source), "restore the original source for paragraph, deletion and code scenarios");
            app.Prepare(256);

            editor.SetSelection({inside, inside});
            press(VK_UP, MK_CONTROL | MK_SHIFT);
            Require(editor.GetSelection() == Selection{inside, first}, "Ctrl+Shift+Up keeps the anchor and selects to the visible paragraph start");
            editor.SetSelection({inside, inside});
            press(VK_DOWN, MK_CONTROL | MK_SHIFT);
            const auto firstParagraphEnd = source.find(L"\r\n", inside);
            Require(editor.GetSelection() == Selection{inside, firstParagraphEnd}, "Ctrl+Shift+Down extends to the exact end of the current visible paragraph");
            editor.SetSelection({inside, inside});
            press(VK_DOWN, MK_CONTROL);
            Require(editor.GetSelection() == Selection{second, second}, "Ctrl+Down enters the visible quote body");
            press(VK_UP, MK_CONTROL);
            Require(editor.GetSelection() == Selection{first, first}, "Ctrl+Up returns to the preceding visible paragraph");

            editor.SetSelection({first, first});
            const auto upper = editor.TryGetTextInputCaretRect(app.Host(), first);
            press(VK_END, MK_SHIFT);
            const auto wrapped = editor.GetSelection();
            const auto edge    = editor.TryGetTextInputCaretRect(app.Host(), wrapped.caret);
            Require(upper && edge && edge->top == upper->top && edge->left > upper->left && wrapped.anchor == first,
                    "Shift+End leaves the caret on the selected visual line");
            press(VK_HOME);
            Require(editor.GetSelection() == Selection{first, first}, "Home returns to that visual line's start");
            editor.SetSelection({inside, inside});
            const auto homeAnchor = editor.TryGetTextInputCaretRect(app.Host(), inside);
            press(VK_HOME, MK_SHIFT);
            const auto shiftedHome = editor.GetSelection();
            const auto homeCaret   = editor.TryGetTextInputCaretRect(app.Host(), shiftedHome.caret);
            Require(shiftedHome.anchor == inside && shiftedHome.caret < inside && homeAnchor && homeCaret && homeCaret->top == homeAnchor->top,
                    "Shift+Home extends to the start of the current visual line and preserves its anchor");

            editor.SetSelection({word + 4u, word + 4u});
            press(VK_BACK, MK_CONTROL);
            auto expected = source;
            expected.erase(word - 2u, 8u);
            Require(editor.GetText() == expected && editor.GetSelection() == Selection{word - 2u, word - 2u},
                    "Ctrl+Backspace removes the whole word and its empty decoration in one edit");
            app.Execute(Command::Undo);
            app.Prepare(256);
            Require(editor.GetText() == source && ! app.Dirty() && ! editor.CanUndo(), "Undo restores the exact Markdown and clean history");

            const std::wstring deleteSource = L"**word**\r\n";
            Require(app.SetDocument(deleteSource), "publish a standalone formatted word for Ctrl+Delete");
            app.Prepare(256);
            editor.SetSelection({2u, 2u});
            press(VK_DELETE, MK_CONTROL);
            Require(editor.GetText() == L"\r\n" && editor.GetSelection() == Selection{0u, 0u},
                    "Ctrl+Delete removes the visible word and its now-empty decoration");
            app.Execute(Command::Undo);
            Require(editor.GetText() == deleteSource && editor.GetSelection() == Selection{2u, 2u} && ! app.Dirty(),
                    "Undo restores the exact formatted word and its original caret");
            const std::wstring crossFormat = L"prefix **bold**tail";
            Require(app.SetDocument(crossFormat), "publish a visible word that crosses an inline-format boundary");
            app.Prepare(256);
            editor.SetSelection({crossFormat.size(), crossFormat.size()});
            press(VK_BACK, MK_CONTROL);
            Require(editor.GetText() == L"prefix " && editor.GetSelection() == Selection{7u, 7u},
                    "Ctrl+Backspace removes one visible word spanning formatted and plain source");
            app.Execute(Command::Undo);
            Require(editor.GetText() == crossFormat && editor.GetSelection() == Selection{crossFormat.size(), crossFormat.size()},
                    "Undo restores the exact source and caret after cross-format word deletion");
            Require(app.SetDocument(source), "restore the keyboard fixture before code-copy assertions");
            app.Prepare(256);

            const auto document = editor.GetAcknowledgedSemanticDocument(app.Host());
            Require(document != nullptr && editor.GetCodeCopyAccessibleName() == Resource(IDS_CODE_COPY), "the localized code-copy action is enabled");
            const auto elements = document->Elements();
            const auto code     = std::ranges::find(elements, SemanticRole::Code, &SemanticElement::role);
            Require(code != elements.end(), "the fenced source has a native code block");
            const auto index = static_cast<std::size_t>(code - elements.begin());
            editor.SetSelection({code->source.first, code->source.first});
            app.Prepare(256);
            const auto frame  = editor.GetSemanticElementBounds(app.Host(), index, false);
            const auto button = editor.GetSemanticCodeCopyBounds(app.Host(), index);
            Require(frame && button && std::abs(button->top - frame->top - 3.0f) < .01f && std::abs(frame->right - button->right - 4.0f) < .01f,
                    "the code-copy hit target belongs to the code frame's top right");
            const auto dpi = app.Host().GetDpi() / 96.0f;
            const auto mouse =
                MAKELPARAM(static_cast<int>((button->left + button->right) * .5f * dpi), static_cast<int>((button->top + button->bottom) * .5f * dpi));
            const auto idleName = view == EditorView::Compose ? L"compose-code-idle.png" : L"split-code-idle.png";
            DxUi::WindowHostBitmapCapture idle, hovered;
            Require(app.Capture(directory / idleName) && app.Host().DebugCaptureBitmap(idle, true), "capture the frame before hover");
            // Preparation pumps synthetic leave messages for a hidden host.
            // Send the move after preparation and read that frame directly.
            (void)app.HandleMessage(app.Window(), WM_MOUSEMOVE, 0u, mouse);
            const auto name = view == EditorView::Compose ? L"compose-copy.png" : L"split-copy.png";
            Require(app.Host().DebugCaptureBitmap(hovered, true) && app.Capture(directory / name, false),
                    "capture the active hover before pumping input again");
            const auto left = static_cast<UINT>(std::floor(button->left * dpi)), right = static_cast<UINT>(std::ceil(button->right * dpi));
            const auto top = static_cast<UINT>(std::floor(button->top * dpi)), bottom = static_cast<UINT>(std::ceil(button->bottom * dpi));
            Require(hovered.widthPx == idle.widthPx && hovered.heightPx == idle.heightPx && left < right && right <= hovered.widthPx && top < bottom &&
                        bottom <= hovered.heightPx,
                    "the full copy target lies inside both capture frames");
            bool buttonInkChanged = false;
            for (auto y = top; y < bottom && ! buttonInkChanged; ++y)
            {
                const auto row        = static_cast<std::size_t>(y) * idle.widthPx;
                const auto pixelStart = (row + left) * 4u;
                const auto pixelEnd   = (row + right) * 4u;
                buttonInkChanged = ! std::equal(idle.bgraPixels.data() + pixelStart, idle.bgraPixels.data() + pixelEnd, hovered.bgraPixels.data() + pixelStart);
            }
            Require(buttonInkChanged && editor.GetText() == source && app.Host().GetFocusControl() == &editor,
                    "hover paints the Copy glyph inside its header target and preserves source and focus");
            if (Tests::DiagramClipboardStation::Active())
            {
                Require(Tests::ScopedPrivateClipboard::IsEmpty(), "code copy starts with an empty private clipboard");
                Tests::ScopedPrivateClipboard clipboard(app.Window());
                Require(app.Host().CopyTextToClipboard(L"prior private contents"), "seed the private clipboard");
                const auto selection = editor.GetSelection();
                SendMessageW(app.Window(), WM_LBUTTONDOWN, MK_LBUTTON, mouse);
                SendMessageW(app.Window(), WM_LBUTTONUP, 0u, mouse);
                Require(app.Host().ReadTextFromClipboard() == L"int copy_this = 7;\n" && editor.GetSelection() == selection &&
                            app.Host().GetFocusControl() == &editor && editor.GetText() == source && ! editor.CanUndo(),
                        "the hover button writes only the code body into the private Windows clipboard");
                Require(clipboard.ClearOwned(), "release the private clipboard after code copy");
            }
            SendMessageW(app.Window(), WM_MOUSELEAVE, 0u, 0);
            if (view == EditorView::Split)
                Require(app.SourceMirror().GetText() == source && app.ActiveSplitPane() == SplitActivePane::Compose,
                        "Split keeps the exact source mirror and Compose input ownership");

            const std::wstring tables = L"| Quantity | Symbol |\r\n| --- | --- |\r\n| Width | w |\r\n\r\n"
                                        L"| Session | Status | Samples | Mean |\r\n| :--- | :---: | ---: | ---: |\r\n"
                                        L"| Evening | Complete | 12 | 4.25 |\r\n| Midnight | Review | 8 | 4.50 |\r\n| Morning | Planned | 0 | \u2014 |\r\n";
            Require(app.SetDocument(tables), "publish the tables from the two reported samples");
            app.Execute(Command::ZoomOut);
            app.Execute(Command::ZoomOut);
            app.Prepare(256);
            for (const std::wstring_view wordInCell : {L"Quantity", L"Samples", L"Complete"})
            {
                const auto offset = tables.find(wordInCell);
                const auto start  = editor.TryGetTextInputCaretRect(app.Host(), offset);
                const auto end    = editor.TryGetTextInputCaretRect(app.Host(), offset + wordInCell.size() - 1u);
                Require(start && end && std::abs(start->top - end->top) < .01f,
                        "the first and last letters in each reported table cell share a line at 90 percent");
            }
            const auto tableName = view == EditorView::Compose ? L"compose-table-90.png" : L"split-table-90.png";
            Require(app.Capture(directory / tableName), "capture the repaired table columns");
            app.Execute(Command::ZoomReset);
        }
        Require(foreground.NeverAcquiredForeground(), "graphical keyboard and hover tests stay in the hidden host");
    }

public:
    static void RegisterTests(const std::filesystem::path& root, const std::function<void(std::string_view, const std::function<void()>&)>& test)
    {
        test("Editor.ComposeHeadingBackspaceBeforePreparation", [&] { HeadingBackspace(root / L"compose-heading-backspace", EditorView::Compose); });
        test("Editor.ScientificPaperHeader",
             [&]
        {
            ScientificPaperHeader(root / L"scientific-paper-header");
            ScientificPaperReferences(root / L"scientific-paper-references");
        });
        test("Editor.SplitHeadingBackspaceBeforePreparation", [&] { HeadingBackspace(root / L"split-heading-backspace", EditorView::Split); });
        test("Editor.ComposeStyleAndTablePickers", [&] { ComposeStyleAndTablePickers(root / L"compose-pickers"); });
        test("Editor.ComposeAndSplitInlineCaretBoundaries", [&] { InlineCaretBoundaries(root / L"inline-caret-boundaries"); });
        test("Editor.ComposeAndSplitQuotedHeadingBoundary", [&] { QuotedHeadingBoundary(root / L"quoted-heading-boundary"); });
        test("Editor.ComposeAndSplitTaskSiblingBoundary", [&] { TaskSiblingBoundary(root / L"task-sibling-boundary"); });
        test("Editor.ComposeAndSplitForwardLinkBoundary", [&] { ForwardLinkBoundary(root / L"forward-link-boundary"); });
        test("Editor.ComposeAndSplitEmptyTableCellBoundary", [&] { EmptyTableCellBoundary(root / L"empty-table-boundary"); });
        test("Editor.ComposeAndSplitMathMatrixCellLimit", [&] { MathMatrixCellLimit(root / L"matrix-cell-limit"); });
        test("Editor.EncodedDuplicateHeadingAnchor", [&] { EncodedDuplicateHeadingAnchor(root / L"encoded-heading-anchor"); });
        test("Editor.ComposeAndSplitGraphicalTableRange", [&] { GraphicalTableRange(root / L"graphical-table-range"); });
        test("Editor.ComposeAndSplitGraphicalKeyboardAndCodeCopy", [&] { GraphicalKeyboardAndCodeCopy(root / L"graphical-keyboard-code-copy"); });
        test("Editor.SplitBidirectionalClickF6AndUnifiedUndoHistory",
             [&]
        {
            Testing::ForegroundOwnershipObserver foreground;
            Application app(Options(root, L"split-bidirectional-undo"));
            Success(app.Initialize(), "initialize hidden bidirectional split app");
            Resize(app, 1440, 900);
            Require(app.SetDocument(L"# First\n\nBody.", {}, false, {}), "seed split document");
            app.SetView(EditorView::Split);
            app.Prepare(128);

            Require(app.ActiveSplitPane() == SplitActivePane::Compose && app.ActiveEditor() == app._editor && ! app._editor->IsReadOnly() &&
                        app._mirror->IsReadOnly() && app._splitComposeChip->GetText() == Resource(IDS_SPLIT_EDITING_CHIP) &&
                        app._splitSourceChip->GetText() == Resource(IDS_READONLYSHORT),
                    "Split initially activates Compose with Source read-only and matching status chips");

            app.Document().SetSelection({app.Document().Snapshot().Length(), app.Document().Snapshot().Length()});
            Require(app.Document().ReplaceSelection(L" One"), "edit in Compose pane");
            app.Prepare(64);
            Require(app._mirror->GetText() == L"# First\n\nBody. One", "Compose edit synchronizes to read-only Source pane");

            const auto mirrorViewport = app._mirror->TryGetTextInputViewportRect();
            Require(mirrorViewport.has_value(), "Source pane exposes valid viewport for pointer click");
            (void)app._mirror->OnMouseDown(
                app.Host(), {(mirrorViewport->left + mirrorViewport->right) * 0.5f, (mirrorViewport->top + mirrorViewport->bottom) * 0.5f}, false, 0u);
            app.Prepare(128);

            Require(app.ActiveSplitPane() == SplitActivePane::Source && app.ActiveEditor() == app._mirror && ! app._mirror->IsReadOnly() &&
                        app._editor->IsReadOnly() && app.Activity().splitPaneSwitches == 1u &&
                        app._splitSourceChip->GetText() == Resource(IDS_SPLIT_EDITING_CHIP) && app._splitComposeChip->GetText() == Resource(IDS_READONLYSHORT),
                    "clicking inside passive Source pane transfers editable authority and updates header chips");

            app.Document().SetSelection({app.Document().Snapshot().Length(), app.Document().Snapshot().Length()});
            Require(app.Document().ReplaceSelection(L" Two"), "edit directly in active Source pane");
            app.Prepare(128);
            Require(app._editor->GetText() == L"# First\n\nBody. One Two" && app.SourceMirror().GetText() == L"# First\n\nBody. One Two",
                    "Source edit live-synchronizes back to read-only Compose preview");

            PressF6(app);
            app.Prepare(64);
            Require(app.ActiveSplitPane() == SplitActivePane::Compose && app.ActiveEditor() == app._editor && ! app._editor->IsReadOnly() &&
                        app._mirror->IsReadOnly() && app.Activity().splitPaneSwitches == 2u,
                    "F6 returns authoritative editing cleanly to Compose pane");

            app.Execute(Command::Undo);
            app.Prepare(64);
            Require(app.Document().GetText() == L"# First\n\nBody. One", "first Undo reverts Source edit across pane transfer");
            app.Execute(Command::Undo);
            app.Prepare(64);
            Require(app.Document().GetText() == L"# First\n\nBody.", "second Undo reverts earlier Compose edit across unified history");
            app.Execute(Command::Redo);
            app.Execute(Command::Redo);
            app.Prepare(64);
            Require(app.Document().GetText() == L"# First\n\nBody. One Two", "unified Redo restores both Compose and Source transactions");
            PressF6(app);
            Require(app.ActiveSplitPane() == SplitActivePane::Source && app.Document().CanUndo(),
                    "128-step Undo stack stays available after switching back to Source");
            Require(foreground.NeverAcquiredForeground() && ! IsWindowVisible(app.Window()), "bidirectional test stays hidden");
        });

        test("Editor.SplitScrollbarClickDoesNotStealEditFocusAndExitRestoresAuthority",
             [&]
        {
            Testing::ForegroundOwnershipObserver foreground;
            Application app(Options(root, L"split-scrollbar-exit"));
            Success(app.Initialize(), "initialize hidden split scrollbar guard app");
            Resize(app, 1440, 720);
            Require(app.SetDocument(LongMarkdownSections(35u), {}, false, {}), "seed long scrollable split document");
            app.SetView(EditorView::Split);
            app.Prepare(256);

            const auto mirrorInfo = app._mirror->GetScrollInfo();
            Require(mirrorInfo && mirrorInfo->contentHeightDip > mirrorInfo->viewportHeightDip + 40.f, "Source mirror is vertically scrollable");
            const auto bounds = app._mirror->GetBounds();
            (void)app._mirror->OnMouseDown(app.Host(), {bounds.right - 6.f, bounds.top + 24.f}, false, 0u);
            Require(app.ActiveSplitPane() == SplitActivePane::Compose && app.Activity().splitPaneSwitches == 0u && ! app._editor->IsReadOnly() &&
                        app._mirror->IsReadOnly(),
                    "clicking inside passive vertical scrollbar track does not steal Split active edit focus");

            PressF6(app);
            Require(app.ActiveSplitPane() == SplitActivePane::Source, "F6 transfers active editing to Source");
            app.Document().SetSelection({0, 0});
            Require(app.Document().ReplaceSelection(L"Edited "), "type while Source is active");
            app.SetView(EditorView::Compose);
            app.Prepare(64);
            Require(app.ActiveSplitPane() == SplitActivePane::Compose && app.ActiveEditor() == app._editor && ! app._editor->IsReadOnly() &&
                        app._editor->GetText().starts_with(L"Edited "),
                    "leaving Split returns authoritative edited Document cleanly to _editor");

            app.SetView(EditorView::Split);
            app.Prepare(64);
            PressF6(app);
            Require(app.ActiveSplitPane() == SplitActivePane::Source, "re-enter Source active before workspace switch");
            Require(app.StartWorkspaceDocument(), "StartWorkspaceDocument restores primary authority before workspace switch");
            Require(app.ActiveSplitPane() == SplitActivePane::Compose && ! app._editor->IsReadOnly(),
                    "workspace document transition ensures _editor holds canonical active state");
            Require(foreground.NeverAcquiredForeground() && ! IsWindowVisible(app.Window()), "scrollbar-guard test stays hidden");
        });

        test("Editor.SplitActivePaneFindReplaceWithoutRebuild",
             [&]
        {
            Testing::ForegroundOwnershipObserver foreground;
            Application app(Options(root, L"split-find-replace"));
            Success(app.Initialize(), "initialize hidden split find/replace app");
            Resize(app, 1440, 900);
            Require(app.SetDocument(L"# Find\n\nalpha middle alpha end.", {}, false, {}), "seed Find target document");
            app.SetView(EditorView::Split);
            app.Prepare(128);

            app.Execute(Command::Find);
            app._findText->SetTextAndNotify(L"alpha");
            app.RefreshFind();
            app.Layout();
            app.Prepare(64);
            Require(app._findBar->IsVisible() && app._findBar->GetAccessibleName() == Resource(IDS_FIND_IN_COMPOSE) &&
                        app._editor->GetSourceHighlights().size() == 2u && app._mirror->GetSourceHighlights().empty() &&
                        app._findBar->GetBounds().right <= app._page->splitChrome.splitX + 1.f,
                    "Find highlights strictly in Compose half and anchors FindBar inside Compose half");

            const auto rebuildsBefore = app.Activity().findMatchRebuilds;
            PressF6(app);
            app.Prepare(64);
            Require(app.Activity().findMatchRebuilds == rebuildsBefore && app._findBar->GetAccessibleName() == Resource(IDS_FIND_IN_SOURCE) &&
                        app._editor->GetSourceHighlights().empty() && app._mirror->GetSourceHighlights().size() == 2u &&
                        app._findBar->GetBounds().left >= app._page->splitChrome.splitX - 32.f,
                    "switching Split side transfers highlights and FindBar to Source without rebuilding MatchTable");

            app._replaceText->SetTextAndNotify(L"omega");
            app.Execute(Command::ReplaceAll);
            app.Prepare(128);
            Require(app._mirror->GetText() == L"# Find\n\nomega middle omega end." && app._editor->GetText() == L"# Find\n\nomega middle omega end.",
                    "ReplaceAll edits active Source pane and synchronizes passive Compose preview");

            app.Execute(Command::CloseDrawer);
            Require(! app._findBar->IsVisible() && app._editor->GetSourceHighlights().empty() && app._mirror->GetSourceHighlights().empty(),
                    "closing Find clears highlights from both Split panes");
            Require(foreground.NeverAcquiredForeground() && ! IsWindowVisible(app.Window()), "find-replace test stays hidden");
        });

        test("Editor.SplitLinkedAndUnlinkedScrollSync",
             [&]
        {
            Testing::ForegroundOwnershipObserver foreground;
            Application app(Options(root, L"split-scroll-sync"));
            Success(app.Initialize(), "initialize hidden split scroll sync app");
            Resize(app, 1440, 820);
            Require(app.SetDocument(LongMarkdownSections(45u), {}, false, {}), "seed 45-section scrollable Split document");
            app.SetView(EditorView::Split);
            app.Prepare(256);

            Require(app.IsSplitScrollSyncEnabled() && app._splitScrollSyncButton->GetToggleState() == std::optional<bool>{true} &&
                        app._page->splitChrome.linked,
                    "linked scrolling defaults to enabled with matching button and Split chrome state");

            const auto syncsBefore = app.Activity().splitScrollSyncs;
            Require(app._editor->SetScrollOffsetDip(420.f), "scroll Compose driver pane down");
            app.Prepare(128);
            const auto syncedMirror = app._mirror->GetScrollInfo();
            Require(syncedMirror && syncedMirror->offsetDip > 50.f && app.Activity().splitScrollSyncs > syncsBefore &&
                        app.Activity().splitScrollSyncs <= syncsBefore + 4u,
                    "linked Compose scroll advances Source follower without ping-pong loop");

            const float mirrorMax = std::max(0.f, syncedMirror->contentHeightDip - syncedMirror->viewportHeightDip);
            Require(app._mirror->SetScrollOffsetDip(mirrorMax), "scroll Source pane to bottom edge");
            app.Prepare(128);
            const auto syncedCompose = app._editor->GetScrollInfo();
            Require(syncedCompose && syncedCompose->offsetDip >= (syncedCompose->contentHeightDip - syncedCompose->viewportHeightDip) * 0.75f,
                    "scrolling Source driver near bottom syncs Compose follower to bottom band");

            app.Execute(Command::ToggleSplitScrollSync);
            app.Prepare(64);
            Require(! app.IsSplitScrollSyncEnabled() && app._splitScrollSyncButton->GetToggleState() == std::optional<bool>{false} &&
                        ! app._page->splitChrome.linked,
                    "toggling Split scroll sync updates setting, button state, and dashed seam chrome");

            Require(app._editor->SetScrollOffsetDip(0.f), "reset Compose scroll independently to top");
            Require(app._mirror->SetScrollOffsetDip(260.f), "scroll Source independently while unlinked");
            app.Prepare(64);
            Require(app._editor->GetScrollInfo()->offsetDip < 5.f && app._mirror->GetScrollInfo()->offsetDip >= 250.f,
                    "unlinked panes scroll completely independently without moving peer");

            PressF6(app);
            app.Document().SetSelection({0, 0});
            Require(app.Document().ReplaceSelection(L"Quiet edit\n\n"), "edit Source while Compose is scrolled independently");
            app.Prepare(128);
            Require(app._editor->GetScrollInfo()->offsetDip < 5.f, "editing Source while unlinked never yanks Compose scroll away from user position");
            Require(foreground.NeverAcquiredForeground() && ! IsWindowVisible(app.Window()), "scroll-sync test stays hidden");
        });

        test("Performance.SplitSourcePreviewBurst",
             [&]
        {
            Testing::ForegroundOwnershipObserver foreground;
            auto options      = Options(root, L"split-preview-burst");
            options.forceWarp = true;
            Application app(options);
            Success(app.Initialize(), "initialize the non-activating large Split fixture");
            Resize(app, 1440, 900);
            std::wstring original = L"# Source preview burst\n\n";
            for (unsigned section = 1u; section <= 110u; ++section)
            {
                original += std::format(L"## Section {}\n\n", section);
                for (unsigned sentence = 0u; sentence < 10u; ++sentence)
                    original += L"The paragraph keeps a short pace through a long draft. ";
                original += L"\n\n";
            }
            Require(original.size() > 55000u && original.size() < DxUi::RichText::Document::MaximumUnits - 16u,
                    "use a supported near-capacity Markdown source");
            Require(app.SetDocument(original, {}, false, {}), "load the same exact large source");
            app.SetView(EditorView::Split);
            app.Execute(Command::ToggleSplitScrollSync);
            app.Prepare(256);
            Require(app._editor->SetScrollOffsetDip(1200.f), "place the large Rich document away from the top before transferring authority");
            PressF6(app);
            app.Prepare(512);
            Require(app.ActiveSplitPane() == SplitActivePane::Source && ! app.IsSplitScrollSyncEnabled(), "use the independent Rich preview");
            const auto afterSwitch = app._editor->GetScrollInfo();
            if (afterSwitch && afterSwitch->offsetDip < 1000.f)
                (void)app._editor->SetScrollOffsetDip(1200.f);
            app.Prepare(256);
            const auto startScroll = app._editor->GetScrollInfo();

            auto expected        = original;
            const auto before    = app.Activity().mirrorResets;
            const auto submitted = std::chrono::steady_clock::now();
            for (unsigned index = 0; index < 12u; ++index)
            {
                const auto offset = index % 2u == 0 ? 1u : expected.size() - 1u;
                app.Document().SetSelection({offset, offset});
                Require(app.Document().ReplaceSelection(L"x"), "submit one hidden source edit at a document boundary");
                expected.insert(offset, L"x");
            }
            const auto editsComplete      = std::chrono::steady_clock::now();
            const auto synchronousMirrors = app.Activity().mirrorResets - before;
            app.Prepare(256);
            const auto previewComplete = std::chrono::steady_clock::now();
            const auto finalScroll     = app._editor->GetScrollInfo();
            const auto actualSelection = app.Document().GetSelection();
            Require(app.Document().GetText() == expected && app._editor->GetText() == expected && app._editor->GetSelection() == actualSelection,
                    "the ready Rich preview has the latest exact source and selection");
            const auto elapsedUs = [](auto start, auto finish) { return std::chrono::duration_cast<std::chrono::microseconds>(finish - start).count(); };
            const auto packet    = std::format("{{\"sourceUnits\":{},\"edits\":12,\"syncMirrors\":{},\"completedMirrors\":{},\"submitUs\":{},\"completeUs\":{},"
                                               "\"scrollAfterSwitch\":{},\"scrollBefore\":{},\"scrollAfter\":{}}}\n",
                                               original.size(),
                                               synchronousMirrors,
                                               app.Activity().mirrorResets - before,
                                               elapsedUs(submitted, editsComplete),
                                               elapsedUs(submitted, previewComplete),
                                               afterSwitch ? afterSwitch->offsetDip : -1.f,
                                               startScroll ? startScroll->offsetDip : -1.f,
                                               finalScroll ? finalScroll->offsetDip : -1.f);
            Success(WriteBytesAtomic(options.dataDirectory / L"split-preview-burst.json", packet), "retain source-bound burst observations");
            Require(synchronousMirrors == 0u && app.Activity().mirrorResets == before + 1u,
                    "publish one current Rich revision on the owner queue for the twelve-edit burst");
            Require(afterSwitch && startScroll && finalScroll && std::abs(afterSwitch->offsetDip - 1200.f) < 3.f &&
                        std::abs(finalScroll->offsetDip - startScroll->offsetDip) < 3.f,
                    "retain the actual independent Rich offset across authority transfer and reparse");

            Require(app.Document().ReplaceSelection(L"tail"), "leave a last edit pending before changing views");
            const auto afterTransition = app.Document().GetText();
            app.SetView(EditorView::Compose);
            app.Prepare(128);
            app.SetView(EditorView::Split);
            app.Prepare(128);
            Require(app.Document().GetText() == afterTransition && app.SourceMirror().GetText() == afterTransition && app.Document().CanUndo(),
                    "queued preview work cannot overwrite the revision transferred during a view change");
            Require(foreground.NeverAcquiredForeground(), "measure bursts without desktop activation");
        });

        test("Settings.SplitScrollSyncPersistenceAndLiveReload",
             [&]
        {
            Testing::ForegroundOwnershipObserver foreground;
            const auto settingsDir = root / L"split-settings-io";
            Settings toSave;
            toSave.splitScrollSync = false;
            Success(SaveSettings(settingsDir, toSave), "persist splitScrollSync=false");
            const auto reloaded = LoadSettingsCold(settingsDir);
            Require(reloaded.status == SettingsLoadStatus::Loaded && ! reloaded.settings.splitScrollSync, "cold settings load restores splitScrollSync=false");

            const auto file = settingsDir / SettingsFileName();
            Require(SUCCEEDED(WriteBytesAtomic(file, "{\n  schema: 1,\n  splitScrollSync: \"bad\",\n  readingWidth: 720\n}\n")),
                    "write invalid splitScrollSync type JSON5 fixture");
            const auto fallback = LoadSettingsCold(settingsDir);
            Require(fallback.status == SettingsLoadStatus::Loaded && fallback.settings.splitScrollSync && fallback.settings.readingWidth == 720u,
                    "unusable non-boolean splitScrollSync falls back cleanly to true while preserving sibling settings");

            Application app(Options(root, L"split-live-reload", true));
            Success(app.Initialize(), "initialize hidden split live-reload app");
            Resize(app, 1440, 900);
            app.SetView(EditorView::Split);
            app.Prepare(64);
            const auto writerDeadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(5000);
            while (app._preferenceWriter.Busy())
            {
                MSG msg{};
                while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE))
                {
                    TranslateMessage(&msg);
                    DispatchMessageW(&msg);
                }
                if (! app._preferenceWriter.Busy())
                    break;
                const auto now = std::chrono::steady_clock::now();
                if (now >= writerDeadline)
                    break;
                const auto remaining = static_cast<DWORD>(std::chrono::duration_cast<std::chrono::milliseconds>(writerDeadline - now).count());
                (void)MsgWaitForMultipleObjects(0, nullptr, FALSE, std::min<DWORD>(remaining, 25u), QS_ALLINPUT);
            }
            Require(! app._preferenceWriter.Busy(), "async preference save from SetView(Split) settles before external live edit");
            Require(app.IsSplitScrollSyncEnabled() && app._splitScrollSyncButton->GetToggleState() == std::optional<bool>{true},
                    "live app starts with splitScrollSync=true");

            const auto liveFile        = (root / L"split-live-reload") / SettingsFileName();
            const std::string liveJson = "{\n  schema: 1,\n  splitScrollSync: false,\n  appearance: \"light\"\n}\n";
            Require(SUCCEEDED(WriteBytesAtomic(liveFile, liveJson)), "write updated live JSON5 setting");
            app.ReloadSettingsFromDisk();
            Require(! app.IsSplitScrollSyncEnabled() && app._splitScrollSyncButton->GetToggleState() == std::optional<bool>{false} &&
                        ! app._page->splitChrome.linked,
                    "live reload updates splitScrollSync, seam toggle, and Split chrome without restarting");
            std::string afterDisk;
            Success(ReadBytes(liveFile, afterDisk), "verify live settings file was not rewritten by live reload");
            Require(afterDisk == liveJson, "live settings reload leaves watched JSON5 file untouched on disk");
            Require(foreground.NeverAcquiredForeground() && ! IsWindowVisible(app.Window()), "settings test stays hidden");
        });

        test("Editor.SplitFaceToFaceScrollAndCaretSync",
             [&]
        {
            Testing::ForegroundOwnershipObserver foreground;
            std::wstring doc = L"# Top Heading\n\n";
            for (unsigned i = 0u; i < 24u; ++i)
                doc += std::format(L"Introductory paragraph {} with enough words to fill vertical space cleanly.\n\n", i);
            const auto diagramStart = doc.size();
            doc += L"## Tall Diagram\n\n```mermaid\nflowchart TD\n"
                   L"A[Alpha] --> B[Beta]\nB --> C[Gamma]\nC --> D[Delta]\nD --> E[Epsilon]\n"
                   L"E --> F[Zeta]\nF --> G[Eta]\nG --> H[Theta]\nH --> I[Iota]\n```\n\n";
            const auto afterDiagram = doc.size();
            for (unsigned i = 0u; i < 24u; ++i)
                doc += std::format(L"Trailing paragraph {} after the diagram section.\n\n", i);

            Application app(Options(root, L"split-face-to-face"));
            Success(app.Initialize(), "initialize hidden face-to-face Split app");
            Resize(app, 1440, 820);
            Require(app.SetDocument(doc, {}, false, {}), "load document with tall Mermaid diagram");
            app.SetView(EditorView::Split);
            app.Prepare(512);
            Require(app.IsSplitScrollSyncEnabled(), "linked scrolling starts enabled");

            // 1. Progressive-focal smooth interpolation across the tall diagram (Compose -> Source).
            const auto composeViewport = app._editor->TryGetTextInputViewportRect();
            const auto sourceViewport  = app._mirror->TryGetTextInputViewportRect();
            Require(composeViewport && sourceViewport, "both Split viewports are prepared");
            const auto diagramCaretTop   = app._editor->TryGetTextInputCaretRect(app.Host(), diagramStart);
            const auto afterCaretTop     = app._editor->TryGetTextInputCaretRect(app.Host(), afterDiagram);
            const float composeScrollNow = app._editor->GetScrollInfo()->offsetDip;
            Require(diagramCaretTop && afterCaretTop, "diagram boundaries have prepared carets");
            const float diagDocTop    = diagramCaretTop->top - composeViewport->top + composeScrollNow;
            const float diagDocBottom = afterCaretTop->top - composeViewport->top + composeScrollNow;
            Require(diagDocBottom > diagDocTop + 120.f, "Compose diagram spans substantial vertical height");

            const float midComposeScroll = std::max(0.f, (diagDocTop + diagDocBottom) * 0.5f - app._editor->GetScrollInfo()->viewportHeightDip * 0.5f);
            Require(app._editor->SetScrollOffsetDip(midComposeScroll), "scroll Compose to middle of tall diagram");
            app.Prepare(128);
            const float midSourceOffset = app._mirror->GetScrollInfo()->offsetDip;
            Require(midSourceOffset > 50.f, "Source smoothly follows Compose into the diagram region");
            Require(app._editor->SetScrollOffsetDip(midComposeScroll + 48.f), "nudge Compose slightly deeper across diagram");
            app.Prepare(128);
            const float nudgedSourceOffset = app._mirror->GetScrollInfo()->offsetDip;
            Require(nudgedSourceOffset >= midSourceOffset, "Source progresses monotonically across the tall diagram without freezing or snapping backwards");

            // 2. Reverse direction (Source -> Compose) tracks monotonically.
            const float sourceScrollMid = nudgedSourceOffset;
            Require(app._mirror->SetScrollOffsetDip(sourceScrollMid + 60.f), "scroll Source forward through diagram");
            app.Prepare(128);
            const float composeAfterSource = app._editor->GetScrollInfo()->offsetDip;
            Require(composeAfterSource >= midComposeScroll + 40.f, "Compose tracks Source forward through the diagram");

            // 3. Face-to-face caret alignment when moving caret in Compose.
            const auto targetOffset = doc.find(L"Trailing paragraph 6");
            Require(targetOffset != std::wstring::npos, "find trailing paragraph target");
            Require(app._editor->ScrollSourceRangeIntoView(app.Host(), targetOffset, targetOffset, true), "bring target into Compose view");
            app.Prepare(128);
            app._editor->SetSelection({targetOffset, targetOffset});
            app.SelectionChanged();
            app.Prepare(128);
            const auto cRect = app._editor->TryGetTextInputCaretRect(app.Host(), targetOffset);
            const auto sRect = app._mirror->TryGetTextInputCaretRect(app.Host(), targetOffset);
            Require(cRect && sRect, "both panes report caret rect for target offset");
            const float cRelY = (cRect->top + cRect->bottom) * 0.5f - composeViewport->top;
            const float sRelY = (sRect->top + sRect->bottom) * 0.5f - sourceViewport->top;
            Require(std::abs(cRelY - sRelY) < 28.f, std::format("caret aligns face-to-face across Compose ({:.1f}) and Source ({:.1f})", cRelY, sRelY));

            // 4. The same alignment works when Source drives and Compose holds an exact text copy.
            app.SwitchSplitActivePane(SplitActivePane::Source, false);
            app.Prepare(256);
            Require(app.ActiveEditor() == app._mirror && ! app._editor->Snapshot().IsSameRevision(app._mirror->Snapshot()),
                    "Source drives a Compose follower that has its own revision");
            const auto requireAligned = [&](std::size_t offset, std::string_view detail)
            {
                const auto composeView  = app._editor->TryGetTextInputViewportRect();
                const auto sourceView   = app._mirror->TryGetTextInputViewportRect();
                const auto composeCaret = app._editor->TryGetTextInputCaretRect(app.Host(), offset);
                const auto sourceCaret  = app._mirror->TryGetTextInputCaretRect(app.Host(), offset);
                Require(composeView && sourceView && composeCaret && sourceCaret, "both panes report the Source-driven caret");
                const float composeY = (composeCaret->top + composeCaret->bottom) * 0.5f - composeView->top;
                const float sourceY  = (sourceCaret->top + sourceCaret->bottom) * 0.5f - sourceView->top;
                Require(std::abs(composeY - sourceY) < 28.f, std::format("{}: Compose {:.1f}, Source {:.1f}", detail, composeY, sourceY));
                Require(app._pendingSplitCaretSync == nullptr, "a settled caret alignment leaves no pending request");
            };
            const auto displaceCompose = [&]
            {
                app._splitScrollSyncInProgress = true;
                const auto reset               = wil::scope_exit([&] { app._splitScrollSyncInProgress = false; });
                Require(app._editor->SetScrollOffsetDip(0.f), "move Compose away from the matching line");
            };
            Require(app._mirror->ScrollSourceRangeIntoView(app.Host(), targetOffset, targetOffset, true), "bring the target into Source view");
            app.Prepare(128);
            displaceCompose();
            const auto sourceCaretOffset = targetOffset + 3u; // The caret is already at targetOffset.
            app._mirror->SetSelection({sourceCaretOffset, sourceCaretOffset});
            app.SelectionChanged();
            app.Prepare(128);
            requireAligned(sourceCaretOffset, "a Source caret move aligns Compose");
            displaceCompose();
            Require(app._mirror->ReplaceSelection(L"x"), "type in Source");
            app.Prepare(256);
            Require(app._editor->GetText() == app._mirror->GetText(), "Compose receives the typed text");
            requireAligned(sourceCaretOffset + 1u, "typing in Source aligns Compose after its update");
            app.SwitchSplitActivePane(SplitActivePane::Compose, false);
            app.Prepare(256);

            // 5. Unlinked mode keeps panes completely independent on caret moves too.
            app.Execute(Command::ToggleSplitScrollSync);
            app.Prepare(64);
            Require(! app.IsSplitScrollSyncEnabled(), "scroll sync disabled");
            Require(app._mirror->SetScrollOffsetDip(0.f), "scroll Source independently to top");
            app.Prepare(64);
            app._editor->SetSelection({targetOffset + 5u, targetOffset + 5u});
            app.SelectionChanged();
            app.Prepare(64);
            Require(app._mirror->GetScrollInfo()->offsetDip < 5.f, "unlinked caret move never yanks Source pane");
            Require(foreground.NeverAcquiredForeground() && ! IsWindowVisible(app.Window()), "face-to-face Split test stays hidden");
        });
    }
    static void RegisterAuditTests(const std::filesystem::path& root, const std::function<void(std::string_view, const std::function<void()>&)>& test)
    {
        test("Editor.AuditTeardownSplitLinksAndModals",
             [&]
        {
            // AQ-SEC-04: SupportedExternalLink rejects userinfo '@', backslashes, and disallowed mailto keys.
            const std::wstring longUser(520u, L'u');
            Require(! Application::SupportedExternalLink(L"https://" + longUser + L"@example.com/path"), "reject long userinfo URL");
            Require(! Application::SupportedExternalLink(L"https://user:pass@example.com/"), "reject userinfo URL");
            Require(! Application::SupportedExternalLink(L"https://example.com\\evil"), "reject backslash in https URL");
            Require(! Application::SupportedExternalLink(L"mailto:a@example.com?attach=c:/secret"), "reject disallowed mailto query key");
            Require(Application::SupportedExternalLink(L"https://example.com/docs?q=1"), "accept valid https URL");
            Require(Application::SupportedExternalLink(L"mailto:a@example.com?subject=Hi&body=Body&cc=b@example.com&bcc=c@example.com"),
                    "accept mailto with allowlisted query keys");

            // AQ-BUG-01: WM_NCHITTEST / WM_NCLBUTTONDOWN after host detach never touch dangling controls.
            {
                Testing::ForegroundOwnershipObserver foreground;
                Application app(Options(root, L"audit-teardown-hittest"));
                Success(app.Initialize(), "initialize hidden teardown hit-test app");
                Resize(app, 1100, 740);
                Require(app.SetDocument(L"| A | B |\n| --- | --- |\n| 1 | 2 |\n\nOutside paragraph.\n"), "seed table doc");
                app.Prepare(64);

                // AQ-PR286-02: IsCaretInTable reflects caret inside vs outside table.
                app._editor->SetSelection({2u, 2u});
                app.SelectionChanged();
                Require(app.IsCaretInTable(), "IsCaretInTable reports true inside table");
                const auto outside = app._editor->GetText().find(L"Outside");
                Require(outside != std::wstring::npos, "find outside paragraph");
                app._editor->SetSelection({outside, outside});
                app.SelectionChanged();
                Require(! app.IsCaretInTable(), "IsCaretInTable reports false outside table");

                // AQ-PR286-01: ApplySplitScrollSync before preparation falls back cleanly without crashing or snapping.
                app.SetView(EditorView::Split);
                app.ApplySplitScrollSync(app._editor, 200.f, false);
                app.Prepare(64);
                app.ApplySplitScrollSync(app._editor, 200.f, false);

                // AQ-BUG-07a: RecordWindowPlacement skips saving while _diagramFullscreen is active.
                const auto savedPlacement = app._settings.windowPlacement;
                app._diagramFullscreen.emplace();
                app.RecordWindowPlacement(false);
                const bool placementUnchanged =
                    app._settings.windowPlacement.has_value() == savedPlacement.has_value() &&
                    (! savedPlacement.has_value() ||
                     (app._settings.windowPlacement->dpi == savedPlacement->dpi && app._settings.windowPlacement->maximized == savedPlacement->maximized &&
                      EqualRect(&app._settings.windowPlacement->normalBounds, &savedPlacement->normalBounds) != FALSE));
                Require(placementUnchanged, "RecordWindowPlacement skips updates during _diagramFullscreen");
                app._diagramFullscreen.reset();

                // AQ-BUG-07b: Execute blocks commands during sequentialSaveActive.
                app._saveConfirmSession.emplace();
                app._saveConfirmSession->sequentialSaveActive = true;
                const auto textBefore                         = app._editor->GetText();
                app.Execute(Command::New);
                Require(app._editor->GetText() == textBefore, "Command::New is blocked during sequentialSaveActive");
                app._saveConfirmSession.reset();

                // AQ-BUG-07c: Leaving FileConflictModal re-posts FileOpReady to drain queued results.
                app._activeOverlay = Application::OverlayKind::FileConflictModal;
                app.SetActiveOverlay(Application::OverlayKind::None);
                MSG readyMsg{};
                Require(PeekMessageW(&readyMsg, app.Window(), Application::FileOpReady, Application::FileOpReady, PM_REMOVE) != FALSE,
                        "exiting FileConflictModal re-posts FileOpReady");

                // AQ-BUG-07d: DxUi emits up to 32 distinct image requests per document; verify all 32 settle cleanly.
                const auto imgDir = root / L"audit-many-images";
                std::filesystem::remove_all(imgDir);
                std::filesystem::create_directories(imgDir);
                std::wstring imgDoc;
                for (unsigned i = 0u; i < 32u; ++i)
                    imgDoc += std::format(L"![img{}](missing-{}.png)\n\n", i, i);
                app.SetView(EditorView::Compose);
                Require(app.SetDocument(imgDoc, imgDir / L"doc.md"), "seed 32 distinct image requests with base path");
                app.Prepare(256);
                const auto imgDeadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
                auto imgStats          = app._editor->GetImageResourceStatistics();
                while (imgStats.failedSources < 32u && std::chrono::steady_clock::now() < imgDeadline)
                {
                    app.Prepare(16);
                    app.ServiceImages();
                    imgStats = app._editor->GetImageResourceStatistics();
                    if (imgStats.failedSources < 32u)
                        std::this_thread::sleep_for(std::chrono::milliseconds(5));
                }
                Require(imgStats.imageElements == 32u && imgStats.failedSources == 32u && imgStats.pendingSources == 0u,
                        "image loader drains all 32 distinct document image requests cleanly");

                // Detach UI host (simulating DrainingForClose) and send NC hit-test messages.
                // Use HTNOWHERE so DefWindowProcW does not enter a modal HTCLOSE mouse-capture loop.
                const HWND hwnd = app.Window();
                app._host.Detach();
                Require(SendMessageW(hwnd, WM_NCHITTEST, 0, MAKELPARAM(100, 10)) != HTCLOSE,
                        "WM_NCHITTEST after host detach never returns HTCLOSE from dangling controls");
                (void)SendMessageW(hwnd, WM_NCLBUTTONDOWN, HTNOWHERE, MAKELPARAM(100, 10));
                Require(foreground.NeverAcquiredForeground(), "teardown hit-test stays hidden");
            }
        });
    }
};

void RegisterSplitEditingTests(const std::filesystem::path& root, const std::function<void(std::string_view, const std::function<void()>&)>& test)
{
    SplitEditingProbe::RegisterTests(root, test);
    SplitEditingProbe::RegisterAuditTests(root, test);
}
} // namespace RedTilde
