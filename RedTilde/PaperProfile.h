#pragma once
#include <DxUi/DxUi.h>

#if defined(DXUI_HAS_RICH_PAPER_LAYOUT)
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
};
struct PaperProfile
{
    DxUi::RichText::PaperLayout layout;
    DxUi::RichText::MarkdownRange header;
    std::optional<DxUi::RichText::MarkdownRange> abstractSection;
    std::wstring title                 = std::wstring(0u, L' ');
    std::wstring date                  = std::wstring(0u, L' ');
    std::wstring runningTitle          = std::wstring(0u, L' ');
    std::wstring bibliography          = std::wstring(0u, L' ');
    std::wstring citationStyle         = std::wstring(0u, L' ');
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
} // namespace RedTilde
#endif
