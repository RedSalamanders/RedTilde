# Markdown document and editing

The editor defaults to DxUi's Unicode-first clipboard preference. When Unicode text and a bitmap coexist,
ordinary Paste selects text in one ownership attempt. Settings provides an independently persisted image-first
option. File-list priority and forced plain-text paste remain governed by the shared input contract.

## Source and views

The exact Markdown source is authoritative. Preserve UTF-8 encoding, optional BOM, Unicode scalar pairs and
existing line endings. View changes never reserialize Markdown, reset history or move selection.

Source-view Enter and Shift+Enter use that same first physical terminator, retain
the exact ending UTF-16 caret position, and create one undoable edit and recovery
submission. RedTilde routes these messages through the adopted DxUi editor.
The native text store must reject a staged edit beyond `DxUi::RichText::Document::MaximumUnits` UTF-16 units
before changing source, selection or history; an in-range retry remains usable and the visible Split mirror follows
only accepted source changes. Editing commands (`ToggleFormatting`, `ReplaceSelection`, `ExecuteMarkdownCommand`,
`ApplyBlockSource`, and `ServiceBitmapPaste`) surface localized `IDS_FILETOOLARGELIMIT` via `ReportCapacityLimit()` on
capacity refusal rather than silently discarding the failure, preserving source, selection, draft, and undo history.
Retained text stores disconnect when their application owner is destroyed.

File-paste preparation rejects file names containing quotes, CR or LF before
producing a Markdown replacement in Compose, Source and Split. A refusal leaves
the source, output replacement, selection, history and recovery unchanged. This
prevents an invalid quoted file name from introducing an image or link. Ordinary
valid file references remain supported; files are not opened during preparation.

New Mermaid, equation, empty-selection quote and fenced-code templates use the document's first physical
terminator (LF, CRLF or CR), with CRLF for an empty or unterminated document. Mixed outside source remains
unchanged. Changed ordinary F2 drafts and their recovery previews normalize only the replacement text by
that same policy. An unchanged draft preserves its exact original mixed endings. Validate editor capacity
after normalization, and keep each accepted replacement in one source/history transaction.

- **Compose** renders supported Markdown and edits its source through DxUi semantic commands.
- **Source** displays exact Markdown in the same editor/document/history.
- **Split** displays Compose on the left and Source on the right over one shared `DxUi::RichText::Document` and
  unified 128-step Undo/Redo history ([Side panes and bidirectional split editing](../Plans/Done/SidePanesAndSplitEditing_2026-11-22.md)).
  Clicking inside either pane's text viewport or pressing `F6`
  transfers authoritative editing (`[[nodiscard]] bool EnsurePrimaryEditorAuthoritative()` / `ExchangeDocumentState()`)
  to that side while keeping the opposite side a read-only
  synchronized mirror (propagating `ExchangeEditorsWithoutCallbacks` success/failure before updating `_splitActivePane` or
  committing `_settings.view`; scrollbar pointer clicks never steal active edit focus; leaving Split or switching workspace
  documents returns authority cleanly to `_editor`). Entering Split and subsequent edits synchronize source, selection,
  and when `splitScrollSync` is enabled (`true` by default, toggleable via the center Split seam button or
  `Ctrl+Shift+Y`), face-to-face vertical alignment guarded against ping-pong reentrancy (targeting the active
  mirror editor cleanly): scrolling interpolates piecewise across top-level block spans and physical lines at a
  progressive focal line (top -> center -> bottom, smoothly interpolating across tall diagrams, images, and
  display math), while clicking, navigating, or typing aligns the matching follower line horizontally across from
  the active caret when visible (and falls back to `TryGetScrollAnchor`/`TryApplyScrollAnchor` for multi-column
  manuscript layouts or pending geometry). Disabling `splitScrollSync` allows completely independent scrolling on
  both panes and suppresses automatic mirror selection scroll. Toolbar commands, Find/Replace highlights, and
  `FloatingSelectionTools` follow
  `ActiveEditor()->GetViewMode()`. Compose/Source defer hidden mirror updates, and the mirror never becomes a second
  independent editable document.
- The read-only Source mirror shares the primary immutable snapshot through the pinned public DxUi API while
  retaining its own revision counter and independent parser. Changed source retires derived state; same source
  and selection skip repeated work. An incompatible mirror profile retains exact `SetText` fallback. After any
  callback, abort an older source-bound update if source/revision/selection/view changes or an editor/mirror/root lifetime is
  retired. These cached controls are app-owned and never reparented independently of that root. Source sharing
  does not publish an old cache over a nested edit or change authoritative undo/history/dirty state.
  In Split with Source active, committed changes queue one Rich preview update on the UI owner. The update reads
  the latest authoritative source and directional selection. A view or workspace transition reconciles the current
  source before showing the receiving pane. Independent scroll restoration and linked sync wait for current layouts
  so a pending reparse cannot consume the requested offset.
  View routing checks the captured editor, mirror and root lifetimes after synchronous callbacks. If only source
  changes during the requested view transition, finish its hint, layout, focus and persisted preference using
  the latest source. A newer view request or retired owner aborts the outer transition.
- Text-service composition previews and cancellation can change live source and selection without a committed
  edit. A visible Split mirror synchronizes immutable source identity before applying their UTF-16 ACPs, even
  when lengths match but scalar/CRLF boundaries differ. This never adds authoritative history or invokes the
  committed document-change/recovery workflow. A result commit remains one undoable source transaction.
- Heading offsets, visible outline rows, line positions and Find section totals derive from the exact current
  source snapshot, including non-notifying previews and cancellation. Repeated selection/syntax notifications for
  one revision reuse its analysis (`DerivedDocumentCaches`). Structural previews do not apply committed collapse
  indices to different headings (`OutlinePreviewBaseline`); cancellation restores the entry outline and its collapse
  choices, while a committed heading-structure change resets them. Previews and cancellation do not increment
  committed activity or submit recovery snapshots.
- **Local source** uses DxUi's source-region API for a prepared code, HTML, metadata or diagram block, or an inline
  or display equation. F2 enters;
  Esc/F2/Ctrl+Enter returns. IME composition and stale semantic publications refuse the transition.
  For ordinary text without a native source-region action, open a local source draft for the selected range or
  physical line. The rest stays rendered; Apply/Ctrl+Enter commits one snapshot-guarded source transaction,
  Esc cancels, and the main editor is read-only while the draft is open. A draft is not a second committed document.

Dirty-state and recovery-copy reuse follow the [file-safety contract](../Core/Core_FileSafety.md). Silent source
replacement and text-service preview/cancellation participate through immutable source identity; cached facts
never make a new revision clean without checking its exact saved content and recovered-copy state.
The application reuses its flat analysis buffer for tracked changes that fit its capacity and leave at most
4,096 UTF-16 units of spare storage. It rematerializes the source after unrelated replacements, larger deletions
or growth beyond that capacity. Opening a document shares the freshly admitted source revision with the saved
baseline. Save completion uses the exact text from the write result.

All commands preserve selection while opening a toolbar/menu. Apply one source transaction per user action,
restore editor focus, and keep exact undo. Source view formatting may use the editor's source marker commands;
structural semantic actions require current rich analysis. Unavailable actions explain the compatible context.
Keyboard activation characters belong to the command that consumed their key: Enter or Space on a toolbar
button must not insert a newline/space into the editor after its callback returns focus. Canonical DxUi owns
that dispatch contract. After application/TSF shortcut pretranslation, each live host's message pump calls
`ControlHost::DispatchKeyboardMessage` before the ordinary `TranslateMessage`/`DispatchMessage` path. The shared
host dispatches Return/Space once and permits translation only when the original text-input owner still owns
the character. RedTilde must not filter ordinary editor characters locally to compensate.

