#include "PaperProfile.h"
#if defined(DXUI_HAS_RICH_PAPER_LAYOUT)
#include "Common/TextUtilities.h"
#include <charconv>
#if defined(DXUI_HAS_MANUSCRIPT_TYPESETTING)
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
            font = profile.Font(role == PaperFontRole::Title ? PaperFontRole::Headings : PaperFontRole::Body);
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
                label += L"\u02d2";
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
           unit == L'.';
}

std::wstring_view TrimBib(std::wstring_view text) noexcept
{
    constexpr std::wstring_view spaces = L" \t\r\n";
    const auto first                   = text.find_first_not_of(spaces);
    return first == text.npos ? std::wstring_view{} : text.substr(first, text.find_last_not_of(spaces) - first + 1u);
}

// Each field is a braced, quoted or bare value. Nested braces group
// capitalization in titles and names and are omitted from the display.
bool TakeBibValue(std::wstring_view& input, std::wstring& value)
{
    input = TrimBib(input);
    if (input.empty())
        return false;
    const auto opener = input.front();
    if (opener != L'{' && opener != L'"')
    {
        const auto end  = input.find_first_of(L",})");
        const auto bare = TrimBib(input.substr(0u, end));
        if (bare.size() > 4096u)
            return false;
        value.assign(bare);
        input.remove_prefix(std::min(end, input.size()));
        return true;
    }

    unsigned depth{};
    bool space{};
    for (std::size_t end = 1u; end < input.size() && value.size() <= 4096u; ++end)
    {
        const auto unit = input[end];
        if (unit == L'\\' && end + 1u < input.size())
        {
            if (space && ! value.empty())
                value += L' ';
            space = false;
            value += input[++end];
        }
        else if (! depth && unit == (opener == L'{' ? L'}' : L'"'))
        {
            input.remove_prefix(end + 1u);
            return true;
        }
        else if (unit == L'{')
            ++depth;
        else if (unit == L'}' && depth)
            --depth;
        else if (unit == L' ' || unit == L'\t' || unit == L'\n' || unit == L'\r')
            space = true;
        else
        {
            if (space && ! value.empty())
                value += L' ';
            space = false;
            value += unit;
        }
    }
    return false;
}

std::pair<std::wstring, std::wstring> BibAuthors(std::wstring_view names, PaperCitationStyle style)
{
    std::wstring shortLabel, formatted;
    unsigned count{};
    while (! names.empty())
    {
        const auto end  = names.find(L" and ");
        const auto name = TrimBib(names.substr(0u, end));
        names           = end == names.npos ? std::wstring_view{} : names.substr(end + 5u);
        if (name.empty())
            continue;
        const auto comma  = name.find(L',');
        const auto space  = name.find_last_of(L' ');
        const auto family = comma != name.npos ? TrimBib(name.substr(0u, comma)) : name.substr(space == name.npos ? 0u : space + 1u);
        auto given        = comma != name.npos ? TrimBib(name.substr(comma + 1u)) : name.substr(0u, space == name.npos ? 0u : space);
        std::wstring initials;
        while (! given.empty())
        {
            if (! initials.empty() && style != PaperCitationStyle::Vancouver)
                initials += L' ';
            initials += given.front();
            if (style != PaperCitationStyle::Vancouver)
                initials += L'.';
            const auto next = given.find_first_of(L" .-");
            given           = next == given.npos ? std::wstring_view{} : TrimBib(given.substr(next + 1u));
        }
        ++count;
        if (count == 1u)
            shortLabel = family;
        else if (count == 2u)
            shortLabel += L" & " + std::wstring(family);
        if (! formatted.empty())
            formatted += names.empty() && style == PaperCitationStyle::Apa ? L", & " : L", ";
        if (style == PaperCitationStyle::Ieee && ! initials.empty())
            formatted += initials + L" " + std::wstring(family);
        else
        {
            formatted += family;
            if (! initials.empty())
                formatted += (style == PaperCitationStyle::Apa ? L", " : L" ") + initials;
        }
    }
    if (count > 2u)
    {
        shortLabel.resize(shortLabel.find(L" & "));
        shortLabel += L" et al.";
    }
    return {std::move(shortLabel), std::move(formatted)};
}

