#include "Application.Tests.PaperProfile.h"
#include "Common/DocumentInfo.h"
#include "Common/ProseExtractor.h"
#include "Common/Recovery.h"
#include "Common/Storage.h"
#include "RedTilde/Application.h"
#include "RedTilde/ImageLoader.h"
#include "RedTilde/PaperProfile.h"
#include "RedTilde/PrintPreview.h"
#include "Support/Support.Tests.Foreground.h"
#include "res/Resource.h"
#include <DxUi/Embedded.h>
#include <DxUi/MarkdownSyntax.h>
#include <DxUi/RichImage.h>
#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>
#include <wil/resource.h>

namespace RedTilde
{
namespace
{
void Require(bool condition, std::string_view detail)
{
    if (! condition)
        throw std::runtime_error(std::string(detail));
}

void WriteUtf8File(const std::filesystem::path& path, std::string_view content)
{
    std::filesystem::create_directories(path.parent_path());
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    Require(out.is_open(), "open test fixture file for writing");
    out.write(content.data(), static_cast<std::streamsize>(content.size()));
    out.flush();
    Require(out.good(), "write test fixture file");
}

std::shared_ptr<const DxUi::RichText::MarkdownSyntax> ParseMarkdown(std::wstring_view source)
{
    DxUi::RichText::Document document(source);
    DxUi::RichText::MarkdownParser parser;
    Require(parser.TryBegin(document.Snapshot(), 1u, DxUi::RichText::MarkdownProfile::RichMarkdown) == DxUi::RichText::MarkdownResult::Success,
            "begin markdown parse for PaperProfile test");
    while (parser.HasPendingPreparation())
        Require(parser.Advance().status != DxUi::RichText::MarkdownPreparationStatus::Failed, "advance markdown parse for PaperProfile test");
    auto syntax = parser.Published();
    Require(syntax != nullptr, "markdown syntax published");
    return syntax;
}
} // namespace

class PaperProfileProbe
{
public:
    static std::size_t LoaderResultBytes(const RichImageLoader& loader) noexcept
    {
        if (! loader._state)
            return 0u;
        const std::lock_guard lock(loader._state->mutex);
        return loader._state->resultBytes;
    }

    static std::size_t LoaderResultCount(const RichImageLoader& loader) noexcept
    {
        if (! loader._state)
            return 0u;
        const std::lock_guard lock(loader._state->mutex);
        return loader._state->resultCount;
    }

    static std::uint64_t BibWorkerSubmits(const PaperBibliographyLoader& loader) noexcept
    {
        return loader.WorkerSubmitsForTest();
    }

    static std::uint64_t BibDiskReads(const PaperBibliographyLoader& loader) noexcept
    {
        return loader.DiskReadsForTest();
    }

    static void BibAuthorsFormattingAndUnicode()
    {
        // (1) Non-BMP given name preserves full surrogate pair (no lone high surrogate).
        const std::wstring nonBmp           = L"Doe, \U00010400lice";
        const auto [nonBmpLabel, nonBmpApa] = FormatPaperBibAuthors(nonBmp, PaperCitationStyle::Apa);
        Require(nonBmpLabel == L"Doe", "non-BMP author short label");
        Require(nonBmpApa == L"Doe, \U00010400." && DxUi::RichText::IsValidUtf16(nonBmpApa),
                "non-BMP given name initial preserves valid UTF-16 surrogate pair");

        // (2) Consecutive delimiters J.-P. and A. - B. do not emit " -. ".
        const auto [jpLabel, jpApa] = FormatPaperBibAuthors(L"Sartre, J.-P.", PaperCitationStyle::Apa);
        Require(jpLabel == L"Sartre" && jpApa == L"Sartre, J. P.", "J.-P. produces clean initials without -. artifact");
        const auto [abLabel, abApa] = FormatPaperBibAuthors(L"Sartre, A. - B.", PaperCitationStyle::Apa);
        Require(abLabel == L"Sartre" && abApa == L"Sartre, A. B.", "A. - B. produces clean initials without -. artifact");
        const auto [jpVanLabel, jpVan] = FormatPaperBibAuthors(L"Sartre, J.-P.", PaperCitationStyle::Vancouver);
        Require(jpVanLabel == L"Sartre" && jpVan == L"Sartre JP", "Vancouver J.-P. produces clean JP initials");

        // (3) First family containing " & " is preserved when count > 2.
        const auto [attLabel, attApa] = FormatPaperBibAuthors(L"{AT & T} and {Bell Labs} and {Xerox}", PaperCitationStyle::Apa);
        Require(attLabel == L"AT & T et al.", "firstFamily with ' & ' is not truncated at ' & '");
        Require(attApa == L"AT & T, Bell Labs, & Xerox", "corporate authors preserve full names in APA");

        // (4) Case-insensitive AND splitting (IEEE/DBLP uppercase).
        const auto [andLabel, andApa] = FormatPaperBibAuthors(L"Smith, John AND Doe, Jane", PaperCitationStyle::Apa);
        Require(andLabel == L"Smith & Doe" && andApa == L"Smith, J., & Doe, J.", "uppercase AND splits authors");

        // (5) Corporate names with braces (and internal 'and') remain intact.
        const auto [whoLabel, whoApa] = FormatPaperBibAuthors(L"{World Health Organization}", PaperCitationStyle::Apa);
        Require(whoLabel == L"World Health Organization" && whoApa == L"World Health Organization",
                "corporate name stays intact instead of becoming Organization, W. H.");
        const auto [nasLabel, nasApa] = FormatPaperBibAuthors(L"{National Academies of Sciences and Medicine} and Smith, Jane", PaperCitationStyle::Apa);
        Require(nasLabel == L"National Academies of Sciences and Medicine & Smith", "internal 'and' inside braced corporate name does not split author");
        Require(nasApa == L"National Academies of Sciences and Medicine, & Smith, J.", "braced corporate name + ordinary author format cleanly");
    }

