# Graphical Compose editing and polish

Status — **ACTIVE**, planned 2026-12-05

Audit baseline — RedTilde `3f00278e283966c7890e68d24dc0d6773732de4f` with DxUi API 6 at
`912cb21f4ba8a0ad9cae3a5cf8f66d3c210ac58e`. The user reported that Backspace can expose `#` while
editing a title. The P0 checkpoint below records the failing native sequence on the post-`#259` pin.

## Implementation checkpoint, 2026-12-07

Compose and Compose-active Split replay deletion through the last title grapheme and Enter at the
end of a title. The tests check exact line endings, the visible result, the caret, the Split source
mirror and Undo. The prepared empty-title demotion and heading delimiter preservation have focused
DxUi tests and follow the producer pin into the product.

The style gallery previews Paragraph and Heading 1–6, highlights the effective style, and
identifies selections spanning distinct styles. Applying a choice works on the revision and
selection that opened it. Cancel and commit return focus to the editor. The table picker shows
the selected rectangle and its actual row and column counts. Contextual row and column actions
use the existing Markdown transaction, and inserting a table is one Undo step.

The encoded duplicate-heading case resolves the second accented title and reveals its collapsed
outline ancestor. A missing target preserves the document and returns a local result. Alt+Left
restores the original selection, scroll position and editor focus. The managed DxUi pin also
supports graphical table ranges and rectangular paste. The checklist tracks wider Markdown
boundary coverage and live IME and Narrator journeys.

## Caret boundary regressions, 2026-12-08

