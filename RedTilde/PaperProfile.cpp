#include "PaperProfile.h"
#if defined(DXUI_HAS_RICH_PAPER_LAYOUT)
#include "Common/TextUtilities.h"
#include <charconv>
#if defined(DXUI_HAS_MANUSCRIPT_TYPESETTING)
#include "Common/PathSecurity.h"
#include "Common/ProcessWork.h"
#include "Common/Storage.h"
#include <DxUi/Failure.h>
#include <mutex>
#endif

namespace RedTilde
{
namespace
{
using namespace DxUi::RichText;

constexpr float DipsFromMm(float mm) noexcept
{
    return mm * (96.f / 25.4f);
}

bool BoundedString(const YamlMetadataNode* node, std::wstring& output, std::size_t maximum, MarkdownRange& issue)
{
    if (! node)
        return true;
    if (node->kind == YamlMetadataKind::String && node->scalar.size() <= maximum && IsValidUtf16(node->scalar))
    {
        output = node->scalar;
        return true;
    }
    issue = node->source;
    return false;
}

bool StringList(const YamlFrontMatter& yaml, const YamlMetadataNode* node, std::vector<std::wstring>& output, MarkdownRange& issue)
{
    if (! node)
        return true;
    if (node->kind != YamlMetadataKind::Sequence || node->children.size() > 64u)
    {
        issue = node->source;
        return false;
    }
    for (const auto child : node->children)
    {
        std::wstring value(0u, L' ');
        if (! BoundedString(yaml.Node(child), value, 255u, issue))
            return false;
        output.push_back(std::move(value));
    }
    return true;
}

bool Decimal(const YamlMetadataNode* node, float& output, float minimum, float maximum, MarkdownRange& issue)
{
    if (! node)
        return true;
    std::array<char, 48u> bytes{};
    if ((node->kind == YamlMetadataKind::Real || node->kind == YamlMetadataKind::Integer) && node->scalar.size() < bytes.size())
    {
        const auto text = std::wstring_view(node->scalar);
        std::size_t used{};
        for (const auto unit : text)
        {
            if (unit > 127)
                break;
            bytes[used++] = static_cast<char>(unit);
        }
        float value{};
        const auto* first = bytes.data() + (used && bytes.front() == '+' ? 1u : 0u);
        const auto* last  = bytes.data() + used;
        const auto parsed = std::from_chars(first, last, value);
        if (used == text.size() && parsed.ec == std::errc{} && parsed.ptr == last && std::isfinite(value) && value >= minimum && value <= maximum)
        {
            output = value;
            return true;
        }
    }
    issue = node->source;
    return false;
}

bool Boolean(const YamlMetadataNode* node, bool& output, MarkdownRange& issue)
{
    if (! node)
        return true;
    if (node->kind == YamlMetadataKind::Boolean)
    {
        output = EqualOrdinalIgnoreCase(node->scalar, L"true");
        return true;
    }
    issue = node->source;
    return false;
}

bool ReadCitationStyle(const YamlMetadataNode* node, PaperCitationStyle& output, MarkdownRange& issue)
{
    if (! node)
        return true;
    constexpr std::array styles{std::pair{L"none", PaperCitationStyle::None},
                                std::pair{L"apa", PaperCitationStyle::Apa},
                                std::pair{L"ieee", PaperCitationStyle::Ieee},
                                std::pair{L"vancouver", PaperCitationStyle::Vancouver}};
    if (node->kind == YamlMetadataKind::String)
        for (const auto& [name, style] : styles)
            if (EqualOrdinalIgnoreCase(node->scalar, name))
            {
                output = style;
                return true;
            }
    issue = node->source;
    return false;
}

bool ReadDimensions(const YamlFrontMatter& yaml, const YamlMetadataNode& paper, PaperProfile& profile, MarkdownRange& issue)
{
    if (paper.kind != YamlMetadataKind::Mapping)
        return false;
    std::wstring size = L"A4";
    if (! BoundedString(yaml.Member(&paper, L"size"), size, 16u, issue))
        return false;
    if (! EqualOrdinalIgnoreCase(size, L"A4") && ! EqualOrdinalIgnoreCase(size, L"Letter"))
    {
        issue = yaml.Member(&paper, L"size")->source;
        return false;
    }
    const bool letter = EqualOrdinalIgnoreCase(size, L"Letter");
    float columns = 1.f, gap = 6.f, left = 20.f, right = 20.f, top = 22.f, bottom = 22.f;
    const auto* margins = yaml.Member(&paper, L"margins-mm");
    if (margins && margins->kind != YamlMetadataKind::Mapping)
    {
        issue = margins->source;
        return false;
    }
    const auto* columnSetting = yaml.Member(&paper, L"columns");
    if (! Decimal(columnSetting, columns, 1.f, 2.f, issue) || (columns != 1.f && columns != 2.f))
    {
        issue = columnSetting->source;
        return false;
    }
    if (! Decimal(yaml.Member(&paper, L"column-gap-mm"), gap, 0.f, 100.f, issue) ||
        ! Decimal(yaml.Member(&paper, L"body-size-pt"), profile.bodySize, 6.f, 36.f, issue) ||
        ! Decimal(yaml.Member(&paper, L"line-spacing"), profile.lineSpacing, 1.f, 4.f, issue) ||
        ! Decimal(yaml.Member(margins, L"left"), left, 0.f, 100.f, issue) || ! Decimal(yaml.Member(margins, L"right"), right, 0.f, 100.f, issue) ||
        ! Decimal(yaml.Member(margins, L"top"), top, 0.f, 100.f, issue) || ! Decimal(yaml.Member(margins, L"bottom"), bottom, 0.f, 100.f, issue) ||
        ! Boolean(yaml.Member(&paper, L"justify"), profile.justifyText, issue) || ! Boolean(yaml.Member(&paper, L"page-numbers"), profile.pageNumbers, issue))
        return false;
    profile.layout = {
        .widthDip     = letter ? 816.f : DipsFromMm(210.f),
        .heightDip    = letter ? 1056.f : DipsFromMm(297.f),
        .leftDip      = DipsFromMm(left),
        .topDip       = DipsFromMm(top),
        .rightDip     = DipsFromMm(right),
        .bottomDip    = DipsFromMm(bottom),
        .columnGapDip = DipsFromMm(gap),
        .pageGapDip   = 24.f,
        .columns      = static_cast<unsigned>(columns),
    };
    if (! profile.layout.IsValid())
    {
        issue = paper.source;
        return false;
    }
    return true;
}

bool ReadFonts(const YamlFrontMatter& yaml, const YamlMetadataNode* fonts, PaperProfile& profile, MarkdownRange& issue)
{
    if (fonts && fonts->kind != YamlMetadataKind::Mapping)
    {
        issue = fonts->source;
        return false;
    }
    constexpr std::array<std::wstring_view, static_cast<std::size_t>(PaperFontRole::Count)> names{L"body",
                                                                                                  L"headings",
                                                                                                  L"title",
                                                                                                  L"abstract",
                                                                                                  L"captions",
                                                                                                  L"tables",
                                                                                                  L"footnotes",
                                                                                                  L"bibliography",
                                                                                                  L"running-header",
                                                                                                  L"running-footer",
                                                                                                  L"code",
                                                                                                  L"math"};
    for (std::size_t index = 0u; index < names.size(); ++index)
    {
        const auto role = static_cast<PaperFontRole>(index);
        auto& font      = profile.fonts[index];
        if (role == PaperFontRole::Body)
            font.family = L"Libertinus Serif";
        else if (role == PaperFontRole::Code)
            font.family = L"Libertinus Mono";
        else if (role == PaperFontRole::Math)
            font.family = L"Libertinus Math";
        else
            font.family = profile.Font(role == PaperFontRole::Title ? PaperFontRole::Headings : PaperFontRole::Body).family;
        const auto* requested = yaml.Member(fonts, names[index]);
        if (! requested)
            continue;
        if (! BoundedString(requested, font.family, 255u, issue) || font.family.empty())
        {
            issue = requested->source;
            return false;
        }
        if (EqualOrdinalIgnoreCase(font.family, L"serif"))
            font.family = L"Libertinus Serif";
        else if (EqualOrdinalIgnoreCase(font.family, L"sans-serif"))
            font.family = L"Libertinus Sans";
        else if (EqualOrdinalIgnoreCase(font.family, L"monospace"))
            font.family = L"Libertinus Mono";
        font.request = requested->source;
    }
    return true;
}

void FindAbstract(const MarkdownSyntax& syntax, PaperProfile& profile)
{
    const auto nodes         = syntax.Nodes();
    const auto yaml          = nodes[0].firstChild;
    profile.layout.wideUntil = nodes[yaml].block.source.last;
    for (auto index = nodes[yaml].nextSibling; index != MarkdownNoNode; index = nodes[index].nextSibling)
    {
        const auto block = nodes[index].block;
        if (block.kind != MarkdownBlockKind::AtxHeading && block.kind != MarkdownBlockKind::SetextHeading)
            continue;
        if (profile.abstractSection && block.heading <= 2u)
        {
            profile.abstractSection->last = block.source.first;
            break;
        }
        if (! profile.abstractSection && block.kind == MarkdownBlockKind::AtxHeading && block.heading == 2u &&
            EqualOrdinalIgnoreCase(syntax.SliceInBlock(block.content), L"Abstract"))
            profile.abstractSection = MarkdownRange{block.source.first, syntax.Source().size()};
        else if (! profile.abstractSection && block.heading <= 2u)
            break;
    }
    if (profile.abstractSection)
        profile.layout.wideUntil = profile.abstractSection->last;
#if defined(DXUI_HAS_MANUSCRIPT_TYPESETTING)
    if (profile.abstractSection)
        profile.layout.abstractFrom = profile.abstractSection->first;
    for (auto index = nodes[yaml].nextSibling; index != MarkdownNoNode; index = nodes[index].nextSibling)
    {
        const auto block = nodes[index].block;
        if ((block.kind != MarkdownBlockKind::AtxHeading && block.kind != MarkdownBlockKind::SetextHeading) || block.heading > 2u)
            continue;
        if (profile.layout.referencesFrom != (std::numeric_limits<std::size_t>::max)())
        {
            profile.layout.referencesUntil = block.source.first;
            break;
        }
        const auto label = syntax.SliceInBlock(block.content);
        if (EqualOrdinalIgnoreCase(label, L"References") || EqualOrdinalIgnoreCase(label, L"Bibliography"))
        {
            profile.layout.referencesFrom  = block.source.first;
            profile.layout.referencesUntil = syntax.Source().size();
        }
    }
#endif
}

#if defined(DXUI_HAS_MANUSCRIPT_TYPESETTING)
std::wstring SuperscriptNumber(std::size_t number)
{
    constexpr std::wstring_view digits = L"\u2070\u00b9\u00b2\u00b3\u2074\u2075\u2076\u2077\u2078\u2079";
    auto label                         = std::to_wstring(number);
    for (auto& digit : label)
        digit = digits[static_cast<std::size_t>(digit - L'0')];
    return label;
}

void BuildByline(const PaperProfile& profile, PaperHeading& heading)
{
    std::vector<std::wstring_view> affiliations;
    std::vector<std::wstring> notes;
    const auto appendLine = [](std::wstring& target, std::wstring_view line)
    {
        if (line.empty() || line.size() + 1u > 8192u - target.size())
            return;
        if (! target.empty())
            target.push_back(L'\n');
        target += line;
    };
    for (const auto& author : profile.authors)
    {
        if (author.name.empty())
            continue;
        std::wstring label = author.name;
        bool first         = true;
        std::vector<std::size_t> listed;
        for (const auto& affiliation : author.affiliations)
        {
            if (affiliation.empty())
                continue;
            const auto existing = std::ranges::find(affiliations, affiliation);
            const auto ordinal  = static_cast<std::size_t>(existing - affiliations.begin()) + 1u;
            if (existing == affiliations.end())
                affiliations.emplace_back(affiliation);
            if (std::ranges::find(listed, ordinal) != listed.end())
                continue;
            listed.push_back(ordinal);
            if (! std::exchange(first, false))
                label += L",";
            label += SuperscriptNumber(ordinal);
        }
        if (! author.note.empty() || ! author.email.empty())
        {
            auto mark = std::wstring(notes.size() + 1u, L'*');
            if (notes.size() > 2u)
                mark = L"*" + SuperscriptNumber(notes.size() + 1u);
            label += mark;
            auto detail = mark + L" " + author.note;
            if (! author.email.empty())
            {
                if (! author.note.empty())
                    detail += L" ";
                detail += author.email;
            }
            notes.push_back(std::move(detail));
        }
        if (label.size() + 2u > 8192u - heading.authors.size())
            break;
        if (! heading.authors.empty())
            heading.authors += L", ";
        heading.authors += label;
    }
    for (std::size_t i = 0u; i < affiliations.size(); ++i)
        appendLine(heading.authorDetails, SuperscriptNumber(i + 1u) + L" " + std::wstring(affiliations[i]));
    for (const auto& note : notes)
        appendLine(heading.authorDetails, note);
    appendLine(heading.authorDetails, profile.date);
}

bool BibliographyKeyUnit(wchar_t unit) noexcept
{
    return (unit >= L'a' && unit <= L'z') || (unit >= L'A' && unit <= L'Z') || (unit >= L'0' && unit <= L'9') || unit == L'_' || unit == L'-' || unit == L':' ||
           unit == L'.' || unit == L'/';
}

bool IsBibSpace(wchar_t unit) noexcept
{
    return unit == L' ' || unit == L'\t' || unit == L'\r' || unit == L'\n';
}

std::wstring_view TrimBib(std::wstring_view text) noexcept
{
    constexpr std::wstring_view spaces = L" \t\r\n";
    const auto first                   = text.find_first_not_of(spaces);
    return first == text.npos ? std::wstring_view{} : text.substr(first, text.find_last_not_of(spaces) - first + 1u);
}

using BibMacros = std::vector<std::pair<std::wstring, std::wstring>>;

bool SkipBalancedBibBody(std::wstring_view& input, wchar_t opener, wchar_t closer) noexcept
{
    unsigned depth = 1u;
    unsigned brace = 0u;
    for (std::size_t index = 0u; index < input.size(); ++index)
    {
        const auto unit = input[index];
        if (unit == L'\\' && index + 1u < input.size())
        {
            ++index;
            continue;
        }
        if (opener == L'(')
        {
            if (unit == L'{')
                ++brace;
            else if (unit == L'}' && brace)
                --brace;
            else if (! brace && unit == L'(')
                ++depth;
            else if (! brace && unit == L')' && --depth == 0u)
            {
                input.remove_prefix(index + 1u);
                return true;
            }
        }
        else
        {
            if (unit == opener)
                ++depth;
            else if (unit == closer && --depth == 0u)
            {
                input.remove_prefix(index + 1u);
                return true;
            }
        }
    }
    input = {};
    return false;
}

wchar_t LookupBibAccent(wchar_t accent, wchar_t base) noexcept
{
    struct Entry
    {
        wchar_t accent{};
        wchar_t base{};
        wchar_t composed{};
    };
    static constexpr std::array<Entry, 108u> table{{
        // Umlaut / diaeresis
        {L'"', L'a', L'\u00e4'},
        {L'"', L'e', L'\u00eb'},
        {L'"', L'i', L'\u00ef'},
        {L'"', L'o', L'\u00f6'},
        {L'"', L'u', L'\u00fc'},
        {L'"', L'y', L'\u00ff'},
        {L'"', L'A', L'\u00c4'},
        {L'"', L'E', L'\u00cb'},
        {L'"', L'I', L'\u00cf'},
        {L'"', L'O', L'\u00d6'},
        {L'"', L'U', L'\u00dc'},
        {L'"', L'Y', L'\u0178'},
        // Acute
        {L'\'', L'a', L'\u00e1'},
        {L'\'', L'e', L'\u00e9'},
        {L'\'', L'i', L'\u00ed'},
        {L'\'', L'o', L'\u00f3'},
        {L'\'', L'u', L'\u00fa'},
        {L'\'', L'y', L'\u00fd'},
        {L'\'', L'c', L'\u0107'},
        {L'\'', L'n', L'\u0144'},
        {L'\'', L's', L'\u015b'},
        {L'\'', L'z', L'\u017a'},
        {L'\'', L'A', L'\u00c1'},
        {L'\'', L'E', L'\u00c9'},
        {L'\'', L'I', L'\u00cd'},
        {L'\'', L'O', L'\u00d3'},
        {L'\'', L'U', L'\u00da'},
        {L'\'', L'Y', L'\u00dd'},
        {L'\'', L'C', L'\u0106'},
        {L'\'', L'N', L'\u0143'},
        {L'\'', L'S', L'\u015a'},
        {L'\'', L'Z', L'\u0179'},
        // Grave
        {L'`', L'a', L'\u00e0'},
        {L'`', L'e', L'\u00e8'},
        {L'`', L'i', L'\u00ec'},
        {L'`', L'o', L'\u00f2'},
        {L'`', L'u', L'\u00f9'},
        {L'`', L'A', L'\u00c0'},
        {L'`', L'E', L'\u00c8'},
        {L'`', L'I', L'\u00cc'},
        {L'`', L'O', L'\u00d2'},
        {L'`', L'U', L'\u00d9'},
        // Circumflex
        {L'^', L'a', L'\u00e2'},
        {L'^', L'e', L'\u00ea'},
        {L'^', L'i', L'\u00ee'},
        {L'^', L'o', L'\u00f4'},
        {L'^', L'u', L'\u00fb'},
        {L'^', L'A', L'\u00c2'},
        {L'^', L'E', L'\u00ca'},
        {L'^', L'I', L'\u00ce'},
        {L'^', L'O', L'\u00d4'},
        {L'^', L'U', L'\u00db'},
        // Tilde
        {L'~', L'a', L'\u00e3'},
        {L'~', L'n', L'\u00f1'},
        {L'~', L'o', L'\u00f5'},
        {L'~', L'A', L'\u00c3'},
        {L'~', L'N', L'\u00d1'},
        {L'~', L'O', L'\u00d5'},
        // Cedilla
        {L'c', L'c', L'\u00e7'},
        {L'c', L'C', L'\u00c7'},
        {L'c', L's', L'\u015f'},
        {L'c', L'S', L'\u015e'},
        // Caron
        {L'v', L'c', L'\u010d'},
        {L'v', L's', L'\u0161'},
        {L'v', L'z', L'\u017e'},
        {L'v', L'r', L'\u0159'},
        {L'v', L'C', L'\u010c'},
        {L'v', L'S', L'\u0160'},
        {L'v', L'Z', L'\u017d'},
        {L'v', L'R', L'\u0158'},
        // Macron
        {L'=', L'a', L'\u0101'},
        {L'=', L'e', L'\u0113'},
        {L'=', L'i', L'\u012b'},
        {L'=', L'o', L'\u014d'},
        {L'=', L'u', L'\u016b'},
        {L'=', L'A', L'\u0100'},
        {L'=', L'E', L'\u0112'},
        {L'=', L'I', L'\u012a'},
        {L'=', L'O', L'\u014c'},
        {L'=', L'U', L'\u016a'},
        // Breve
        {L'u', L'a', L'\u0103'},
        {L'u', L'g', L'\u011f'},
        {L'u', L'u', L'\u016d'},
        {L'u', L'A', L'\u0102'},
        {L'u', L'G', L'\u011e'},
        {L'u', L'U', L'\u016c'},
        // Ring above
        {L'r', L'a', L'\u00e5'},
        {L'r', L'u', L'\u016f'},
        {L'r', L'A', L'\u00c5'},
        {L'r', L'U', L'\u016e'},
        // Double acute
        {L'H', L'o', L'\u0151'},
        {L'H', L'u', L'\u0171'},
        {L'H', L'O', L'\u0150'},
        {L'H', L'U', L'\u0170'},
        // Ogonek
        {L'k', L'a', L'\u0105'},
        {L'k', L'e', L'\u0119'},
        {L'k', L'A', L'\u0104'},
        {L'k', L'E', L'\u0118'},
        // Dot above
        {L'.', L'z', L'\u017c'},
        {L'.', L'Z', L'\u017b'},
        {L'.', L'e', L'\u0117'},
        {L'.', L'E', L'\u0116'},
        // Dotless i mapped with common accents
        {L'"', L'\u0131', L'\u00ef'},
        {L'\'', L'\u0131', L'\u00ed'},
        {L'`', L'\u0131', L'\u00ec'},
        {L'^', L'\u0131', L'\u00ee'},
        {L'=', L'\u0131', L'\u012b'},
        {L'~', L'\u0131', L'\u0129'},
    }};
    for (const auto& entry : table)
        if (entry.accent == accent && entry.base == base)
            return entry.composed;
    return base;
}

bool IsBibAsciiAlpha(wchar_t unit) noexcept
{
    return (unit >= L'a' && unit <= L'z') || (unit >= L'A' && unit <= L'Z');
}

bool DecodeBibEscape(std::wstring_view input, std::size_t& pos, std::wstring& value, bool emit, std::size_t maxLen)
{
    // Caller sits at '\\' with pos + 1 < input.size().
    const auto emitChar = [&](wchar_t c)
    {
        if (emit && value.size() <= maxLen)
            value.push_back(c);
    };
    const auto next             = input[pos + 1u];
    const auto readAccentTarget = [&](std::size_t start, wchar_t& target, std::size_t& consumedEnd) noexcept -> bool
    {
        std::size_t cur = start;
        while (cur < input.size() && IsBibSpace(input[cur]))
            ++cur;
        if (cur >= input.size())
            return false;
        if (input[cur] == L'{')
        {
            ++cur;
            while (cur < input.size() && IsBibSpace(input[cur]))
                ++cur;
            if (cur >= input.size())
                return false;
            if (input[cur] == L'\\' && cur + 1u < input.size() && (input[cur + 1u] == L'i' || input[cur + 1u] == L'j'))
            {
                target = input[cur + 1u] == L'i' ? L'\u0131' : L'\u0237';
                cur += 2u;
            }
            else
            {
                target = input[cur++];
            }
            while (cur < input.size() && IsBibSpace(input[cur]))
                ++cur;
            if (cur < input.size() && input[cur] == L'}')
            {
                consumedEnd = cur;
                return true;
            }
            return false;
        }
        if (input[cur] == L'\\' && cur + 1u < input.size() && (input[cur + 1u] == L'i' || input[cur + 1u] == L'j'))
        {
            target      = input[cur + 1u] == L'i' ? L'\u0131' : L'\u0237';
            consumedEnd = cur + 1u;
            return true;
        }
        target      = input[cur];
        consumedEnd = cur;
        return true;
    };

    if (next == L'"' || next == L'\'' || next == L'`' || next == L'^' || next == L'~' || next == L'=' || next == L'.')
    {
        wchar_t target{};
        std::size_t end{};
        if (readAccentTarget(pos + 2u, target, end))
        {
            emitChar(LookupBibAccent(next, target));
            pos = end;
            return true;
        }
        emitChar(next);
        pos += 1u;
        return true;
    }

    if (IsBibAsciiAlpha(next))
    {
        std::size_t wordEnd = pos + 1u;
        while (wordEnd < input.size() && IsBibAsciiAlpha(input[wordEnd]))
            ++wordEnd;
        const auto word = input.substr(pos + 1u, wordEnd - (pos + 1u));

        // Single-letter accents (\c, \v, \u, \r, \H, \k)
        if (word.size() == 1u && (word[0] == L'c' || word[0] == L'v' || word[0] == L'u' || word[0] == L'r' || word[0] == L'H' || word[0] == L'k'))
        {
            wchar_t target{};
            std::size_t end{};
            if (wordEnd < input.size() && (input[wordEnd] == L'{' || IsBibSpace(input[wordEnd])) && readAccentTarget(wordEnd, target, end))
            {
                emitChar(LookupBibAccent(word[0], target));
                pos = end;
                return true;
            }
        }

        // Formatting wrappers whose following braced argument should be kept as plain inner text.
        static constexpr std::array<std::wstring_view, 14u> wrappers{L"emph",
                                                                     L"textit",
                                                                     L"textbf",
                                                                     L"textrm",
                                                                     L"textsf",
                                                                     L"texttt",
                                                                     L"textsc",
                                                                     L"textup",
                                                                     L"underline",
                                                                     L"url",
                                                                     L"mbox",
                                                                     L"mathrm",
                                                                     L"mathit",
                                                                     L"mathbf"};
        if (std::ranges::find(wrappers, word) != wrappers.end())
        {
            std::size_t after = wordEnd;
            while (after < input.size() && IsBibSpace(input[after]))
                ++after;
            if (after < input.size() && input[after] == L'{')
            {
                pos = after - 1u; // Next loop iteration consumes '{' and emits inner text.
                return true;
            }
        }

        // Named symbol commands.
        static constexpr std::array<std::pair<std::wstring_view, wchar_t>, 13u> symbols{{
            {L"o", L'\u00f8'},
            {L"O", L'\u00d8'},
            {L"ae", L'\u00e6'},
            {L"AE", L'\u00c6'},
            {L"oe", L'\u0153'},
            {L"OE", L'\u0152'},
            {L"ss", L'\u00df'},
            {L"l", L'\u0142'},
            {L"L", L'\u0141'},
            {L"i", L'\u0131'},
            {L"j", L'\u0237'},
            {L"aa", L'\u00e5'},
            {L"AA", L'\u00c5'},
        }};
        for (const auto& [name, ch] : symbols)
        {
            if (word == name)
            {
                emitChar(ch);
                pos = wordEnd - 1u;
                if (wordEnd < input.size() && input[wordEnd] == L' ')
                    pos = wordEnd;
                return true;
            }
        }

        // Unknown control word: preserve literally so math/custom macros aren't silently garbled.
        for (std::size_t i = pos; i < wordEnd; ++i)
            emitChar(input[i]);
        pos = wordEnd - 1u;
        return true;
    }

    if (next == L'!' || next == L'-')
    {
        pos += 1u;
        return true;
    }
    if (next == L' ' || next == L',' || next == L';' || next == L':')
    {
        emitChar(L' ');
        pos += 1u;
        return true;
    }
    emitChar(next);
    pos += 1u;
    return true;
}

bool TryUnwrapSimpleEscapedBrace(std::wstring_view input, std::size_t openBrace, std::wstring& value, std::size_t& closeBrace, bool emit, std::size_t maxLen)
{
    if (openBrace + 2u >= input.size() || input[openBrace] != L'{' || input[openBrace + 1u] != L'\\')
        return false;
    std::wstring decoded;
    std::size_t pos = openBrace + 1u;
    if (! DecodeBibEscape(input, pos, decoded, true, 64u))
        return false;
    if (pos + 1u < input.size() && input[pos + 1u] == L'}')
    {
        if (emit)
        {
            for (const auto ch : decoded)
                if (value.size() <= maxLen)
                    value.push_back(ch);
        }
        closeBrace = pos + 1u;
        return true;
    }
    return false;
}

// Reads one braced, quoted, or bare BibTeX atom. When captureValue is false,
// skips arbitrarily large ignored field values (e.g., abstract/annote) without
// the 4,096-char cap. When preserveBraces is true, inner grouping braces are
// retained for BibAuthors while simple LaTeX accent braces like {\"o} unwrap.
bool TakeBibAtom(
    std::wstring_view& input, std::wstring& value, bool captureValue, bool preserveBraces, bool& trailingSpace, const BibMacros& macros, std::size_t maxLen)
{
    input = TrimBib(input);
    if (input.empty())
        return false;
    const auto opener = input.front();
    if (opener != L'{' && opener != L'"')
    {
        const auto end  = input.find_first_of(L",})#");
        const auto bare = TrimBib(input.substr(0u, end));
        if (bare.empty())
            return false;
        if (captureValue)
        {
            const auto macro                 = std::ranges::find_if(macros, [&](const auto& item) { return EqualOrdinalIgnoreCase(item.first, bare); });
            const std::wstring_view resolved = macro != macros.end() ? std::wstring_view(macro->second) : bare;
            const std::size_t spaceCost      = trailingSpace && ! value.empty() && ! resolved.empty() ? 1u : 0u;
            if (resolved.size() > maxLen || value.size() + spaceCost + resolved.size() > maxLen)
                return false;
            if (spaceCost)
                value.push_back(L' ');
            value.append(resolved);
        }
        trailingSpace = false;
        input.remove_prefix(std::min(end, input.size()));
        return true;
    }

    unsigned depth{};
    bool space = trailingSpace;
    for (std::size_t end = 1u; end < input.size(); ++end)
    {
        if (captureValue && value.size() > maxLen)
            return false;
        const auto unit = input[end];
        if (unit == L'\\' && end + 1u < input.size())
        {
            if (space && captureValue && ! value.empty())
                value.push_back(L' ');
            space = false;
            DecodeBibEscape(input, end, value, captureValue, maxLen);
        }
        else if (! depth && unit == (opener == L'{' ? L'}' : L'"'))
        {
            trailingSpace = space;
            input.remove_prefix(end + 1u);
            return ! captureValue || value.size() <= maxLen;
        }
        else if (unit == L'{')
        {
            if (preserveBraces)
            {
                if (space && captureValue && ! value.empty())
                    value.push_back(L' ');
                space = false;
                std::size_t closeBrace{};
                if (TryUnwrapSimpleEscapedBrace(input, end, value, closeBrace, captureValue, maxLen))
                {
                    end = closeBrace;
                    continue;
                }
                if (captureValue)
                    value.push_back(unit);
            }
            ++depth;
        }
        else if (unit == L'}' && depth)
        {
            --depth;
            if (preserveBraces && captureValue)
                value.push_back(unit);
        }
        else if (IsBibSpace(unit))
            space = true;
        else
        {
            if (space && captureValue && ! value.empty())
                value.push_back(L' ');
            space = false;
            if (captureValue)
                value.push_back(unit);
        }
    }
    return false;
}

bool TakeBibValue(std::wstring_view& input, std::wstring& value, bool captureValue, bool preserveBraces, const BibMacros& macros, std::size_t maxLen = 4096u)
{
    bool trailingSpace = false;
    if (! TakeBibAtom(input, value, captureValue, preserveBraces, trailingSpace, macros, maxLen))
        return false;
    for (;;)
    {
        input = TrimBib(input);
        if (! input.starts_with(L'#'))
            return true;
        input.remove_prefix(1u);
        if (! TakeBibAtom(input, value, captureValue, preserveBraces, trailingSpace, macros, maxLen))
            return false;
    }
}

bool IsBibAndToken(std::wstring_view text, std::size_t at) noexcept
{
    if (at + 3u > text.size())
        return false;
    const auto lower = [](wchar_t c) noexcept { return (c >= L'A' && c <= L'Z') ? static_cast<wchar_t>(c + (L'a' - L'A')) : c; };
    if (lower(text[at]) != L'a' || lower(text[at + 1u]) != L'n' || lower(text[at + 2u]) != L'd')
        return false;
    const bool leftSpace  = at > 0u && IsBibSpace(text[at - 1u]);
    const bool rightSpace = at + 3u < text.size() && IsBibSpace(text[at + 3u]);
    return leftSpace && rightSpace;
}

std::vector<std::wstring_view> SplitBibAuthors(std::wstring_view names)
{
    std::vector<std::wstring_view> parts;
    unsigned depth{};
    std::size_t start{};
    for (std::size_t i = 0u; i < names.size(); ++i)
    {
        const auto ch = names[i];
        if (ch == L'{')
            ++depth;
        else if (ch == L'}' && depth)
            --depth;
        else if (! depth && IsBibAndToken(names, i))
        {
            const auto piece = TrimBib(names.substr(start, i - start));
            if (! piece.empty())
                parts.push_back(piece);
            i += 3u;
            start = i;
        }
    }
    const auto last = TrimBib(names.substr(start));
    if (! last.empty())
        parts.push_back(last);
    return parts;
}

bool IsFullyBracedBibName(std::wstring_view name) noexcept
{
    if (name.size() < 2u || name.front() != L'{' || name.back() != L'}')
        return false;
    unsigned depth{};
    for (std::size_t i = 0u; i < name.size(); ++i)
    {
        if (name[i] == L'{')
            ++depth;
        else if (name[i] == L'}')
        {
            if (depth)
                --depth;
            if (! depth)
                return i + 1u == name.size();
        }
    }
    return false;
}

std::wstring StripBibBraces(std::wstring_view text)
{
    std::wstring result;
    result.reserve(text.size());
    for (const auto ch : text)
        if (ch != L'{' && ch != L'}')
            result.push_back(ch);
    return result;
}

std::size_t FindTopLevelChar(std::wstring_view text, wchar_t needle, bool fromBack) noexcept
{
    unsigned depth{};
    std::size_t match = text.npos;
    for (std::size_t i = 0u; i < text.size(); ++i)
    {
        const auto ch = text[i];
        if (ch == L'{')
            ++depth;
        else if (ch == L'}' && depth)
            --depth;
        else if (! depth && ch == needle)
        {
            if (! fromBack)
                return i;
            match = i;
        }
    }
    return match;
}

std::wstring_view TrimInitialDelims(std::wstring_view text) noexcept
{
    constexpr std::wstring_view delims = L" .-";
    const auto first                   = text.find_first_not_of(delims);
    return first == text.npos ? std::wstring_view{} : text.substr(first);
}

std::pair<std::wstring, std::wstring> BibAuthors(std::wstring_view names, PaperCitationStyle style)
{
    const auto parts = SplitBibAuthors(names);
    std::wstring firstFamily, shortLabel, formatted;
    unsigned count{};
    for (std::size_t partIndex = 0u; partIndex < parts.size(); ++partIndex)
    {
        const auto raw = parts[partIndex];
        std::wstring family, given;
        if (IsFullyBracedBibName(raw))
        {
            family = StripBibBraces(raw);
            family = std::wstring(TrimBib(family));
        }
        else
        {
            const auto comma = FindTopLevelChar(raw, L',', false);
            if (comma != raw.npos)
            {
                family = StripBibBraces(TrimBib(raw.substr(0u, comma)));
                given  = StripBibBraces(TrimBib(raw.substr(comma + 1u)));
            }
            else
            {
                const auto space = FindTopLevelChar(raw, L' ', true);
                family           = StripBibBraces(TrimBib(raw.substr(space == raw.npos ? 0u : space + 1u)));
                given            = space == raw.npos ? std::wstring{} : StripBibBraces(TrimBib(raw.substr(0u, space)));
            }
        }
        if (family.empty() && given.empty())
            continue;
        std::wstring initials;
        std::wstring_view givenView = TrimInitialDelims(given);
        while (! givenView.empty())
        {
            if (! initials.empty() && style != PaperCitationStyle::Vancouver)
                initials += L' ';
            std::size_t unitCount = 1u;
            if (givenView.front() >= 0xD800u && givenView.front() <= 0xDBFFu && givenView.size() >= 2u && givenView[1u] >= 0xDC00u && givenView[1u] <= 0xDFFFu)
                unitCount = 2u;
            initials.append(givenView.substr(0u, unitCount));
            if (style != PaperCitationStyle::Vancouver)
                initials += L'.';
            givenView.remove_prefix(unitCount);
            const auto next = givenView.find_first_of(L" .-");
            givenView       = next == givenView.npos ? std::wstring_view{} : TrimInitialDelims(givenView.substr(next + 1u));
        }
        ++count;
        if (count == 1u)
        {
            firstFamily = family;
            shortLabel  = family;
        }
        else if (count == 2u)
            shortLabel += L" & " + family;
        if (! formatted.empty())
            formatted += partIndex + 1u == parts.size() && style == PaperCitationStyle::Apa ? L", & " : L", ";
        if (style == PaperCitationStyle::Ieee && ! initials.empty())
            formatted += initials + L" " + family;
        else
        {
            formatted += family;
            if (! initials.empty())
                formatted += (style == PaperCitationStyle::Apa ? L", " : L" ") + initials;
        }
    }
    if (count > 2u)
        shortLabel = firstFamily + L" et al.";
    return {std::move(shortLabel), std::move(formatted)};
}

PaperReferences ParseBibliography(std::wstring_view input, PaperCitationStyle style)
{
    auto records = std::make_shared<std::vector<PaperReference>>();
    BibMacros macros;
    for (std::size_t at{}; records->size() < 512u && (at = input.find(L'@')) != input.npos;)
    {
        input.remove_prefix(at + 1u);
        const auto start = input.find_first_not_of(L"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ \r\n\t");
        if (start == input.npos || (input[start] != L'{' && input[start] != L'('))
            continue;
        const auto type   = TrimBib(input.substr(0u, start));
        const auto opener = input[start];
        const auto close  = opener == L'{' ? L'}' : L')';
        input.remove_prefix(start + 1u);

        if (EqualOrdinalIgnoreCase(type, L"comment") || EqualOrdinalIgnoreCase(type, L"preamble"))
        {
            static_cast<void>(SkipBalancedBibBody(input, opener, close));
            continue;
        }
        if (EqualOrdinalIgnoreCase(type, L"string"))
        {
            const auto eq = input.find_first_of(L"=})");
            if (eq != input.npos && input[eq] == L'=' && macros.size() < 128u)
            {
                const auto name        = TrimBib(input.substr(0u, eq));
                std::wstring_view body = input.substr(eq + 1u);
                std::wstring val;
                if (! name.empty() && name.size() <= 64u && std::ranges::all_of(name, BibliographyKeyUnit) &&
                    TakeBibValue(body, val, true, false, macros, 256u))
                {
                    const auto existing = std::ranges::find_if(macros, [&](const auto& item) { return EqualOrdinalIgnoreCase(item.first, name); });
                    if (existing != macros.end())
                        existing->second = std::move(val);
                    else
                        macros.emplace_back(std::wstring(name), std::move(val));
                }
            }
            static_cast<void>(SkipBalancedBibBody(input, opener, close));
            continue;
        }

        const auto keyEnd = input.find_first_of(L",})");
        if (keyEnd == input.npos || input[keyEnd] != L',')
        {
            static_cast<void>(SkipBalancedBibBody(input, opener, close));
            continue;
        }
        const auto key = TrimBib(input.substr(0u, keyEnd));
        input.remove_prefix(keyEnd + 1u);
        if (key.empty() || key.size() > 96u || ! std::ranges::all_of(key, BibliographyKeyUnit))
        {
            static_cast<void>(SkipBalancedBibBody(input, opener, close));
            continue;
        }

        constexpr std::array fields{L"author", L"title", L"year", L"journal", L"booktitle", L"publisher", L"volume", L"number", L"pages", L"doi", L"url"};
        std::array<std::wstring, fields.size()> values;
        bool complete = false;
        for (;;)
        {
            input = TrimBib(input);
            if (input.empty())
                break;
            if (input.front() == close)
            {
                input.remove_prefix(1u);
                complete = true;
                break;
            }
            const auto equals = input.find_first_of(L"=,)}@");
            if (equals == input.npos || input[equals] != L'=')
                break;
            const auto name = TrimBib(input.substr(0u, equals));
            input.remove_prefix(equals + 1u);
            const auto field      = std::ranges::find_if(fields, [&](const auto* item) { return EqualOrdinalIgnoreCase(name, item); });
            const bool keepField  = field != fields.end();
            const bool keepBraces = keepField && field == fields.begin();
            std::wstring value;
            if (! TakeBibValue(input, value, keepField, keepBraces, macros))
                break;
            if (keepField)
                values[static_cast<std::size_t>(field - fields.begin())] = std::move(value);
            input = TrimBib(input);
            if (! input.starts_with(L','))
            {
                if (input.empty() || input.front() != close)
                    break;
                continue;
            }
            input.remove_prefix(1u);
        }
        if (! complete)
            static_cast<void>(SkipBalancedBibBody(input, opener, close));
        auto& [author, title, year, journal, book, publisher, volume, issue, pages, doi, url] = values;
        if (! complete || title.empty())
            continue;
        auto [label, entry] = BibAuthors(author, style);
        if (label.empty())
            label = title;
        // Bibliographic-style tokens ("n.d.", "et al.", "vol.", "no.", "pp.") are
        // defined by APA/IEEE/Vancouver style conventions rather than UI chrome.
        if (year.empty())
            year = L"n.d.";
        const auto& venue = ! journal.empty() ? journal : ! book.empty() ? book : publisher;
        if (style == PaperCitationStyle::Apa)
        {
            if (! entry.empty())
                entry += L". ";
            entry += L"(" + year + L"). " + title + L".";
            if (! venue.empty())
                entry += L" " + venue;
            if (! volume.empty())
                entry += L", " + volume + (issue.empty() ? L"" : L"(" + issue + L")");
            if (! pages.empty())
                entry += L", " + pages;
        }
        else if (style == PaperCitationStyle::Ieee)
        {
            if (! entry.empty())
                entry += L", ";
            entry += L"\u201c" + title + L",\u201d";
            if (! venue.empty())
                entry += L" " + venue + L",";
            if (! volume.empty())
                entry += L" vol. " + volume + L",";
            if (! issue.empty())
                entry += L" no. " + issue + L",";
            if (! pages.empty())
                entry += L" pp. " + pages + L",";
            entry += L" " + year;
        }
        else
        {
            if (! entry.empty())
                entry += L". ";
            entry += title + L".";
            if (! venue.empty())
                entry += L" " + venue + L".";
            entry += L" " + year;
            if (! volume.empty())
                entry += L";" + volume + (issue.empty() ? L"" : L"(" + issue + L")");
            if (! pages.empty())
                entry += L":" + pages;
        }
        entry += L".";
        if (! doi.empty())
        {
            if (StartsWithAsciiOrdinalIgnoreCase(doi, L"http://") || StartsWithAsciiOrdinalIgnoreCase(doi, L"https://"))
                entry += L" " + doi;
            else
                entry += L" https://doi.org/" + doi;
        }
        else if (! url.empty())
            entry += L" " + url;
        if (entry.size() <= 8192u)
            records->push_back({std::wstring(key), std::move(label), std::move(year), std::move(entry)});
    }
    std::ranges::stable_sort(*records, {}, &PaperReference::key);
    const auto duplicates = std::ranges::unique(*records, {}, &PaperReference::key);
    records->erase(duplicates.begin(), duplicates.end());
    return records->empty() ? nullptr : std::move(records);
}

std::filesystem::path BibliographyPath(const std::filesystem::path& document, std::wstring_view bibliography)
{
    if (document.empty() || bibliography.empty() || bibliography.find(L':') != bibliography.npos)
        return {};
    const std::filesystem::path relative(bibliography);
    if (relative.has_root_path() || relative.has_root_name() || ! EqualOrdinalIgnoreCase(relative.extension().native(), L".bib"))
        return {};
    for (const auto& component : relative)
        if (component == L"..")
            return {};
    auto path = (document.parent_path() / relative).lexically_normal();
    // BibTeX follows only local drive paths (including extended \\?\X:\ paths).
    // Markdown's network image permission does not cover an independently supplied bibliography.
    const auto& native    = path.native();
    const auto rootEnd    = RootNameEnd(native);
    const bool localDrive = (rootEnd == 2u) || (rootEnd == 6u && native.starts_with(L"\\\\?\\"));
    return localDrive && path.is_absolute() ? path : std::filesystem::path{};
}

struct BibliographyStamp
{
    std::uint64_t size{};
    std::uint64_t modified{};
    std::uint64_t hash{};
    bool exists{};
    bool operator==(const BibliographyStamp&) const = default;
};

PaperReferences ReadBibliography(const std::filesystem::path& path,
                                 PaperCitationStyle style,
                                 BibliographyStamp* stampOut = nullptr,
                                 HRESULT* errorOut           = nullptr)
{
    if (stampOut)
        *stampOut = {};
    if (errorOut)
        *errorOut = S_OK;
    if (path.empty() || style == PaperCitationStyle::None)
        return {};
    std::filesystem::path driveRoot = path.root_path();
    if (driveRoot.native().starts_with(L"\\\\?\\") && driveRoot.native().size() >= 7u)
        driveRoot = driveRoot.native().substr(4u, 3u);
    if (GetDriveTypeW(driveRoot.c_str()) == DRIVE_REMOTE)
    {
        if (errorOut)
            *errorOut = E_ACCESSDENIED;
        return {};
    }
    std::string bytes;
    const HRESULT readHr = ReadImageFileBytes(path.native(), bytes, nullptr, 128u * 1024u);
    if (FAILED(readHr))
    {
        if (errorOut)
            *errorOut = readHr;
        return {};
    }
    if (stampOut)
    {
        stampOut->size   = bytes.size();
        stampOut->hash   = ContentHash(bytes);
        stampOut->exists = true;
        WIN32_FILE_ATTRIBUTE_DATA attrs{};
        if (GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &attrs))
            stampOut->modified = (static_cast<std::uint64_t>(attrs.ftLastWriteTime.dwHighDateTime) << 32u) | attrs.ftLastWriteTime.dwLowDateTime;
    }
    std::string_view input(bytes);
    if (input.starts_with("\xef\xbb\xbf"))
        input.remove_prefix(3u);
    std::wstring decoded;
    if (TryDecodeUtf8(input, decoded) != SourceResult::Success || decoded.find(L'\0') != decoded.npos)
    {
        if (errorOut)
            *errorOut = HRESULT_FROM_WIN32(ERROR_INVALID_DATA);
        return {};
    }
    return ParseBibliography(decoded, style);
}
#endif
} // namespace

