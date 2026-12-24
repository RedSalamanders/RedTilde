#include "ProseExtractor.h"
#include <DxUi/Failure.h>
#include <algorithm>
#include <cstdint>
#include <span>
#include <string>
#include <utility>

namespace RedTilde
{
namespace
{
constexpr std::size_t MaximumChunkUnits = 4096u;
constexpr wchar_t MaskSentinel          = L'\uFFFC';

[[nodiscard]] bool IsMaskOrSpace(wchar_t ch) noexcept
{
    return ch == MaskSentinel || ch == L' ' || ch == L'\t' || ch == L'\r' || ch == L'\n';
}

void MaskRange(std::wstring& buffer, std::size_t first, std::size_t last) noexcept
{
    const std::size_t clampedFirst = std::min(first, buffer.size());
    const std::size_t clampedLast  = std::min(last, buffer.size());
    for (std::size_t i = clampedFirst; i < clampedLast; ++i)
        buffer[i] = MaskSentinel;
}

void UnmaskRange(std::wstring& buffer, std::wstring_view source, std::size_t first, std::size_t last) noexcept
{
    const std::size_t clampedFirst = std::min({first, buffer.size(), source.size()});
    const std::size_t clampedLast  = std::min({last, buffer.size(), source.size()});
    for (std::size_t i = clampedFirst; i < clampedLast; ++i)
        buffer[i] = source[i];
}

// A paragraph separator can have zero display width. Split before URL
// masking as well as spell checking so a URL in one block cannot swallow
// prose on its other side. Keep the original display/source coordinates.
void AppendProseBlock(std::wstring& storage, std::size_t first, std::size_t last, bool ignoreInternetAndPaths, std::vector<ProseChunk>& chunks)
{
    const std::wstring_view buffer(storage.data() + first, last - first);
    const auto len = buffer.size();
    if (ignoreInternetAndPaths)
    {
        std::size_t i{};
        while (i < len)
        {
            while (i < len && IsMaskOrSpace(buffer[i]))
                ++i;
            const auto start = i;
            while (i < len && ! IsMaskOrSpace(buffer[i]))
                ++i;
            if (i > start && LooksLikeInternetOrFilePath(buffer, start, i - start))
                MaskRange(storage, first + start, first + i);
        }
    }

    std::size_t pos{};
    while (pos < len)
    {
        while (pos < len && IsMaskOrSpace(buffer[pos]))
            ++pos;
        if (pos >= len)
            break;

        std::size_t end = std::min(len, pos + MaximumChunkUnits);
        if (end < len)
        {
            // Adjust split backward to a mask/whitespace boundary so words never split across chunks.
            std::size_t split = end;
            while (split > pos && ! IsMaskOrSpace(buffer[split - 1u]))
                --split;
            if (split > pos)
                end = split;
            else
            {
                // Single >4,096-unit token: advance to its natural delimiter without breaking UTF-16 pairs.
                while (end < len && ! IsMaskOrSpace(buffer[end]))
                    ++end;
                if (end < len && IS_LOW_SURROGATE(buffer[end]))
                    ++end;
            }
        }
        while (end > pos && IsMaskOrSpace(buffer[end - 1u]))
            --end;
        if (end > pos)
            chunks.push_back(ProseChunk{first + pos, std::wstring(buffer.substr(pos, end - pos))});
        pos = end;
    }
}

[[nodiscard]] std::vector<ProseChunk> ChunkMaskedBuffer(std::wstring& buffer, std::span<const std::size_t> boundaries, bool ignoreInternetAndPaths)
{
    std::vector<ProseChunk> chunks;
    std::size_t first{};
    for (const auto last : boundaries)
    {
        if (last > first && last < buffer.size())
        {
            AppendProseBlock(buffer, first, last, ignoreInternetAndPaths, chunks);
            first = last;
        }
    }
    AppendProseBlock(buffer, first, buffer.size(), ignoreInternetAndPaths, chunks);
    return chunks;
}

[[nodiscard]] bool LooksLikeEmailToken(std::wstring_view token) noexcept
{
    const std::size_t at = token.find(L'@');
    if (at == std::wstring_view::npos || at == 0u || at + 3u >= token.size())
        return false;
    const auto domain = token.substr(at + 1u);
    return domain.find(L'.') != std::wstring_view::npos && ! domain.starts_with(L'.') && ! domain.ends_with(L'.');
}

[[nodiscard]] bool LooksLikeWindowsOrUncPathToken(std::wstring_view token) noexcept
{
    if (token.size() >= 3u && ((token[0] >= L'A' && token[0] <= L'Z') || (token[0] >= L'a' && token[0] <= L'z')) && token[1] == L':' &&
        (token[2] == L'\\' || token[2] == L'/'))
        return true;
    if (token.starts_with(L"\\\\") && token.size() >= 5u && token.find(L'\\', 2u) != std::wstring_view::npos)
        return true;
    return false;
}

void StripSurroundingPunctuation(std::wstring_view& token) noexcept
{
    while (! token.empty() && (token.front() == L'(' || token.front() == L'[' || token.front() == L'<' || token.front() == L'"' || token.front() == L'\''))
        token.remove_prefix(1u);
    while (! token.empty() && (token.back() == L')' || token.back() == L']' || token.back() == L'>' || token.back() == L'"' || token.back() == L'\'' ||
                               token.back() == L'.' || token.back() == L',' || token.back() == L';' || token.back() == L':'))
        token.remove_suffix(1u);
}

void MaskInlineSyntaxNode(std::wstring& buffer,
                          const DxUi::RichText::RecordSequence<DxUi::RichText::MarkdownInline>& inlines,
                          std::size_t index,
                          bool ignoreInternetAndPaths,
                          std::vector<DxUi::RichText::MarkdownRange>& transparentSyntax)
{
    using DxUi::RichText::MarkdownInlineKind;
    using DxUi::RichText::MarkdownNoNode;
    while (index != MarkdownNoNode && index < inlines.size())
    {
        const auto& node = inlines[index];
        if (node.kind == MarkdownInlineKind::Code || node.kind == MarkdownInlineKind::Html || node.kind == MarkdownInlineKind::Math ||
            node.kind == MarkdownInlineKind::FootnoteReference || node.kind == MarkdownInlineKind::SourceEditor || node.kind == MarkdownInlineKind::Image)
        {
            MaskRange(buffer, node.source.first, node.source.last);
        }
        else if (node.kind == MarkdownInlineKind::Link)
        {
            // Keep link label text unmasked inside children unless autolink; mask destination/title tail if present.
            if (node.firstChild != MarkdownNoNode)
            {
                std::size_t maxChildEnd = node.source.first;
                for (std::size_t child = node.firstChild; child != MarkdownNoNode && child < inlines.size(); child = inlines[child].nextSibling)
                    maxChildEnd = std::max(maxChildEnd, inlines[child].source.last);
                if (maxChildEnd < node.source.last)
                    MaskRange(buffer, maxChildEnd, node.source.last);
                // Mask leading '[' of [label](url).
                if (inlines[node.firstChild].source.first > node.source.first)
                    MaskRange(buffer, node.source.first, inlines[node.firstChild].source.first);
                MaskInlineSyntaxNode(buffer, inlines, node.firstChild, ignoreInternetAndPaths, transparentSyntax);
            }
            else if (ignoreInternetAndPaths)
            {
                MaskRange(buffer, node.source.first, node.source.last);
            }
        }
        else
        {
            const bool formatting = node.kind == MarkdownInlineKind::Emphasis || node.kind == MarkdownInlineKind::Strong ||
                                    node.kind == MarkdownInlineKind::Strikethrough || node.kind == MarkdownInlineKind::Highlight ||
                                    node.kind == MarkdownInlineKind::Superscript || node.kind == MarkdownInlineKind::Subscript ||
                                    node.kind == MarkdownInlineKind::Inserted;
            if (formatting && node.firstChild != MarkdownNoNode)
            {
                std::size_t firstChildStart = node.source.last;
                std::size_t lastChildEnd    = node.source.first;
                for (std::size_t child = node.firstChild; child != MarkdownNoNode && child < inlines.size(); child = inlines[child].nextSibling)
                {
                    firstChildStart = std::min(firstChildStart, inlines[child].source.first);
                    lastChildEnd    = std::max(lastChildEnd, inlines[child].source.last);
                }
                if (node.source.first < firstChildStart)
                    transparentSyntax.push_back({node.source.first, firstChildStart});
                if (lastChildEnd < node.source.last)
                    transparentSyntax.push_back({lastChildEnd, node.source.last});
            }
            if (node.firstChild != MarkdownNoNode)
                MaskInlineSyntaxNode(buffer, inlines, node.firstChild, ignoreInternetAndPaths, transparentSyntax);
        }
        index = node.nextSibling;
    }
}
} // namespace

bool LooksLikeInternetOrFilePath(std::wstring_view segment, std::size_t start, std::size_t length) noexcept
{
    if (start >= segment.size() || length == 0u || length > segment.size() - start)
        return false;

    std::size_t tokenStart = start;
    while (tokenStart > 0u && ! IsMaskOrSpace(segment[tokenStart - 1u]))
        --tokenStart;
    std::size_t tokenEnd = start + length;
    while (tokenEnd < segment.size() && ! IsMaskOrSpace(segment[tokenEnd]))
        ++tokenEnd;

    std::wstring_view token = segment.substr(tokenStart, tokenEnd - tokenStart);
    StripSurroundingPunctuation(token);
    if (token.empty())
        return false;

    if (StartsWithOrdinalIgnoreCase(token, L"http://") || StartsWithOrdinalIgnoreCase(token, L"https://") || StartsWithOrdinalIgnoreCase(token, L"mailto:") ||
        StartsWithOrdinalIgnoreCase(token, L"ftp://") || StartsWithOrdinalIgnoreCase(token, L"file://") || StartsWithOrdinalIgnoreCase(token, L"www."))
        return true;

    if (LooksLikeEmailToken(token) || LooksLikeWindowsOrUncPathToken(token))
        return true;

    return false;
}

bool ShouldSkipSpellError(std::wstring_view segment, SpellErrorSpan span, const SpellCheckOptions& options) noexcept
{
    if (span.start >= segment.size() || span.length == 0u || span.length > segment.size() - span.start)
        return true;
    if (span.kind == SpellIssueKind::RepeatedWord)
        return false;
    const std::wstring_view word = segment.substr(span.start, span.length);
    if (options.ignoreUppercase || options.ignoreWordsWithDigits)
    {
        bool isAllUpper = false;
        bool hasDigit   = false;
        AnalyzeWordCtype1(word, isAllUpper, hasDigit);
        if (options.ignoreUppercase && isAllUpper)
            return true;
        if (options.ignoreWordsWithDigits && hasDigit)
            return true;
    }
    if (options.ignoreInternetAndPaths && LooksLikeInternetOrFilePath(segment, span.start, span.length))
        return true;
    return false;
}

std::optional<std::wstring> ExtractFrontMatterLanguage(const DxUi::RichText::MarkdownSyntax* syntax, std::wstring_view sourceText)
{
    using namespace DxUi::RichText;
    if (! syntax || sourceText.empty())
        return std::nullopt;
    for (const auto& block : syntax->Blocks())
    {
        if (block.kind != MarkdownBlockKind::FrontMatter)
            continue;
        if (block.content.first >= block.content.last || block.content.last > sourceText.size())
            continue;
        const std::wstring_view body = sourceText.substr(block.content.first, block.content.last - block.content.first);
        std::size_t pos              = 0u;
        while (pos < body.size())
        {
            std::size_t lineEnd = body.find_first_of(L"\r\n", pos);
            if (lineEnd == std::wstring_view::npos)
                lineEnd = body.size();
            std::wstring_view line = body.substr(pos, lineEnd - pos);
            pos                    = lineEnd;
            while (pos < body.size() && (body[pos] == L'\r' || body[pos] == L'\n'))
                ++pos;

            // Only inspect top-level (column-0) keys so nested metadata maps do not spoof document language.
            if (line.empty() || line.front() == L' ' || line.front() == L'\t' || line.front() == L'#')
                continue;
            const bool isLangKey = line.starts_with(L"lang") || line.starts_with(L"language");
            if (! isLangKey)
                continue;
            const std::size_t keyLen = line.starts_with(L"language") ? 8u : 4u;
            std::wstring_view rest   = line.substr(keyLen);
            while (! rest.empty() && (rest.front() == L' ' || rest.front() == L'\t'))
                rest.remove_prefix(1u);
            if (rest.empty() || (rest.front() != L':' && rest.front() != L'='))
                continue;
            rest.remove_prefix(1u);
            while (! rest.empty() && (rest.front() == L' ' || rest.front() == L'\t'))
                rest.remove_prefix(1u);

            // Strip trailing inline YAML/TOML comment after unquoted or quoted values.
            if (! rest.empty() && (rest.front() == L'"' || rest.front() == L'\''))
            {
                const wchar_t quote     = rest.front();
                const std::size_t close = rest.find(quote, 1u);
                if (close != std::wstring_view::npos)
                    rest = rest.substr(1u, close - 1u);
            }
            else if (! rest.empty())
            {
                if (const std::size_t comment = rest.find(L'#'); comment != std::wstring_view::npos)
                    rest = rest.substr(0u, comment);
                while (! rest.empty() && (rest.back() == L' ' || rest.back() == L'\t'))
                    rest.remove_suffix(1u);
            }
            if (IsValidBcp47Tag(rest))
                return std::wstring(rest);
        }
    }
    return std::nullopt;
}

ExtractedProse ExtractSemanticProse(const DxUi::RichText::SemanticDocument& document,
                                    const DxUi::RichText::MarkdownSyntax* syntax,
                                    std::wstring_view sourceText,
                                    bool ignoreInternetAndPaths)
{
    using namespace DxUi::RichText;
    ExtractedProse result;
    result.semanticMode        = true;
    result.frontMatterLanguage = ExtractFrontMatterLanguage(syntax ? syntax : document.Syntax().get(), sourceText);

    const auto display = document.Map().Display();
    if (display.empty())
        return result;

    std::wstring buffer;
    display.CopyTo(buffer);
    std::wstring labelScratch;
    for (const auto& element : document.Elements())
    {
        if (element.role == SemanticRole::Code || element.role == SemanticRole::Html || element.role == SemanticRole::Metadata ||
            element.role == SemanticRole::Math || element.role == SemanticRole::Diagram || element.role == SemanticRole::Image)
        {
            MaskRange(buffer, element.display.first, element.display.last);
        }
        else if (ignoreInternetAndPaths && element.role == SemanticRole::Link)
        {
            if (element.display.first < element.display.last && element.display.last <= buffer.size())
            {
                const std::wstring_view label = document.Map().DisplayText(element.display, labelScratch);
                if (label == element.destination || StartsWithOrdinalIgnoreCase(label, L"http://") || StartsWithOrdinalIgnoreCase(label, L"https://") ||
                    StartsWithOrdinalIgnoreCase(label, L"www.") || StartsWithOrdinalIgnoreCase(label, L"mailto:"))
                    MaskRange(buffer, element.display.first, element.display.last);
            }
        }
    }

    for (const auto& run : document.Runs())
    {
        if ((run.flags & static_cast<unsigned>(Style::Code)) != 0u)
            MaskRange(buffer, run.start, run.start + run.length);
    }

    for (const auto& span : document.Map().Spans())
    {
        if (span.kind == DisplaySpanKind::Generated || span.kind == DisplaySpanKind::Object)
            MaskRange(buffer, span.display.first, span.display.last);
    }

    std::vector<std::size_t> blockBoundaries;
    for (const auto& paragraph : document.Paragraphs())
        if (paragraph.display.first > 0u && paragraph.display.first < buffer.size())
            blockBoundaries.push_back(paragraph.display.first);
    const auto* activeSyntax = syntax ? syntax : document.Syntax().get();
    if (activeSyntax)
    {
        for (const auto& node : activeSyntax->Nodes())
        {
            if (node.block.kind != MarkdownBlockKind::Paragraph && node.block.kind != MarkdownBlockKind::AtxHeading &&
                node.block.kind != MarkdownBlockKind::SetextHeading && node.block.kind != MarkdownBlockKind::TableCell)
                continue;
            for (std::size_t lineIndex = 1u; lineIndex < node.lines.size(); ++lineIndex)
            {
                std::size_t displayOffset{};
                // Preserve repeated-word checks across a soft wrap that already
                // has a space. Only a collapsed boundary needs a new segment.
                if (document.Map().TryToDisplay(node.lines[lineIndex].source.first, MappingAffinity::Leading, displayOffset) == SourceResult::Success &&
                    displayOffset > 0u && displayOffset < buffer.size() && ! IsMaskOrSpace(buffer[displayOffset - 1u]) &&
                    ! IsMaskOrSpace(buffer[displayOffset]))
                    blockBoundaries.push_back(displayOffset);
            }
        }
    }
    std::ranges::sort(blockBoundaries);
    blockBoundaries.erase(std::unique(blockBoundaries.begin(), blockBoundaries.end()), blockBoundaries.end());

    result.chunks = ChunkMaskedBuffer(buffer, blockBoundaries, ignoreInternetAndPaths);
    return result;
}

ExtractedProse ExtractSourceProse(const DxUi::RichText::MarkdownSyntax& syntax, std::wstring_view sourceText, bool ignoreInternetAndPaths)
{
    using namespace DxUi::RichText;
    ExtractedProse result;
    result.semanticMode        = false;
    result.frontMatterLanguage = ExtractFrontMatterLanguage(&syntax, sourceText);

    if (sourceText.empty())
        return result;

    std::wstring buffer(sourceText.size(), MaskSentinel);
    std::vector<MarkdownRange> transparentSyntax;
    std::vector<std::size_t> sourceBlockBoundaries;
    bool hasProseBlock = false;
    const auto nodes   = syntax.Nodes();
    const auto inlines = syntax.Inlines();
    for (const auto& node : nodes)
    {
        if (node.block.kind == MarkdownBlockKind::Paragraph || node.block.kind == MarkdownBlockKind::AtxHeading ||
            node.block.kind == MarkdownBlockKind::SetextHeading || node.block.kind == MarkdownBlockKind::TableCell)
        {
            for (std::size_t lineIndex = 0u; lineIndex < node.lines.size(); ++lineIndex)
            {
                const auto& line = node.lines[lineIndex];
                UnmaskRange(buffer, sourceText, line.source.first, line.source.last);
                if (lineIndex > 0u || hasProseBlock)
                    sourceBlockBoundaries.push_back(line.source.first);
            }
            if (node.firstInline != MarkdownNoNode)
                MaskInlineSyntaxNode(buffer, inlines, node.firstInline, ignoreInternetAndPaths, transparentSyntax);
            hasProseBlock = true;
        }
    }

    for (const auto& diag : syntax.Diagnostics())
        MaskRange(buffer, diag.source.first, diag.source.last);

    // Compact in place. Only skipped ranges need storage, even for long documents.
    std::ranges::sort(transparentSyntax, {}, &MarkdownRange::first);
    std::vector<ProseSourceBreak> breaks;
    std::size_t read = 0u, written = 0u;
    for (const auto& range : transparentSyntax)
    {
        if (range.last <= read || range.last > buffer.size())
            continue;
        while (read < range.first)
            buffer[written++] = buffer[read++];
        read = range.last;
        if (! breaks.empty() && breaks.back().textOffset == written)
            breaks.back().sourceOffset = read;
        else
            breaks.push_back({written, read});
    }
    if (! breaks.empty())
    {
        while (read < buffer.size())
            buffer[written++] = buffer[read++];
        buffer.resize(written);
    }
    std::size_t breakIndex = 0u, omittedBefore = 0u;
    std::ranges::sort(sourceBlockBoundaries);
    for (auto& sourceOffset : sourceBlockBoundaries)
    {
        while (breakIndex < breaks.size() && breaks[breakIndex].sourceOffset <= sourceOffset)
        {
            omittedBefore = breaks[breakIndex].sourceOffset - breaks[breakIndex].textOffset;
            ++breakIndex;
        }
        sourceOffset -= omittedBefore;
    }
    result.chunks       = ChunkMaskedBuffer(buffer, sourceBlockBoundaries, ignoreInternetAndPaths);
    auto next           = breaks.begin();
    std::size_t omitted = 0u;
    for (auto& chunk : result.chunks)
    {
        const auto first = chunk.baseOffset;
        while (next != breaks.end() && next->textOffset <= first)
        {
            omitted = next->sourceOffset - next->textOffset;
            ++next;
        }
        chunk.baseOffset += omitted;
        while (next != breaks.end() && next->textOffset < first + chunk.text.size())
        {
            chunk.sourceBreaks.push_back({next->textOffset - first, next->sourceOffset});
            omitted = next->sourceOffset - next->textOffset;
            ++next;
        }
    }
    return result;
}

bool TryProjectDisplayErrorToSource(const DxUi::RichText::SemanticDocument& document,
                                    DxUi::RichText::MarkdownRange displayRange,
                                    std::vector<DxUi::RichText::MarkdownRange>& outSourceFragments)
{
    outSourceFragments.clear();
    if (displayRange.first >= displayRange.last)
        return false;
    if (document.Map().TrySourceRanges(displayRange, outSourceFragments) != DxUi::RichText::SourceResult::Success)
    {
        outSourceFragments.clear();
        return false;
    }
    std::erase_if(outSourceFragments, [](const DxUi::RichText::MarkdownRange& range) { return range.first >= range.last; });
    if (outSourceFragments.empty())
        return false;
    std::sort(outSourceFragments.begin(), outSourceFragments.end(), [](const DxUi::RichText::MarkdownRange& a, const DxUi::RichText::MarkdownRange& b) {
        return a.first < b.first;
    });
    const auto source           = document.Syntax() ? document.Syntax()->Source() : DxUi::RichText::TextSequence{};
    const std::size_t sourceLen = source.size();
    for (std::size_t i = 0u; i < outSourceFragments.size(); ++i)
    {
        const auto& frag = outSourceFragments[i];
        if (frag.last > sourceLen)
            return false;
        if (IS_LOW_SURROGATE(source[frag.first]) || (frag.last < sourceLen && IS_LOW_SURROGATE(source[frag.last])))
            return false;
        if (i > 0u && outSourceFragments[i - 1u].last > frag.first)
            return false;
    }
    return true;
}

bool TryBuildSpellReplacementEdits(const DxUi::RichText::SourceSnapshot& source,
                                   const std::vector<DxUi::RichText::MarkdownRange>& fragments,
                                   std::wstring_view replacement,
                                   std::vector<DxUi::RichText::SourceEdit>& outEdits)
{
    outEdits.clear();
    if (fragments.empty())
        return false;
    const std::size_t len = source.Length();
    for (std::size_t i = 0u; i < fragments.size(); ++i)
    {
        const auto& frag = fragments[i];
        if (frag.first >= frag.last || frag.last > len || ! source.IsBoundary(frag.first) || ! source.IsBoundary(frag.last))
            return false;
        if (i > 0u && fragments[i - 1u].last > frag.first)
            return false;
    }
    outEdits.reserve(fragments.size());
    for (std::size_t i = 0u; i < fragments.size(); ++i)
        outEdits.push_back(DxUi::RichText::SourceEdit{fragments[i], i == 0u ? replacement : std::wstring_view{}});
    return true;
}
} // namespace RedTilde
