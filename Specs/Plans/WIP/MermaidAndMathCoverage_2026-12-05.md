# Mermaid and math coverage

Status — **ACTIVE**, planned 2026-12-05

Audit baseline — RedTilde `3f00278e283966c7890e68d24dc0d6773732de4f` with DxUi API 6 at
`912cb21f4ba8a0ad9cae3a5cf8f66d3c210ac58e`. The 2026-12-05 sample census used a hidden,
non-activating x64 Release WARP host linked to that exact DxUi pin. It compared pure RichMarkdown
semantics with acknowledged native layout for the exact shipped sample text. Product captures and
workflow qualification are listed as implementation work below.

Implementation checkpoint, 2026-12-05 — The diagram viewer pins DxUi API 6 at
`7816c0aa108701919165d99b556cb829434e74a9`. [DxUi #389](https://github.com/RedSalamanders/DxUi/pull/389)

The first diagram implementation, DxUi `e2f9c04e081db99f7ca50d2ea7e6b267de16f8c4`, rendered
all 39 intended diagrams and 56 intended equations in the hidden x64 Release WARP census at
480, 760, 1,280 and 1,920 DIP and 96 DPI. That includes the 13 recovered examples.
Intentional refusals preserved their authored source. The dark Compose capture of the pipeline
shows shorter side corridors, rounded turns and separate arrivals at Paint.

The icon toolbar groups zoom, fit and full screen beside a Copy diagram dropdown for Mermaid
text, SVG and PNG. The Release media case covers hover discovery, fitted viewing, full-screen
frame restoration, vector clipboard bytes and decoded PNG alpha. The exact-pin desktop lease
exercises keyboard navigation and focus return, pastes Unicode Mermaid into a Win32 edit control,
and imports SVG and decodes PNG from the private Windows clipboard. [Validation](../../Testing/Testing_Validation.md)

Implementation checkpoint, 2026-12-06 — RedTilde pins DxUi API 6 at `9fb10d3a51cf8c4b33e1636836bdecba41567f3e`. [DxUi #392](https://github.com/RedSalamanders/DxUi/pull/392)

The shared renderer fits the measured diagram into the editor column. F04 uses straight paths where
the node faces line up. Dense labeled joins use separate ports and a small bridge where two solid
paths cross. The updated state markers, Gantt date axis and task checkboxes share the native
rendering path.

RedTilde keeps toolbar zoom centered in the visible diagram and anchors wheel zoom at the cursor.
A drag pans along each overflowing axis. The full-screen view keeps its own zoom and restores the
inline view when toggled off. Applying the custom window frame before attaching DxUi keeps the first
layout and the restored client geometry consistent.

The product capture grid uses 16 fixtures, including all 13 historical layout refusals, in Compose
and Split at 96, 144 and 192 DPI. Exact-pin verification covers the diagram camera, Copy menu,
private clipboard paste, and keyboard and pointer restoration. [RedTilde #259](https://github.com/RedSalamanders/RedTilde/pull/259)

The sample sweep on RedTilde `1a0bc5ad0` and DxUi `6af35f2a2` rendered all 39 intended
Mermaid fences in hidden Compose at 96 DPI and Split at 144 DPI. The six intentional fallbacks
remained literal. The `Captures` scope now runs the same positive cases and checks the specific
diagnostic and an independent supported neighbor for each fallback.

RedTilde adopts DxUi API 6 at `822bb05bc8f40eba328c09cd0f7a8662b2ff113b`, including the
simpler forward connector routing. Both native Release regressions and SDK packages passed
qualification. [DxUi #394](https://github.com/RedSalamanders/DxUi/pull/394) [DxUi qualification](https://github.com/RedSalamanders/DxUi/actions/runs/47765431106)

## Implementation checkpoint, 2026-12-07

The Captures suite inventories the shipped math envelopes by file, line, section and source digest.
It checks native rendering of 56 intended equations in Compose at 96 DPI and Split at 144 DPI.
Seven intentional refusals preserve their exact envelope and leave an independent equation native.
The F2 edit covers supported, refused, repaired and undone formulas while preserving a neighboring
link and the measured size of a display matrix.

The synthetic print job includes a narrow paper fixture with both inline math and a display
matrix. The matrix's three rows must appear together on one sheet, and preview and submission
continue to exercise native fractions and the literal control. Same-line display compatibility
and equation numbering have separate acceptance cases below.

## Short feedback routes, 2026-12-09

RedTilde pins the qualified DxUi API-6 SDK at `f80da7925ef1cf7699fa3da1f28878efe17fed55`.
F01 routes the save-declined return through the nearby right-side corridor and draws retry as
a straight connection. The app gallery checks F01–F04 in Compose at 96 DPI and Split at 144 DPI.
A tall F01 capture in each view shows both returns in a single frame.

The remaining routing work covers dense fan-in, long feedback paths and mixed-direction graphs.
[DxUi #399](https://github.com/RedSalamanders/DxUi/pull/399) · [Release qualification](https://github.com/RedSalamanders/DxUi/actions/runs/48293193524)

## F02 and dense joins, 2026-12-09

The managed pin adopts API-6 SDK 0.1.2532 at `5f594695eaf1d91c4612e323db039bb3663136dd`.
F02 uses shorter feedback routing and has ten proper crossings, down from sixteen. The dense-joins
sample has straight outer links and distinct labels. The matched Compose and Split captures include
F01–F04 and the four-link join. [Completed adoption](../Done/F02AndDenseJoinAdoption_2026-12-09.md)

## State and class routing and applied equations, 2026-12-12

The pin advances to a79a97b2db714e3a6926d0251f566b944fba1d14 from the [qualified API 6 SDK 0.1.2538](https://github.com/RedSalamanders/DxUi/actions/runs/48985230332).

[DxUi #404](https://github.com/RedSalamanders/DxUi/pull/404) orders flat state and class diagrams
with their long routes and assigns distinct ports. On the exact S01, S02 and C01 sources,
the producer measured 2, 0 and 0 proper centerline crossings. The same sources in Mermaid Live
12.4.1 with the ELK layout yielded 5, 1 and 0 at its own font metrics. This comparison is
specific to these examples. Both S01 crossings have bridges and the S02 entry is straight.

S03 exercises a review loop and three arrivals at one state. C03 adds reciprocal associations.
M28–M30 cover a weighted mean, a transition matrix and a bounded Newton update. M31–M35 cover
running statistics, weighted fitting, a distribution, Fourier analysis and rotation. T01–T03 add
a two-sided mind map, a colored loop and a survey data model. M36–M41 add ruled arrays,
elimination and probability calculations, a recurrence and inline matrix alignment.
Keep all 47 supported Mermaid examples and 83 gallery math objects visible in Compose and Split,
with exact source retention for the seven diagram and eight equation refusals.

## Compact maps and consistent zoom colors

[DxUi #405](https://github.com/RedSalamanders/DxUi/pull/405) supplied the API 6 pin for RedTilde #273
`f6d8afb614c753273667b2baf6139c32cb855660` from [SDK 0.1.2539 on x64 and ARM64](https://github.com/RedSalamanders/DxUi/actions/runs/49034346375).
Measure child subtrees before packing the two sides. The small Notebook map stays on one row.
The F01 regression checks the local rejection return, clearance between the analysis paths
and the straight connection from the completed frame to the next decision. F02–F04 are controls.
The inline diagram and the zoom view use the same theme for the surface and edge labels.
Changing the theme invalidates the recorded scene and keeps the camera in place.

### Remaining diagram families

The [Mermaid 12.4.1 syntax index](https://mermaid.js.org/intro/) includes additional diagram
families. After the Timeline candidate, the next candidates are GitGraph, architecture,
block and XY charts. Add positive and refusal fixtures per family in DxUi before advertising
support in RedTilde. Keep the exact fence editable on unsupported input.

Other gaps include user journeys, requirements, quadrants, C4, Sankey, packet, Kanban,
ZenUML, radar, treemap, event modeling, Venn, Ishikawa, Wardley, Cynefin, use cases,
swimlanes, tree view and Agentflow. Track grid layout separately as a layout option.
Several entries are upstream betas. Each native profile also has syntax limits.

## Outcome

Make diagrams and equations dependable in real Markdown documents. A recognized object should remain legible
while editing, scrolling, zooming, printing and moving between Compose and Split. Give diagrams compact
hover and keyboard controls for zoom, fit, full-screen viewing and copying a transparent SVG or PNG.
Writers can open the exact source, repair a rejected object and undo the edit. A genuine refusal preserves
the original source and explains what happened while surrounding content stays rendered.

Start with executable coverage for the supported profiles, then expand the common constructs that offer the
most value. Each extension needs a positive corpus, a rejection corpus, and a RedTilde workflow test before
its support claim changes. [Editor contract](../../Editor/Editor_Markdown.md) · [User guide](../../../docs/README.md)
· [Capability record](../../../capabilities.json)

## Reconciliation, 2026-12-13

- [x] [#273](https://github.com/RedSalamanders/RedTilde/pull/273) consumed SDK 0.1.2539.
  The merged sample baseline is 44 diagrams, six intentional diagram refusals, 77 equations
  and eight equation refusals. [Hosted Release](https://github.com/RedSalamanders/RedTilde/actions/runs/49105773488)
  passed the 268-case application suite on both x64 and ARM64.
- [x] Add [Timeline](../../../docs/examples/mermaid-supported-families.md#timeline) and the X14
  orphan-continuation refusal to the candidate. Keep the two April periods distinct. Enter F2
  and leave the fence unchanged. The producer owns admission limits and typed syntax diagnostics.
- [x] Add [T04 and T05](../../../docs/examples/field-survey-diagrams.md) for oppositely
  declared ER relationships and a straight path through nested subgraph frames. Preserve
  multiplicities, readable titles and separate ends at each shared entity.
- [x] Register `Editor.MixedMathCapacityPasteAndPrint` for one additional object beyond
  the shared limit, invalid F2 input, exact undo and first visible geometry. Compare the recovered
  matrix with a short print reference and keep all three rows together after a page break.
- [x] On the local x64 Release build of `d35c34b` with DxUi `ae836db5e`, all 179 Editor cases
  passed on rerun. The gallery rendered 47 diagrams and 77 math examples in Compose and Split.
  Seven diagram and eight math refusals kept editable source. The first run exposed a
  reproducible workspace checkpoint failure tracked by `Storage.RecoveryCheckpointReplacement`.
  After the recovery fix in `4956b70`, the full Editor suite and both galleries passed again
  with the same local SDK.
- [x] Pin [DxUi #407](https://github.com/RedSalamanders/DxUi/pull/407) at
  `f967fdff5210147a8a6ee5401da58198cd3f18f4` after
  [SDK 0.1.2540 qualification](https://github.com/RedSalamanders/DxUi/actions/runs/49153067372).
  Both native Release regressions and extracted SDK smoke tests passed on x64 and ARM64.
- [x] [RedTilde #274](https://github.com/RedSalamanders/RedTilde/pull/274) passed
  [Release qualification](https://github.com/RedSalamanders/RedTilde/actions/runs/49169894984)
  on x64 and ARM64. The pinned x64 rerun passed 179 Editor cases, 47 diagrams and 77 math examples
  in both views. The 15 expected refusals retained their source.
- [x] The first desktop run on #274 left math text on the private clipboard before the diagram
  probe. After isolating each writer, the x64 Release desktop run passed math, diagram and code
  copy, all 13 keyboard and focus checks, and foreground, focus and pointer restoration.
- [x] [#275](https://github.com/RedSalamanders/RedTilde/pull/275) isolated the private clipboard
  writers. [Release 1.0.801](https://github.com/RedSalamanders/RedTilde/actions/runs/49244004523)
  passed on x64 and ARM64 including both package smoke checks. That release covered M01–M35.
- [x] Exercise M36–M41 with the local x64 Release SDK. The sample runner produced 174
  captures for 83 rendered examples in both views and eight deliberate fallbacks.
  The ruled-array checks include F2 correction, Undo, Redo, preview and print submission.
- [ ] Recheck the expanded math set with the qualified SDK on both architectures.
- [ ] Compare F02, grouped F03 and the new single S01 bridge in the product. Review
  narrow widths, both views, print and non-default themes before closing the work.

## Original gaps at the 2026-12-05 audit

This table describes the starting point. The dated checkpoints above and the checklists below
track subsequent fixes, including standalone display math, native printing and diagram layout.

| Priority | Observed baseline | Gap and consequence | Effort and risk |
| --- | --- | --- | --- |
| P0 | The printing test fixture `MultipageSource` includes a same-line double-dollar expression. The editor contract and `Editor.InDocumentMathLocalSourceAndBroaderMermaid` explicitly retain that form as literal text. The print suite also has real Mermaid checks and general paper-ink assertions. | A document that prints ink can pass without exercising native formula drawing. Add explicit native-object and page-level oracles using an admitted display envelope. Keep a separate negative print fixture for literal math. | Small fixture and test changes. High confidence from the source and contract. |
| P0 | `Editor.NativeMermaidProfilesAndDisplayRegressions` covers the eight published families in Light and Dark, adds Timeline in the local candidate, checks view-switch invariants, opens F2, and edits and undoes an extended sequence note. | Extend that baseline to narrow and high-DPI layout, High Contrast, family-specific accessible output, a real edit for each family, and recovery from rejected input. A native Diagram role alone cannot establish that its content, labels and routes are correct. | Medium consumer work. Shared geometry bugs may need a DxUi fix. |
| P0 | `Math.NativeSubsetAndRejection` checks representative nodes, limits, rejection and selected capacity boundaries. The native integration tests cover inline and display source, the inspector, and a device-replacement capture. | Build a product corpus for delimiter precedence, Unicode, incomplete edits, many objects, and transitions between native, rejected and pending states. Add more than capture success to the paint oracles, especially where a formula can clip or disturb adjacent lines. | Medium work across tests and captures. Parser or layout corrections belong in DxUi. |
| P0 | Thirteen positive Mermaid samples reach Diagram semantics but produce a layout `DiagramCapacity` fallback at one or more measured widths. F02 and S01 still fall back in the 1,920 px host. | Require all thirteen tracked examples to render natively and stay usable in narrow Compose and Split. Use exact sources and prove where layout refuses each case. | Medium to large producer work plus consumer integration. Layout and prepared bounds carry the main risk. |
| P1 | Both checked-in copies of the preparation pipeline render. The supplied screenshots show avoidable exterior detours and tiny angular jogs around a shared fan-in. | Qualify clearer paths and label clearance in the app, and add an interactive view with true vector and transparent bitmap copies. | Shared routing and snapshot/export seams, then product UI and clipboard integration. |
| P1 | The pin admits bounded flowchart, state, class, sequence, pie, ER, Gantt and mind-map syntax. Its documented fallbacks include flowchart subgraph endpoints and in-group direction, and sequence fragments, activations and creation/destruction. | Use reported authoring cases to prioritize reviewed syntax additions after the existing positive corpus renders. | Medium to large producer work. Preserve exact-source rejection of advanced input at the syntax and work limits. |
| P1 | The pin supports substantial TeX notation inside its own envelope, including arrays, aligned rows and operator limits. Same-line display delimiters stay literal and the admitted equation aliases carry no numbering. | Pasted display notation and numbered mathematical documents need explicit compatibility decisions. Guard existing currency, code, escaping and source behavior before expanding the grammar. | Medium for a bounded envelope change. Numbering and references require larger document-level work. |
| P1 | Captures cover representative diagrams and math scenes. The product also has semantic diagnostics, focus tests, print preview and a bounded preparation pipeline. | Define end-to-end gates for mixed documents, geometry capacity, export, stale publications and accessibility. Today the audited assertions cover portions of those journeys. | Medium integration and evidence work. Keep platform, device and physical checks independently observable. |

[Core math tests](../../../Tests/Application.Tests.Core.cpp) · [Editor integration and Mermaid fixtures](../../../Tests/Application.Tests.DesignRefresh.cpp)
· [Printing tests](../../../Tests/Application.Tests.Printing.cpp) · [Pinned native profiles](https://github.com/RedSalamanders/DxUi/blob/f6d8afb614c753273667b2baf6139c32cb855660/docs/rich-text.md#native-in-document-mathematics-and-broader-diagrams)

## Historical sample failures and current regression checks

The census covered all 23 Markdown files under [docs/examples](../../../docs/examples/README.md), including
the folder notebook, at 96 DPI with host widths of 480, 760, 1,280 and 1,920 px. It found 39 intended
Mermaid blocks and 56 intended equations. A current Math object with no matching rejection published
for every intended equation at all four widths. The sequence below identifies all 13 positive diagrams
that lost their native Diagram object to `DiagramCapacity`. Their source had already been accepted
by the pinned parser. Widths here describe the DxUi test host. The full RedTilde canvas includes app
insets, panes and toolbars and needs its own acceptance runs.

| Exact sample and heading | Fence line | Host widths with layout refusal |
| --- | ---: | --- |
| [F02 — Request routing and retries, left to right](../../../docs/examples/complex-flowcharts.md#f02--request-routing-and-retries-left-to-right) | 58 | 480, 760, 1,280, 1,920 px |
| [S01 — An upload lifecycle with retry and cancellation](../../../docs/examples/complex-state-and-class-diagrams.md#s01--an-upload-lifecycle-with-retry-and-cancellation) | 9 | 480, 760, 1,280, 1,920 px |
| [F01 — Document preparation and recovery, top to bottom](../../../docs/examples/complex-flowcharts.md#f01--document-preparation-and-recovery-top-to-bottom) | 9 | 480, 760 px |
| [F03 — Grouped endpoints, parallel edges and Unicode, right to left](../../../docs/examples/complex-flowcharts.md#f03--grouped-endpoints-parallel-edges-and-unicode-right-to-left) | 93 | 480, 760 px |
| [S02 — A circuit breaker, top to bottom](../../../docs/examples/complex-state-and-class-diagrams.md#s02--a-circuit-breaker-top-to-bottom) | 46 | 480, 760 px |
| [C01 — Revision ownership and derived views](../../../docs/examples/complex-state-and-class-diagrams.md#c01--revision-ownership-and-derived-views) | 68 | 480, 760 px |
| [C02 — Rendering stages and inheritance in the other arrow direction](../../../docs/examples/complex-state-and-class-diagrams.md#c02--rendering-stages-and-inheritance-in-the-other-arrow-direction) | 113 | 480, 760 px |
| [Long labels on branches](../../../docs/examples/mermaid-display-regressions.md#long-labels-on-branches) | 28 | 480 px |
| [Arrow labels share the graph surface](../../../docs/examples/mermaid-display-regressions.md#arrow-labels-share-the-graph-surface) | 79 | 480 px |
| [Actors and chronological notes](../../../docs/examples/mermaid-sequence.md#actors-and-chronological-notes) | 9 | 480 px |
| [Gantt timeline](../../../docs/examples/mermaid-supported-families.md#gantt-timeline) | 61 | 480 px |
| [Mind map](../../../docs/examples/mermaid-supported-families.md#mind-map) | 72 | 480 px |
| [Technical notes — State diagram](../../../docs/examples/technical-notes.md#state-diagram) | 24 | 480 px |

- [x] Keep all 13 recovered examples in the native regression grid, including F02 and S01.
- [ ] Recheck all 47 candidate diagrams and 83 intended math objects on each pin change, then
  inspect representative geometry, narrow-pane fit and pan, label readability and print output.
  Bind the fixture's document, heading, body, pin, size, mode, theme and DPI to the result.
- [x] Keep the numbered [intentional fallback examples](../../../docs/examples/rendering-fallback-cases.md)
  as negative controls. Check the original source and typed refusal for the eight equations and seven diagrams
  under X01–X14. Keep the supported equation and supported diagram after X12, and the standalone display
  after X13, in the positive corpus.
- [x] Add [standalone display examples](../../../docs/examples/standalone-display-math.md) and check the same-line
  fraction through native Compose/Split captures, print, original source, and F2. Use a sentence containing
  double dollars as the literal control. The managed DxUi pin supplies the standalone display envelope.
  [DxUi dependency](../../../Dependencies/DxUi.lock.json)

## Ownership and sequence

RedTilde owns the sample corpus, accepted syntax claims, user-visible diagnostic and F2/inspector behavior,
diagram controls, clipboard and print integration, and tests at the product's actual viewport sizes. DxUi owns
grammar, typed models, source maps, routing, native geometry, diagram hit/bounds and portable rendering or
export primitives. Shared fixes and seams are tracked in sibling repository DxUi at
`Specs/Plans/WIP/NativeDiagramRoutingAndRichEditing_2026-12-05.md`.

Freeze the acceptance inputs at the consumer pin. Land the required shared correction and its geometry tests
upstream, then review the RedTilde pin update and rerun the affected product scenarios. Run fixture and viewer
work in RedTilde against the public interfaces as they become available. Keep each refusal associated with its
actual parser, preparation, rendering or consumer state. [Native dependency policy](../../Build/Build_Toolchain.md)

Before a slice, recheck both the committed changes since the audit and work already in progress.
Compare current fixtures and the pinned guide where either source changed.

```powershell
git status --short --untracked-files=all -- RedTilde Tests Specs docs Dependencies capabilities.json test.ps1
git diff --name-status 3f00278 -- RedTilde Tests Specs docs Dependencies capabilities.json test.ps1
Get-Content .\Dependencies\DxUi.lock.json
```

Pause an extension that changes an existing literal case, exceeds a native resource bound, or loses the exact
source on refusal. Preserve the failing fixture and keep the last verified syntax and dependency available while
the owning implementation is corrected.

The [graphical Compose plan](GraphicalComposeEditing_2026-12-05.md) owns general editing workflows,
anchors, table chrome and styles. Share conventions for source switching, popup placement, undo, focus and
UI Automation. Keep the existing
[API 6 adoption obligations](DxUiApi6Adoption_2026-11-25.md) in their owning plan.

## P0 — Make the existing claims executable

- [ ] **Inventory and reserve fixtures.** Give every existing user-facing family, math construct and envelope a row
  in an acceptance inventory. Record the exact pin, syntax and rendering outcome, named test, test layer and open
  gaps. Use original small examples, one readable mixed-document fixture for repeated workflows, and fixed seeds
  for generated boundary cases. Keep fixtures under `Tests/Fixtures`, captures in the native harness and
  durable released examples under `docs/examples`.
- [x] **Repair the print oracle.** `Editor.MixedMathF2AndPrint` complements the individual
  fraction case with a mixed document, F2 and recorded page placement.
  - [x] `Editor.PrintingNativeInlineAndDisplayMath` covers the native inline and own-line display fractions.
    It checks their roles, ink and fraction rules on recorded preview pages, distinct horizontal placement,
    the same-line double-dollar literal control, and page submission through the synthetic printer.
- [ ] Repeat print checks on narrow paper and rotated media, including graph clipping.
- [x] Keep native captures in both views and exact refuse-and-recover controls for the admitted
  families on the merged pin. Record each source digest, section and executable.
- [ ] **Deepen each Mermaid profile.** Verify the current family and extended sequence cases,
  details at the upstream layer and visible semantics, source invariants and integration at the consumer layer.
  Cover LF, CRLF and mixed line endings, nested quote/list contexts where supported, Unicode labels, narrow
  width, and supported objects adjacent to one refused fence.
- [ ] **Check the admitted math profiles.** Cover syntax, parsed roles, layout, editing, accessibility and print
  independently. Use documented positive and negative outcomes to build expected values. Check typed
  `UnsupportedMath` and `MathCapacity` where the pin publishes those reasons, with the exact source span,
  accessible explanation, and unchanged geometry of unrelated content.
  - [x] Prove exact matrix-cell admission, one-cell overflow, the literal F2 envelope, repair and Undo
    in Compose and Split. DxUi owns the independent row, column, source, node and nesting boundaries.
    [Completed math-limit checks](../Done/MathLimitsAndGraphicalEditing_2026-12-09.md)
- [x] **Register native Editor cases.** Keep each new case in
  [the native case catalog](../../../Tests/native-case-catalog.json) and use the owning Editor partition and
  [capture runner](../../../test.ps1). Add files to the native inventory when introducing a test translation unit.
- [ ] Keep small deterministic fixtures in normal qualification and put larger adversarial or performance studies
  in a named bounded diagnostic workload. Correct a stalled scenario at its cause.

### Mermaid cases to add or deepen

| Family | Representative coverage and independent oracles |
| --- | --- |
| Flowchart | Exercise LR, RL, TB and BT, implicit direction, nested groups, grouped node endpoints, loops and long labels. Check actual node/edge counts and direction, measured label clearance, endpoint shape, group containment, and caption order. Include unsupported subgraph endpoints as a whole-fence control at the baseline pin. |
| State | Use two nested composites with independent initial/final nodes, choice/fork/join, and multiline notes. Assert terminal scoping, ordering and containment. Exercise state/label/route collisions and exact fallback. |
| Class | Exercise member blocks, notes, namespaces, supported simple generics, inheritance and aggregation/cardinalities. Check member order, endpoint ownership and one intentional nested-generic rejection. |
| Sequence | Exercise aliases, actors, notes, self-messages, dotted/solid messages, bare numbering and narrow timelines. Check ordering, derived numbers, lifelines and exact source after an F2 note edit. Use fragments and activations as separate current fallback controls. |
| Pie | Check data labels, values, proportional sweep, legend order and keyboard-visible alternative. Include tiny slices, long labels and invalid values, with an explicit syntax or geometry oracle. |
| Entity relationship | Assert correct endpoint multiplicities, labels and direction at narrow width and fan-in/fan-out. Include weak/strong relationship cases that the pin admits and an ambiguous-label rejection. |
| Gantt | Use date/section/task fixtures, narrow date columns and date-bound axes. Assert ordering and duration relationships with fixed dates. Include invalid/reversed input and capacity cases independently of the current date and locale. |
| Timeline (local SDK) | Preserve repeated April columns, section headings and continued events in source order. Check X14 orphan recovery, wrapping at narrow widths and F2 round trips. |
| Mind map | Check hierarchy, child order, indentation, long Unicode labels and fit. Assert bounded fallback at the published depth/size limits and for malformed indentation. |

Use the [pinned profile guide](https://github.com/RedSalamanders/DxUi/blob/f6d8afb614c753273667b2baf6139c32cb855660/docs/rich-text.md#native-in-document-mathematics-and-broader-diagrams)
as the expected syntax baseline. Use the [Mermaid syntax catalog](https://mermaid.js.org/intro/syntax-reference.html)
for new fixture ideas and compatibility comparisons. RedTilde’s native geometry has its own layout contract.

### Math cases to add or deepen

| Area | Representative coverage and independent oracles |
| --- | --- |
| Markdown envelopes | Exercise inline dollar and slash forms, own-line displays, `math` and `latex` fences, surrounding text, escaped delimiters, currency, a digit after a dollar close, code/HTML, both Markdown profiles, and an unclosed envelope. Assert exact half-open ranges, including the first position after the closing line. |
| Layout | Combine indexed roots, fractions, simultaneous scripts, large operator limits, styles, accents and tall delimiters with mixed ordinary prose. Assert baseline alignment, extents, row clearance, overlay clipping, and direction/style-sensitive metrics across x64 and ARM64. |
| Environments | Exercise admitted matrix, cases, aligned, gathered and array forms, with short/padded rows, empty cells, and syntax or width refusal. Assert typed rows and columns plus native geometry. Test proof of the exact published cell, row, column, node, source and nesting boundaries in the layer that owns each limit. |
| Font and Unicode | Cover styled alphabets, non-ASCII operator and relation characters, supplementary glyphs, combining marks, fallback glyphs and RTL surroundings. Measure line placement and clipping at multiple scales and in High Contrast. Keep a readable literal alternative for expected rejection. |
| Editing and diagnostics | Type a formula through complete, incomplete, refused and repaired states. Verify the current document object and Equation inspector, exact F2 envelope, source/selection/history, and the difference between exiting a native source region and cancelling a guarded draft. Include two formulas on a line and adjacent links to prove a diagnostic stays with its own range. |

The [KaTeX support table](https://katex.org/docs/support_table.html) provides a compatibility reference for
notation examples. Use DxUi's pinned corpus and published syntax as the authority for RedTilde's current output.

## P1 — Adopt improved routing and reviewed syntax slices

- [x] Capture the F01–F04 controls in Compose and Split. The horizontal search reduced F02
  to seven crossings and F03 to two. The two F01 returns and straight F04 link stay covered.
- [ ] **Complete equal-scale pipeline comparisons.** Use the exact `graph BT` in
  [Preparation pipeline](../../../docs/examples/layout-and-math-regressions.md#preparation-pipeline) and
  [F04](../../../docs/examples/complex-flowcharts.md#f04--dependency-ordering-bottom-to-top).
  Check all nine nodes and ten original connections, especially the three separate arrivals at Paint,
  the two arrivals at Native geometry and the unheaded Source-to-Selection link. The supplied reference
  shows cleaner lateral corridors and rounded turns. Compare equal-scale app captures for less
  unnecessary detour, fewer short jogs, stable ports, readable labels and clear arrowheads.
  Add the F01 save-declined and retry returns to the fixed product checks. Capture both views on the same
  prepared scene, check edge/label direction and local clearance, and verify that the right-side routes
  do not cut through the recovery path or the save outcome branches. Keep the older F04 straight-route check.
  Record the Mermaid release, layout and curve for regenerated comparisons. Check topology and readable
  route geometry across multiple DPIs and a narrow pane, with the owned layout oracles in DxUi.
  [Mermaid Live](https://mermaid.live/edit) · [Mermaid layouts](https://mermaid.js.org/config/layouts.html)
  · [Flowchart curves](https://mermaid.js.org/syntax/flowchart.html#styling-line-curves)
  - [x] Adopt and verify the F02 and dense-join routing slice against identical authored fixtures in Compose
    and Split. Compare all four flowcharts with the preceding pin.
    [Completed adoption](../Done/F02AndDenseJoinAdoption_2026-12-09.md)
- [ ] **Adopt high-value Mermaid additions.** Supply user-facing positive and exact-fallback cases for
  nested direction and subgraph-boundary endpoints, and for static sequence regions and activation bars
  when the relevant DxUi slice qualifies. Use guarded source editing, print and reading-order checks
  before documenting support. Evaluate additional families such as GitGraph or XY Chart after these gates.
- [ ] **Adopt common math interop.** Record authored use cases for same-line display and bare environments.
  Qualify each producer change in the document, Equation inspector and print, including adjacent prose,
  currency, escapes, implicit aliases and both Markdown profiles. Give numbered equations, editable tags
  and references their own source and navigation acceptance cases before adding them to the supported guide.
- [ ] **Qualify isolated failures and recovery.** Drive unsupported, malformed and exact/over-capacity cases across
  mixed native objects. Verify current source and reason, neighboring rendering, and zero mutation after an
  expected refusal. One change of width, DPI, theme/font, device or source should schedule the appropriate
  preparation; idle processing should stay quiescent. Entering and leaving F2, undo/redo or changing documents
  must retire stale diagnostics, cached geometry and accessibility data. Test long labels, dense graphs and
  multiple equations sharing the product's native-object budget.

## P1 — Add diagram controls and transparent clipboard output

- [x] **Ship the compact toolbar.** Hover and Ctrl+Shift+D expose the themed controls. The copy
  menu offers Mermaid text, SVG and transparent PNG. Keyboard traversal, Escape and focus return
  have desktop coverage. The private clipboard tests decode the payloads and exercise paste.
- [ ] **Extend toolbar access.** Add equivalent actions in the context menu and a touch invocation. Use themed icon buttons,
  localized tooltips and accessible names for **Zoom out**, **Zoom in**, **Fit to area**, **Full screen**, and
  **Copy diagram**. Verify the dropdown's Mermaid text, SVG and PNG choices. Anchor to the current diagram bounds,
  stay inside the pane, and keep the path from diagram to toolbar hoverable. The overlay must stay reachable at high
  DPI, at pane edges and over a scrolled diagram with no flicker, shifting text or obscured labels.
- [x] **Keep zoom and fit local.** Use complete bounds, pan and fit, and preserve the
  document position across toolbar clicks with a distant caret. The pinned app checks
  both panes and theme changes during zoom.
- [x] **Open and leave full screen.** `Editor.DiagramViewerAndTransparentCopy` covers
  the viewer, returning focus, stale content and transparent exports. The desktop probe
  exercises the actual clipboard on an isolated Windows desktop.
- [x] **Copy the complete diagram.** The app offers text, self-contained SVG and transparent
  PNG. Test decoded alpha, outlines and omission of editor and toolbar chrome.
- [ ] Verify device loss and monitor transitions in full screen, paste into independent
  applications, scaling of glyph outlines, clipboard contention and failure feedback.
- [ ] **Prove the state transitions.** Drive hover entry/exit, toolbar traversal, keyboard and touch invocation,
  two diagrams in one pane, overlay repositioning, repeated full-screen open/close, rapid edits while copying,
  cancel and clipboard contention. Hidden tests use a clipboard adapter and assert the intended bytes and
  revision. Use the desktop lease for system clipboard, pointer/keyboard and focus-restoration checks.

## P2 — Close the product journeys

- [ ] **Use the same fixtures through editing and output.** In Compose and Compose-active Split, insert, edit,
  invalidate, repair, undo, redo, save and reopen the same native object. Verify the other pane, source-span
  mapping and history from user-visible entry points. Cover a document switch during preparation, print
  snapshot semantics during a later edit, and the source view and literal fallback in printing/export where
  the app already offers those routes.
- [ ] **Capture the tricky cells of the matrix.** Use hidden native captures for graph labels and edge routing,
  math baselines, fallback, narrow panes, Light/Dark/Paper/High Contrast, 96/144/192 DPI and device replacement.
  Keep source, pin, DPI, theme and renderer provenance. Pair selected image comparisons with semantic bounds
  and an independent readable-ink or spacing oracle. Keep hardware/WARP and platform observations explicit.
- [ ] **Qualify responsiveness and reading.** Pair Release measurements on the same fixtures for cold open, first
  completed native frame, typed edits/undo, resize/reflow, clean paint and settled idle. Exercise many short
  formulas, a near-capacity graph and mixed objects. Use existing resource counters and fixed budgets for retained
  state, preparation and redraw. Test Windows UI Automation roles, names, source ranges, graph reading order and
  precise fallback reasons. Add an owner-agreed keyboard/Narrator session for representative equations, a complex
  graph and a rejected object. [Performance contract](../../Testing/Testing_Performance.md)
  · [Validation contract](../../Testing/Testing_Validation.md)

## Validation and closeout

- [ ] Use `Test-Changes.ps1 -Explain` during implementation, followed by affected coverage. Use
  `test.ps1 -Suites Editor,Captures` for targeted product checks and the existing print tests for output.
  Run spec, format and changelog validation, `Test-Changes.ps1 -Mode PrePush`, the real x64 ASan detection
  probe and native ARM64 runtime evidence for the scope claimed. Run `test.ps1 -Interactive` only at an
  agreed desktop time and retain restoration evidence.
- [ ] Publish a verified support inventory that distinguishes syntax acceptance, successful native rendering,
  source editing and qualified platform/accessibility scope. Update the editor/UI/testing contracts, samples,
  user guide and capability record in the same change as shipped behavior.
- [ ] Require all named positive diagram failures to pass on the adopted pin, both pipeline fixtures to meet
  the route checks, and diagram viewing and both transparent clipboard formats to pass product acceptance.
- [ ] Retain exact source, pin, fixture, configuration and scenario IDs for successful and failed runs. Resolve each
  P0 coverage gap for all currently supported families and the math corpus. Record the disposition of each
  extension, bounded fallback and qualification gate before moving this plan to Done.