#if defined(DXUI_HAS_MANUSCRIPT_TYPESETTING)
std::filesystem::path ResolvePaperBibliographyPath(const std::filesystem::path& document, std::wstring_view bibliography)
{
    return BibliographyPath(document, bibliography);
}

std::pair<std::wstring, std::wstring> FormatPaperBibAuthors(std::wstring_view names, PaperCitationStyle style)
{
    return BibAuthors(names, style);
}

PaperReferences ParsePaperBibliography(std::wstring_view input, PaperCitationStyle style)
{
    return ParseBibliography(input, style);
}

PaperReferences LoadPaperBibliography(const std::filesystem::path& document, const PaperProfile& profile, HRESULT* error)
{
    const auto path = BibliographyPath(document, profile.bibliography);
    if (! document.empty() && ! profile.bibliography.empty() && profile.citationStyle != PaperCitationStyle::None && path.empty())
    {
        if (error)
            *error = E_ACCESSDENIED;
        return {};
    }
    return ReadBibliography(path, profile.citationStyle, nullptr, error);
}

struct PaperBibliographyLoader::State
{
    State()                        = default;
    State(const State&)            = delete;
    State& operator=(const State&) = delete;
    State(State&&)                 = delete;
    State& operator=(State&&)      = delete;

    struct Key
    {
        std::filesystem::path path;
        PaperCitationStyle style{};
    };