## Scientific paper layout

A validated leading YAML `paper` mapping activates the paper view in Compose and Split. `paper: {}` selects
A4 with one column, 22 mm top and bottom margins, 20 mm side margins, 11 pt body text and 1.15 line
spacing. Two columns use a 6 mm gap by default. A named family or a generic alias can be set for each
role. The paper view applies the body, title, heading, code and math roles. Its system fallbacks are
Times New Roman for body, the effective body family for headings, the effective heading family for
title, Consolas for code and Cambria Math for formulas. The bundled-font and remaining role gates
are recorded in the [scientific paper plan](../Plans/WIP/ScientificPaperAuthoring_2026-12-16.md).

The first top-level `## Abstract` section can follow the YAML header. Its Markdown range ends at the
next top-level heading of level 1 or 2, or at the end of the document. Fenced text, quote headings and
list headings stay in their own blocks. Abstract formatting and paragraph breaks come from the normal
Markdown projection. The title and author lines use the YAML metadata's source owner, so F2 opens the
source-backed header. Valid header edits reflow the active document. Undo restores the previous source
and lets Compose rebuild the matching presentation.

With the manuscript typesetting SDK, the title and byline are centered. Authors remain in YAML order.
The first use of each distinct affiliation gives it a superscript number. The matching numbered lines,
the author's optional `note` and `email`, and the date appear below the byline. The live global
`underlinePaperTitle` setting defaults to false. It controls the title rule across manuscripts.
`paper.page-numbers` defaults to true and numbers the running header from 1. `running-title` supplies
the text on the other side of that header. `paper.justify` defaults to true and distributes spacing
on wrapped column prose. An authored top-level `References` or `Bibliography` section remains
leading-aligned until the next level 1 or 2 heading. Generated References also remain leading-aligned.
Inline math and images affect the leading of their own line.