The new hidden Compose and Split cases exercise Backspace at a quoted heading, Backspace joining
sibling task items, forward Delete through a combining grapheme and its link wrapper, and repeat
Backspace in an emptied table cell. Each action reaches the normal input path and checks exact
source, the caret, the live Split mirror and Undo. The task regression exposed a skipped join
while preparation was pending. The managed pin adopts the fix from DxUi
`6c4d27306198430631b197043d29c91a0ddd200a`, qualified as SDK 0.1.2530 on x64 and ARM64.
[DxUi #398](https://github.com/RedSalamanders/DxUi/pull/398) · [SDK qualification](https://github.com/RedSalamanders/DxUi/actions/runs/48124991483)

## Table widths, keyboard navigation and Copy code, 2026-12-11

The reported `Quantity`, `Samples` and `Complete` cells come from the shipped standalone
math and Markdown showcase documents. DxUi owns the intrinsic width and visible caret
fixes. The app enables the native Copy code action in Compose and Split with a localized
accessible name. The hidden Editor case drives the keyboard and hover path in both views.
The private clipboard child checks the full app path. RedTilde adopts DxUi API 6 at
`a79a97b2db714e3a6926d0251f566b944fba1d14` after the [SDK 0.1.2538 x64 and ARM64 qualification](https://github.com/RedSalamanders/DxUi/actions/runs/48985230332).
The matrix covers arrow and page selection, paragraph and word boundaries, wrapped lines,
combining marks, cross-format erase and exact Undo. Full Word parity and physical assistive
technology coverage remain separate.

## Reading position and floating tools, 2026-12-12

Clicking a diagram tool with a distant caret must leave the document in place. The regression
exercises Zoom out, Zoom in, Fit and Close in Compose and Split. For text selections, exercise
Bold, Italic and Code with independent fractional scroll offsets in Split. Check exact Markdown,
the source mirror, one-step Undo and focus return. A focus change alone must never scroll to
the selection. Explicit navigation and typing still reveal the caret.

## Reconciliation, 2026-12-14

The previous baseline was [RedTilde #273](https://github.com/RedSalamanders/RedTilde/pull/273)
with DxUi SDK 0.1.2539. Its [Release run](https://github.com/RedSalamanders/RedTilde/actions/runs/49105773488)
passed 268 cases on each of x64 and ARM64. The checklist below separates that work from
the new candidate. The same producer pin and verification gates apply to both new cases.

- [x] Cover independent Split offsets through Bold, Italic, Code and Undo. Keep the diagram
  camera independent of a distant caret in both views (`Editor.DiagramPointerPreservesReadingPosition`).
- [x] Add `Editor.FloatingHeadingAndLinkReadingPosition` to the candidate. Exercise heading
  commit, link drafts, Escape, stale pane switches, Undo and fractional offsets in both Split modes.
- [x] Exercise `Editor.ContextualTableSelection` with the producer's `TrySelectTableRange`.
  Inspect the one-row Compose toolbar at 96 DPI and the wrapped Split toolbar at 144 DPI.
  Check row, column and whole-table selection, Delete, Undo and keyboard focus return.
- [x] Both checks passed in the x64 Release Editor suite on `4956b70` with the local
  DxUi `ae836db5e` snapshot. The suite also exercised recovery when switching documents.
- [x] Adopt the [qualified DxUi 0.1.2540 SDK](https://github.com/RedSalamanders/DxUi/actions/runs/49153067372)
  with row, column and whole-table selection and the read-only focus fix.
- [x] [RedTilde #274](https://github.com/RedSalamanders/RedTilde/pull/274) qualified both
  cases with the managed pin. [#275](https://github.com/RedSalamanders/RedTilde/pull/275)
  isolated the private clipboard checks. [Release 1.0.801](https://github.com/RedSalamanders/RedTilde/actions/runs/49244004523)
  passed 272 cases per architecture including 179 Editor cases, plus extracted-package smoke
  on x64 and ARM64. The x64 desktop rerun covered 13 input and focus cases, three private
  clipboard checks and focus and pointer restoration.
- [x] Verify the local x64 Release build in Compose and Split. Exercise insertion above and
  to the right, row and column moves, alignment, Tab and Shift+Tab, final row growth,
  mismatched paste refusal and the style gallery's keyboard navigation and dismissal.
- [x] Adopt a DxUi pin with the insert-above and insert-right commands and offer them unconditionally.
- [ ] Qualify Table options and the style picker in a Release run and on the desktop. Verify
  Tab and Shift+Tab, final row growth, moves, alignment, explicit range paste refusals
  and style picker paging, focus return and stale state handling in Compose and Split.

## Outcome

Make Compose feel like a mature graphical word processor. A writer can create, edit and restyle a title,
navigate local links, insert and edit a table, and return from contextual tools without losing the caret or
seeing unexpected Markdown tokens. Every action preserves a single authoritative Markdown document, with
existing Source and F2 entry points for deliberate syntax edits.

Use Word as a workflow reference for visible style choices and commands revealed when a table is active.
Use RedTilde's native design system and existing command surfaces. [Word heading styles](https://support.microsoft.com/en-us/word/add-a-heading)
· [Word table row and column commands](https://support.microsoft.com/en-us/word/add-a-cell-row-or-column-to-a-table-in-word)
· [RedTilde design system](../../UI/UI_DesignSystem.md)

## Current behavior and priorities

| Priority | Observed baseline | Work to verify or deliver | Effort and risk |
| --- | --- | --- | --- |
| P0 | The pin documents a structural backward join that removes a heading marker at its visible start. RedTilde delegates ordinary document editing to DxUi. | Record the reported Backspace failure through the normal key route. Exercise start, end, reverse selection, empty title, nested heading and pending-layout transitions. Determine whether the revealed `#` comes from a wrong source edit, a wrong caret anchor, or a stale/rich-fallback paint. | Medium. Repair the owning semantic or presentation path after reproducing the trigger. |
| P0 | Compose and Split map a visible caret to the authoritative source. Outline rows and same-document `#fragment` links already use semantic heading data. | Establish end-to-end coverage for Markdown syntax boundaries and link anchors. Cover duplicate titles, Unicode fragments, a collapsed target, and edits that change or remove a target. | Medium. Cross-frame and cross-pane ownership are the main risks. |
| P1 | The pinned editor has a GFM table scaffold, cell navigation using affinity, `SetTableCell`, and row/column commands. RedTilde exposes Insert Table and structural actions through its command menus. | Deliver a visible insert grid, direct table selection, a compact table action surface, and predictable keyboard, clipboard and undo behavior. Extend the shared semantic API only where the existing public commands cannot express the operation. | Large. Cell geometry, valid GFM, range paste and selection across padded cells require separate tests. |
| P1 | The Heading command opens a text menu for Paragraph and Heading 1–3. The toolbar caption publishes Paragraph/Math, and the command anchors to the main toolbar button. | Create a native style gallery using the actual invoker and selection. Show a formatted sample and the effective style, including mixed or unavailable contexts. | Medium. Popup positioning, text-service focus and one-transaction application are acceptance gates. |
| P2 | RedTilde already has native light/dark captures, an exact-source editor and a desktop keyboard lease. | Add authored document journeys that stress mouse, keyboard, accessibility, boundary edits, reflow, transitions and return to focus. Give every shipped surface an actionable polish checklist and failure oracle. | Medium. Plan physical input and platform checks separately from the hidden suite. |

[RedTilde command routing](../../../RedTilde/Application.cpp) · [Toolbar construction](../../../RedTilde/Application.Chrome.cpp)
· [Current user workflow](../../../docs/README.md)
· [Pinned semantic command behavior](https://github.com/RedSalamanders/DxUi/blob/912cb21f4ba8a0ad9cae3a5cf8f66d3c210ac58e/docs/rich-text.md)

## Ownership and acceptance invariants

This plan owns the RedTilde authoring workflows. The shared work is in sibling repository DxUi at
`Specs/Plans/WIP/NativeDiagramRoutingAndRichEditing_2026-12-05.md`. Start through the existing public
commands and file a producer case when a minimal editor with the same source, input and rendering mode
exhibits the defect, or a required operation cannot be expressed through the public API.

| Workflow | RedTilde deliverable | DxUi handoff |
| --- | --- | --- |
| Title Backspace and hidden Markdown boundaries | Reproduce through the real Compose and Split key route. Verify which pane owns input and whether app refresh or a Source/F2 transition reveals raw markers. Repair RedTilde routing and refresh if implicated. | Fix a shared structural edit, caret affinity or native projection defect when the same trace fails on a standalone `RichTextEditor`. Preserve the source/selection/history contract and qualify both shapes of the reproduction. |
| Headings, outline and Markdown links | Resolve and reveal the target in the right pane, expand a collapsed region, keep scroll synchronization and history coherent, and give the user a return path. Own any explicit rename-and-update workflow. | Own the heading index and slug policy, percent decoding and fragment resolution, revision-local source ranges and the semantic navigation seam. |
| Tables | Own the insert grid, contextual actions, selection affordances and feedback, menu/clipboard integration, and product acceptance of keyboard, paste, focus and undo. | Own source-backed cell geometry and identity, logical selection and GFM transactions. Extend public row/column/range edits and UI Automation Table/Grid only where a demonstrated interaction needs them. |
| Styles and contextual UI | Own the style catalog and preview samples, invoker and selection binding, command routing, labels, enablement and focus return. Use RedTilde's native design system. | Own the shared format query and heading edit, popup anchoring/input primitives, and reusable accessibility behavior. Improve a generic popup or input defect with an independent fixture. |

Adopt each required producer slice through a reviewed pin update with fresh consumer evidence. Work on
app affordances can proceed against existing APIs. Recheck the exact user repro when both sides publish
source, layout or focus decisions.

All editing uses the current authoritative source snapshot and directional UTF-16 selection. Commands use
proven source ownership, grapheme and CRLF boundaries, and source-current geometry for screen hit tests.
A committed command forms one undo transaction, restores a meaningful caret, and changes only its owned
Markdown. Opening, previewing, scrolling or navigating a surface preserves source and history. Pending or
stale state retains a coherent editor; it cannot apply an edit to a replacement selection or document.
[Editor contract](../../Editor/Editor_Markdown.md) · [Native dependency policy](../../Build/Build_Toolchain.md)

Before a slice, compare the affected command routes, contracts and tests to the audit baseline and recheck
the pinned DxUi behavior on a newer checkout.

```powershell
git status --short --untracked-files=all -- RedTilde Common Tests Specs docs Dependencies capabilities.json
git diff --name-status 3f00278 -- RedTilde Common Tests Specs docs Dependencies capabilities.json
Get-Content .\Dependencies\DxUi.lock.json
```

Pause a new action if it edits unowned source, loses a selection, breaks undo or cannot map the target through
the public API. Preserve the failing fixture, keep the existing command route available and resolve the shared
seam with its owner before enabling that action.

The [Mermaid and math plan](MermaidAndMathCoverage_2026-12-05.md) owns native-object acceptance, the
diagram toolbar, zoom/fit, full-screen viewing and copying. Share the invoker, pending-publication, focus and
local-source checks with it. Its producer grammar work can proceed independently of the style gallery
and table chrome.

## P0 — Make title editing and Markdown anchors seamless

- [x] **Reproduce the title glitch.** Isolate rapid Backspace in both application views and
  in DxUi before replacement layout finishes. Retain the normal input path in both suites.
  - [x] On DxUi `9fb10d3a51cf8c4b33e1636836bdecba41567f3e`, two immediate Backspaces from
    after the first grapheme of `# Title` leave `#itle` in Compose, Compose-active Split and a
    standalone DxUi editor. The first key reaches the visible title start while replacement
    preparation is pending. The second removes the source space before the title.
  - [x] Adopt the shared fix from DxUi `6af35f2a21eabfed5df462d6b6286534c03baf7f`.
    [DxUi #393](https://github.com/RedSalamanders/DxUi/pull/393) · [Native x64 and ARM64 Release qualification](https://github.com/RedSalamanders/DxUi/actions/runs/47667701549).
- [x] **Make heading changes semantic.** The Compose and Split heading regressions cover
  demotion at the visible start, deleting through the last grapheme, Enter and Undo. Quoted
  headings preserve the quote. DxUi covers Setext, closing markers and literal hashes.
- [x] Compare settled and rapid deletion across nested and mixed-indent lists in Compose
  and Split. Exercise 96 and 144 DPI with nested bullets. Cover word deletion, punctuation
  and Ctrl+Shift selections ending beside a bold opener in the local SDK tests.
- [ ] Recheck those boundaries with the qualified pin and the desktop keyboard suite.
- [ ] Record the first visible frame while the replacement layout is still pending. A settled
  caret assertion alone cannot establish what the user saw during reflow.
- [ ] **Generalize to Markdown boundaries.** Build a transition matrix for emphasis/strong/strike, code spans,
  inline and reference links, image alternatives, task markers, ordered/list prefixes, quotes, callouts,
  thematic breaks, fenced code, inline math and table separators. Cover moves, selections, Backspace, Delete,
  Enter, Shift+Enter, Ctrl+Backspace, Cut and plain paste through their normal paths. For each boundary,
  specify a visible caret site, the exact owned edit or contextual action, retention of untouched syntax,
  and one-step undo/redo. Keep explicit fallbacks readable and editable locally. Cover emoji, combining text,
  RTL, escaped punctuation, soft wraps and LF/CRLF/mixed EOLs.
  - [x] Rapid Backspace on strong, code and link bodies preserves syntax ownership and exact history in
    Compose and Split. The standalone DxUi test also drives Delete across the same three boundaries.
- [ ] **Unify anchor navigation.** Bind outline rows, same-document links, link context commands and the visible
  caret to the same current heading resolution. Use the existing `ResolveHeadingFragment` and
  `NavigateSemanticElement` paths. Verify duplicate titles, suffixes, Unicode and percent-encoded links,
  empty/missing targets, heading rename/move/delete, folded targets, scroll linking, split-pane switches,
  and Undo. Provide a clear local result for a missing target and let keyboard users return to their
  origin. Keep unresolved links intact during ordinary editing. Evaluate an explicit rename-and-update-local-links
  action as a separate one-undo operation with a preview of the affected links. Retain the existing confirmation
  policy for external navigation.
  - [x] Alt+Left returns from a local heading link to its original selection and scroll. Cover encoded duplicate
    headings, outline reveal, missing targets, edits and return from the Split Source pane.
  - [x] Rename the destination, confirm the prior return expires, then Undo and verify a fresh link return
    in Compose and Split. [Completed anchor checks](../Done/MathLimitsAndGraphicalEditing_2026-12-09.md)
- [ ] **Guard state transitions.** Drive commands while preparation is pending, after equal-text Undo, during
  TSF composition, while a popup is open, and after the document or active pane changes. Preserve input
  ownership and selection order, coalesce refreshes and avoid source flash or a jump to another visible line.
  Add a failing behavioral check before each correction, with a matching Source or F2 control that confirms
  deliberate raw access.

Use the [CommonMark heading rules](https://spec.commonmark.org/0.31.2/#atx-headings) and
[Setext heading rules](https://spec.commonmark.org/0.31.2/#setext-headings) to separate authored heading
trivia from literal text in fixtures.

## P1 — Make tables directly editable

- [x] **Insert visually.** `Editor.ComposeStyleAndTablePickers` covers the size grid,
  header-inclusive counts, insertion through the GFM planner, focus and a single Undo.
- [ ] **Edit and navigate cells.** A click should place the caret in the intended cell, including empty and
  generated cells that share a source offset. Maintain cell identity, affinity and visible selection through
  wrap, scroll, resize and source preparation. Tab/Shift+Tab move between cells, with one appended row at
  the final Tab as supported by the pin. Define arrows, Home/End, Enter, Esc and selection extension in the
  context of a multiline visual cell. Use a single logical paste/edit transaction for each change. Represent
  a line break only with a documented single-cell Markdown spelling.
- [ ] **Make structure actionable on the canvas.** Show a restrained table action surface when a cell or range
  is active. Offer keyboard and pointer access to adding rows above/below, adding columns left/right,
  deleting the selected scope, and aligning columns. Distinguish cell, row, column and whole-table selection.
  Keep header promotion and deletion of the last row/column predictable with a visible resulting selection.
  Send the current semantic target and proposed operation to the shared planner. Queue any required
  rectangular selection, range replacement or row/column move seam in the DxUi plan with exact before/after
  Markdown and input fixtures. Revalidate the target at commit time.
- [ ] **Handle paste and data loss deliberately.** Test rectangular plain text and TSV, e.g. two rows across two
  columns pasted over an active range, along with a single cell containing a literal pipe, backticks, a link,
  an image alternative or Unicode. Define range expansion, oversized input and pasted multiline content
  behavior before implementation. Preserve table structure, source escapes, alignment markers, optional
  outer pipes and EOL style outside the edited region. Show a useful outcome on a refused paste without
  changing the source. Undo and redo must restore exact source and cell focus.
  - [x] Select a rectangle by drag, Shift+click or Shift+Arrow, including padded or wrapped cells. Verify Delete
    and history in Compose and Split, and exact-size and mismatched TSV through the shared clipboard path.
    [Graphical editing examples](../../../docs/examples/graphical-editing.md)
  - [x] Preserve a selection through reflow and prove graphical typing, contextual row insertion, exact history
    and native reopening in both views. [Completed table checks](../Done/MathLimitsAndGraphicalEditing_2026-12-09.md)
- [ ] **Keep presentation portable.** Persist standard GFM semantics. Put merged cells, nested tables and
  document-persistent width or decoration behind an explicit format decision. Evaluate a session-only
  width affordance after direct editing is stable, with clear treatment in Source, print and reopening.
  Keep fitting, overflow, the focus outline and affordances coherent on a narrow or high-DPI canvas.
- [ ] **Expose the actual grid to assistive technology.** Give the table, headers, cells, position, current
  selection and structural actions meaningful native accessibility semantics. Where public support is
  sufficient, bind the shared Table/Grid and item navigation patterns and name the app's contextual commands.
  When a provider gap surfaces, route it to DxUi with the failing client query and adopt the fixed pin.
  Exercise keyboard-only row/column actions and Narrator interpretation under an agreed desktop session.

[GitHub Flavored Markdown table syntax](https://github.github.com/gfm/#tables-extension-)

## P1 — Turn the style popup into a native gallery

- [x] **Show Paragraph and Heading 1–6.** The gallery previews each style and identifies
  the active or mixed selection. Commit uses the held revision and selection.
- [ ] Check the announced reason for unavailable styles inside code, table cells and pending analysis.
- [ ] **Place one gallery consistently.** Main toolbar, floating toolbar, context menu and overflow should share
  the style model and use the actual invoker or active selection anchor. Recompute safe placement on DPI,
  zoom, pane or viewport changes. Verify that long localized labels, High Contrast, narrow layouts and
  right-edge invocation preserve the menu content and a stable focus path. Record common native menu
  defects at the reusable DxUi popup seam with a minimal focused test.
- [ ] **Make preview reversible.** Ship previews in the gallery items first. Evaluate in-document preview as a
  separate opt-in improvement only after the rendering seam can preserve source, redo, dirty state,
  original selection, scrolling and text-service composition. Hover and arrow movement update
  the visual choice. Click/Enter applies once. Escape, outside dismissal, document switching and a stale
  selection cancel the staged choice. The actual selection and native focus return to the correct editor.
- [ ] **Validate native input and accessibility.** Cover open by pointer or keyboard, arrow navigation,
  type-ahead where supported, Enter/Space activation, Escape, Tab routing, scroll and outside dismissal.
  Verify readable accessible names, current/mixed state and focus restoration. Cover the actual native
  message loop so Enter/Space on a choice applies the style without inserting an extra editor character.
  Compare toolbar, floating toolbar and direct command results for single and multi-block selections.

## P2 — Qualify the complete authoring experience

- [ ] **Use end-to-end writing journeys.** Create a note, title it, change heading level, enter nested
  list/quote/task content, navigate a local link, insert and edit a table, paste rich text, undo/redo a
  structural edit, then save and reopen. Repeat in Compose-active Split, then switch to Source and
  back within the same session to verify exact bytes, active pane, logical caret, dirty state and history.
  Verify the saved bytes and clean state on reopen. Use explicit F2 access in a code block, formula and
  graph while the rest of the document stays rendered.
- [ ] **Review the remaining everyday interactions.** Include selection extension and wrapping, keyboard
  accelerators, popups competing for focus, Find/Replace, outline navigation, relinking Split scroll,
  context tools near edges, reduced motion, DPI transitions, narrow windows and High Contrast. Validate
  status changes and actionable errors with accessible names and keyboard recovery. Record physical
  TSF/IME, Narrator and pointer results separately from hidden command fixtures.
- [ ] **Set visual and responsiveness gates.** Keep the writing canvas dominant at the minimum client size.
  Use the design-system typography, spacing and focus rules. Reject clipped controls, stray marker flashes,
  selection/scroll jumps, frame-to-frame popup drift, lost keystrokes, unexpected focus loss and stale
  content. Capture the ordinary and boundary states through the hidden application harness and verify
  the matching geometry and behavior. On the same fixture, pair Release timing/resource measurements
  for rapid typing, caret motion, large tables, narrow reflow and repeated popup cycles. Record the
  existing workflow's idle, allocation, preparation and redraw budgets.
  [Performance contract](../../Testing/Testing_Performance.md)

## Definition of done

- [x] Pin the failing reproduction for title Backspace and verify the correction through both views.
- [ ] Finish the remaining Markdown boundary matrix, including exact selection and undo.
- [ ] For each producer dependency, record the upstream fix or public API, admitted pin and RedTilde test
  that proves the end-to-end correction in both Compose and Compose-active Split.
- [ ] The graphical table journey and the style gallery work by mouse and keyboard, stay readable in
  the supported DPI/theme/size combinations, and have meaningful native accessibility behavior.
- [ ] Register targeted cases in [the native case catalog](../../../Tests/native-case-catalog.json) and
  add app-harness captures for title boundaries, the gallery and table editing. Use
  `Test-Changes.ps1 -Explain` and affected checks, `test.ps1 -Suites Editor,Captures`,
  `validate.ps1`, `format.ps1 -Check` and `Test-Changes.ps1 -Mode PrePush`. Retain the
  real x64 ASan detection result, native ARM64 runtime evidence for the claimed scope, and the
  time-authorized desktop lease evidence for `test.ps1 -Interactive`.
- [ ] Record exact source, dependency, profile and fixture evidence for pass, failure and retry. Close
  the behavior and performance gates explicitly. Update the [editor contract](../../Editor/Editor_Markdown.md),
  [design system](../../UI/UI_DesignSystem.md), [validation contract](../../Testing/Testing_Validation.md),
  [user guide](../../../docs/README.md) and [capability record](../../../capabilities.json) with each
  shipped slice. Move this plan to Done after all claimed work and evidence have closed.
