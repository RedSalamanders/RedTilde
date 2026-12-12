#pragma once
#include "SpellProvider.h"
#include "TextUtilities.h"
#include <DxUi/MarkdownSyntax.h>
#include <DxUi/RichDocument.h>
#include <DxUi/RichSemanticDocument.h>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace RedTilde
{
// Start of a new source run after skipped Markdown delimiters.
struct ProseSourceBreak
{
    std::size_t textOffset{};
    std::size_t sourceOffset{};
    bool operator==(const ProseSourceBreak&) const = default;
};

struct ProseChunk
{
    std::size_t baseOffset{};
    std::wstring text;
    std::vector<ProseSourceBreak> sourceBreaks;
    bool operator==(const ProseChunk&) const = default;
};

struct ExtractedProse
{
    std::vector<ProseChunk> chunks;
    std::optional<std::wstring> frontMatterLanguage;
    bool semanticMode{};
};

// Script-aware uppercase filter and digit helper live in Common/TextUtilities.h.
[[nodiscard]] bool LooksLikeInternetOrFilePath(std::wstring_view segment, std::size_t start, std::size_t length) noexcept;
[[nodiscard]] bool ShouldSkipSpellError(std::wstring_view segment, SpellErrorSpan span, const SpellCheckOptions& options) noexcept;

// Read-only front-matter language hint extractor (YAML/TOML top-level `lang:` / `language:` scalar, 1..32 ASCII [A-Za-z0-9-]).
[[nodiscard]] std::optional<std::wstring> ExtractFrontMatterLanguage(const DxUi::RichText::MarkdownSyntax* syntax, std::wstring_view sourceText);

// Compose / Split extractor: masks non-prose semantic spans 1:1 with U+FFFC so every display offset matches Display().
[[nodiscard]] ExtractedProse ExtractSemanticProse(const DxUi::RichText::SemanticDocument& document,
                                                  const DxUi::RichText::MarkdownSyntax* syntax,
                                                  std::wstring_view sourceText,
                                                  bool ignoreInternetAndPaths = true);

// Source view masks non-prose content and omits formatting delimiters. Each chunk maps back through baseOffset and sourceBreaks.
[[nodiscard]] ExtractedProse ExtractSourceProse(const DxUi::RichText::MarkdownSyntax& syntax, std::wstring_view sourceText, bool ignoreInternetAndPaths = true);

// Map a provider-reported display range back to ascending, disjoint, UTF-16 boundary-valid raw source fragments.
[[nodiscard]] bool TryProjectDisplayErrorToSource(const DxUi::RichText::SemanticDocument& document,
                                                  DxUi::RichText::MarkdownRange displayRange,
                                                  std::vector<DxUi::RichText::MarkdownRange>& outSourceFragments);

// Plan one atomic undoable SourceEdit sequence replacing a multi-fragment or single-fragment word while keeping inline formatting intact.
[[nodiscard]] bool TryBuildSpellReplacementEdits(const DxUi::RichText::SourceSnapshot& source,
                                                 const std::vector<DxUi::RichText::MarkdownRange>& fragments,
                                                 std::wstring_view replacement,
                                                 std::vector<DxUi::RichText::SourceEdit>& outEdits);
} // namespace RedTilde