    static void CALLBACK Worker(PTP_CALLBACK_INSTANCE, void* context) noexcept
    try
    {
        auto item        = std::unique_ptr<ProcessWorkItem<State>>(static_cast<ProcessWorkItem<State>*>(context));
        auto lease       = std::move(item->lease);
        const auto state = std::move(item->state);
        for (;;)
        {
            std::optional<Key> query;
            std::uint64_t revision{};
            bool isRevalidate{};
            bool canStatSkip{};
            BibliographyStamp knownStamp{};
            {
                const std::lock_guard lock(state->mutex);
                if (! state->queued || ! state->window)
                {
                    state->working = false;
                    return;
                }
                query             = state->requested;
                revision          = state->revision;
                isRevalidate      = state->revalidate;
                canStatSkip       = isRevalidate && state->stamp.exists && SUCCEEDED(state->lastError);
                knownStamp        = state->stamp;
                state->queued     = false;
                state->revalidate = false;
            }
            if (canStatSkip)
            {
                WIN32_FILE_ATTRIBUTE_DATA attrs{};
                if (GetFileAttributesExW(query->path.c_str(), GetFileExInfoStandard, &attrs) &&
                    ! (attrs.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)))
                {
                    const std::uint64_t size = (static_cast<std::uint64_t>(attrs.nFileSizeHigh) << 32u) | attrs.nFileSizeLow;
                    const std::uint64_t modified =
                        (static_cast<std::uint64_t>(attrs.ftLastWriteTime.dwHighDateTime) << 32u) | attrs.ftLastWriteTime.dwLowDateTime;
                    if (size == knownStamp.size && modified == knownStamp.modified)
                        continue;
                }
            }
            state->diskReads.fetch_add(1u, std::memory_order_relaxed);
            BibliographyStamp nextStamp{};
            HRESULT nextError = S_OK;
            auto result       = ReadBibliography(query->path, query->style, &nextStamp, &nextError);
            {
                const std::lock_guard lock(state->mutex);
                if (state->window && state->revision == revision)
                {
                    if (isRevalidate && nextStamp == state->stamp && nextError == state->lastError)
                        continue;
                    state->references = std::move(result);
                    state->stamp      = nextStamp;
                    state->lastError  = nextError;
                    state->pending    = false;
                    state->changed    = true;
                    (void)PostMessageW(state->window, state->message, 0, 0);
                }
            }
        }
    }
    catch (const std::bad_alloc&)
    {
        DxUi::Failure::FailAllocation();
    }
    catch (const std::exception&)
    {
        DxUi::Failure::FailUnexpected();
    }

    std::mutex mutex;
    std::optional<Key> requested;
    std::filesystem::path document;
    std::wstring authoredPath;
    PaperReferences references;
    BibliographyStamp stamp;
    HRESULT lastError = S_OK;
    std::uint64_t revision{};
    HWND window{};
    UINT message{};
    bool queued{}, revalidate{}, pending{}, working{}, changed{};
    std::atomic_uint64_t workerSubmits{};
    std::atomic_uint64_t diskReads{};

    bool SubmitLocked(const std::shared_ptr<State>& self)
    {
        auto work = std::make_unique<ProcessWorkItem<State>>(self);
        if (SUCCEEDED(ProcessWork::Acquire(work->lease)) && TrySubmitThreadpoolCallback(Worker, work.get(), nullptr))
        {
            working = true;
            workerSubmits.fetch_add(1u, std::memory_order_relaxed);
            static_cast<void>(work.release());
            return true;
        }
        return false;
    }
};