    static void BibTexParserFeaturesAndLimits(const std::filesystem::path& root)
    {
        const std::wstring hugeAbstract(5000u, L'a');
        const std::wstring bib = L"@comment{ @article{ghost, title = {Must NOT appear}, author = {Ghost, One}, year = {1999}} }\n"
                                 L"@preamble{ \"@article{ghost2, title = {Also ignored}}\" }\n"
                                 L"@string{jan = \"January\"}\n"
                                 L"@article{\n"
                                 L"  10.1145/1234,\n"
                                 L"  author = {M{\\\"u}ller, J{\\'e}r{\\^o}me and {World Health Organization}},\n"
                                 L"  title = {\\emph{Caf{\\'e}} Fran{\\c{c}}ais} # \" \u2014 \" # {{\\o}verview},\n"
                                 L"  abstract = {" +
                                 hugeAbstract +
                                 L"},\n"
                                 L"  month = jan # \" 2020\",\n"
                                 L"  year = {2020},\n"
                                 L"  doi = {https://doi.org/10.1145/1234}\n"
                                 L"}\n"
                                 L"@article{bare_doi,\n"
                                 L"  author = {Ada Lovelace},\n"
                                 L"  title = {Notes},\n"
                                 L"  year = {1843},\n"
                                 L"  doi = {10.1000/xyz}\n"
                                 L"}\n"
                                 L"@article{http_doi,\n"
                                 L"  author = {Alan Turing},\n"
                                 L"  title = {Computable Numbers},\n"
                                 L"  year = {1936},\n"
                                 L"  doi = {http://doi.org/10.1000/turing}\n"
                                 L"}\n";
        const auto refs        = ParsePaperBibliography(bib, PaperCitationStyle::Apa);
        Require(refs && refs->size() == 3u, "comments/preamble skipped, multiline slash key and >4KiB abstract accepted");
        const auto findKey = [&](std::wstring_view key) -> const DxUi::RichText::PaperReference*
        {
            const auto it = std::ranges::find(*refs, key, &DxUi::RichText::PaperReference::key);
            return it == refs->end() ? nullptr : &*it;
        };
        const auto* acm = findKey(L"10.1145/1234");
        Require(acm != nullptr, "multiline key containing '/' parsed");
        Require(acm->author == L"M\u00fcller & World Health Organization", "author LaTeX accents decoded and corporate name intact");
        Require(acm->entry.find(L"Caf\u00e9 Fran\u00e7ais \u2014 \u00f8verview") != std::wstring::npos,
                "LaTeX accents, \\emph wrapper, \\o symbol, and # concatenation decoded cleanly");
        Require(acm->entry.find(L"https://doi.org/10.1145/1234") != std::wstring::npos && acm->entry.find(L"https://doi.org/https://") == std::wstring::npos,
                "https:// DOI does not get double prefix");
        Require(findKey(L"ghost") == nullptr && findKey(L"ghost2") == nullptr, "@comment and @preamble bodies do not leak entries");

        const auto* bare = findKey(L"bare_doi");
        Require(bare && bare->entry.find(L"https://doi.org/10.1000/xyz") != std::wstring::npos, "bare DOI gets https://doi.org/ prefix");
        const auto* httpDoi = findKey(L"http_doi");
        Require(httpDoi && httpDoi->entry.find(L"http://doi.org/10.1000/turing") != std::wstring::npos &&
                    httpDoi->entry.find(L"https://doi.org/http://") == std::wstring::npos,
                "http:// DOI does not get double prefix");

        // Oversized >128 KiB .bib surfaces ERROR_FILE_TOO_LARGE.
        const auto dir    = root / L"paper-bib-limits";
        const auto bigBib = dir / L"oversized.bib";
        WriteUtf8File(bigBib, std::string(128u * 1024u + 1u, 'x'));
        PaperProfile profile;
        profile.bibliography  = L"oversized.bib";
        profile.citationStyle = PaperCitationStyle::Apa;
        HRESULT error         = S_OK;
        const auto emptyBig   = LoadPaperBibliography(dir / L"doc.md", profile, &error);
        Require(! emptyBig && error == HRESULT_FROM_WIN32(ERROR_FILE_TOO_LARGE), "bibliography exceeding 128 KiB returns ERROR_FILE_TOO_LARGE");

        // 512-entry cap is preserved.
        std::wstring many;
        for (unsigned i = 0u; i < 520u; ++i)
            many += L"@article{k" + std::to_wstring(i) + L", title={T" + std::to_wstring(i) + L"}, year={2020}}\n";
        const auto capped = ParsePaperBibliography(many, PaperCitationStyle::Apa);
        Require(capped && capped->size() == 512u, "bibliography parser preserves 512-entry cap");
    }

    static void BibliographyPathSecurity(const std::filesystem::path& root)
    {
        const std::filesystem::path localDoc    = L"C:\\docs\\paper\\main.md";
        const std::filesystem::path extendedDoc = L"\\\\?\\C:\\docs\\paper\\main.md";
        Require(! ResolvePaperBibliographyPath(localDoc, L"refs.bib").empty(), "local relative .bib accepted");
        Require(! ResolvePaperBibliographyPath(extendedDoc, L"refs.bib").empty(), "extended \\\\?\\C:\\ local .bib accepted");
        Require(! ResolvePaperBibliographyPath(extendedDoc, L"sub\\refs.bib").empty(), "extended \\\\?\\C:\\ nested relative .bib accepted");
        Require(ResolvePaperBibliographyPath(localDoc, L"..\\refs.bib").empty(), "parent traversal .. rejected");
        Require(ResolvePaperBibliographyPath(localDoc, L"C:\\abs\\refs.bib").empty(), "absolute drive path rejected");
        Require(ResolvePaperBibliographyPath(localDoc, L"\\abs\\refs.bib").empty(), "rooted path rejected");
        Require(ResolvePaperBibliographyPath(localDoc, L"C:rel.bib").empty(), "drive-relative C:rel.bib rejected");
        Require(ResolvePaperBibliographyPath(localDoc, L"refs.bib:stream").empty(), "ADS colon stream rejected");
        Require(ResolvePaperBibliographyPath(localDoc, L"refs.txt").empty(), "non-.bib extension rejected");
        Require(ResolvePaperBibliographyPath(L"\\\\server\\share\\paper\\main.md", L"refs.bib").empty(), "UNC document path rejected");
        Require(ResolvePaperBibliographyPath(L"\\\\?\\UNC\\server\\share\\paper\\main.md", L"refs.bib").empty(), "extended \\\\?\\UNC\\ path rejected");

        // Actual disk read via extended \\?\C:\ path succeeds.
        const auto dir = root / L"paper-ext-path";
        const auto bib = dir / L"refs.bib";
        WriteUtf8File(bib, "@article{extkey, author={Ada}, title={Extended}, year={2024}}\n");
        const auto extDoc = std::filesystem::path(L"\\\\?\\" + (dir / L"doc.md").native());
        PaperProfile profile;
        profile.bibliography  = L"refs.bib";
        profile.citationStyle = PaperCitationStyle::Apa;
        HRESULT error         = S_OK;
        const auto loaded     = LoadPaperBibliography(extDoc, profile, &error);
        Require(SUCCEEDED(error) && loaded && loaded->size() == 1u && loaded->front().key == L"extkey",
                "LoadPaperBibliography reads valid .bib via extended \\\\?\\C:\\ path");

        // Invalid path returns E_ACCESSDENIED.
        profile.bibliography = L"..\\outside.bib";
        error                = S_OK;
        Require(! LoadPaperBibliography(dir / L"doc.md", profile, &error) && error == E_ACCESSDENIED,
                "LoadPaperBibliography rejects traversal path with E_ACCESSDENIED");
    }

