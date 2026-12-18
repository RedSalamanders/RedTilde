#include "PaperProfile.h"
#if defined(DXUI_HAS_RICH_PAPER_LAYOUT)
#include "Common/TextUtilities.h"
#include <charconv>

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
        ! Decimal(yaml.Member(margins, L"top"), top, 0.f, 100.f, issue) || ! Decimal(yaml.Member(margins, L"bottom"), bottom, 0.f, 100.f, issue))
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
}
} // namespace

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
        ! BoundedString(yaml->Member(metadata, L"csl"), staged.citationStyle, 1024u, issue) ||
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
                ! StringList(*yaml, yaml->Member(author, L"affiliations"), value.affiliations, issue))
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
    style.paper                = profile.layout;
    style.bodyFontSizeDip      = profile.bodySize * (4.f / 3.f);
    style.codeFontSizeDip      = 10.f * (4.f / 3.f);
    style.lineHeightMultiplier = profile.lineSpacing;
    style.bodyFontFamily       = family(PaperFontRole::Body, L"Times New Roman");
    style.headingFontFamily    = family(PaperFontRole::Headings, style.bodyFontFamily.c_str());
    style.codeFontFamily       = family(PaperFontRole::Code, L"Consolas");
    style.mathFontFamily       = family(PaperFontRole::Math, L"Cambria Math");
    style.headingFontSizeDip   = {14.f * (4.f / 3.f), 14.f * (4.f / 3.f), 16.f, 44.f / 3.f, 44.f / 3.f, 44.f / 3.f};
    style.headingLineHeightMultiplier.fill(profile.lineSpacing);
    style.paragraphSpacingAfterLines = .50f;
    style.listItemSpacingDip         = 3.f;
    style.semanticSpacing =
        SemanticSpacing{.headingBeforeDip = {0.f, 9.f, 9.f, 6.f, 6.f, 6.f}, .headingAfterDip = {3.f, 3.f, 3.f, 3.f, 3.f, 3.f}, .containerIndentDip = 10.f};
    if (! profile.title.empty())
    {
        PaperHeading heading;
        heading.title           = profile.title;
        heading.titleFontFamily = family(PaperFontRole::Title, style.headingFontFamily.c_str());
        const auto appendLine   = [&](std::wstring_view line)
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