PaperBibliographyLoader::~PaperBibliographyLoader()
{
    Close();
}

void PaperBibliographyLoader::Close() noexcept
{
    if (auto state = std::exchange(_state, {}))
    {
        const std::lock_guard lock(state->mutex);
        state->window = nullptr;
        state->queued = false;
    }
}

void PaperBibliographyLoader::Clear()
{
    if (_state)
    {
        const std::lock_guard lock(_state->mutex);
        if (! _state->requested && SUCCEEDED(_state->lastError))
            return;
        ++_state->revision;
        _state->requested.reset();
        _state->document.clear();
        _state->authoredPath.clear();
        _state->references.reset();
        _state->stamp     = {};
        _state->lastError = S_OK;
        _state->queued = _state->revalidate = _state->pending = _state->changed = false;
    }
}

PaperReferences PaperBibliographyLoader::Request(const std::filesystem::path& document, const PaperProfile& profile, HWND window, UINT message, bool revalidate)
{
    if (profile.bibliography.empty() || profile.citationStyle == PaperCitationStyle::None || ! window)
    {
        Clear();
        return {};
    }
    if (! _state)
        _state = std::make_shared<State>();
    const std::lock_guard lock(_state->mutex);
    if (_state->requested && _state->document == document && _state->authoredPath == profile.bibliography && _state->requested->style == profile.citationStyle)
    {
        if (revalidate && ! _state->queued && ! _state->working && ! _state->requested->path.empty())
        {
            _state->window     = window;
            _state->message    = message;
            _state->revalidate = true;
            _state->queued     = true;
            if (! _state->SubmitLocked(_state))
                _state->queued = _state->revalidate = false;
        }
        return _state->references;
    }
    State::Key next{BibliographyPath(document, profile.bibliography), profile.citationStyle};
    _state->window  = window;
    _state->message = message;
    ++_state->revision;
    _state->document     = document;
    _state->authoredPath = profile.bibliography;
    const auto hasPath   = ! next.path.empty();
    _state->requested    = std::move(next);
    _state->references.reset();
    _state->stamp      = {};
    _state->lastError  = (! document.empty() && ! hasPath) ? E_ACCESSDENIED : S_OK;
    _state->changed    = false;
    _state->revalidate = false;
    _state->queued = _state->pending = hasPath;
    if (hasPath && ! _state->working && ! _state->SubmitLocked(_state))
        _state->queued = _state->pending = false;
    return {};
}