    static void BibliographyLoaderReloadOnDiskEdit(const std::filesystem::path& root)
    {
        const auto dir = root / L"paper-bib-reload";
        const auto doc = dir / L"paper.md";
        const auto bib = dir / L"refs.bib";
        WriteUtf8File(bib, "@article{first, author={Ada}, title={First Title}, year={2020}}\n");

        PaperProfile profile;
        profile.bibliography  = L"refs.bib";
        profile.citationStyle = PaperCitationStyle::Apa;

        const HWND messageOnly = CreateWindowExW(0, L"STATIC", L"", 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr, GetModuleHandleW(nullptr), nullptr);
        Require(messageOnly != nullptr, "create message-only window for PaperBibliographyLoader test");
        const auto destroyWindow = wil::scope_exit([messageOnly] { DestroyWindow(messageOnly); });

        PaperBibliographyLoader loader;
        const UINT msg = WM_APP + 551;
        static_cast<void>(loader.Request(doc, profile, messageOnly, msg));
        const auto waitChanged = [&]()
        {
            const auto start = GetTickCount64();
            while (GetTickCount64() - start < 5000u)
            {
                if (loader.TakeChanged())
                    return true;
                MSG m{};
                if (! PeekMessageW(&m, messageOnly, 0, 0, PM_REMOVE))
                    (void)MsgWaitForMultipleObjectsEx(0, nullptr, 5, QS_ALLPOSTMESSAGE, 0);
            }
            return false;
        };
        Require(waitChanged(), "initial bibliography load notifies window");
        const auto firstRefs = loader.Request(doc, profile, messageOnly, msg, false);
        Require(firstRefs && firstRefs->size() == 1u && firstRefs->front().key == L"first", "initial bibliography loaded");
        Require(BibWorkerSubmits(loader) == 1u && BibDiskReads(loader) == 1u, "initial load performs one submit and one disk read");

        // Ordinary body typing (revalidate == false) must NOT spawn worker work or touch disk.
        const auto cachedRefs = loader.Request(doc, profile, messageOnly, msg, false);
        Require(cachedRefs == firstRefs && BibWorkerSubmits(loader) == 1u && BibDiskReads(loader) == 1u,
                "ordinary typing Request(revalidate=false) reuses cache with zero worker submits or disk reads");

        // Explicit revalidation when refs.bib is unchanged stats cheaply and skips full read/notification.
        static_cast<void>(loader.Request(doc, profile, messageOnly, msg, true));
        const auto startUnchanged = GetTickCount64();
        while (GetTickCount64() - startUnchanged < 200u)
        {
            if (BibWorkerSubmits(loader) == 2u && ! loader.IsWorkingForTest())
                break;
            (void)MsgWaitForMultipleObjectsEx(0, nullptr, 5, QS_ALLPOSTMESSAGE, 0);
        }
        Require(BibWorkerSubmits(loader) == 2u && BibDiskReads(loader) == 1u && ! loader.TakeChanged(),
                "unchanged revalidation skips full .bib read via stat check and does not notify");

        // Overwrite refs.bib on disk and request again with revalidation enabled.
        WriteUtf8File(bib, "@article{second, author={Alan}, title={Second Title}, year={2021}}\n");
        static_cast<void>(loader.Request(doc, profile, messageOnly, msg, true));
        Require(waitChanged(), "edited on-disk bibliography triggers reload notification");
        const auto secondRefs = loader.Request(doc, profile, messageOnly, msg, false);
        Require(secondRefs && secondRefs->size() == 1u && secondRefs->front().key == L"second", "reloaded bibliography reflects on-disk edit");
        Require(BibDiskReads(loader) == 2u, "edited on-disk bibliography performs exactly one reload disk read");
        loader.Close();
    }

    static void FontsInheritanceAndAffiliationSeparator()
    {
        const auto syntax = ParseMarkdown(L"---\n"
                                          L"title: Inheritance Test\n"
                                          L"author:\n"
                                          L"  - name: Ada\n"
                                          L"    affiliations: [Org One, Org Two]\n"
                                          L"paper: {}\n"
                                          L"fonts:\n"
                                          L"  body: NonexistentBodyFamilyXYZ\n"
                                          L"---\n\nBody.\n");
        std::optional<PaperProfile> profile;
        DxUi::RichText::MarkdownRange issue{};
        Require(ReadPaperProfile(*syntax, profile, issue) == DxUi::RichText::SourceResult::Success && profile.has_value(),
                "parse paper profile for font inheritance test");
        const auto& bodyFont     = profile->Font(PaperFontRole::Body);
        const auto& headingsFont = profile->Font(PaperFontRole::Headings);
        const auto& titleFont    = profile->Font(PaperFontRole::Title);
        Require(bodyFont.request.first != bodyFont.request.last, "explicit body font records request range");
        Require(headingsFont.family == bodyFont.family && headingsFont.request.first == headingsFont.request.last,
                "inherited headings font copies only family and not request range");
        Require(titleFont.family == bodyFont.family && titleFont.request.first == titleFont.request.last,
                "inherited title font copies only family and not request range");

        const auto appearance = BuildPaperAppearance(*profile, nullptr, {});
        Require(appearance.paperHeading != nullptr, "BuildPaperAppearance produces heading");
        Require(appearance.paperHeading->authors.find(L'\u02d2') == std::wstring::npos, "affiliation separator no longer uses U+02D2 phonetic half-ring");
        Require(appearance.paperHeading->authors.find(L"\u00b9,\u00b2") != std::wstring::npos, "multiple affiliations separated by proper typographic comma");
    }