PaperReferences ParseBibliography(std::wstring_view input, PaperCitationStyle style)
{
    auto records = std::make_shared<std::vector<PaperReference>>();
    for (std::size_t at{}; records->size() < 512u && (at = input.find(L'@')) != input.npos;)
    {
        input.remove_prefix(at + 1u);
        const auto start = input.find_first_not_of(L"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ \r\n\t");
        if (start == input.npos || (input[start] != L'{' && input[start] != L'('))
            continue;
        const auto type  = TrimBib(input.substr(0u, start));
        const auto close = input[start] == L'{' ? L'}' : L')';
        input.remove_prefix(start + 1u);
        const auto keyEnd = input.find_first_of(L",})\r\n");
        if (keyEnd == input.npos || input[keyEnd] != L',')
            continue;
        const auto key = TrimBib(input.substr(0u, keyEnd));
        input.remove_prefix(keyEnd + 1u);
        if (key.empty() || key.size() > 96u || ! std::ranges::all_of(key, BibliographyKeyUnit) || EqualOrdinalIgnoreCase(type, L"string") ||
            EqualOrdinalIgnoreCase(type, L"comment") || EqualOrdinalIgnoreCase(type, L"preamble"))
            continue;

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
            std::wstring value;
            if (! TakeBibValue(input, value))
                break;
            const auto field = std::ranges::find_if(fields, [&](const auto* item) { return EqualOrdinalIgnoreCase(name, item); });
            if (field != fields.end())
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
        auto& [author, title, year, journal, book, publisher, volume, issue, pages, doi, url] = values;
        if (! complete || title.empty())
            continue;
        auto [label, entry] = BibAuthors(author, style);
        if (label.empty())
            label = title;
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
            entry += L" https://doi.org/" + doi;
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
    if (relative.has_root_path() || ! EqualOrdinalIgnoreCase(relative.extension().native(), L".bib"))
        return {};
    for (const auto& component : relative)
        if (component == L"..")
            return {};
    auto path = (document.parent_path() / relative).lexically_normal();
    // BibTeX follows only local drive paths. Markdown's network image permission
    // does not cover an independently supplied bibliography.
    return path.root_name().native().size() == 2u && path.is_absolute() ? path : std::filesystem::path{};
}

PaperReferences ReadBibliography(const std::filesystem::path& path, PaperCitationStyle style)
{
    if (path.empty() || style == PaperCitationStyle::None || GetDriveTypeW(path.root_path().c_str()) == DRIVE_REMOTE)
        return {};
    std::string bytes;
    if (FAILED(ReadImageFileBytes(path.native(), bytes, nullptr, 128u * 1024u)))
        return {};
    std::string_view input(bytes);
    if (input.starts_with("\xef\xbb\xbf"))
        input.remove_prefix(3u);
    std::wstring decoded;
    if (TryDecodeUtf8(input, decoded) != SourceResult::Success || decoded.find(L'\0') != decoded.npos)
        return {};
    return ParseBibliography(decoded, style);
}
#endif
} // namespace

#if defined(DXUI_HAS_MANUSCRIPT_TYPESETTING)
PaperReferences LoadPaperBibliography(const std::filesystem::path& document, const PaperProfile& profile)
{
    return ReadBibliography(BibliographyPath(document, profile.bibliography), profile.citationStyle);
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
            {
                const std::lock_guard lock(state->mutex);
                if (! state->queued || ! state->window)
                {
                    state->working = false;
                    return;
                }
                query         = state->requested;
                revision      = state->revision;
                state->queued = false;
            }
            auto result = ReadBibliography(query->path, query->style);
            {
                const std::lock_guard lock(state->mutex);
                if (state->window && state->revision == revision)
                {
                    state->references = std::move(result);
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
    std::uint64_t revision{};
    HWND window{};
    UINT message{};
    bool queued{}, pending{}, working{}, changed{};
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
        if (! _state->requested)
            return;
        ++_state->revision;
        _state->requested.reset();
        _state->document.clear();
        _state->authoredPath.clear();
        _state->references.reset();
        _state->queued = _state->pending = _state->changed = false;
    }
}

PaperReferences PaperBibliographyLoader::Request(const std::filesystem::path& document, const PaperProfile& profile, HWND window, UINT message)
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
        return _state->references;
    State::Key next{BibliographyPath(document, profile.bibliography), profile.citationStyle};
    _state->window  = window;
    _state->message = message;
    ++_state->revision;
    _state->document     = document;
    _state->authoredPath = profile.bibliography;
    const auto hasPath   = ! next.path.empty();
    _state->requested    = std::move(next);
    _state->references.reset();
    _state->changed = false;
    _state->queued = _state->pending = hasPath;
    if (hasPath && ! _state->working)
    {
        auto work = std::make_unique<ProcessWorkItem<State>>(_state);
        if (SUCCEEDED(ProcessWork::Acquire(work->lease)) && TrySubmitThreadpoolCallback(State::Worker, work.get(), nullptr))
        {
            _state->working = true;
            static_cast<void>(work.release());
        }
        else
            _state->queued = _state->pending = false;
    }
    return {};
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
#if ! defined(DXUI_HAS_MANUSCRIPT_TYPESETTING)
    if (! profile.title.empty() || ! profile.runningTitle.empty() || ! profile.authors.empty())
#endif
    {
        PaperHeading heading;
        heading.title           = profile.title;
        heading.titleFontFamily = family(PaperFontRole::Title, style.headingFontFamily.c_str());
#if defined(DXUI_HAS_MANUSCRIPT_TYPESETTING)
        heading.runningTitle      = profile.runningTitle;
        heading.runningFontFamily = family(PaperFontRole::RunningHeader, style.bodyFontFamily.c_str());
        heading.citationStyle     = static_cast<DxUi::RichText::PaperCitationStyle>(profile.citationStyle);
        heading.references        = profile.references;
        heading.appendReferences  = heading.references && style.paper->referencesFrom == (std::numeric_limits<std::size_t>::max)();
        BuildByline(profile, heading);
#else
        const auto appendLine = [&](std::wstring_view line)
        {
            if (line.empty() || line.size() + 1u > 8192u - heading.authors.size())
                return;
            if (! heading.authors.empty())
                heading.authors.push_back(L'\n');
            heading.authors += line;
        };
        for (const auto& author : profile.authors)
        {
            appendLine(author.name);
            for (const auto& affiliation : author.affiliations)
                appendLine(affiliation);
        }
        appendLine(profile.date);
#endif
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