HRESULT PaperBibliographyLoader::LastError() const
{
    if (! _state)
        return S_OK;
    const std::lock_guard lock(_state->mutex);
    return _state->lastError;
}

bool PaperBibliographyLoader::TakeChanged()
{
    if (! _state)
        return false;
    const std::lock_guard lock(_state->mutex);
    return std::exchange(_state->changed, false);
}

bool PaperBibliographyLoader::Pending() const
{
    if (! _state)
        return false;
    const std::lock_guard lock(_state->mutex);
    return _state->pending;
}

#if defined(ENABLE_TESTS)
std::uint64_t PaperBibliographyLoader::WorkerSubmitsForTest() const noexcept
{
    return _state ? _state->workerSubmits.load(std::memory_order_relaxed) : 0u;
}

std::uint64_t PaperBibliographyLoader::DiskReadsForTest() const noexcept
{
    return _state ? _state->diskReads.load(std::memory_order_relaxed) : 0u;
}

bool PaperBibliographyLoader::IsWorkingForTest() const
{
    if (! _state)
        return false;
    const std::lock_guard lock(_state->mutex);
    return _state->working;
}
#endif
#endif

DxUi::RichText::SourceResult ReadPaperProfile(const MarkdownSyntax& syntax, std::optional<PaperProfile>& output, MarkdownRange& issue)
{
    std::optional<YamlFrontMatter> yaml;
    const auto status = TryReadYamlFrontMatter(syntax, yaml);
    if (status != SourceResult::Success)
    {
        const auto nodes = syntax.Nodes();
        if (! nodes.empty() && nodes[0].firstChild != MarkdownNoNode)
            issue = nodes[nodes[0].firstChild].block.source;
        return status;
    }
    const auto* settings = yaml ? yaml->Member(yaml->Root(), L"paper") : nullptr;
    if (! settings)
    {
        output.reset();
        return SourceResult::Success;
    }
    const auto* metadata = yaml->Root();
    PaperProfile staged;
    staged.header = yaml->Source();
    issue         = staged.header;
    if (! ReadDimensions(*yaml, *settings, staged, issue) || ! ReadFonts(*yaml, yaml->Member(metadata, L"fonts"), staged, issue) ||
        ! BoundedString(yaml->Member(metadata, L"title"), staged.title, 4096u, issue) ||
        ! BoundedString(yaml->Member(metadata, L"date"), staged.date, 128u, issue) ||
        ! BoundedString(yaml->Member(metadata, L"running-title"), staged.runningTitle, 255u, issue) ||
        ! BoundedString(yaml->Member(metadata, L"bibliography"), staged.bibliography, 1024u, issue) ||
        ! ReadCitationStyle(yaml->Member(metadata, L"csl"), staged.citationStyle, issue) ||
        ! StringList(*yaml, yaml->Member(metadata, L"keywords"), staged.keywords, issue))
        return SourceResult::InvalidArgument;
    if (const auto* authors = yaml->Member(metadata, L"author"))
    {
        issue = authors->source;
        if (authors->kind != YamlMetadataKind::Sequence || authors->children.size() > 128u)
            return SourceResult::InvalidArgument;
        for (const auto child : authors->children)
        {
            const auto* author = yaml->Node(child);
            if (! author || author->kind != YamlMetadataKind::Mapping)
                return SourceResult::InvalidArgument;
            PaperAuthor value;
            if (! BoundedString(yaml->Member(author, L"name"), value.name, 255u, issue) ||
                ! StringList(*yaml, yaml->Member(author, L"affiliations"), value.affiliations, issue) ||
                ! BoundedString(yaml->Member(author, L"email"), value.email, 255u, issue) ||
                ! BoundedString(yaml->Member(author, L"note"), value.note, 512u, issue))
                return SourceResult::InvalidArgument;
            staged.authors.push_back(std::move(value));
        }
    }
    FindAbstract(syntax, staged);
    output = std::move(staged);
    return SourceResult::Success;
}

