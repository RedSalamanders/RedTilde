# Scientific paper authoring and export

Status — **IN PROGRESS**, proposed 2026-12-16.

## Implementation checkpoint

The manuscript layout, heading editing and document-capacity changes landed in DxUi `main`.
RedTilde's managed SDK lock selects the exact DxUi main commit with the manuscript changes and the
[path-paste capacity checks](https://github.com/RedSalamanders/DxUi/pull/414).
[DxUi manuscript PR](https://github.com/RedSalamanders/DxUi/pull/413) · [RedTilde SDK lock](../../../Dependencies/DxUi.lock.json)

The SDK admits 262,144 UTF-16 units with compact per-buffer line indexes. RedTilde derives the file
and recovery limits from the pinned SDK. The hidden regressions
cover UTF-16 and CRLF boundaries, exact storage and directed selections, and erasing a visible heading
with Backspace or Delete. The application tests also exercise Keep & Exit and interrupted-session
recovery near the SDK limit.

The paper view uses the [sample manuscript](../../../docs/examples/scientific-paper.md) and the existing
native source editor. The first implementation prepares fixed pages, flows a Markdown abstract across
the full width, and uses one or two columns for the remaining text. Title, author and affiliation lines
come from YAML. The body, heading, title, code and math family settings feed native shaping.
Print Preview freezes the manuscript's source and layout settings and prepares the same native page
geometry at physical scale. This stage uses the existing Windows printing pipeline.

A local x64 trial with the published Weavon v0.3.1 CLI produced a DOCX containing a formatted abstract,
a resolved author–date citation and bibliography, editable Office Math, and a native table. The release
provides a Windows x64 archive. Windows ARM64 requires a source build and native qualification before
RedTilde can adopt the worker. [Weavon v0.3.1 release assets](https://github.com/weavon/weavon/releases/expanded_assets/v0.3.1)

Release qualification is still open. Full PDF parity and installed and bundled font checks,
citations, running page content, editable Word output, and native ARM64 runtime qualification remain
acceptance items. The same-document paired workload records complete edit and Undo frames and process
memory. Add open, scroll, resize, save and recovery measurements before accepting the performance gate.
The first 63,975-unit paired trial missed the gate on Compose memory and Split p95 edit time. Retain the
old-pin reference for paired comparisons. The queued x64 run requires system CPU below 20% throughout.
A capacity-only x64 smoke trial completed edits and Undo at 131,040 units in Compose and Split and at
262,112 units in Compose. Split exceeded the native frame preparation deadline at 262,112 units with the old Source layout chunk size.
The follow-up sets a size-dependent Source chunk target and keeps the 127-chunk geometry bound.
After the chunk change, the x64 paper candidate completes native edits and Undo at 262,112 units in Compose and Split.
Local Release cross-builds and focused x64 behavior are development evidence. Native ARM64 execution
and a passing same-document latency and memory comparison are required for release qualification.

### December 18 x64 validation

The Release x64 app at `0cf6344` used the local DxUi candidate at `73f4a9d`. The editor, storage and recovery
suites passed 245 behavioral cases, and the crash and interrupted-save restart probes passed.
Compose and Split both completed four edits and four Undo frames on the same 262,112-unit paginated manuscript.
RedTilde shares the freshly opened revision with the saved baseline, bounds spare analysis-buffer storage, and
materializes ordinary recovery snapshots on the worker when they are due.

The first post-optimization 63,975-unit same-document comparison used WARP, twelve randomized blocks per view and
16 edit/Undo cycles per process. The reference was a local x64 Release build of RedTilde main with the
managed DxUi pin at `f967fdff`. Compared with that reference, median completed edits improved by
0.02 ms in Compose and 0.03 ms in Split. Settled private bytes fell by 464 KiB and 772 KiB, respectively.
Private-byte growth fell by 212 KiB and 380 KiB, and working-set growth fell by 24 KiB and 440 KiB.
The strict p95 gate remains open after increases of 0.33 ms in Compose and 0.09 ms in Split.
The same-executable control shifted p95 by +0.22 ms and −0.11 ms on a host with concurrent native workloads.
The paired timing analysis was inconclusive.

### December 18 x64 rerun on the shared workstation

The observer measured 11.66% total CPU at the authorized start. The same-executable control averaged
18.86% and peaked at 98.64% CPU. The candidate comparison averaged 58.52% and peaked at 100%,
with concurrent native build activity and an observation gap of 2.64 seconds. Both cohorts missed the quiet-host
criteria of at most 5% observed CPU, no tracked external CPU and sampling gaps of at most 2.5 seconds.

The rerun used the same 63,975-UTF-16-unit fixture, Release x64 executables and WARP viewport as the
previous comparison. The reference was RedTilde `b96c045` with managed DxUi `f967fdff`. The candidate
was RedTilde `0cf6344` with local DxUi `73f4a9d`. Each cohort used twelve ABBA/BAAB blocks per view,
16 edit/Undo cycles per process and schedule seed `2762026`.

| Observed delta | A/A Compose | A/A Split | A/B Compose | A/B Split |
| --- | ---: | ---: | ---: | ---: |
| Completed edit median | +0.001 ms | +0.034 ms | +0.057 ms | +0.058 ms |
| Completed edit p95 | −0.583 ms | +0.108 ms | +0.400 ms | +0.247 ms |
| Settled private bytes | −100 KiB | −60 KiB | −364 KiB | −520 KiB |
| Private-byte growth | −28 KiB | −8 KiB | +76 KiB | −192 KiB |
| Settled working set | −136 KiB | −200 KiB | +184 KiB | −328 KiB |
| Working-set growth | −196 KiB | −200 KiB | +240 KiB | −316 KiB |

Compose p95 moved from 18.140 to 18.540 ms and Split from 18.057 to 18.305 ms in the candidate
comparison. Paired per-process p95 increased in five of twelve Compose blocks and six of twelve Split
blocks, with Holm-adjusted sign-flip p = 0.6875 for both views. The noisy control and inconsistent
block results leave the cause of the increases unresolved. The observed latency and Compose memory
deltas miss the strict no-increase check. Keep x64 qualification open. ARM64 execution is deferred.

The retained SHA-256 for the synthetic manuscript is
`FE5CC921621F66C361CE2AE18235CA9BA53273E388EB85EAD7B768403FD14BD5`.
The A/A comparison SHA-256 is `1AB5E4BA1BAA84AA2462CBD44109AD8F8DB8105195908BD77DAEA61E495BE14C`.
The A/B comparison SHA-256 is `F7B07202E1331A264C99CEEA82179435394C716347F3AFDEA22D83407BF3C421`.

### Figure and table editing probe

The medium and large examples reached the hidden edit probe's preparation deadline in Compose
and Split. The failure occurred before the first edit. Native layout work was still advancing
with no canceled preparations, while the figures were pending admission to the decoder.
The probe now keeps advancing native layout before waiting on image completion. The
`scientific-compose` and `scientific-split` cases apply paper settings to the hidden view and
check native pages, resolved figures and source fidelity through the edit and Undo.
[Native probe commands](../../../Tests/README.md)

The x64 Release build at `6aaf347` with local DxUi `73f4a9d` completed four edit and Undo
cycles in paginated Compose and Split for both published papers. The medium paper settled at five
pages and one decoded figure. The large paper settled at 25 pages and three decoded figures.
Both original Split failures and the reduced figure-and-table case also passed. The local Editor
suite passed 180 behavioral cases and the performance smoke completed. Quiet-host same-document
qualification remains open.

The local SHA-256 for the seven-case probe receipt is
`E6E47B6B80E681A2418570751E4508B6E0DC2B5F3ED46DEBDCB3C1D27B41C793`.
The x64 Editor and performance smoke receipt SHA-256 is
`FF3AB5EA05CCF7A47C8AE045C5AAB505A556FD2A28939248DE8941EE27759798`.

## First release

A researcher can start or open a manuscript and edit the finished page layout in Compose. The rich view shows the title
block, running header, selected fonts, one or two columns, and the same pagination as the exported PDF. The workflow also
checks citations and numbered references and produces an editable Word document. A coauthor can copy the source folder
to another Windows machine, check it into Git if desired, and rebuild the paper offline with the tools shipped with
RedTilde. The first release includes a larger manuscript limit and native Windows x64 and ARM64 qualification from
editing and recovery through export. It must pass the same-document performance and memory gate.

EDTR's workflow suggests a starter organized around Abstract, Introduction, Methods, Results and Discussion, with citations,
math and tables in the text and figures beside it. [Markdown for Researchers](https://edtr.md/blog/markdown-for-researchers)

Tollander's workflow puts the bibliography and build recipe beside the Markdown and uses a separate renderer to produce
the final paper. Adopt that project layout and use his examples of Unicode, equations and vector figures to shape the
fixture. [Scientific Writing with Markdown](https://jaantollander.com/post/scientific-writing-with-markdown/)

## Starting point in RedTilde

The audit used RedTilde `cbc2623` on `main` and its checked [DxUi SDK lock](../../../Dependencies/DxUi.lock.json).
Compose, Source and Split share one authoritative document. The editor already provides an outline, local raster images,
pipe tables, bounded native math with an F2 source editor, and paginated Windows printing. DxUi validates leading
YAML syntax, and the shipped example exposes it in Source or through F2. The paper workflow adds manuscript metadata,
bibliography handling and publishing to those foundations. At that audit the editor limit was 65,536 UTF-16 units per document.
The merged manuscript SDK raises the limit to 262,144 UTF-16 units.
[Editor contract](../../Editor/Editor_Markdown.md) · [YAML example](../../../docs/examples/front-matter-yaml.md) ·
[Capability record](../../../capabilities.json)

Use the [Compose editing plan](GraphicalComposeEditing_2026-12-05.md) for shared table and navigation work and the
[math and Mermaid plan](MermaidAndMathCoverage_2026-12-05.md) for native rendering coverage. Qualify footnote
presentation, the supported math subset and caption syntax with the exact consumed SDK. Route any shared editor
changes through DxUi and qualify the resulting pin in RedTilde. Use Source and F2 for exact metadata editing and qualify
the paginated Compose surface as part of the first paper release.

## Native export engine

Evaluate Weavon in native mode for BibTeX and CSL processing, cross-references and editable DOCX. Build a small worker
from the relevant native libraries so RedTilde can pass validated inputs and bound each job. The worker runs with a
restricted resource provider and prepares citation or asset results when their inputs change. The checked Weavon release
ships Windows x64 artifacts for its CLI and C library. A native Windows ARM64 build from the same pinned source is an
adoption gate.
[Weavon native features](https://github.com/weavon/weavon/blob/v0.3.1/docs/NATIVE_FEATURES.md) ·
[Weavon release assets](https://github.com/weavon/weavon/releases/expanded_assets/v0.3.1)

For fixed-layout PDF, prove that the writer accepts the positions and glyph runs from the [editable paper layout](#wysiwyg-paper-view).
Trial Weavon's PDF seam and a positioned writer such as Krilla if needed. Prove searchable, selectable text, fonts, vector
figures and working links from those pages. A Typst route qualifies if it can supply the same source-mapped pages to
Compose and PDF. If Weavon fails the portability gate, evaluate Hayagriva for citations and a native Office Open XML
writer for DOCX. Qualify every selected component on both Windows architectures.
[Weavon PDF entry point](https://github.com/weavon/weavon/blob/v0.3.1/crates/weavon-pdf/src/embedded.rs) ·
[Krilla positioned glyph API](https://docs.rs/krilla/latest/krilla/surface/struct.Surface.html#method.draw_glyphs) ·
[Typst release assets](https://github.com/typst/typst/releases/expanded_assets/v0.15.1) · [Hayagriva](https://github.com/typst/hayagriva)

## Manuscript layout

```text
paper.md
references.bib
figures/
  response.png
  study-flow.svg
```

Use Markdown with an explicit paper profile for citations, footnotes, tables, math and numbered references. Leading YAML
holds the [manuscript header](#manuscript-header-and-page-layout). The template starts the Markdown body with `## Abstract`
and supplies section headings and optional slots for acknowledgments, funding and data availability. Use the existing
outline to navigate those sections. Keep style assets separate from content and document the files and versions a
coauthor needs to rebuild.

Start with one UTF-8 BibTeX file, including a file exported from Zotero. Support narrative `@key`, parenthetical `[@key]`,
grouped citations and page locators, and generate the bibliography from cited entries. Admit ordinary Markdown footnotes,
inline and display equations, captioned figures and pipe tables, and stable labels for figures, tables and equations.
Check that ordinary mail addresses, escaped tokens and code examples retain their meaning. The native `csl`
enum starts with `none`, `apa`, `ieee` and `vancouver`. Citation groups and locators remain separate work.

## Manuscript header and page layout

Define the paper header as the leading YAML block in `paper.md`, editable in Source or through F2. Today RedTilde
validates the YAML envelope and exposes its source. Its Windows Print layout uses fixed typography. In the proposed
workflow, the `paper` block activates the paper layout, and these fields control the editable rich view and the output.
[Current YAML example](../../../docs/examples/front-matter-yaml.md) · [Print behavior](../../Editor/Editor_Markdown.md#printing)

```markdown
---
title: "Sampling intervals and signal recovery"
author:
  - name: "Mira Vale"
    affiliations: ["Signal Processing Laboratory"]
date: "2026-12-16"
keywords: [sampling, signal processing]
bibliography: references.bib
csl: apa
running-title: "Sampling intervals"
paper:
  size: A4
  columns: 2
  column-gap-mm: 6
  margins-mm: {top: 22, right: 20, bottom: 22, left: 20}
  body-size-pt: 11
  line-spacing: 1.15
  justify: true
  page-numbers: true
fonts:
  body: "Libertinus Serif"
  headings: "Libertinus Sans"
  code: monospace
  math: "Libertinus Math"
---

## Abstract

We compare reconstruction error across sampling intervals using a *synthetic*
signal with a known reference waveform. **Primary outcome.** Each run measures
root mean square error $e_{\mathrm{RMS}}$ on a common time grid. The study uses
the same signal and reconstruction method for each interval, with units shown
in the text, table and plot. The example records the analysis settings so a
reader can repeat the comparison, and describes which conclusions apply only
to the simulated conditions.

## Introduction
```

Require a title and at least one named author to publish. The first-page title block displays the title, ordered authors,
affiliations and optional date across the full width inside the margins. The `## Abstract` section follows as editable
Markdown with the paper profile's full-width abstract styling. Preserve the author's paragraph breaks and supported
Markdown formatting, including emphasis, links and inline math. Continue the abstract at full width if it spans a page
break. Place any keywords after the abstract, then flow the next section into the selected columns. A cited paper
requires a local bibliography. An omitted `csl` selects the built-in APA-style author–date preset. The optional
`running-title` supplies the left side of the header. Numbering starts on the first page. Shared affiliations
appear once below the centered byline, and optional author notes or email follow the affiliations. Title rules
are controlled by the live global `underlinePaperTitle` setting and start off.

### Standard scientific defaults

Every presentation field is optional. `paper: {}` applies the standard scientific layout, and absent keys in a partial
`paper` or `fonts` mapping get the same defaults. The starter can rely on those defaults and the example above shows
how to override them.

| Setting | Default |
| --- | --- |
| `paper.size` | A4 portrait. Letter is also supported. |
| `paper.columns` | One column. |
| `paper.column-gap-mm` | 6 mm when two columns are selected. |
| `paper.margins-mm` | Top and bottom 22 mm, left and right 20 mm. Omitted sides inherit individually. |
| `paper.body-size-pt` | 11 pt. |
| `paper.line-spacing` | 1.15 times single-line spacing. |
| `paper.justify` | True for wrapped column prose. References stay leading-aligned. |
| `paper.page-numbers` | True, with consecutive numbers in the header. |
| `running-title` | Empty. |

### Font names, roles and defaults

Each `fonts` value is a font family name such as `"Libertinus Serif"` or an alias such as `serif`. Resolve names by
case-insensitive family matching against approved bundled faces and supported locally installed Windows fonts. Prefer the
bundled face for a matching family name. Bind `serif`, `sans-serif` and `monospace` to the bundled Libertinus Serif,
Libertinus Sans and Libertinus Mono families, respectively. Ship pinned font files and notices and qualify the bundled
glyph fallback chain on both architectures. [Libertinus font families](https://github.com/alerque/libertinus) ·
[DirectWrite font family lookup](https://learn.microsoft.com/en-us/windows/win32/api/dwrite/nf-dwrite-idwritefontcollection-findfamilyname)

| Font role | Default family and typography |
| --- | --- |
| `body` | `serif`, with the paper's body size and line spacing. |
| `title` | Inherits `headings`, 18 pt bold. |
| `headings` | Inherits `body`, bold. Main sections use 14 pt, subsections 12 pt and deeper headings 11 pt. |
| `abstract` | Inherits `body`, with the body size and line spacing in its full-width region. |
| `captions` | Inherits `body`, 10 pt for figure and table captions. |
| `tables` | Inherits `body`, 10 pt for table cells. |
| `footnotes` | Inherits `body`, 9 pt. |
| `bibliography` | Inherits `body`, 10 pt. Inline citations inherit their surrounding text. |
| `running-header` | Inherits `body`, 9 pt. |
| `running-footer` | Reserved font role. |
| `code` | `monospace`, at the surrounding text size inline and 10 pt in code blocks. |
| `math` | `Libertinus Math`, with the surrounding text size as the base for inline and display math. |

Author lines, affiliations and keywords use the resolved body family. Authored bold and italic use the selected family's
qualified faces, and code and math apply their own roles inside any section. Require a supported OpenType `MATH` table
for a named math family. Reuse DxUi's native math font selection and qualify its metrics for the bundled and named faces.
[DxUi math layout](https://github.com/RedSalamanders/DxUi/blob/f967fdff5210147a8a6ee5401da58198cd3f18f4/docs/rich-text.md) ·
[OpenType MATH table](https://learn.microsoft.com/en-us/typography/opentype/spec/math)

Resolve the exact faces, style variants and glyph fallbacks before laying out pages. Check font compatibility and PDF
embedding permissions during resolution. An unavailable or incompatible request uses its resolved role default in
Compose and export, with a **Check Paper** diagnostic naming the requested and effective family at the source range.
Reuse the resolved faces for the accepted layout and DOCX styles. Record the font identities for reproduction and tell
coauthors which fonts their local Word setup needs. [OpenType embedding permissions](https://learn.microsoft.com/en-us/typography/opentype/spec/os2#fstype)

## WYSIWYG paper view

- [ ] Extend the existing source-backed DxUi layout to prepare pages and columns using RedTilde's validated paper
  settings. Reuse prepared text, math, table and figure geometry and the native print pagination work where it fits.
  Keep text ranges, glyph positions, line and column breaks, table and figure placement, footnotes, and generated
  headers and page numbers in one immutable, device-independent layout for the accepted manuscript revision.
  [Current native pagination](../../../RedTilde/Printing.cpp) · [Editor contract](../../Editor/Editor_Markdown.md)
- [ ] Use those pages as the editable surface in Compose and on the Compose side of Split. Display the actual resolved
  fonts, page margins, column widths and gaps, line wraps and breaks. Zoom and fit-to-page scale that geometry as the
  viewport changes. Keep caret hit testing, selection, keyboard navigation, text-service composition and UI Automation
  tied to the same Markdown source ranges across page and column boundaries. Edit the abstract in place with ordinary
  Markdown commands. Use F2 on the title block to edit the header. A valid header edit updates the rich pages on
  reflow, and Undo restores both the previous YAML and layout.
- [ ] Bind each layout to the exact source, header, citations, figures and font identities used to produce it. Coalesce
  reflow and retire stale work. During incomplete YAML edits, keep the last valid paper settings, keep the source editable
  and show the diagnostic. Reuse stable page geometry and retain bounded rendering resources as the paper grows.
  Keep citation resolution and export work off the keystroke path.
- [ ] Replay the accepted pages for PDF and paper-mode Print Preview. Use the same page boxes, fonts, text placement,
  columns and pagination that the author sees. Qualify the Word handoff with the same title block, editable formatted
  abstract, running header, columns, margins and font styles in a recorded Word and font setup. The PDF is the
  fixed-layout proof for Compose.
- [ ] Add hidden native tests that edit a one- and two-column paper, change header text, body and heading fonts, font
  size and margins, and Undo those edits. Exercise a long formatted abstract that crosses a page boundary. Verify its
  exact Markdown selection and formatting through edits and Undo, and the transition from the full-width abstract to
  body columns. Compare the updated Compose and Split page geometry and document reading order with the PDF for the
  same revision. Check exact line, column and page assignments and font identities with an independent PDF reader.
  Declare the coordinate tolerance for numeric rounding before running the comparisons. Qualify source editing and
  export on x64 and ARM64, including a manuscript near the larger limit.
- [ ] Compare an omitted typography block with its explicit defaults, a generic alias with the corresponding named
  bundled family, and partial settings with their inherited roles. Exercise a supported installed family, a missing
  family, a face incompatible with PDF embedding, a text family selected for math, and a glyph that uses fallback.
  Verify the expected effective fonts in the rich layout and PDF, requested-to-effective diagnostics at the header
  source range, and equivalent named font styles in the editable DOCX on both architectures.

## Larger manuscript capacity

The proposed first target is **262,144 UTF-16 units per manuscript**, four times the current limit. This counts the
complete Markdown source, including the header and equations. The bibliography and figure files have their own bounds.

### DxUi capacity and RedTilde adoption

- [ ] Freeze the audited RedTilde source, its exact DxUi pin and the shared performance fixture before changing either
  product. Track the producer work in DxUi's active qualification plan and qualify the resulting SDK before RedTilde
  adopts its exact pin. [DxUi qualification plan](https://github.com/RedSalamanders/DxUi/blob/main/Specs/Plans/WIP/RemainingWork_2026-11-04.md)
- [ ] Raise `DxUi::RichText::Document::MaximumUnits` and address the 16-bit per-buffer line-break offsets that enforce
  the old ceiling. Favor bounded source chunks or a wider index only where needed so current-size documents retain
  compact indexes and shared snapshots. Audit the source coordinate, UTF-8 codec, parser, layout, history, text service
  and UI Automation paths for bounds tied to the old capacity. Keep independent element and resource budgets explicit.
  [DxUi document capacity](https://github.com/RedSalamanders/DxUi/blob/f967fdff5210147a8a6ee5401da58198cd3f18f4/include/DxUi/RichDocument.h#L136-L141) ·
  [DxUi line index](https://github.com/RedSalamanders/DxUi/blob/f967fdff5210147a8a6ee5401da58198cd3f18f4/src/Controls/DxUi.RichDocument.cpp#L194-L234)
- [ ] Derive RedTilde's document byte and recovery payload and selection bounds from the qualified SDK limit with checked
  arithmetic. Review all admission paths, including Open, Save As, clipboard edits, recovery and paper export. Keep
  older recovery records readable and preserve each file's existing encoding marker and line endings through normal saves.
  [File safety](../../Core/Core_FileSafety.md) · [Storage limits](../../../Common/Storage.h) · [Recovery](../../../Common/Recovery.cpp)

### Functional tests on native x64 and ARM64

- [ ] In DxUi, test one unit below, at and above both the old and new boundaries. Place line breaks and surrogate pairs
  around offset 65,536, then verify indexed line and caret positions, selection, edits, undo/redo and incremental/fresh
  layout agreement against independent expectations. Verify successful admission at 65,537 units and at the new ceiling.
  A transaction that would exceed the new ceiling must preserve source, selection and history and report the limit.
- [ ] In RedTilde, add cases to `Editor`, `Storage`, `Recovery` and `RecoveryRestart`. Open a larger multilingual
  manuscript and edit above the old boundary in Compose, Source and Split. Exercise paste, find/replace, outline
  navigation and undo/redo. Verify exact UTF-8 round trips with and without a BOM and with CRLF, LF and mixed line
  endings through Save, Save As and reopen. Check durable replacement failure and an oversized open or insert with
  exact old bytes and editor state.
- [ ] Reopen a test-owned child after **Keep & Exit** and after an interrupted session. Verify the newest admitted
  recovery revision, the exact source, and selection offsets above the old boundary. Check old recovery records and
  invalid or oversize records. Run these cases on native Windows x64 and ARM64 with the same SDK pin that will ship.
  [RedTilde case catalog](../../../Tests/native-case-catalog.json) · [Validation](../../Testing/Testing_Validation.md)

### Same-document performance and memory gate

- [ ] Add a deterministic manuscript workload to the DxUi and RedTilde performance harnesses. Freeze the same fixture
  bytes, assets, fonts, mode, viewport and edit sequence for baseline and candidate. Include a typical manuscript and
  one at the old limit. Pair native Release builds on the same host within each architecture, run the same-executable
  A/A control before A/B, and retain the exact builds, raw samples and process order. Extend the harness for native
  ARM64 where needed and record each platform's result.
- [ ] Measure median and p95 durations for open-to-ready, edit/undo-to-completed-frame, scrolling, resizing, durable
  save and recovery-to-ready. Keep command time, owner CPU cycles and preparation/submission/GPU-wait phases. Measure
  steady and peak private bytes and working set through open, edit, save, recovery and close, including a filled undo
  history and repeated reopen cycles. Reuse the repository's completed-frame and resource counters.
- [ ] Require baseline-equivalent or better latency and memory for the same document. Confirmed slowdowns or memory
  growth fail the gate, including regressions below the standard investigation bands. Unstable controls or inconclusive
  comparisons keep the gate open. Deterministic allocation and retention bounds must hold in every run. Apply the same
  manuscript latency and memory ceilings to open, edit, scroll, save and recovery in WYSIWYG Compose and Split. Before
  the trials, set budgets for new layout operations such as changing the column count or font and repaginating.
- [ ] Declare latency and peak-memory budgets for 128 Ki and 256 Ki UTF-16 units before running those acceptance trials.
  Qualify editing, saving and recovery with representative manuscript structure and stress fixtures with many lines
  and long paragraphs. Check bounded retention across repeated operations and the retirement of document-owned
  resources after close and worker settlement. Archive source-bound evidence on both platforms before making the
  larger limit a release capability.
  [Paired measurement and resource contract](../../Testing/Testing_Performance.md) · [Run evidence](../../Testing/Testing_RunEvidence.md)

## Delivery sequence

### P0 — Prove native builds and shared editable page layout

- [x] Add [small, medium and large synthetic manuscripts](../../../docs/examples/scientific/README.md) with Unicode authors,
  formatted Markdown abstracts, a local bibliography, a cited page range, footnotes, tables, plots, and display math
  with aligned terms. The large fixture contains 864 trial records and crosses the previous editor limit.
  The local x64 candidate prepared all three manuscripts as native pages. The sample capture suites passed
  151 math and 51 Mermaid positive examples alongside the intentional fallback cases. Keep native capture evidence
  below `.build/`.
- [ ] Pin a reviewed Weavon revision, Rust toolchain and Cargo lockfile. Build the export worker for
  `x86_64-pc-windows-msvc` and `aarch64-pc-windows-msvc` from the same inputs. Check the PE machine type for each
  executable and DLL and run the worker on both corresponding Windows hosts. Verify a clean launch from each staged
  package and record dependency and font notices, binary hashes and package sizes.
  [Weavon crate features](https://github.com/weavon/weavon/blob/v0.3.1/crates/weavon/src/lib.rs) ·
  [Rust platform support](https://doc.rust-lang.org/rustc/platform-support.html)
- [ ] Prototype the editable paginated Compose surface and fixed-page PDF emission with a two-page, two-column paper.
  Verify the header, full-width formatted abstract, selected fonts, wraps and breaks in both. Exercise caret and edit
  mapping across a column break. Prove the default font package and a named family resolve identically in Compose
  and PDF, including mathematical glyphs.
  Prove searchable PDF text, equation layout, figures and links, plus editable Word equations (OMML), tables and footnotes.
  Report lost or degraded content before publication. Use the same assertions for any fallback backend.
- [ ] Inventory admitted metadata, links, fonts and assets. Exercise the worker with in-memory resources or checked
  copies of approved local files. Verify directory and network boundaries and measure time, memory and output limits
  before wiring the worker to app commands.
- [ ] Trial Weavon's built-in cross-references for `@fig:`, `@tbl:` and `@eq:`. Resolve these before CSL citations.
  Preserve DxUi's own-line equation delimiters and test a label on the following line in both the editor and export.
  Qualify the exact caption and label syntax with the chosen writers before exposing authoring commands.
  [Weavon cross-reference implementation](https://github.com/weavon/weavon/blob/v0.3.1/crates/weavon/src/crossref.rs)

Exit when the prototype can edit source through the paginated Compose surface and export the same page geometry to PDF,
and the fixture produces editable DOCX offline. Record the native x64 and ARM64 results, selected libraries, syntax and
layout handoff before building the full authoring workflow.

### P1 — Deliver WYSIWYG authoring, paper checks and PDF export

- [ ] Add **New Paper**, **Check Paper** and **Export Paper** using the existing document and file flows. Create the starter
  in an explicitly chosen folder and handle existing names before writing. An existing `.md` paper can enter the same
  workflow through **Check Paper** or **Export Paper**. Reuse Source and F2 for metadata and equation editing.
- [ ] Check the supported metadata, citation keys, bibliography and asset files before building. Show a source range
  where the parser supplies a reliable location, or identify the file and failing input. An unresolved citation, duplicate
  bibliography key, unreadable asset or invalid required field blocks publication with a repair action.
- [ ] Apply valid header changes to the next prepared rich layout in Compose and Split. Show the formatted title block
  and running header with the chosen page, columns, sizes and fonts while the user continues editing. Export from the
  same accepted layout for the exact saved revision. Use the normal save flow for untitled, remote-origin or dirty papers.
  Show where the PDF was written and provide an explicit **Open PDF** action.

Exit when a user can edit a paginated manuscript in the rich view, change fonts and columns in its header, and export the
pages as seen with the expected references, equation, table and plot. A failed or cancelled export preserves any previously
published file.

### P2 — Make references and figures practical to edit

- [ ] Add a keyboard-accessible citation picker that searches the local bibliography by key, author, title and year.
  Insert at the current source selection as one undoable edit. Recompute formatted citations and bibliography when their
  inputs change and use the accepted results in the rich pages and in export. Let **Check Paper** refresh and diagnose the
  current revision.
- [ ] Render numbered figures, tables and equations, with stable links and captions. Diagnose duplicate labels and
  missing targets. Reorder fixture objects and verify that labels stay stable, numbers update and links still land on the
  correct object. Keep custom syntax exact and editable in Source and expose only qualified native presentation in Compose.
- [ ] Add a paper figure insertion path that copies approved assets into the project and writes relative links. Support
  PNG and JPEG, then qualify a static SVG subset against representative scientific plots. Preserve vector output in PDF
  for the accepted subset. Provide an actionable result when the figure needs a raster alternative for a target. Qualify
  alt text and captions independently. Document how to use RedTilde's existing Mermaid SVG/PNG copy as a paper figure.

### P3 — Coauthor handoff and release qualification

- [ ] Add DOCX with editable equations and tables, native footnotes and a checked reference document for styles. In Word,
  verify the title block, editable abstract and its inline styles, running header, columns, margins, font roles,
  citations, bibliography, figures, numbering and links. Qualify one author–date and one numeric CSL style against
  independent expected results. Include a local independent CSL option.
- [ ] Document a supported headless rebuild using the same export pipeline and tool identities as the app. Copy the
  fixture to a differently named folder on clean x64 and ARM64 Windows hosts, rebuild offline with the matching RedTilde
  packages, and compare content, references and layout. Record input hashes, executable architectures and tool, font,
  style and profile versions for evidence. Define reproducibility by equivalent paper contents and structure, with
  byte-for-byte output treated as a separate goal.
- [ ] Run a researcher or technical writer through a complete paper including a revision and a failed export recovery.
  Publish the starter, supported syntax, setup and recovery steps in the user guide and record qualified formats and
  platforms in `capabilities.json`. Close WYSIWYG, larger-manuscript correctness and same-document performance gates
  on both architectures before releasing the paper workflow.

After the general paper release, evaluate author-selected publisher templates, a LaTeX source bundle, standalone HTML
with local figures and MathML, and workflows that bring notebook-generated figures and tables into the paper as assets.

## Export ownership and acceptance

- RedTilde owns paper settings, commands, resource admission, the export job and output publication. DxUi owns shared
  syntax, source ranges, editing transactions and native layout. Bind results to the admitted document, paper layout,
  revision, inputs and destination. Run conversion away from the editor thread with bounded output and process lifetime.
  Report the captured revision when a build finishes after additional edits. Cancellation or document close retires
  unpublished results.
- Resolve referenced files against the saved paper folder with checked file handles. Stage only validated local copies
  and approved renderer files. Use fixed, versioned export options, templates and tool paths. Translate the supported
  math subset and keep scripts, custom filters, raw HTML and TeX, and document-supplied export directives inert. Give
  the worker access to admitted resources only and enforce filesystem and network isolation at the process boundary.
  Publish only the validated artifact to the selected destination through owned atomic staging and a rechecked overwrite
  decision. [Weavon conversion context](https://github.com/weavon/weavon/blob/v0.3.1/crates/weavon/src/lib.rs)
- Test cancellation, timeout, malformed metadata, missing or incompatible tools, relative paths with spaces and Unicode,
  links outside the project, assets changed during staging, and a destination changed before publication. Verify source,
  history, dirty state, recovery and existing output through failure and retry. Keep repository test writes in approved
  roots and use hidden, non-activating harness cases.
- Check the pilot fixture with independent oracles for citation text and order, cross-reference numbers and links,
  footnotes, Unicode names, math and figure placement. Include a multi-page table and a manuscript near the supported
  size limit. Record native x64 and ARM64 results, paired editor responsiveness and worker resource measurements, and
  keyboard and Narrator checks for paper commands and diagnostics. Apply the repository's desktop lease to live tests.
  [Validation](../../Testing/Testing_Validation.md) · [Performance](../../Testing/Testing_Performance.md) ·
  [Run evidence](../../Testing/Testing_RunEvidence.md)

When behavior lands, create `Specs/Editor/Editor_ScientificPapers.md` to own the paper header schema, font catalog,
source-backed page geometry, WYSIWYG behavior, supported Markdown subset and export rules. Keep the template and fonts
in versioned application assets.
Update the [Markdown](../../Editor/Editor_Markdown.md), [architecture](../../Core/Core_Architecture.md),
[file safety](../../Core/Core_FileSafety.md), [UI](../../UI/UI_DesignSystem.md) and
[validation](../../Testing/Testing_Validation.md) contracts for their respective changes. Update the
[toolchain and packaging contract](../../Build/Build_Toolchain.md) for the exporter pin and platform-matched packages.
Follow the normal scoped testing and release qualification before closing this plan.