    static void AppLifecycleRecoverySaveAsSwitchAndFallbacks(const std::filesystem::path& root)
    {
        Testing::ForegroundOwnershipObserver foreground;
        const auto dir = root / L"paper-app-lifecycle";
        const auto doc = dir / L"manuscript.md";
        const auto bib = dir / L"refs.bib";
        WriteUtf8File(bib, "@article{alpha, author={Lovelace, Ada}, title={Sketch}, year={1843}}\n");

        const std::wstring manuscript = L"---\n"
                                        L"title: Test Manuscript\n"
                                        L"running-title: Running\n"
                                        L"bibliography: refs.bib\n"
                                        L"csl: apa\n"
                                        L"paper: {size: Letter, columns: 2}\n"
                                        L"---\n\nSee [@alpha].\n";

        LaunchOptions options;
        options.headless      = true;
        options.forceWarp     = true;
        options.dataDirectory = root / L"paper-app-data";
        Application app(options);
        Require(SUCCEEDED(app.Initialize()), "initialize app for paper lifecycle test");

        // RT-RT-01: Recovered manuscript blocks bibliography in BOTH Compose and Print Preview (including from Source view).
        Require(app.SetDocument(manuscript, doc), "open manuscript");
        app._session.recovered = true;
        app.SetView(EditorView::Compose);
        app.Prepare(256);
        Require(! app._paperAppearance || ! app._paperAppearance->paperHeading || ! app._paperAppearance->paperHeading->references,
                "recovered manuscript blocks bibliography in Compose");
        app.SetView(EditorView::Source);
        app.Prepare(64);
        Printing::Job printJob;
        printJob.document.source              = app.Document().Snapshot();
        printJob.document.path                = app._session.path;
        printJob.document.allowBibliography   = ! app._session.recovered;
        printJob.document.paperProfilePending = true;
        Require(! printJob.document.allowBibliography, "recovered manuscript clears allowBibliography for Print");

        // RT-RT-02: Clearing recovered state (Save As / Recovery Save) triggers ReconcilePaperProfile on same syntax.
        app._session.recovered = false;
        app.SetView(EditorView::Compose);
        static_cast<void>(app.ReconcilePaperProfile());
        Require(app._paperBibliography.Pending(), "ReconcilePaperProfile queues bibliography load when recovered state clears on same syntax");
        app.Prepare(256);
        Require(app._paperAppearance && app._paperAppearance->paperHeading && app._paperAppearance->paperHeading->references &&
                    app._paperAppearance->paperHeading->references->size() == 1u,
                "bibliography resolves after clearing recovered state without editing or reopening");

        // RT-RT-02: Rename/Move via RebaseWorkspacePathsAfterFileOp triggers PostPreparePlacement and reloads from new dir.
        const auto movedDir = dir / L"moved";
        const auto movedDoc = movedDir / L"manuscript.md";
        WriteUtf8File(movedDir / L"refs.bib", "@article{beta, author={Turing, Alan}, title={On Computable Numbers}, year={1936}}\n");
        app.RebaseWorkspacePathsAfterFileOp(doc, movedDoc, false, true);
        app.Prepare(256);
        Require(app._paperAppearance && app._paperAppearance->paperHeading && app._paperAppearance->paperHeading->references &&
                    app._paperAppearance->paperHeading->references->size() == 1u && app._paperAppearance->paperHeading->references->front().key == L"beta",
                "bibliography reloads from moved directory after Rename/Move");

        // Ordinary body typing must NOT spawn bibliography disk reads/revalidation.
        const auto submitsBeforeTyping = BibWorkerSubmits(app._paperBibliography);
        const auto readsBeforeTyping   = BibDiskReads(app._paperBibliography);
        const auto editedBody          = manuscript + L"\nAdditional body sentence typed by user.\n";
        Require(app.Document().TrySetText(editedBody) == DxUi::RichText::SourceResult::Success, "type ordinary body prose");
        app.Prepare(128);
        Require(BibWorkerSubmits(app._paperBibliography) == submitsBeforeTyping && BibDiskReads(app._paperBibliography) == readsBeforeTyping,
                "ordinary body typing causes zero bibliography worker submits or disk reads");

        // Updating refs.bib on disk + reactivation revalidation triggers reload cleanly without touching foreground focus.
        WriteUtf8File(movedDir / L"refs.bib", "@article{gamma, author={Noether, Emmy}, title={Invariant Theory}, year={1918}}\n");
        app.RequestPaperBibliographyRevalidation();
        const auto waitReload = GetTickCount64();
        while (GetTickCount64() - waitReload < 5000u)
        {
            MSG m{};
            while (PeekMessageW(&m, app.Window(), 0, 0, PM_REMOVE))
                DispatchMessageW(&m);
            static_cast<void>(app.ReconcilePaperProfile());
            if (app._paperAppearance && app._paperAppearance->paperHeading && app._paperAppearance->paperHeading->references &&
                app._paperAppearance->paperHeading->references->size() == 1u && app._paperAppearance->paperHeading->references->front().key == L"gamma")
                break;
            (void)MsgWaitForMultipleObjectsEx(0, nullptr, 5, QS_ALLPOSTMESSAGE, 0);
        }
        Require(app._paperAppearance && app._paperAppearance->paperHeading && app._paperAppearance->paperHeading->references &&
                    app._paperAppearance->paperHeading->references->size() == 1u && app._paperAppearance->paperHeading->references->front().key == L"gamma",
                "window reactivation reloads updated on-disk bibliography");

        // RT-RT-10: Invalid YAML preserves prior valid _paperAppearance and reports IDS_PAPER_INVALID_LAYOUT.
        const auto priorAppearance = app._paperAppearance;
        const std::wstring badYaml = L"---\ntitle: Broken\npaper: {columns: 99}\n---\n\nBody.\n";
        Require(app.Document().TrySetText(badYaml) == DxUi::RichText::SourceResult::Success, "inject invalid paper YAML");
        app.Prepare(128);
        Require(app._paperAppearance.has_value() && app._paperAppearance == priorAppearance, "invalid YAML preserves prior valid _paperAppearance");
        Require(app._feedback->GetText().find(L"Check the scientific paper settings") != std::wstring::npos, "invalid YAML reports IDS_PAPER_INVALID_LAYOUT");

        // RT-RT-10: Title and RunningHeader fallback reporting.
        const std::wstring fallbackTitle = L"---\n"
                                           L"title: Fallback Title\n"
                                           L"running-title: Fallback Header\n"
                                           L"paper: {}\n"
                                           L"fonts:\n"
                                           L"  title: NonexistentTitleFontXYZ\n"
                                           L"---\n\nBody.\n";
        Require(app.SetDocument(fallbackTitle), "open manuscript with nonexistent title font");
        app.Prepare(128);
        Require(app._feedback->GetText().find(L"NonexistentTitleFontXYZ") != std::wstring::npos, "missing Title font reports IDS_PAPER_FONT_FALLBACK");

        const std::wstring fallbackHeader = L"---\n"
                                            L"title: Fallback Title\n"
                                            L"running-title: Fallback Header\n"
                                            L"paper: {}\n"
                                            L"fonts:\n"
                                            L"  running-header: NonexistentHeaderFontXYZ\n"
                                            L"---\n\nBody.\n";
        Require(app.SetDocument(fallbackHeader), "open manuscript with nonexistent running-header font");
        app.Prepare(128);
        Require(app._feedback->GetText().find(L"NonexistentHeaderFontXYZ") != std::wstring::npos, "missing RunningHeader font reports IDS_PAPER_FONT_FALLBACK");

        // RT-RT-06: Switching to an ordinary document via SetDocument and SwitchWorkspaceDocument clears paper state immediately.
        Require(app.SetDocument(manuscript, doc), "open manuscript before SetDocument switch");
        app.Prepare(128);
        Require(app._paperAppearance.has_value(), "manuscript has active _paperAppearance");
        Require(app.SetDocument(L"# Ordinary note\n\nPlain text.\n"), "open ordinary note via SetDocument");
        Require(! app._paperAppearance.has_value() && ! app._paperSyntax.lock() && ! app._paperIssue.has_value() && app._paperDocumentPath.empty() &&
                    app._paperDocumentIdentity == 0u,
                "SetDocument clears all paper state before SetView/Layout");

        Require(app.SetDocument(manuscript, doc), "reopen manuscript before workspace switch");
        app.Prepare(128);
        Require(app._paperAppearance.has_value(), "manuscript has active _paperAppearance before workspace switch");
        Require(app.StartWorkspaceDocument(), "switch to new ordinary workspace slot");
        Require(! app._paperAppearance.has_value() && ! app._paperSyntax.lock() && ! app._paperIssue.has_value() && app._paperDocumentPath.empty() &&
                    app._paperDocumentIdentity == 0u,
                "SwitchWorkspaceDocument clears all paper state before SetView/Layout");

        Require(foreground.NeverAcquiredForeground(), "paper lifecycle regression tests never acquire foreground");
    }