The top-level YAML `csl` enum accepts `none`, `apa` (default), `ieee`, and `vancouver`.
These native presets accept one local UTF-8 `.bib` path relative to the Markdown file (including extended
`\\?\X:\` local drive paths, while refusing UNC, remote drives, parent traversal, absolute paths and alternate
data streams). Recovered documents withhold bibliography loading identically in Compose and Print Preview.
The loader admits up to 128 KiB and 512 entries with common article and book metadata, skipping balanced
`@comment`/`@preamble`/`@string` bodies and oversized ignored fields, supporting `#` concatenation, multiline
keys, `/` in keys, `http(s)://` DOIs, common LaTeX accents/escapes, and UTF-16 surrogate pairs and braced
corporate names in author lists. It reads away from the owner thread, publishes to the current document and style, reloads on reopening, path/style change, `Save As`,
rename/move, or window reactivation when the `.bib` file stamp changes (without disk reads on ordinary typing), and surfaces localized diagnostics for >128 KiB or unreadable/invalid files.
Print stops when the named file cannot be loaded, whether or not the editor has already finished loading it.
Print reads the file again after a failed load, so a repaired file prints at once. The message
says that nothing was printed, what the file must satisfy, and how to print without references. Recovered documents print without it, as in Compose.
Bibliographic style tokens (`et al.`, `n.d.`, `vol.`, `no.`, `pp.`) follow APA/IEEE/Vancouver conventions rather
than UI chrome localization. A successful lookup projects `@key_name` or `[@key_name]` in the
surrounding rich paragraph. APA distinguishes narrative and parenthetical citations. IEEE and Vancouver
reuse a number assigned at the first occurrence. Unresolved cite keys, code spans, escaped syntax and
the `none` preset retain their ordinary Markdown text. A manuscript with cited entries and no authored
References section gets a generated bibliography. Citation groups, locators, and external CSL files
are outside these presets.

A standalone Markdown image whose description ends with `\label{fig:1}` gets an automatic numbered
caption. `\ref:{fig:1}` displays and links to the figure. Numbers follow source order. A duplicate
label is ambiguous and its references remain literal. Local SVG files use the bounded native image
pipeline, including the image alternative when a file is missing or outside the supported SVG subset.
The [small paper](../../docs/examples/scientific/small-aliasing.md) demonstrates authored PNG and SVG labels.
Ordinary Markdown `[^1]` and `[^1]: ...` retain their source-exact backlink and note number. A used
note appears at the end of the section containing its first reference. `> [!NOTE]`,
`> [!INFO]`, `> [!WARNING]` and `> [!STOP]` introduce themed callouts with editable quote bodies.
`> [!INFORMATION]` also selects Information. The editor uses a green tint for Information and blue for Note. The panel border fits within the column and the
last line has padding below it.

The native layout prepares the manuscript at its physical dimensions. A narrow Compose or Split pane
scales the prepared page geometry and preserves line and column assignments. Native hit testing,
selection rectangles and carets follow the same page placement. Vertical keys follow manuscript reading
order across columns. Linked Split scrolling follows the source location and fractional line displacement
of the driving pane. Print Preview lays out the frozen manuscript revision with the same page settings
and resolved families at physical scale. When the rich layout is pending, the print worker derives
the profile from the frozen source. Printing requires the driver to support the manuscript's sheet
and printable area before page submission. Shape parity and output remain subject to the native
acceptance gates.

## Printing

File → Print and Ctrl+P preview the active document's formatted Markdown from Compose, Source and Split.
The print session captures the admitted source revision, document identity, syntax options and completed-task
preference. Unsaved source is eligible. Local-source drafts and active native IME composition use the existing
command guards. Previewing or completing a job preserves source, selection, scroll, undo, the saved baseline
and recovery. The preview and printed document share the formatted content and its readable literal and image alternatives.

Paper width and hardware offsets come from the accepted printer configuration in 96-DPI units. The print
layout uses dark ink on the paper, up to ¾-inch insets and fixed paper typography. Prepare it at the printable
width independently of the editor's theme, view, zoom or viewport. One print worker owns the DxUi single-threaded
factory, preview pages, native print control, and each command list through `AddPage` and release. It reuses the WARP
device, editor, and decoded images across paper and printer changes through `Pages::SetPaper()`. Page breaks follow prepared lines, with
headings kept with following text (soft non-transitive `Band::keepWithNext`) and rows and objects kept together where they fit. Scale an oversized
indivisible band to fit the page. Empty source yields one blank sheet. Resolve allowed local image files
through the application image reader. Use retained, approved pixels for remote and network-file images
that are already available. An unavailable source uses the image's alternative without a new network fetch.
Use the latest accepted or Windows default printer geometry for initial pagination. Use and identify Letter
paper when the selected printer's geometry is unavailable. Reflow on destination or paper changes and show
the revised pages before submission. Preserve and revalidate the page selection in the preview. A single
number selects one sheet. A list accepts up to 32 page numbers or inclusive ranges separated by commas.
Ignore surrounding whitespace at each number. Reject zero, reversed ranges and endpoints beyond the
displayed page count. Submit each selected page of the reviewed layout once in document order. Closing preview during
active submission prompts via `TaskDialogIndirect`. Cancellation stops further page submission and closes output
publication without waiting for a blocked driver. The driver retains its stage and native resources until it returns.
Only the admitted atomic publication holds a `ProcessWorkLease`. If another modal is already open when a print file is
requested, the current print operation retains its choice and resumes after the modal closes. A cancelled operation
cannot present its old file choice.

Draw hyperlink labels without automatic link underlines in preview and print output. Explicit document
formatting still applies. The Windows print path sends drawing primitives and a PrintTicket. Files produced
by Microsoft Print to PDF through this path contain the link label without a clickable link annotation.

Native Mermaid diagrams use the underlying document canvas in the editor and the paper in preview and
output. Paint diagram elements and their local fills on that surface without a separate graph backdrop.

Live Windows destination qualification covers end-to-end PDF generation and WinRT PDF inspection on
`Microsoft Print to PDF` (Letter Portrait, A4 Landscape disjoint ranges, single-page selection, five local
image formats, atomic overwrite, cancel preservation, and open-source refusal) alongside real-driver
`DEVMODE`/`PrintTicket` configuration and preview generation on `Microsoft IPP Class Driver`,
`Send to Microsoft OneNote 16 Driver`, and `Microsoft Virtual Print Class Driver`
([Gate 3 receipt](../../Measurements/PrintDriverQualification_2026-11-22/README.md)); physical paper/toner
sheet inspection remains separately scoped.

## Formatting and navigation

Insert Quote and Insert Code Block transform a nonempty selection through
`RichTextEditor::WrapSelectionInMarkdownBlock` in Compose, Source and the primary Split editor. Quote prefixes
each selected physical line; Code Block encloses the exact payload with a fence longer than any selected run
of backticks and the `text` language. Retain unselected spelling and every original selected CRLF, LF or CR.
Use the document's first line-ending style for new separators (CRLF when there is none), adding the blank
separation required to make a block without deleting outside content. Preserve selection direction and
logical editor focus. One Undo restores the original source, selection and clean/dirty identity; one Redo
restores the whole transformation. A selected command refused for capacity, read-only/disabled input or an
active text-service preview/composition must retain source, selection and history and show the unavailable
status. Never replace a refused selection with sample content. With a collapsed selection, retain the
existing Quote and Code Block insertion templates. These source transactions require no prepared rich geometry.

Provide New, Open, Save, Save As, undo/redo, bold, italic, strike, inline code, headings, paragraphs, bullets,
numbered lists, tasks, quotes, links, images, fenced code, tables and table-row/column actions. Commands use the
public planner when supported. An outline derives from ATX headings outside fences and navigates source ranges.
Refresh its source offsets on every edit, including prose inserted before a heading; unchanged labels and levels
do not require chrome layout. Renaming, changing the level or adding/removing a heading updates the visible outline.
In Compose and on the Compose side of Split, Backspace at the visible start of
a heading converts it to a paragraph in one undo step. That boundary action
also applies when the preceding grapheme deletion is still preparing.
The Split mirror reflects the resulting Markdown while Compose keeps input ownership.

In Compose and Compose-active Split, Left and Right move by visible grapheme, and Ctrl+Left or
Ctrl+Right move by visible word. Up, Down, Home and End use the displayed line, including soft wraps.
End keeps the caret on the line it ends. Ctrl+Up and Ctrl+Down move between visible paragraphs.
Shift extends from the original anchor. Ctrl+Shift+Down extends to the end of the current paragraph
before continuing to the next paragraph. Ctrl+Home moves a collapsed caret to the first graphical
insertion site. Ctrl+End reaches the end of the document. Shift with those document shortcuts extends
to the exact source boundary. Page Up and Page Down use the viewport. The Source pane uses logical
source lines for paragraph keys. A graphical table selection retains its cell range with Shift+Arrow.

Backspace and Delete remove a displayed grapheme or selected content. Ctrl removes a visible word;
the same edit clears Markdown decoration when its body becomes empty. Shift+Backspace follows
Backspace, and Shift+Delete cuts the selection after a successful clipboard write. Within a graphical
cell range, Delete clears the selected cell contents. Source and an F2 source region use exact source
characters for erasure.

With the heading-erase SDK, removing an ATX heading's last visible content clears the opening marker,
any closing marker and the fully erased inline formatting. The enclosing quote or list prefix and line
ending are preserved. Delete at a paragraph boundary can join the following ATX heading within the same
document or quote. It inserts one separating space for a nonempty heading and retains any authored
trailing hash. The same source transaction applies before and after the replacement geometry is ready.
Undo restores the exact Markdown and the direction of the original selection.

In Compose and Compose-active Split, a Shift selection to the start of a formatted word in a
single-line paragraph leaves that word's opening marker intact when deleted. Undo restores the
original selection direction. Rapid Ctrl+Backspace or Ctrl+Delete after erasing punctuation
still clears the wrapper if its last word is removed.

At a simple list boundary, Backspace at the next item's visible start and Delete at the previous
item's visible end join compatible siblings with one space. Keep the first marker and checkbox.
Backspace on the first nested item outdents it one level. These actions must give the same result
before and after preparation of the preceding grapheme deletion. Preserve unrelated indentation
and line endings. Undo the structural edit separately from the grapheme deletion, and keep the
Split mirror synchronized without transferring editing focus.

The Compose style gallery previews Paragraph and Heading 1–6 and shows the style of the current selection.
Tab and Shift+Tab cycle through enabled styles. Home or Page Up and End or Page Down
focus the first and last choices respectively. Enter or Space applies one choice.
Pending analysis, table cells, code and other ineligible selections have localized
explanations. When all choices are disabled, focus remains in the editor and its next
navigation or typing key dismisses the gallery and reaches the editor. Escape dismisses
the gallery alone. A stale selection, pane, document revision or composition cannot
apply a held style.
The table picker previews column and row counts, including the header. Its choice inserts a valid table
through the shared planner. Placing the caret in a table exposes contextual selection and row/column actions in
the right-hand block inspector and the right-click context menu without automatically popping a floating toolbar
over the document.
Alt+F10 from a table cell explicitly opens and focuses Select row in the floating table toolbar. Select column and Select table include the header.
All three commands address logical cells, including generated cells in short rows. Arrow keys,
Tab, Home and End move among actions. Enter and Space activate one action. Escape returns
to the editor. Narrow windows wrap the controls into two rows. A selection command alone
must leave the source, dirty state and history unchanged.
With the editor focused in a single cell, Tab advances and Shift+Tab retreats
through logical cells. Tab in the final cell adds one body row and enters its
first cell. Undo restores the previous table and the caret in the last cell.
Table options is available on the contextual toolbar and as a submenu of the cell context menu,
which lists the three selection commands beside it. The block inspector keeps the compact actions.
For a single cell, it offers row and column insertion, deletion and adjacent moves,
plus default, left, center and right column alignment. The compact add actions
insert below the row or to the left of the column. Table options also inserts
above body rows and to the right of any column. Header and outer edges exclude
impossible moves. Structural edits use the active cell in the shared Markdown
planner. The chooser checks the document, revision, view and selection before
committing. A rectangular selection retains the range paste and clear contract.
The alignment choice reflects the current marker when a single source cell is
unambiguous. Moving a column moves its alignment with it.
A floating heading or link tool preserves each pane's reading position across dismissal,
commit and immediate Undo, including independent fractional Split offsets. Switching panes
retires the held style operation. A link draft checks the source revision and both selection
endpoints before Ctrl+Enter commits. Escape cancels the draft.
Opening, navigating and dismissing these controls preserve source and history. Commit applies to the held
document revision and selection in one transaction and returns focus to the editor.
Navigation to a heading reveals a collapsed outline ancestor. Local links resolve encoded and duplicate
fragments through the shared semantic index and select the destination in the active pane.
Find operates on the current editable view's exact Markdown source (`ActiveEditor()` in Split, clearing any passive mirror
highlights), wraps with a visible result, and selects/reveals the match. Never search rendered-only text. Switching active
Split panes transfers match highlights and active-pane overlay placement without rescanning `MatchTable`.
Find is case-insensitive by default, using locale-independent ordinal Unicode comparison. A localized Match case
toggle enables exact case matching. Preserve original UTF-16 ACPs and source edit boundaries in either mode.
`FindController` owns one `MatchTable` (cached by source revision, query and case preference) and derived
`Projections` (section totals, bounded highlights, status label and outline badges). Selection-only caret updates
reuse `MatchTable` and section totals; rebuild the bounded highlight list only when its source/query or active current
match changes. Render at most 4,096 match highlights, including the active match even when it falls beyond that prefix,
while Find navigation and Replace All continue to use the complete match set. Closing Find clears highlights and
section badges once; subsequent closed selection/syntax updates do not scan source or rebuild badges. `F3`/`Shift+F3`
repeat the retained query while the bar stays closed using the same `FindController::table`, and reopening Find reuses
that `MatchTable` without rebuilding when the source snapshot, query, and case preference are unchanged. A successful
single Replace selects the following match without requiring a second navigation action; each replacement remains one
undoable source transaction. Same-ACP text-service preview, successive preview revisions and cancellation each use the
exact current source revision without creating committed history or losing the entry source's results on cancel.
The guarded local draft owns its separate exact-source highlight while open. Syntax refreshes must retain that
highlight; Cancel and Apply clear it explicitly before ordinary Find presentation resumes. A closed-Find cache
must never leave a draft highlight behind or clear an active draft's highlight as incidental work.