DxUi::RichTextEditorAppearance BuildPaperAppearance(const PaperProfile& profile,
                                                    IDWriteFactory* factory,
                                                    const std::shared_ptr<const PaperHeading>& previousHeading)
{
    wil::com_ptr<IDWriteFontCollection> collection;
    if (factory)
        static_cast<void>(factory->GetSystemFontCollection(collection.put()));
    const auto family = [&](PaperFontRole role, const wchar_t* fallback)
    {
        const auto& wanted = profile.Font(role).family;
        UINT32 index{};
        BOOL present{};
        if (! collection || FAILED(collection->FindFamilyName(wanted.c_str(), &index, &present)) || ! present)
            return std::wstring(fallback);
        if (role == PaperFontRole::Math)
        {
            wil::com_ptr<IDWriteFontFamily> fontFamily;
            wil::com_ptr<IDWriteFont> font;
            wil::com_ptr<IDWriteFontFace> face;
            if (FAILED(collection->GetFontFamily(index, fontFamily.put())) ||
                FAILED(fontFamily->GetFirstMatchingFont(DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STRETCH_NORMAL, DWRITE_FONT_STYLE_NORMAL, font.put())) ||
                FAILED(font->CreateFontFace(face.put())))
                return std::wstring(fallback);
            const void* table{};
            void* context{};
            UINT32 size{};
            if (FAILED(face->TryGetFontTable(DWRITE_MAKE_OPENTYPE_TAG('M', 'A', 'T', 'H'), &table, &size, &context, &present)) || ! present)
                return std::wstring(fallback);
            const bool validMathTable = table && size >= 10u;
            face->ReleaseFontTable(context);
            if (! validMathTable)
                return std::wstring(fallback);
        }
        return wanted;
    };
    DxUi::RichTextEditorAppearance style;
    style.paper = profile.layout;
#if defined(DXUI_HAS_MANUSCRIPT_TYPESETTING)
    style.paper->justifyText = profile.justifyText;
    style.paper->pageNumbers = profile.pageNumbers;
#endif
    style.bodyFontSizeDip      = profile.bodySize * (4.f / 3.f);
    style.codeFontSizeDip      = 10.f * (4.f / 3.f);
    style.lineHeightMultiplier = profile.lineSpacing;
    style.bodyFontFamily       = family(PaperFontRole::Body, L"Times New Roman");
    style.headingFontFamily    = family(PaperFontRole::Headings, style.bodyFontFamily.c_str());
    style.codeFontFamily       = family(PaperFontRole::Code, L"Consolas");
    style.mathFontFamily       = family(PaperFontRole::Math, L"Cambria Math");
    style.headingFontSizeDip   = {14.f * (4.f / 3.f), 14.f * (4.f / 3.f), 16.f, 44.f / 3.f, 44.f / 3.f, 44.f / 3.f};
    style.headingLineHeightMultiplier.fill(profile.lineSpacing);
    style.paragraphSpacingAfterLines = .32f;
    style.listItemSpacingDip         = 3.f;
    style.semanticSpacing =
        SemanticSpacing{.headingBeforeDip = {0.f, 9.f, 9.f, 6.f, 6.f, 6.f}, .headingAfterDip = {3.f, 3.f, 3.f, 3.f, 3.f, 3.f}, .containerIndentDip = 10.f};
    {
        PaperHeading heading;
        heading.title             = profile.title;
        heading.titleFontFamily   = family(PaperFontRole::Title, style.headingFontFamily.c_str());
        heading.runningTitle      = profile.runningTitle;
        heading.runningFontFamily = family(PaperFontRole::RunningHeader, style.bodyFontFamily.c_str());
        heading.citationStyle     = static_cast<DxUi::RichText::PaperCitationStyle>(profile.citationStyle);
        heading.references        = profile.references;
        heading.appendReferences  = heading.references && style.paper->referencesFrom == (std::numeric_limits<std::size_t>::max)();
        BuildByline(profile, heading);
        if (previousHeading && *previousHeading == heading)
            style.paperHeading = previousHeading;
        else
            style.paperHeading = std::make_shared<const PaperHeading>(std::move(heading));
    }
    return style;
}

void ApplyPaperAppearance(const DxUi::RichTextEditorAppearance& paper, DxUi::RichTextEditorAppearance& target)
{
    target.paper                       = paper.paper;
    target.paperHeading                = paper.paperHeading;
    target.maximumTextWidthDip         = paper.paper->widthDip;
    target.zoom                        = 1.f;
    target.bodyFontSizeDip             = paper.bodyFontSizeDip;
    target.codeFontSizeDip             = paper.codeFontSizeDip;
    target.lineHeightMultiplier        = paper.lineHeightMultiplier;
    target.headingFontSizeDip          = paper.headingFontSizeDip;
    target.headingLineHeightMultiplier = paper.headingLineHeightMultiplier;
    target.bodyFontFamily              = paper.bodyFontFamily;
    target.headingFontFamily           = paper.headingFontFamily;
    target.codeFontFamily              = paper.codeFontFamily;
    target.mathFontFamily              = paper.mathFontFamily;
    target.paragraphSpacingAfterLines  = paper.paragraphSpacingAfterLines;
    target.listItemSpacingDip          = paper.listItemSpacingDip;
    target.semanticSpacing             = paper.semanticSpacing;
    target.tableOverflow               = false;
}
} // namespace RedTilde
#endif