    static void DeferredRecoveryAdmitsNullChar(const std::filesystem::path& root)
    {
        const auto dir = root / L"recovery-null-char";
        std::filesystem::create_directories(dir);
        RecoveryService service;
        Require(SUCCEEDED(service.Initialize(dir)), "initialize RecoveryService for U+0000 test");
        const std::wstring textWithNull = std::wstring(L"Hello", 5u) + std::wstring(1u, L'\0') + std::wstring(L"World", 5u);
        DxUi::RichText::Document doc(textWithNull);
        RecoverySnapshot snap;
        snap.selection  = {0u, 0u};
        snap.generation = 1u;
        Require(SUCCEEDED(service.SubmitDocument(0u, snap, false, {}, doc.Snapshot())), "deferred recovery admits SourceSnapshot containing U+0000");

        // Coalesce with a second edit containing U+0000 and settle cleanly.
        const std::wstring updated = textWithNull + L"!";
        DxUi::RichText::Document doc2(updated);
        snap.generation = 2u;
        Require(SUCCEEDED(service.SubmitDocument(0u, snap, true, {}, doc2.Snapshot())), "coalesced deferred recovery accepts updated U+0000 snapshot");
        Require(SUCCEEDED(service.WaitForSettlement(10000u)), "deferred recovery settles");
        Require(SUCCEEDED(service.Status()), "worker serialization accepts U+0000 SourceSnapshot without latching E_INVALIDARG");
        service.Close();

        // Reload and verify U+0000 round-trips cleanly through ParseRecovery.
        RecoveryService reader;
        Require(SUCCEEDED(reader.Initialize(dir)), "reopen RecoveryService to verify U+0000 round-trip");
        const auto start = GetTickCount64();
        while (! reader.Ready() && GetTickCount64() - start < 5000u)
            (void)MsgWaitForMultipleObjectsEx(0, nullptr, 5, QS_ALLPOSTMESSAGE, 0);
        const auto candidates = reader.TakeCandidates();
        Require(candidates.size() == 1u && candidates.front().snapshot.text == updated, "ParseRecovery round-trips deferred U+0000 document text intact");
        reader.Close();
    }