Ctrl+plus/equal, Ctrl+minus and their numeric-keypad equivalents change the persisted document text scale by
five percentage points within 75–200%; Ctrl+0 restores 100%. Ctrl+vertical-wheel uses the same command
admission and accumulates sub-notch deltas; a multi-notch message applies its bounded change in one action.
An ordinary wheel message ends that partial gesture. Do not intercept AltGr. Consume admitted Ctrl-wheel
without additionally scrolling. A clamped no-op causes no layout or preference submission. These operations
preserve exact source revision, directional selection, undo/redo, saved state and logical focus in every view;
the existing active-composition and pending-local-draft guards still apply.

### Markdown syntax options

The editor, Split mirror and equation inspector analyse with the RichMarkdown profile and one explicit extension
mask. GFM tables, task lists, strikethrough, autolinks and the tag filter are always on. Seven optional families
are individually controlled preferences, each enabled by default: highlight `==text==`, superscript `^text^`,
subscript `~text~`, inserted `++text++`, wiki links `[[target]]` / `[[target|label]]` / `![[target]]`, definition
lists (a term followed by `: description` lines) and single-line abbreviation definitions `*[term]: text`.
Toggling one applies the new mask to all three controls at once, so the mirror stays eligible for parsed-syntax
adoption. Reanalysis changes presentation only: source, selection, undo history, revision and dirty state are
unchanged. Text for a disabled family remains exact literal source. Undo and redo decline while a changed
text-service preview is active and return when it is cancelled or committed.

Shortcuts: Ctrl+N/O/S/W/P, Ctrl+Shift+O for Open Folder, Ctrl+Shift+S, Ctrl+Z/Y, Ctrl+B/I/E/K, Ctrl+F, F3/Shift+F3, Ctrl+1/2/3 for Compose/Source/Split,
Ctrl+Shift+E for the Files pane, Ctrl+Shift+L for the Outline panel, F6 to switch the active Split side, Ctrl+Shift+Y to toggle Split linked scrolling, F2 local source, F11 focus mode, Ctrl+, settings, Esc dismiss/restore. Keep native
IME handling ahead of commands that could interrupt composition. Ctrl accelerators exclude Alt so AltGr text reaches
native translation. F2/F6/F7/F11 are unmodified, F3 permits only optional Shift, and Alt+F10 excludes Ctrl/Shift.
Keyboard-only access must reach formatting,
outline, Files, settings and menus. Compose/Source/Split use segmented command buttons with consumer-owned,
mutually exclusive toggle state exposed through UI Automation; they are not a RadioGroup.

A local heading-link jump records the current selection direction and Compose scroll for the current
document revision. Alt+Left returns to that origin once, with Compose focus. In Split it can return
from an active Source pane. An edit or document replacement retires the saved origin. A missing target
has no return entry. Return does not interrupt IME composition or F2 local source editing.

In Compose and Compose-active Split, drag between table cells, Shift+click, or use Shift+Arrow to select
a rectangular range. The Source pane continues to show the authoritative Markdown. Paste a TSV block
of the same size or press Delete to clear the cells in a single undoable edit. Escape clears the range
and leaves the active cell caret. A pasted block of a different size leaves the range and document intact.
Show the matching-size TSV and Delete guidance on explicit selection and when a paste leaves
the rectangle in place. A single-cell table action cannot delete a row or column through a
rectangular selection. Escape the range first to resume structural edits.

## Files navigation

