# Math limits and graphical editing

**DONE · 9 December 2026**

The hidden application regressions exercise Compose and Compose-active Split on the same fixtures.
The [validation spec](../../Testing/Testing_Validation.md) owns the ongoing checks, and
the [graphical editing examples](../../../docs/examples/graphical-editing.md) show the authoring journeys.

| Journey | Verified outcome |
| --- | --- |
| Matrix capacity | The 1,024-cell matrix has native bounds. A 1,025-cell matrix preserves its exact source and reports `MathCapacity`. Removing one row in the F2 source region restores native rendering. Undo restores the original refusal and clean state. The adjacent math and link remain native. |
| Heading-link return | An encoded duplicate title resolves to the intended heading. Alt+Left restores reversed selection, scroll and Compose focus, including from Split Source. Renaming retires the prior return. Undo restores the target, and following it again creates a fresh origin. |
| Graphical table editing | Keyboard range selection and Delete preserve neighboring cells. Reflow preserves the visible selection. Typing and contextual row insertion each have exact Undo and Redo. Saving and reopening preserve the CRLF Markdown, column alignment and native table. |

## Evidence

All 174 Editor cases passed in hidden x64 Release on DxUi `f80da7925ef1cf7699fa3da1f28878efe17fed55`.
Run `20261209T161212972Z-70812-2d8a30e566f74ec7a387568962a011a9` records the actual cases, including
the two native math print cases. Its source identity is
`6f7cd48c9ee98557d2d9bc3fbf68603ea007c659db7d410c8a6e2c80720e236b`.
An earlier run on the same binary retained a failed file-seeding step in the separate save-identity case.
The complete suite passed on rerun.

The full Editor suite and both sample catalogs passed again on the subsequent exact managed routing pin.
[Managed pin verification](F02AndDenseJoinAdoption_2026-12-09.md#verification)

The active plans own wider [equation and Mermaid coverage](../WIP/MermaidAndMathCoverage_2026-12-05.md)
and [editor interactions](../WIP/GraphicalComposeEditing_2026-12-05.md).