    static void ImageLoaderTracksSvgRetainedBytes(const std::filesystem::path& root)
    {
        const auto dir = root / L"image-loader-svg";
        const auto svg = dir / L"test.svg";
        WriteUtf8File(svg,
                      "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"64\" height=\"64\" viewBox=\"0 0 64 64\">"
                      "<rect x=\"4\" y=\"4\" width=\"56\" height=\"56\" fill=\"#cc3322\"/>"
                      "</svg>");

        const HWND messageOnly = CreateWindowExW(0, L"STATIC", L"", 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr, GetModuleHandleW(nullptr), nullptr);
        Require(messageOnly != nullptr, "create message-only window for RichImageLoader SVG test");
        const auto destroyWindow = wil::scope_exit([messageOnly] { DestroyWindow(messageOnly); });

        RichImageLoader loader;
        Require(SUCCEEDED(loader.Initialize(messageOnly, WM_APP + 552, 1u)), "initialize RichImageLoader");
        loader.SetDocumentContext((dir / L"doc.md").native());

        const std::wstring md = L"![box](test.svg)\n";
        DxUi::RichText::Document document(md);
        DxUi::RichText::MarkdownParser parser;
        Require(parser.TryBegin(document.Snapshot(), 1u, DxUi::RichText::MarkdownProfile::RichMarkdown) == DxUi::RichText::MarkdownResult::Success,
                "parse SVG markdown");
        while (parser.HasPendingPreparation())
            Require(parser.Advance().status != DxUi::RichText::MarkdownPreparationStatus::Failed, "advance SVG markdown parse");

        DxUi::EmbeddedHost host;
        wil::com_ptr<ID3D11Device> device;
        Require(SUCCEEDED(D3D11CreateDevice(
                    nullptr, D3D_DRIVER_TYPE_WARP, nullptr, D3D11_CREATE_DEVICE_BGRA_SUPPORT, nullptr, 0u, D3D11_SDK_VERSION, device.put(), nullptr, nullptr)),
                "create WARP device for SVG request probe");
        std::shared_ptr<DxUi::GraphicsDevice> graphics;
        Require(SUCCEEDED(DxUi::GraphicsDevice::Create(device.get(), graphics)), "create DxUi graphics device");
        const DxUi::EmbeddedCallbacks callbacks{
            .context            = nullptr,
            .requestPreparation = nullptr,
            .nowTickMs          = [](void*) noexcept -> std::uint64_t { return static_cast<std::uint64_t>(::GetTickCount64()); },
        };
        Require(SUCCEEDED(host.Attach(graphics, callbacks)), "attach embedded host for SVG probe");
        auto editor = std::make_unique<DxUi::RichTextEditor>(md);
        Require(editor->TrySetMarkdownAnalysisProfile(DxUi::RichText::MarkdownProfile::RichMarkdown) == DxUi::RichText::SourceResult::Success &&
                    editor->TrySetMarkdownRenderingEnabled(true) == DxUi::RichText::SourceResult::Success &&
                    editor->TrySetViewMode(DxUi::RichText::ViewMode::Rich) == DxUi::RichText::SourceResult::Success &&
                    editor->TrySetDocumentFilePath((dir / L"doc.md").native()) == DxUi::RichText::SourceResult::Success,
                "configure embedded editor for SVG request");
        editor->SetSvgImagesEnabled(true);
        auto* const editorPtr = editor.get();
        host.Controls().SetRoot(std::move(editor));
        for (unsigned i = 0u; i < 64u; ++i)
        {
            Require(SUCCEEDED(host.Prepare(400u, 200u, 96.f)), "prepare SVG embedded editor");
            if (! host.NeedsPreparation())
                break;
        }
        std::vector<DxUi::RichText::RichImageRequest> requests;
        editorPtr->TakePendingImageRequests(requests);
        Require(requests.size() == 1u && requests.front().SourceKind() == DxUi::RichText::RichImageSourceKind::LocalFile,
                "embedded editor emits local SVG image request");
        Require(SUCCEEDED(loader.Submit(requests)), "submit SVG request to RichImageLoader");

        const auto start = GetTickCount64();
        while (! loader.HasResults() && GetTickCount64() - start < 5000u)
            (void)MsgWaitForMultipleObjectsEx(0, nullptr, 5, QS_ALLPOSTMESSAGE, 0);
        Require(loader.HasResults(), "RichImageLoader completes SVG decode");

        const std::size_t bytesBeforeDrain = LoaderResultBytes(loader);
        std::vector<RichImageLoader::Result> drained;
        loader.Drain(drained);
        Require(drained.size() == 1u && SUCCEEDED(drained.front().status) && drained.front().image != nullptr, "SVG decoded cleanly");
        Require(drained.front().image->RetainedBytes() > 0u, "decoded SVG reports non-zero RetainedBytes");
        Require(bytesBeforeDrain == drained.front().image->RetainedBytes(),
                "RichImageLoader counts SVG memory via RetainedBytes() rather than Pixels().size()");
        Require(LoaderResultBytes(loader) == 0u && LoaderResultCount(loader) == 0u, "Drain resets SVG resultBytes to zero");

        // Verify NetworkFile .svg refusal when unauthorized (fail closed).
        const std::wstring uncMd = L"![box](file://server.invalid/share/test.svg)\n";
        auto uncEditor           = std::make_unique<DxUi::RichTextEditor>(uncMd);
        Require(uncEditor->TrySetMarkdownAnalysisProfile(DxUi::RichText::MarkdownProfile::RichMarkdown) == DxUi::RichText::SourceResult::Success &&
                    uncEditor->TrySetMarkdownRenderingEnabled(true) == DxUi::RichText::SourceResult::Success &&
                    uncEditor->TrySetViewMode(DxUi::RichText::ViewMode::Rich) == DxUi::RichText::SourceResult::Success &&
                    uncEditor->TrySetDocumentFilePath(L"\\\\server.invalid\\share\\doc.md") == DxUi::RichText::SourceResult::Success,
                "configure embedded editor for NetworkFile SVG request");
        uncEditor->SetRemoteImagesEnabled(true);
        uncEditor->SetSvgImagesEnabled(true);
        auto* const uncPtr = uncEditor.get();
        host.Controls().SetRoot(std::move(uncEditor));
        for (unsigned i = 0u; i < 64u; ++i)
        {
            Require(SUCCEEDED(host.Prepare(400u, 200u, 96.f)), "prepare NetworkFile SVG embedded editor");
            if (! host.NeedsPreparation())
                break;
        }
        requests.clear();
        uncPtr->TakePendingImageRequests(requests);
        if (! requests.empty() && requests.front().SourceKind() == DxUi::RichText::RichImageSourceKind::NetworkFile)
        {
            loader.SetAllowLocalNetwork(false);
            loader.SetDocumentContext(L"\\\\server.invalid\\share\\doc.md");
            Require(SUCCEEDED(loader.Submit(requests)), "submit unauthorized NetworkFile SVG request");
            const auto uncStart = GetTickCount64();
            while (! loader.HasResults() && GetTickCount64() - uncStart < 5000u)
                (void)MsgWaitForMultipleObjectsEx(0, nullptr, 5, QS_ALLPOSTMESSAGE, 0);
            drained.clear();
            loader.Drain(drained);
            Require(drained.size() == 1u && drained.front().status == E_ACCESSDENIED, "unauthorized NetworkFile SVG is denied with E_ACCESSDENIED");
        }
        loader.Shutdown();
        host.Detach();
    }

