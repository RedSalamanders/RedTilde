# Documents to try in RedTilde

Open these files in RedTilde and switch between Compose, Source and Split. They
are editable sample documents using RedTilde's bounded Markdown, math and
Mermaid profiles. The examples open offline and credit their published references.

| Document | What to inspect |
| --- | --- |
| [Starter](example.md) | Ordinary writing and mixed Markdown |
| [Scientific papers](scientific/README.md) | Three manuscript sizes with page profiles, formulas, figures, Mermaid diagrams, and bibliographies |
| [Markdown showcase](markdown-showcase.md) | Typography, Unicode, nested/task lists, aligned tables, colored code, equations and a flowchart |
| [Local images](local-images.md) | Offline PNG with transparency, JPEG, BMP, animated GIF, and TIFF in the editor and print preview |
| [Syntax options](syntax-options.md) | Every independently configurable RichMarkdown extension |
| [Native Mermaid family gallery](mermaid-supported-families.md) | Small positive examples of all nine bounded native profiles |
| [Sequence actors, notes and numbers](mermaid-sequence.md) | Actor figures, chronological notes, automatic message numbers and plain arrows |
| [Shared display regressions](mermaid-display-regressions.md) | Styled labels, ER/class fans, task markers and readable code chrome |
| [Layout and mathematical spacing](layout-and-math-regressions.md) | The BT preparation pipeline, LR inheritance, close accents and gathered vectors |
| [Tasks and text insets](tasks-and-insets.md) | Theme accent, optional completed-task strike-through, table cells and inline-code spacing |
| [YAML metadata](front-matter-yaml.md) | A valid document-start YAML front-matter envelope |
| [TOML metadata](front-matter-toml.md) | A valid document-start TOML front-matter envelope |
| [Folder notebook](workspace/README.md) | A realistic nested tree of `.md` and `.markdown` documents for Open Folder and restart |
| [Technical notes](technical-notes.md) | Small equations, state and class diagrams |
| [Complex mathematics](complex-math.md) | Nested fractions, roots, scripts, operators, matrices, cases, aligned systems and applied examples including a weighted fit, a damped rotation, ruled arrays, elimination, probability totals and a recurrence |
| [Standalone display math](standalone-display-math.md) | Complete-line dollar pairs, containers, F2, print, and literal controls. Requires a DxUi build with standalone display math. |
| [Graphical editing](graphical-editing.md) | Caret boundaries, local heading links, and a table with wrapped, empty and generated cells |
| [Complex flowcharts](complex-flowcharts.md) | Branches, joins, cycles, self/parallel edges, grouped endpoints and four directions |
| [Complex state and class diagrams](complex-state-and-class-diagrams.md) | State machines with retries and self-loops, a batch review cycle, class inheritance and reciprocal report links |
| [Field survey diagrams](field-survey-diagrams.md) | A two-sided mind map, a colored review loop and a survey data model |
| [Dictionary checks](complex-dictionary.md) | Paragraph breaks, formatted words, punctuation, accents, exclusions and a fictional site name |
| [Intentional fallback cases](rendering-fallback-cases.md) | Unsupported and malformed notation that must remain exact editable source |

The complex documents target the current bounded native profiles. The
fallback document deliberately contains examples outside those profiles; a
literal result there is expected. Large equations and graphs can require more
room or fall back at a narrow viewport; parser acceptance alone does not prove
readable layout.

## Manual check sequence

1. Open a supported sample in Compose. Inspect baselines, brackets, matrix cells,
   labels, arrowheads and edge-label backgrounds. Scroll through the entire file.
2. Repeat in Split and Source. Source must preserve every delimiter, backslash,
   label and line break. The source mirror remains read-only.
3. Use F2 on an equation or diagram. Change one coefficient, label or edge. Apply,
   undo and redo; then try another edit and cancel. Check that unrelated source
   and selection stay intact.
4. Resize the window and try light, dark and high-contrast presentation. Where
   available, repeat at 96, 144 and 192 DPI. Look for clipping and collisions.
5. Open the fallback sample. Its unsupported formulas and complete Mermaid fences
   must remain available for source editing; neighboring supported content should
   still work. No directive, package, file access or link should execute.
6. Open the local images sample in Compose or Split. Check that all five images
   load, the fern has a transparent background, and the GIF shows its first
   frame. Open Print preview and inspect the images across the sheets.

These are manual review steps, not recorded pass results. Use the governed
hidden harness for screenshots and reproducible application validation.

Choose **File → Open Folder...** (Ctrl+Shift+O) and select this examples folder to
keep all samples in the Files pane. Opening a sample, saving elsewhere, or using
New keeps the chosen root. Restart restores that folder and the pane's visibility.
**Open File...** (Ctrl+O) remains available; the first file establishes its parent
as the root when no folder has been chosen yet.

The existing `s5-performance.md` and `performance-fixture.md` are measurement inputs.
The reference-dark capture input lives in `Tests/Fixtures/reference-dark.md`.
This sample expansion does not change or replace them.