The available optional Files tree lists `.md` and `.markdown` files in the persistent selected root and subfolders. It
supports listing and opening only. Opening a row activates a retained document or reads a new document into the
workspace without a save question. Each of at most 64 documents retains its `DocumentSessionMetadata` (authoritative
path, exact saved-content baseline, file stamp, collapsed headings, stable workspace key, BOM, recovered state, and
per-document remote-image grant) alongside its `DxUi::RichText::Document` state, oriented ACP selection, and Undo/Redo
history. `SwitchWorkspaceDocument()` swaps `session` and the inactive slot's `metadata` atomically alongside
`ExchangeDocumentState()` and resets `DerivedDocumentCaches`, `OutlinePreviewBaseline`, and
`FindController::InvalidateMatches()` before any reentrant UI or close callback can observe partial metadata.
Reopening a retained path does no read and does not replace edits with an externally changed file. Global
Compose/Source/Split presentation and the read-only Split mirror use the newly active source; presentation does not
merge histories. `Command::CloseDocument` (`Ctrl+W`) protects dirty edits via `AskThen`, switches to the adjacent
retained slot (retiring the closed document's recovery slot), or resets the final document to a clean untitled buffer.
Drag-and-drop (`WM_DROPFILES` / `OpenDroppedFile`) opens a single valid `.md`, `.markdown`, or `.txt` file through the
same dirty-safe file flow (only when `CanAcceptCommand()`, `!HasActiveModalUi()`, `!_printPreview`, and `!files.Busy()`) and
refuses multi-drops, directories, or unsupported extensions without prompting or mutating the active document.
The first opened/saved file seeds an empty root. After that, Open File, Save As and New keep that root. Explicit
Open File, Open Folder, New and Close protect every dirty document through Save/Discard/Cancel. A decision applies
only to the exact document/source revision shown; edits made during an asynchronous save/open need fresh protection.
Cancel, including cancelling the file/folder picker, retains all sources and histories. Successful Open File/New
starts a new workspace; successful Open Folder starts an empty workspace at the new root. Restart restores the
root and pane visibility. Without a root, the pane explains Open Folder and Open File.

When one or more documents have unsaved modifications, the Files tree also exposes a **Modified documents** group. Its stable
workspace identities distinguish untitled/missing files and separate recovered copies with the same original
path, and keep modified documents in workspace opening order across switches. Activating a **Modified documents** row
keeps selection on that workspace row even when the document also appears in the folder listing; activating a
folder row selects that folder row, and collapsing **Modified documents** falls back to the visible folder row when
present. Clean retained workspace documents still preserve their undo history, selection, and recovery slots in memory without cluttering **Modified documents**. Folder listing, expansion, filtering and the persistent root remain independent. Dirty dots cover retained
documents as well as the active file. Capacity refusal explains the limit and preserves every source, selection
and history; it must never evict an edited document to admit a completed read. Switching declines atomically
while a file operation, local draft, native composition or an unsaved question owns the current binding.

An Open completion arriving while a local source draft is active retains its staged result. It cannot replace
the editor, close the draft or discard its text. After Apply/Cancel, the ordinary source-specific unsaved protection
runs before that exact staged result is applied. A later Close invalidates both the reader and any held result.

### Fenced code presentation

The authoritative editor registers DxUi's public `TokenizeBuiltinCode` callback. C-like, JSON, PowerShell and
diff fences receive bounded keyword, literal and comment ink during native preparation. Unknown languages or
capacity refusal retain ordinary complete code ink. Tokenization never changes source, selection, history or
dirty state, and composition never parses code. Hover over a native code frame to reveal its top-right **Copy code**
button. Ctrl+Shift+C inside the block and its accessible Copy code action use the same Unicode clipboard
write. Copy preserves the code body, indentation and final line break with normalized line endings.
A successful write animates the icon into a check, or shows it immediately with reduced motion. Copy preserves editor focus, selection, the Source mirror and Undo
history. Printed pages contain the code without editor controls.
Unordered task-list presentation should use the checkbox as its sole visible list marker while preserving its exact source
anchor, interaction and accessibility. Ordered tasks retain their number. Task markers use the theme accent; high contrast
uses foreground ink. The Writing preference **Strike through completed tasks** is disabled by default and changes only
Compose/Split presentation. It strikes the nearest checked item's body, including inline formatting and continuation
paragraphs; nested unchecked or ordinary list items keep their own state. Toggling it never inserts `~~`, changes source,
selection, revision, undo/redo history or dirty state. Explicit source strikethrough remains independent of this preference.

Subtle tables reserve ten DIP on each horizontal cell side when their width permits. Intrinsic column sizing
includes those insets and rounds measured text widths outward. A word stays on one line when the table can
allocate its intrinsic minimum. Longer content wraps as necessary when the available width is constrained.
Inline-code chips reserve three DIP at both text endpoints in native glyph metrics so their background
does not touch the letters or cover adjacent prose. Wrapping, RTL carets and source mapping use those same metrics.
Fenced-code content retains its separate frame/gutter spacing. Adjacent labeled diagram ranks reserve measured label
space along the graph direction, including endpoint cardinalities; simple labeled arrows use that inter-box corridor.

Enumeration is bounded and asynchronous: maximum depth 8 and 5,000 total visited entries. Hidden/system entries
are excluded; reparse points can be listed but are never traversed. Prune directories without Markdown below
them, order directories before files, then use Explorer-style natural order. Expand the current file's ancestors;
other directories start collapsed and show their Markdown count. A name filter keeps matching files and ancestor
directories. The footer distinguishes the actual returned Markdown-file count from the total-entry visit limit.
Directory change notifications are coalesced; no polling timer is used. Requests are canceled and results rejected
when their root/request identity becomes stale. Access and offline errors stay local to the pane and do not block
editing.

The tree supports arrow navigation, Left/Right collapse and expand, Home/End, type-ahead, and Tree/TreeItem UI
Automation with ExpandCollapse and SelectionItem. Opening moves focus into the tree. Escape/close restores focus to
the authoritative editor without changing its source selection. The active file keeps its filename as the TreeItem
Name; when edited, its localized state text is exposed as UI Automation ItemStatus, not by color alone. A row invokes
on single-click release; file rows open through the guarded Open flow,
while directory rows are ignored by the application and their separate disclosure target expands/collapses.
Arrow keys navigate/select; Enter invokes the selected row. Outline rows also invoke on single-click release and
navigate to the source heading, including headings with descendants.

The persistent status line shows word count, character count and estimated reading time; its position side reports
selection length, line/column, UTF-8 BOM state and line-ending kind. Transient command feedback appears in the
document footer without replacing those facts. Focus mode hides position status and keeps the count/save summary
in its bottom pill.

Word count is a simple source-unit run count, not full Unicode word segmentation. ASCII A–Z, a–z and 0–9 are
word units; non-ASCII BMP UTF-16 units use Windows `GetStringTypeW(CT_CTYPE1)` (`C1_ALPHA | C1_DIGIT`), which
preserves Latin, Greek, Cyrillic, Arabic, and CJK letters while excluding whitespace (`U+3000`), punctuation (including
CJK punctuation), controls, and symbols. Supplementary surrogate pairs (such as emoji) separate runs and are not
counted as words. Consecutive word units count once; any other unit separates runs. Reading time uses 200 words per
minute rounded up with a minimum of 1 minute when at least one word exists.

Position and current physical-line length come from the source revision's `DocumentInfo` index, using a
logarithmic `DocumentPositionAt` query on caret movement. Do not scan the complete document again for status,
newline kinds or a physical line's character count. Lines and columns count source UTF-16 units, start at one,
and exclude terminators from the line-content length. CRLF is one terminator; the next line starts after its
LF. An interior CRLF offset reports the preceding line's content end. Empty source is line 1/column 1 with zero
content; a final CR, LF or CRLF exposes an empty final line. Newline facts remain revision-bound and distinguish
no terminator, LF, CRLF, lone CR and mixed kinds.

Analysis stages the next revision's complete facts while the previous `DocumentInfo` remains published, then
swaps them without throwing. The application may reuse one retired physical-line index. Its retained spare
capacity is at most `min(16384, max(64, 2 * currentLineCount))` entries; oversized retired buffers are released
at publication. The active index is bounded to `max(64, 2 * currentLineCount)` entries after analysis. Capacity
bounds do not truncate source or lines. Reserve hints are capped by the incoming source length plus one;
documents above the spare limit retain that hint rather than repeatedly growing from zero. Caret-only refreshes
do not consume storage or reanalyze source. Preview, cancellation, commit and undo/redo each publish exact
source-bound facts, with no changes to the editor's source, selection or history.

## Images, diagrams and mathematics

Use the pinned native image API with an explicit absolute document path. Relative paths resolve from the
document directory, never process CWD. Paste uses upstream structured file-reference policy. Decode supported
local PNG/JPEG/BMP/GIF/TIFF off the UI thread; retain alt text on failure. HTTP(S) requests require the explicit
privacy opt-in below. Data URI fetch, UNC access by default, script execution and automatic external link
navigation remain disabled. External asset copying and drag/drop remain separate work. The image worker branches on every
request kind: wiki-target (`![[target]]`) and data requests are declined with `ERROR_NOT_SUPPORTED` before any file
or network access, even when a same-named local file exists. RedTilde resolves no wiki targets. The explicit
external-link activation handler declines wiki destinations, so unresolved wiki links stay inert.

### Clipboard bitmap assets

RedTilde owns the pinned editor's bitmap-paste callback in Compose and Split. The callback copies at most
32 MiB of borrowed CF_DIB/CF_DIBV5 bytes and admits one asynchronous operation through creation, owner
disposition and cleanup. It returns immediately without inserting source. WIC decoding/PNG encoding and all
filesystem work run on an application-owned COM MTA worker. Validated 24/32-bit RGB/bitfield input is bounded
to 8192 pixels per side and 64 MiB of decoded/output bytes; embedded/linked color profiles are refused.

The worker creates a unique PNG beneath the local fixed-drive application data directory's `Assets` folder.
It never replaces an existing file and publishes success only after durable flush and full file-stamp
capture. The source uses an absolute escaped file URI, so an unsaved document can render the asset immediately.
These references depend on this local asset store: moving/exporting a document to another machine does not
copy assets. Accepted assets remain after Undo so Redo, saved documents and crash-recovered Markdown retain
their image references. Automatic unreferenced-asset collection is outside this contract.

The owner inserts the returned URI through the public Markdown image command only while the admitted source
snapshot, selection, document identity/path, view, control lifetime and editing context still match. Read-only,
Source-only, source-draft, prompt, gesture or closing contexts decline. A later source edit retires the request
permanently even if Undo restores its wording. New/Open/Open Folder, document switching and accepted Close
also retire pending insertion. Errors, stale results and busy refusal leave source/selection/history unchanged.
Successful insertion replaces the selection as one undoable edit. A leased result keeps the one-operation
bound across reentrant change notifications and Close.

Unreferenced declined assets retire on a worker only when identity, size, timestamp, link count and content
still match the created file. Changed, linked or reparse entries are preserved. Failed cleanup retains the
complete file and records a diagnostic; it must never delete an unrelated replacement. Shutdown waits
asynchronously for this worker alongside preferences and recovery, without joining storage on the UI thread.

Mermaid uses the exact library pin's bounded flowchart, state, class, sequence, pie, entity-relationship, Gantt,
Timeline and mind-map profiles. Timeline preserves authored order, repeated periods, section
headings, colon-delimited events and continuation lines. An orphan continuation keeps the
complete fence as editable source. Supported grouping, members, multiplicities and native style subsets follow that pin's
`docs/rich-text.md`; do not freeze an older family list into app behavior or examples. The deterministic native
graph/timeline router need not match Mermaid coordinates. Advanced constructs outside each documented grammar,
arbitrary CSS and interaction directives remain exact fenced source. Each supported family must remain a native
diagram in Compose, with exact source/history through Source, Split and F2. Source fallback is local to an
unsupported object; a supported styled label must not force unrelated Markdown into Source presentation.

The editor fits admitted diagrams proportionately to the Compose column, including Compose in Split.
Hover a visible diagram to reveal a quiet corner trigger button; click that trigger or press Ctrl+Shift+D at
the diagram caret to expand the full icon toolbar with localized tooltips
and accessible names. The first inline zoom reuses the fitted drawing's original placement. Toolbar
zoom anchors at the center of the visible diagram, and wheel zoom anchors at the pointer. Entering and exiting
diagram full screen preserves the editor reading position (including Compose and Source offsets in Split). The recorded
scene uses the same opaque card surface as the document, including the backing under edge labels.
Preserve the reading position on a diagram toolbar round trip even if the caret is off screen.
Floating Bold, Italic and Code apply a single edit and restore the existing pane offsets. Drag can
pan each overflowing axis to either edge without scrolling the document. Fit shows the complete diagram
inside the current view. Full screen uses its own fitted camera and restores the inline camera on exit.
Escape or Close dismisses the viewer and restores editor focus. Hover can reopen the toolbar when the pointer moves
in screen coordinates. The Copy diagram dropdown offers Mermaid text, SVG and PNG. Mermaid text
uses the fenced block's content lines with Windows clipboard line endings. SVG and PNG replay DxUi's
complete intrinsic diagram drawing with transparent space around its ink. Copy binds the current source
revision and rejects a stale menu choice. Viewing and copying preserve source, selection and undo history.

The adopted sequence extension adds actor figures and plain aliases; chronological left/right/over notes;
bare `autonumber` counting messages from one, excluding notes; and solid/dotted messages without arrowheads.
Derived numbers do not enter the Markdown source. Notes retain their text and order in accessibility, and
F2 edits use ordinary source undo/redo. Directionless flowchart headers default to top-to-bottom placement.
Flowcharts and wide state diagrams use the pinned library's layout choice, which prefers fewer crossings and a narrower
drawing, with centered wrapped labels. RedTilde does not position nodes or connections itself.
Custom number arguments, activations, control fragments and creation/destruction remain whole-fence fallbacks.
Default diagram connections, arrowheads, lifelines and outlines use effective foreground ink in every theme;
faint decorative Markdown borders do not control meaningful diagram structure. Authored palettes and explicit
snapshot/export stroke choices retain the library's separate contract.

Mathematics uses native source-backed objects throughout the document and in the read-only inspector. RichMarkdown
recognizes inline `$...$` / `\(...\)`. Display math is a source-owned block whose `$$` or `\[` / `\]` delimiters
stand on their own logical lines. A complete logical line `$$x$$` and closed `math` or `latex` fences
also render as display formulas. Double-dollar prose and a single-line `\[x\]` stay literal. Insert Equation
writes own-line delimiters.
Code, escaped delimiters and CommonMark/GFM profiles retain literal interpretation. Single-dollar notation has
nonspace content edges and cannot close immediately before a digit. Explicit slash delimiters allow whitespace
around the formula and use their own closing-delimiter rules, independent of dollar-currency heuristics. `\text{...}`
preserves internal spaces as upright text. Typed atom classes, display/text/script styles and explicit operator
limits survive parsing into native layout. A formula reserves its full native height, shares an inline baseline and
exposes its TeX notation through semantic accessibility. View changes do not edit it.

The library parser handles fractions, indexed roots, simultaneous scripts, Greek/operators, named functions,
text and alphabets, accents, scalable paired delimiters, matrices, cases and aligned/gathered rows. The pinned
limits are 16,384 source units, 4,096 nodes, group depth 64 and 64 rows/columns/1,024 cells per equation; total
mathematical records are 32,768 and combined native objects 128. Each preparation event shapes at most one mathematical leaf. Paint
uses cached glyphs/lines and inherits theme/selection brushes. No web runtime, external TeX, packages or network fonts.

F2 on a math object shows its exact source envelope, delimiters included, in place through DxUi's native source
region, like code and diagram blocks. Typing edits the authoritative source directly; each edit is ordinary undoable
history. F2, Esc or Ctrl+Enter returns to the rendered formula and keeps the edits. A display block ends at its
closing delimiter, excluding that line's terminator; a caret at the start of the following line is outside the
equation for F2 and the inspector. If the native region refuses (IME composition or a stale or pending
publication), F2 falls back to the guarded local draft of the same envelope: Apply is one source transaction and
Cancel preserves source/history. Unsupported/malformed/oversized notation remains exact literal source with a
diagnostic. Full LaTeX/MathML and arbitrary Mermaid conformance remain separate compatibility goals.

Native fallback MUST retain the adopted SDK's exact source owner and typed reason. Math/diagram geometry
or storage limits remain capacity diagnostics; unsupported notation or native targets retain their unsupported
diagnostic. Accessibility HelpText MUST describe that same cause. The application MUST NOT replace either
reason with a generic refusal or infer it from display wording. Neighboring supported content, source,
selection and history remain intact under an expected element refusal.

Inspector selection changes use only the shared immutable Markdown syntax for the current source revision.
While analysis is pending or unavailable, clear the inspector temporarily instead of rescanning the whole source
with a delimiter fallback. Current syntax excludes code/escaped notation and covers both dollar and slash delimiters,
inline formulas and closed display blocks. The preview places its `\[` and `\]` delimiters on their own lines.
While a math source region is open, the inspector previews the TeX currently between that region's delimiters,
reading only the region's range, and the current block reads Equation; it clears when the delimiters are incomplete.

Aligned equations share right/left operand edges at each ampersand pair; cases align both columns left and
ordinary matrices center each column. Oversized notation conservatively keeps the remaining inline physical
line (display: logical leaf) literal with a diagnostic. The inspector clears over-capacity values.

### Remote image policy

Remote image requests are disabled in the shared editor and application preferences by default. The explicit
Settings privacy toggle, “Always allow remote images”, grants future documents access. Otherwise the document
shows a nonmodal permission bar for network image sources. “Allow here” grants only the active workspace
document; “Block here” retires its remote requests and pixels. Switching retained workspace documents restores
each grant independently. A new/replacement document and crash/session restoration start without a document
grant. These grants are not serialized into preferences or recovery. Global preference changes do not create
document grants. Permission, revocation and “Reload images” preserve source, selection, saved state and undo history.
Loading an image never opens a link.
Explicit confirmed link dispatch is independent of remote-image permission. DxUi resolves and
cancels immutable requests and decodes bounded encoded images. RedTilde's existing single image worker owns the
transport and applies the same 32-job/64-MiB completion budget as local images. Opt-off immediately retires remote
requests/pixels, preserves local identities and prevents stale completion publication.

The EXE delay-loads `WINHTTP.dll` and `WS2_32.dll`; ordinary startup must not resolve these
imports on behalf of unused image support. The image worker resolves both network DLLs' imports after pure URI,
limit and pre-cancellation admission and before its first transport/address-parser call. Only the delay loader's missing-module
and missing-procedure structured exceptions become failing HRESULTs, preserving its captured Win32 error when
available; all other structured exceptions continue search. The Windows 11 system-API dependency remains
required. Imports remain loaded until process exit so late asynchronous handle callbacks cannot outlive their
code; disabling remote images cancels requests without unloading the client. OS library loading cannot be
preempted by the request abort event. The transfer deadline starts before resolution, and cancellation/deadline
are checked again before entering transport. This does not promise a hard bound on the OS loader itself.

`Common/RemoteImage.*` performs anonymous direct GET with no proxy discovery, cookies, redirects, authentication,
referrer or client certificate. Networks requiring a proxy receive the ordinary visible load failure; there is no
PAC, automatic proxy discovery, credential prompt or silent transport fallback. This is the explicit direct-only
Q19 policy. Standard TLS 1.2/1.3 validation is retained. Require status 200, identity encoding, at most 32-KiB headers,
16-MiB encoded bytes and an 8-second whole-transfer deadline; decoded limits remain 4,096 per
dimension and 4,194,304 pixels. Failures retain alt text. Request cancellation is checked within 50 ms during active I/O and
owner-close signals an event; the UI never waits for or closes a network transfer. WinHTTP callbacks retain the
fixed transfer buffer through the documented final
[HANDLE_CLOSING notification](https://learn.microsoft.com/en-us/windows/win32/api/winhttp/nc-winhttp-winhttp_status_callback).
Before transport, resolve through the DNS namespace with the same transfer deadline and abort/cancellation
signals. The asynchronous lookup owns its input, OVERLAPPED, result memory, Winsock lifetime and process-work
lease through completion, including after cancellation; the UI and retiring worker never wait for that callback.
Inspect at most 64 results and select an admitted numeric endpoint, preferring IPv4 when available. Pin that
endpoint using `WINHTTP_OPTION_RESOLUTION_HOSTNAME` before sending, while retaining the original URL host for
HTTP authority and normal TLS name validation. No second hostname lookup or unvalidated address fallback is allowed.
This uses the documented [DNS endpoint option](https://learn.microsoft.com/en-us/windows/win32/winhttp/option-flags)
and [asynchronous lookup lifetime](https://learn.microsoft.com/en-us/windows/win32/api/ws2tcpip/nf-ws2tcpip-getaddrinfoexw).

Default policy refuses single-label names, loopback, private, link-local, shared-address and non-public numeric
destinations, including IPv4-mapped IPv6. Public global-unicast IPv6 is admitted; transition/documentation
prefixes are declined. The separate “Allow images from local networks” preference defaults off and authorizes
local unicast only after image consent. Unspecified, multicast, invalid and reserved IPv4 destinations remain
refused. Disabling that preference aborts the active request, retires old request identities and retries only
under the new policy. A lookup/connection failure preserves alt/source; the permission bar explains privacy,
size, timeout or generic load failures. Explicit reload uses the SDK's bounded reload path, preserving editing state.
The File menu also exposes Reload images for local-only documents. Local read/decode/watch refusals expose the
same nonmodal failure explanation and reload action without granting remote access. Same-share network-file
admission and the guarded image reader are specified in [file safety](../Core/Core_FileSafety.md).
Automatic local refresh watches at most 32 image paths in eight directories through native change notifications,
without recursive scanning or an idle timer. Coalesce writes for at most 250 ms; overflow reloads the existing
bounded image set. A refresh after arming closes the initial read/watch gap. UI work retains the same source,
history and saved baseline; newer document/image bindings reject stale notifications. A successfully completed
decode request's cancellation flag retires the decode job, not the canonical file watch. Keep that watch across
ordinary prose edits and image reloads; retire it when its references disappear, change destination or change
document base. Repeated reloads of one file never consume additional watch slots. Optional watch
capacity/failure preserves manual Reload. These directed native cases do not qualify real remote/cloud providers.
Adding or changing only a non-file image reference does not retire or rearm unchanged local-file watches.
It must not trigger an extra HTTP reload. Tests distinguish current semantic image elements from admitted image
resource bindings: a permission-blocked image appears in the former and not the latter.
Tests use only an owned loopback server, proving default zero requests, explicit opt-in, exact pixels, refusal,
cancellation and off/teardown behavior without contacting live internet services.

Source view and the read-only Split mirror use the host's monospace family at 13.5/1.75, scaled with text size.
Canonical DxUi source ink prepares syntax ranges cooperatively; delimiters are subdued, heading/list markers
and URL destinations use the theme accent. It never removes syntax, changes ACP mapping or edits source/history;
high contrast retains ordinary system text. Rich document headings retain their 34/23 scale independently.

## Spell checking and custom dictionaries

Spell checking follows **Option E (Pluggable `ISpellProvider` Hybrid)** behind `Common/SpellProvider.h`, separating
Windows spell-checking COM access from prose masking, custom dictionary storage, and UI state
([WIP plan](../Plans/WIP/DictionaryAndSpellChecking_2026-11-21.md)):

- **Read-only OS provider & deterministic test double**: `Common/WinSpellProvider` implements `ISpellProvider` over
  `<spellcheck.h>` (`ISpellCheckerFactory` / `ISpellChecker`) strictly read-only on `SpellService`'s lazy STA worker
  (caching `installedLanguagesEnumerated`, polling `shouldAbort()`, and yielding to urgent suggestion/enumeration work)
  with an 8-entry LRU checker cache (`ResetComObjects()` before `CoUninitialize()`), never calling `ISpellChecker::Add`,
  `Ignore`, `Remove`, or `IUserDictionariesRegistrar` and never mutating `%APPDATA%\Microsoft\Spelling`. Headless
  tests and captures under `ENABLE_TESTS` may inject `FakeSpellProvider` (with zero `catch (...)`).
- **Request identity and asynchronous language discovery**. Reuse an equivalent queued, executing, or applied result
  before extracting prose. The key includes the workspace, immutable source, semantic identity, dictionary generation
  and language configuration. A later key supersedes earlier work and only the current result can update issues.
  The language picker opens with available choices while the STA worker enumerates installed dictionaries, then
  receives the worker's result. Shutdown signals cancellation and detaches the notification window with no thread join
  in the application or service destructor. Ordinary Close waits by message for the worker to release its COM apartment.
- **Zero silent English fallback**: Languages resolve from session override -> optional front-matter `lang:` /
  `language:` hint -> `spelling.languages` (default `["auto"]`, `1..3` normalized BCP-47 tags). Checking validates
  `languages[0]` first and filters errors through `languages[1..N-1]`. When configured languages report
  `NoDictionary`, `DictionaryUnreadable`, or `Unavailable`, RedTilde emits zero squiggles and reports truthful status
  (`(<lang> — no dictionary)` / `(<lang> — dictionary unreadable)` / `(unavailable)`) without falling back to `en-US`.
- **Offset-preserving prose masking & script-aware filters**: `Common/ProseExtractor` avoids flattening `Snapshot().Text()`
  on unrelated checks where unnecessary, passes `ignoreInternetAndPaths` to both `ExtractSemanticProse` and
  `ExtractSourceProse` (gating URL/e-mail/path masking), and masks excluded spans (inline/fenced
  code, inline/display LaTeX math, Mermaid diagrams, HTML blocks, metadata envelopes, generated/object display spans,
  link destinations while retaining prose link labels, plus autolinks, bare URLs, e-mail addresses, and Windows/UNC paths
  when enabled) using identical-length `\uFFFC` sentinels so offsets align cleanly while preserving contractions (`don't`)
  and elisions (`l'arbre`, `aujourd'hui`, `peut-être`) across `<= 4,096`-unit chunks. `IsScriptAwareAllUppercase` batches
  `GetStringTypeW` checks, skips acronyms only when cased uppercase letters exist (`C1_UPPER` present, `C1_LOWER` absent),
  and never skips caseless scripts (e.g., Hebrew, Arabic, CJK); digit-containing tokens follow `spelling.ignoreWordsWithDigits`.
  In Source and the source pane of Split, omit only parsed inline formatting delimiters from provider text.
  Keep each source run's UTF-16 offset so `**re**commnd` is checked as one word. Underline only the two
  letter ranges and preserve the markers across correction and undo. Code, math and link destinations remain
  hard boundaries. Segment headings, paragraphs and table cells before URL detection and provider
  checking. Split collapsed line breaks between letters, retaining ordinary whitespace at soft wraps
  so the provider can still detect repeated words in the same paragraph. Keep the UTF-16 source
  origin of each segment. Compose uses its semantic projection. The theme error wave is continuous across touching
  runs and uses the system text color in high contrast.
- **Portable custom dictionaries (`CUSTOM.DIC` interop)**: `Common/CustomDictionary` manages `%LOCALAPPDATA%\RedTilde\custom-dictionary.txt`
  (or `--data-dir` / user-chosen `customDictionaryPath`). It uses `4 MiB` Win32 UTF-8/UTF-16 codecs (`MultiByteToWideChar` /
  `WideCharToMultiByte` validating strict UTF-8 before BOM-less UTF-16LE and retrying `NormalizeString` on buffer growth)
  and `Common/PathSecurity.h` ancestor-and-self surrogate-reparse checks, treats `ERROR_PATH_NOT_FOUND` on cold startup
  like a missing dictionary, stages `Load()` transactionally (`&_stamp`), preserves original encoding (`UTF-8`, `UTF-8 BOM`,
  `UTF-16LE BOM`, `UTF-16BE BOM`, BOM-less `UTF-16LE`), EOLs, comments/directives (`#`, `;`, `//`), and entry casing verbatim,
  refuses legacy ANSI/Windows-1252 (`ERROR_NO_UNICODE_TRANSLATION`) and symlinks/reparse points fail-closed without overwriting,
  enforces `4 MiB` / `100,000` words / `64` scalar chars caps, and persists via atomic same-directory replacement (retaining
  session-added words in memory if disk persistence fails). When the loaded file changed outside RedTilde, the next save
  merges every unsaved addition and removal into the current file. When that file was deleted, the save writes the whole
  in-memory list again. `IsAcceptedNormalized` uses transparent lookup over keys
  normalized via `NormalizeString(NormalizationC, ...)` + `LCMapStringEx(LOCALE_NAME_INVARIANT, LCMAP_LOWERCASE, ...)`.
  `Ignore Once` tracks `(workspaceKey, occurrenceKey, key)` across source anchors and workspace cleanup, `Ignore All` stays
  in session memory only, and only `Add to Dictionary` writes to disk. `SuggestionCache` retains NFC original-cased keys.
- **Viewport projection, suppression & guarded edits**: Completed async checks validated by `SpellRequestKey` populate
  `SpellIssueTable` (`<= 4,096` raw issues). Only issues overlapping the visible source window (`+/- 2,048` units, checked
  visible-viewport-first) are projected via `TrySetDecorations` (up to 256 `Squiggle` / `Error` /
  `SpellingError` items per pane, with backoff on `E_BOUNDS`). Both Split panes project one spelling result
  from the active editor for the same source revision. Each scroll callback projects only the pane whose
  viewport moved. When linked scrolling also moves the follower, its callback projects that viewport once.
  Scrolling reuses the settled provider result. Print and preview omit squiggles. Active typing suppresses
  squiggles on the word touching the caret until caret exit or the `300 ms` debounce
  expires (killing `SpellDebounceTimerId` cleanly); `immediatePending`, IME composition, Split switches, file opens, and
  open `F2` block drafts reschedule safely, suspend updates, and refuse mutations. Left-clicking once inside a flagged word
  (early-outing when clean, collapsed caret, no drag or modifier keys, avoiding redundant `TryGetTextInputRangeRects`) or
  opening the editor context menu (`Right-click` / `Shift+F10`) surfaces up to 5 suggestions (supporting `CORRECTIVE_ACTION_NONE`,
  `CORRECTIVE_ACTION_REPLACE` with span validation, and `CORRECTIVE_ACTION_DELETE`), **Ignore Once**, **Ignore All**, and
  **Add to Dictionary**, while Settings Proofing and the cached status-bar `IDWriteTextLayout` `DxUi::ComboBox` selectors
  avoid double combo refresh. Mid-word formatting (`**re**commnd`) splits into boundary-validated disjoint fragments committed
  as one undoable `ApplySourceEdits` step after revalidating `(workspaceKey, sourceSnapshot, revision, selection, lifetime)`.
  External locale tags, paths, GitHub strings, and provider error strings pass through `SanitizeUiText` / `SanitizeSpellUiText`
  (stripping controls, bidi overrides/isolates, zero-width chars including `U+061C`, `U+180E`, `U+2060..U+2069`, and `U+E0000..U+E007F`).
- **Proofing review**: `F7` opens or closes the non-modal right pane. Show the selected issue in its sentence with up to
  eight suggestions. Previous and Next reveal the target in the editable view. Change uses the context menu's
  source-edit path, including preserving inline formatting and one-step undo. Ignore Once, Ignore All and Add to
  Dictionary use the same acceptance rules as the context menu. Check again reruns the current document. Suggestion
  delivery and edits belong to the exact active editor, workspace, source revision, language and dictionary generation.
  Stale results are retired, and IME composition suspends review actions.
- **Read-through GitHub documents (`DocumentOriginInfo::Kind::GitHub`)**: Opening a `.md` or `.markdown` file from a
  connected GitHub repository loads its decoded UTF-8 Markdown into an ordinary editable workspace document carrying its
  `owner`/`repo`/`branch`/`relativePath` metadata while clearing any local path so **Save** (`Ctrl+S`) opens **Save As…**
  for a local destination and never writes back to GitHub. Markdown opened from a pull request uses the same workspace
  behavior and retains the exact blob identity from its changed-file row.