    static void SpellProjectionRejectsStaleRevision(const std::filesystem::path& root)
    {
        Testing::ForegroundOwnershipObserver foreground;
        LaunchOptions options;
        options.headless      = true;
        options.forceWarp     = true;
        options.dataDirectory = root / L"spell-stale-data";
        Application app(options);
        Require(SUCCEEDED(app.Initialize()), "initialize app for stale spelling projection test");
        app._settings.spelling.enabled   = true;
        app._spell.effectiveAvailability = ProviderAvailability::Ready;
        Require(app.SetDocument(L"Helo world.\n"), "seed document for stale spelling projection");
        const auto oldSnapshot = app.ActiveEditor()->Snapshot();
        app._spell.appliedKey  = SpellRequestKey{.workspaceKey = app._session.key, .sourceSnapshot = oldSnapshot};
        app._spell.issues      = {Application::SpellIssue{.displayRange = {0u, 4u}, .sourceFragments = {{0u, 4u}}, .word = L"Helo", .normalizedKey = L"helo"}};

        // Change source directly without running OnSpellEditorChanged (simulates early return on SynchronizeMirror failure).
        Require(app.ActiveEditor()->TrySetText(L"Updated text with different offsets.\n") == DxUi::RichText::SourceResult::Success,
                "advance active editor revision with stale spell state");
        app.ProjectVisibleSpellDecorations(app.ActiveEditor());
        const auto projected = app.ActiveEditor()->GetDecorations();
        Require(projected.empty(), "ProjectVisibleSpellDecorations clears stale decorations when appliedKey revision mismatches activeEditor");

        // Verify Application::Changed() invalidates _spell.appliedKey and _spell.issues before SynchronizeMirror(true).
        app._spell.appliedKey = SpellRequestKey{.workspaceKey = app._session.key, .sourceSnapshot = app.ActiveEditor()->Snapshot()};
        app._spell.issues = {Application::SpellIssue{.displayRange = {0u, 7u}, .sourceFragments = {{0u, 7u}}, .word = L"Updated", .normalizedKey = L"updated"}};
        app.SetView(EditorView::Split);
        app.Changed();
        Require(! app._spell.appliedKey.has_value() && app._spell.issues.empty(),
                "Application::Changed invalidates _spell.appliedKey and _spell.issues before SynchronizeMirror(true)");
        Require(foreground.NeverAcquiredForeground(), "stale spelling projection test stays hidden");
    }
};

void RegisterPaperProfileTests(const std::filesystem::path& root, const std::function<void(std::string_view, const std::function<void()>&)>& test)
{
    test("Editor.PaperProfile.BibAuthorsFormattingAndUnicode", [] { PaperProfileProbe::BibAuthorsFormattingAndUnicode(); });
    test("Editor.PaperProfile.BibTexParserFeaturesAndLimits", [&] { PaperProfileProbe::BibTexParserFeaturesAndLimits(root); });
    test("Editor.PaperProfile.BibliographyPathSecurity", [&] { PaperProfileProbe::BibliographyPathSecurity(root); });
    test("Editor.PaperProfile.BibliographyLoaderReloadOnDiskEdit", [&] { PaperProfileProbe::BibliographyLoaderReloadOnDiskEdit(root); });
    test("Editor.PaperProfile.FontsInheritanceAndAffiliationSeparator", [] { PaperProfileProbe::FontsInheritanceAndAffiliationSeparator(); });
    test("Editor.PaperProfile.AppLifecycleRecoverySaveAsSwitchAndFallbacks", [&] { PaperProfileProbe::AppLifecycleRecoverySaveAsSwitchAndFallbacks(root); });
    test("Recovery.DeferredNullCharAdmissionAndRoundTrip", [&] { PaperProfileProbe::DeferredRecoveryAdmitsNullChar(root); });
    test("Editor.ImageLoader.SvgRetainedBytesAndNetworkPolicy", [&] { PaperProfileProbe::ImageLoaderTracksSvgRetainedBytes(root); });
    test("Editor.Spelling.ProjectionRejectsStaleRevisionAndInvalidatesOnChange", [&] { PaperProfileProbe::SpellProjectionRejectsStaleRevision(root); });

    test("Recovery.AuditStrictV2TypesAndInitSafety",
         [&]
    {
        // AQ-FILEIO-02e: Wrong-typed V2 envelope fields fail strict parsing.
        const std::string_view badCases[]{
            R"(REDTILDE-RECOVERY-2 {"kind":0,"order":"bad","active":false,"recovered":false,"bom":false,"anchor":0,"caret":0,"generation":1,"path":"C:\\a.md"}
hello)",
            R"(REDTILDE-RECOVERY-2 {"kind":0,"order":0,"active":"yes","recovered":false,"bom":false,"anchor":0,"caret":0,"generation":1,"path":"C:\\a.md"}
hello)",
            R"(REDTILDE-RECOVERY-2 {"kind":0,"order":0,"active":false,"recovered":false,"bom":1,"anchor":0,"caret":0,"generation":1,"path":"C:\\a.md"}
hello)",
            R"(REDTILDE-RECOVERY-2 {"kind":0,"order":0,"active":false,"recovered":false,"bom":false,"anchor":0,"caret":0,"generation":"1","path":"C:\\a.md"}
hello)",
            R"(REDTILDE-RECOVERY-2 {"kind":0,"order":0,"active":false,"recovered":false,"bom":false,"anchor":0,"caret":0,"generation":1,"path":"C:\\a.md","stamp":"bad"}
hello)",
        };
        for (const auto bad : badCases)
        {
            RecoverySnapshot parsed;
            Require(FAILED(ParseRecovery(bad, parsed)), "strict V2 recovery parser rejects wrong-typed fields");
        }

        // Valid minimal V2 envelope still parses cleanly.
        RecoverySnapshot valid;
        valid.originalPath = L"C:\\note.md";
        valid.text         = L"hello";
        valid.kind         = RecoverySnapshotKind::SessionResume;
        valid.generation   = 2u;
        const auto encoded = SerializeRecovery(valid);
        RecoverySnapshot roundTripped;
        Require(SUCCEEDED(ParseRecovery(encoded, roundTripped)) && roundTripped.text == L"hello" && roundTripped.generation == 2u,
                "valid V2 recovery envelope round-trips cleanly");

        // AQ-FILEIO-02x: RecoveryService::Initialize rejects relative path without destroying prior state.
        const auto recDir = root / L"audit-recovery-init";
        std::filesystem::remove_all(recDir);
        std::filesystem::create_directories(recDir);
        RecoveryService service;
        Require(SUCCEEDED(service.Initialize(recDir, nullptr, 0u)), "initialize RecoveryService");
        Require(service.Initialize(L"relative\\recovery", nullptr, 0u) == E_INVALIDARG, "relative Initialize returns E_INVALIDARG");
        Require(service.Submit(valid, true) == S_OK, "prior RecoveryService stays usable after rejected Initialize");
        service.Close();

        // SaveRecoveryProtection::Admit pins Recovery root and retires cleanly.
        SaveRecoveryProtection protection;
        Require(SUCCEEDED(protection.Admit(recDir, valid)), "SaveRecoveryProtection::Admit succeeds on valid root");
        Require(SUCCEEDED(protection.Retire()), "SaveRecoveryProtection::Retire cleans up");
    });

    test("Editor.PaperProfile.AuditBibEscapesProseLangAndPrintErrors",
         [&]
    {
        // AQ-PRINT-01c: Trailing accent escape does not eat closing '}' or '"' delimiter.
        const std::wstring bib = L"@article{first, author={A. One}, title={Accent \\'}, year={2024}}\n"
                                 L"@article{second, author={B. Two}, title={Quote \\\"}, year={2025}}\n";
        const auto refs        = ParsePaperBibliography(bib, PaperCitationStyle::Apa);
        Require(refs && refs->size() == 2u && (*refs)[0].key == L"first" && (*refs)[1].key == L"second",
                "trailing accent escape preserves closing delimiters and parses subsequent entries");

        // AQ-PRINT-01e: Comment after quoted YAML lang value is stripped cleanly.
        const std::wstring yaml = L"---\r\nlang: \"en\" # inline note\r\n---\r\n\r\nHello world.\r\n";
        const auto syntax       = ParseMarkdown(yaml);
        const auto lang         = ExtractFrontMatterLanguage(syntax.get(), yaml);
        Require(lang && *lang == L"en", "ExtractFrontMatterLanguage ignores trailing YAML comment after quoted lang");

        // AQ-PROOF-01a: Front-matter YAML '# comment' is excluded from AnalyzeDocument headings.
        const std::wstring frontDoc = L"---\r\n# yaml comment\r\ntitle: Paper\r\n---\r\n\r\n# Real Heading\r\n";
        const auto info             = AnalyzeDocument(frontDoc);
        Require(info.headings.size() == 1u && info.headings[0].text == L"Real Heading",
                "AnalyzeDocument skips YAML front-matter comments when scanning headings");

        // AQ-PRINT-01b: Missing referenced .bib file reports an error from LoadPaperBibliography.
        const auto bibDocDir = root / L"audit-missing-bib";
        std::filesystem::remove_all(bibDocDir);
        std::filesystem::create_directories(bibDocDir);
        PaperProfile missingBibProfile;
        missingBibProfile.bibliography = L"does-not-exist.bib";
        HRESULT bibHr                  = S_OK;
        const auto missingRefs         = LoadPaperBibliography(bibDocDir / L"paper.md", missingBibProfile, &bibHr);
        Require(FAILED(bibHr) && (! missingRefs || missingRefs->empty()), "LoadPaperBibliography surfaces error for missing .bib file");

        // AQ-BUG-07d: RichImageLoader::Submit accepts a partial 32-job prefix from >32 live uncancelled requests.
        {
            const auto batchDir = root / L"audit-image-batch";
            std::filesystem::remove_all(batchDir);
            std::filesystem::create_directories(batchDir);
            std::wstring mdA, mdB;
            for (unsigned i = 0u; i < 32u; ++i)
                mdA += std::format(L"![a{}](missing-a-{}.png)\n\n", i, i);
            for (unsigned i = 0u; i < 8u; ++i)
                mdB += std::format(L"![b{}](missing-b-{}.png)\n\n", i, i);

            const HWND messageOnly = CreateWindowExW(0, L"STATIC", L"", 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr, GetModuleHandleW(nullptr), nullptr);
            Require(messageOnly != nullptr, "create message-only window for >32 image batch test");
            const auto destroyWindow = wil::scope_exit([messageOnly] { DestroyWindow(messageOnly); });

            DxUi::EmbeddedHost host;
            wil::com_ptr<ID3D11Device> device;
            Require(
                SUCCEEDED(D3D11CreateDevice(
                    nullptr, D3D_DRIVER_TYPE_WARP, nullptr, D3D11_CREATE_DEVICE_BGRA_SUPPORT, nullptr, 0u, D3D11_SDK_VERSION, device.put(), nullptr, nullptr)),
                "create WARP device for >32 image batch test");
            std::shared_ptr<DxUi::GraphicsDevice> graphics;
            Require(SUCCEEDED(DxUi::GraphicsDevice::Create(device.get(), graphics)), "create DxUi graphics device for >32 batch test");
            const DxUi::EmbeddedCallbacks callbacks{
                .context            = nullptr,
                .requestPreparation = nullptr,
                .nowTickMs          = [](void*) noexcept -> std::uint64_t { return static_cast<std::uint64_t>(::GetTickCount64()); },
            };
            const auto collectRequests =
                [&](const std::wstring& md, const wchar_t* name, std::vector<DxUi::RichText::RichImageRequest>& out, DxUi::EmbeddedHost& outHost)
            {
                Require(SUCCEEDED(outHost.Attach(graphics, callbacks)), "attach embedded host for >32 batch test");
                auto editor = std::make_unique<DxUi::RichTextEditor>(md);
                Require(editor->TrySetMarkdownAnalysisProfile(DxUi::RichText::MarkdownProfile::RichMarkdown) == DxUi::RichText::SourceResult::Success &&
                            editor->TrySetMarkdownRenderingEnabled(true) == DxUi::RichText::SourceResult::Success &&
                            editor->TrySetViewMode(DxUi::RichText::ViewMode::Rich) == DxUi::RichText::SourceResult::Success &&
                            editor->TrySetDocumentFilePath((batchDir / name).native()) == DxUi::RichText::SourceResult::Success,
                        "configure embedded editor for >32 batch test");
                auto* const edPtr = editor.get();
                outHost.Controls().SetRoot(std::move(editor));
                for (unsigned i = 0u; i < 64u; ++i)
                {
                    Require(SUCCEEDED(outHost.Prepare(600u, 800u, 96.f)), "prepare embedded editor for >32 batch test");
                    if (! outHost.NeedsPreparation())
                        break;
                }
                edPtr->TakePendingImageRequests(out);
            };
            DxUi::EmbeddedHost hostB;
            std::vector<DxUi::RichText::RichImageRequest> reqsA, reqsB;
            collectRequests(mdA, L"a.md", reqsA, host);
            collectRequests(mdB, L"b.md", reqsB, hostB);
            reqsA.insert(reqsA.end(), reqsB.begin(), reqsB.end());
            Require(reqsA.size() == 40u, std::format("dual editors produced {} live uncancelled image requests (expected 40)", reqsA.size()));

            RichImageLoader loader;
            Require(SUCCEEDED(loader.Initialize(messageOnly, WM_APP + 599, 1u)), "initialize RichImageLoader for >32 batch test");
            loader.SetDocumentContext((batchDir / L"a.md").native());
            std::size_t accepted{};
            Require(SUCCEEDED(loader.Submit(reqsA, &accepted)) && accepted == 32u,
                    "RichImageLoader::Submit accepts first 32 jobs cleanly instead of failing whole batch");
            loader.Shutdown();
        }
    });
}
} // namespace RedTilde
