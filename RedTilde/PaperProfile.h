#pragma once
#include <DxUi/DxUi.h>

#if defined(DXUI_HAS_RICH_PAPER_LAYOUT)
#include <filesystem>

namespace RedTilde
{
enum class PaperFontRole : std::size_t
{
    Body,
    Headings,
    Title,
    Abstract,
    Captions,
    Tables,
    Footnotes,
    Bibliography,
    RunningHeader,
    RunningFooter,
    Code,
    Math,
    Count,
};
struct PaperFont
{
    std::wstring family;
    DxUi::RichText::MarkdownRange request{};
};
struct PaperAuthor
{
    std::wstring name;
    std::vector<std::wstring> affiliations = std::vector<std::wstring>(0u);
    std::wstring email;
    std::wstring note;
};
enum class PaperCitationStyle
{
    None,
    Apa,
    Ieee,
    Vancouver
};
#if defined(DXUI_HAS_MANUSCRIPT_TYPESETTING)
using PaperReferences = std::shared_ptr<const std::vector<DxUi::RichText::PaperReference>>;
#endif
struct PaperProfile
{
    DxUi::RichText::PaperLayout layout;
    DxUi::RichText::MarkdownRange header;
    std::optional<DxUi::RichText::MarkdownRange> abstractSection;
    std::wstring title               = std::wstring(0u, L' ');
    std::wstring date                = std::wstring(0u, L' ');
    std::wstring runningTitle        = std::wstring(0u, L' ');
    std::wstring bibliography        = std::wstring(0u, L' ');
    PaperCitationStyle citationStyle = PaperCitationStyle::Apa;
    bool justifyText                 = true;
    bool pageNumbers                 = true;
#if defined(DXUI_HAS_MANUSCRIPT_TYPESETTING)
    PaperReferences references;
#endif
    std::vector<PaperAuthor> authors   = std::vector<PaperAuthor>(0u);
    std::vector<std::wstring> keywords = std::vector<std::wstring>(0u);
    std::array<PaperFont, static_cast<std::size_t>(PaperFontRole::Count)> fonts;
    float bodySize    = 11.f;
    float lineSpacing = 1.15f;

    [[nodiscard]] const PaperFont& Font(PaperFontRole role) const noexcept
    {
        return fonts[static_cast<std::size_t>(role)];
    }
};

// Reads one accepted source publication. An absent paper key clears the
// profile. Invalid settings return the owning source range and preserve output.
[[nodiscard]] DxUi::RichText::SourceResult ReadPaperProfile(const DxUi::RichText::MarkdownSyntax& syntax,
                                                            std::optional<PaperProfile>& output,
                                                            DxUi::RichText::MarkdownRange& issue);
[[nodiscard]] DxUi::RichTextEditorAppearance BuildPaperAppearance(const PaperProfile& profile,
                                                                  IDWriteFactory* factory,
                                                                  const std::shared_ptr<const DxUi::RichText::PaperHeading>& previousHeading);
void ApplyPaperAppearance(const DxUi::RichTextEditorAppearance& paper, DxUi::RichTextEditorAppearance& target);
#if defined(DXUI_HAS_MANUSCRIPT_TYPESETTING)
[[nodiscard]] std::filesystem::path ResolvePaperBibliographyPath(const std::filesystem::path& document, std::wstring_view bibliography);
[[nodiscard]] std::pair<std::wstring, std::wstring> FormatPaperBibAuthors(std::wstring_view names, PaperCitationStyle style);
[[nodiscard]] PaperReferences ParsePaperBibliography(std::wstring_view input, PaperCitationStyle style);
[[nodiscard]] PaperReferences LoadPaperBibliography(const std::filesystem::path& document, const PaperProfile& profile, HRESULT* error = nullptr);

class PaperBibliographyLoader
{
public:
    PaperBibliographyLoader() = default;
    ~PaperBibliographyLoader();
    PaperBibliographyLoader(const PaperBibliographyLoader&)            = delete;
    PaperBibliographyLoader& operator=(const PaperBibliographyLoader&) = delete;
    void Close() noexcept;
    void Clear();
    [[nodiscard]] PaperReferences Request(
        const std::filesystem::path& document, const PaperProfile& profile, HWND window, UINT message, bool revalidate = false);
    [[nodiscard]] HRESULT LastError() const;
    [[nodiscard]] bool TakeChanged();
    [[nodiscard]] bool Pending() const;
#if defined(ENABLE_TESTS)
    [[nodiscard]] std::uint64_t WorkerSubmitsForTest() const noexcept;
    [[nodiscard]] std::uint64_t DiskReadsForTest() const noexcept;
    [[nodiscard]] bool IsWorkingForTest() const;
#endif

private:
    struct State;
    std::shared_ptr<State> _state;
};
#endif
} // namespace RedTilde
#endif
