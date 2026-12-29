# RedTilde design system

## Product direction

Write naturally. Keep the precision of Markdown. Use Word's familiar text actions without a permanently expanded
ribbon, pagination controls or modal formatting workflow. A quiet writing surface, one compact formatting row,
contextual selection tools and an optional outline leave the document dominant.

The app-owned Win32 non-client frame presents one merged document bar for brand, file identity, dirty state, view
selection, File menu, Save and caption controls. The native title text remains the current filename and dirty marker
for taskbar and Alt+Tab identity. The app owns non-client hit testing, caption actions, drag regions, DPI behavior
and caption-button UI Automation; DxUi's host owns only the client area and must not paint over or compete with the
app frame. Repeated edits with the same displayed identity skip redundant native title writes; save-state feedback,
Unicode, undo and document replacement stay exact.
Close during Save hides the existing window until the admitted write settles. A failed save restores its
placement without activation and shows the storage error in the existing status area; source and recovery
remain available. Ignore duplicate Close and queued commands while waiting. If later edits are still dirty
after success, restore the window and use the ordinary unsaved-changes question. Close abandons a pending Open
before applying that same question to any new edits. The [file-safety contract](../Core/Core_FileSafety.md)
owns storage, continuation and recovery semantics.
An ordinary file conflict uses one accessible native task dialog offering **Reload from disk**, **Save as...**,
**Overwrite** and **Cancel**, with Cancel as the default and escape/close choice. Its explanation names the
consequence of each action. Cancelling it never opens a second generic error box. A stale choice, failed Reload
or invalid/oversized file keeps the current document and uses the localized existing status area. Hidden harness
tests supply choices without opening a desktop dialog or acquiring focus; they do not claim native dialog pixels.
The application manifest declares Common Controls v6 for the task-dialog import; every native catalog/startup
run must reach the application dispatcher, including test-enabled and production builds.

File → Print… and Ctrl+P open an owned Print preview (`RedTilde.PrintPreview`, carrying the `IDI_REDTILDE` window
icon). Show the formatted sheet, its editable page number
and the total page count. The left arrow selects the previous page and the right arrow selects the next page.
Disable each arrow at its boundary. Enter commits a typed page number. Place the printer dropdown, page
selection, status, Close and Print controls beside the sheet. Give the preview the remaining width and height.
With Fit page, the mouse wheel and Page Up or Page Down move between sheets. With Fit width they scroll
the sheet first and continue to the adjacent page at its edge. A notch accepted by the sheet stays consumed
even before an animated offset changes. Only declined deltas at a visible edge accumulate toward a page turn.
Expose keyboard navigation and accessible names through the native controls. Use the app theme for the
preview controls and the paper's print colors for the sheet. Close or Escape posts `Action::Close` through `pendingAction_`—overriding any pending `Action::Print` without queuing a duplicate submission—and returns focus to the invoking control if it survives. The hidden `--scenario print-preview` harness scenario (available in test-enabled builds) renders the preview window with synthetic printer destinations and a Letter Portrait sheet, while live Windows PDF and virtual/IPP queue qualification is recorded separately in [Gate 3 print driver evidence](../../Measurements/PrintDriverQualification_2026-11-22/README.md).

The Pages to print field is part of the preview settings. Blank means all pages. Accept one page,
inclusive ranges and comma-separated combinations, bounded by the displayed page count. Current page fills the
field with the displayed page number. Invalid input leaves the entered text available for correction and prevents
submission.

The Printer dropdown lists local queues and installed connections, including virtual print drivers. Populate and
enable the Printer dropdown as soon as queues are enumerated, keeping it interactive while checking a printer's
configuration so users can switch queues immediately without waiting on a slow or offline driver. The sidebar
exposes driver-supported paper size, orientation, print sides, copies and collation, scrolling independently of
the preview. Selecting a queue or paper setting requests fresh paper geometry on an isolated helper query so
a slow driver query never stalls queue switches or preview dismissal; if a query exceeds its bounded wait, present
a browsable Letter fallback with Print disabled and promote the preview if the configuration completes later. When
preview preparation or printer configuration takes longer than 800 ms, present a centered waiting indicator over
the preview canvas while leaving the sidebar Printer dropdown and Close action accessible. Animate smoothly when
motion is enabled, show a crisp static indicator under reduced motion (after a short entrance fade in the `Reduce` form) or high contrast, and hide immediately once
a sheet presents, another queue is selected, or preview closes. The indicator owns its animation request and
retires it when reduced motion takes effect (once any entrance fade lands) or the indicator hides. Show
the updated pages before enabling Print. Preserve entered page ranges and prompt for correction when a range
exceeds the new page count. When no destination can be prepared, show a browsable Letter fallback and disable
Print. For a rejected setting on the same queue, restore its previous accepted values and show the driver error.

Print in the preview confirms and submits the reviewed pages to the selected queue. For a file port or
Print to file, open the owned Windows Save dialog to collect a filename. Close or Escape before submitting
cancels the preview. Cancelling the filename ends the job and returns to the document. Show setup and range
correction beside the sheet. Report submission failure in an owned error dialog with the failed step, known
destination and Windows error details. Paper submission means Windows accepted the spool job.

Cold header layout reserves bounded identity space without initializing host typography. Once the host prepares
typography, measure the filename canonically and reuse it until text, available width, typography revision or DPI changes.

Brand: a flowing red tilde, with a restrained scarlet accent. App name is RedTilde. Short product line:
**Words, beautifully in flow.** The icon must read at 16/24/32 pixels as well as 256; preserve alpha.
The application extracts and retains bounded premultiplied BGRA pixels from its own 32-bit alpha icon resource
across device replacement; ordinary branding does not instantiate WIC. Native extraction must match the independent
WIC reference byte for byte, including transparent and partially transparent pixels, at native
16/24/32/48/64/128/256 sizes, scaled 20/40/96 sizes and Windows' default class-icon dimensions.
It prepares the device-dependent Direct2D bitmap through DxUi visual-content preparation. Paint only draws a bitmap
stamped for the host's current resource generation; resource queries and bitmap creation stay out of paint.

The native host opts into DxUi's bounded initial root-child submission policy after swap-chain creation or resize.
Only the first successfully completed D2D draw uses intermediate submissions, including when the hidden harness
reports occluded presentation. Warm frames keep the ordinary final submission. Flush/EndDraw failures retain retry
and device-loss recovery; source, draw order, overlays, focus and accessibility stay identical. Qualification includes
initial/reset completed work and retained memory alongside the fixed warm edit/frame comparison.

## Layout

The Compose style gallery uses the invoking control's bounds and displays Paragraph and Heading 1–6 at
distinct preview sizes. It exposes the current style or a mixed selection and keeps unavailable choices
disabled. The disabled choices expose the localized explanation as accessible help
and in the gallery title. Main and floating toolbar, overflow and context menu
invocations use the same gallery. Open inward from a screen edge and above a low
anchor when the space below is insufficient. Recalculate placement on layout changes.
The table picker shows a highlighted rectangle and its actual dimensions, including the header.
Arrow keys move through both controls. Enter or Space applies the choice and Escape returns focus to the editor.
Keep the panels in the client area. Selecting a row, column or table precedes structural edits
in the contextual toolbar. Retain the full action names for accessibility and tooltips when the
buttons use compact captions. The last button opens Table options with insertion,
move, alignment and deletion groups. Its icon retains the full tooltip and accessible
name. Wrap the toolbar on narrow canvases. Closing a heading or link
tool must preserve the reading position in both panes, including after applying a change or
immediately undoing it.

The owner's image-2 Compose proposal is the visual target for the 2026-10-23 fidelity correction. The document
identity and compact dirty indicator share one baseline, with no header or bottom-left `"Saved"` chip. View commands use underlined tabs; toolbar and caption
commands use subtle chrome, with persistent selection fill for checked toolbar commands. Only Save is a filled
primary action. Find has a leading search glyph and a separate keyboard hint. The Files pane has its own section
label, pin/minimize action, root label, filter and aligned file/folder icons. Both navigation trees expose the pane ground
without an outer input frame. Block tools follow a short outline immediately; a long outline scrolls within the
space left for the inspector. A full-width command row omits overflow when every command fits.

The document's outer focus rectangle is decorative and omitted in ordinary themes. The editor retains its real
caret, selection, text services and keyboard routing; high contrast forces the shared focus indicator. In ordinary
light/dark themes links underline on hover or caret, with persistent underlines in high contrast.

Document task markers share the current theme accent and use foreground ink in high contrast. The Writing drawer
offers **Strike through completed tasks**, disabled by default, with a real toggle state and explanatory help.
It applies immediately to Compose and Split. Code chips keep three-DIP text insets; table cells keep ten-DIP side
insets when space permits. Diagram labels determine the spacing between adjacent boxes along their direction.

The `reference-dark` harness scene uses the visible weekly-report source from image 2 with invented continuation,
the same twenty-file tree, seven headings and current section. Its canonical comparison is 1440x900 pixels at
96 DPI; additional 144/192-DPI captures keep the same DIP viewport. Source, pane state, requested/actual dimensions,
theme and SDK identity must accompany actual captures. Document counts always reflect the real fixture; the
proposal's illustrative word/character totals and unseen source are not fabricated.

Native document typography uses independent heading minima and a 10-DIP container indent; paragraph minima
are 18 DIP and list-item gaps 10 DIP. Real source blank lines remain navigable and contribute their actual height.
The reference fixture uses compact Markdown after headings rather than removing source sites. The inspector
shows the enclosing list's actual item count for list content, with the source-line diagnostic retained internally;
the visible and accessible label identifies bulleted versus numbered lists. File counts are quiet badges on
collapsed folders; the current edited file uses a dot with the textual Edited accessibility description. The
six-DIP splitter hit region remains usable while the idle presentation is a thin seam at the pane boundary.

The 56-DIP document bar groups brand, file identity/dirty state, global view selector, File menu, primary Save and
caption controls. A 48-DIP command row groups Files, text structure, inline emphasis, lists, insertion and contextual
commands; 20-DIP group dividers make these command families legible. Both the left Files toggle (`_filesToggle`,
`Ctrl+Shift+E`) and the right Outline/panel toggle (`_panelToggle`, `Ctrl+Shift+L` via `IDS_TIP_PANEL`) use
`SubtleToggleButton` (`DxUi::ButtonVariant::IconOnly` with `DxUi::ButtonAppearance::Subtle`) so both paint identical
hover, pressed, and active selection fills (including subtle hover/pressed pill feedback when already toggled on);
`_panelToggle` must never use `ButtonVariant::Disclosure`. The canvas starts below it with
generous gutters and a configurable reading measure, defaulting to 760 DIP (480–1040 DIP). Source and Split use the
available width. A 240-DIP right panel holds the hierarchical outline, active-block actions and the equation inspector.
Panel section labels use 11-DIP semibold uppercase text with 0.08em tracking. Per
[Side panes and bidirectional split editing](../Plans/Done/SidePanesAndSplitEditing_2026-11-22.md), outside Focus mode both **Files** and **Outline** remain accessible at all times as either a docked pane or a `28`-DIP compact edge rail (`CollapsedPaneRail`, collapsing automatically in `Auto` when remaining width cannot accommodate the reading measure plus a docked panel—Right collapsing before Left with a `24`-DIP hysteresis band and Right collapsing whenever `Auto` Left is collapsed or Split view is active—or explicitly when unpinned). On the compact right rail, heading dots are vertically centered inside the rail band when all dots fit without overflow. Each panel animates (`200 ms`, `EasingCurve::FastDecelerate`; under reduced motion a `140 ms` fade in place or a `0 ms` snap, per
[the motion rule](#motion)) between `28`-DIP rail and flush edge-attached drawer (`Surface::Kind::DrawerLeft` / `DrawerRight`, `0`-DIP square corners flush with the window border, command bar, and status bar, crisp inner edge divider, and directional canvas-side shadow bounded vertically to `[top, bottom]`) rather than rounded inset floating cards (`Surface::Kind::Floating`). Hover-reveal (`180 ms` dwell) or left-clicking any free zone on the compact rail (outside dots, dot gaps, the inner `4`-DIP scrollbar-adjacent strip, or the top pin button, and suppressed while Settings, modals, menus, or block drafts are active) slides the overlay open without canvas reflow (`200 ms` `PointToPoint`), holds open while keyboard focus or pointer remains inside the drawer or rail, reverses smoothly back open if the pointer re-enters mid-collapse, and dismisses after `300 ms` leave grace on mouse leave, `Esc`, outside clicks, or invoking a file/heading inside an unpinned overlay. Both **Files** and **Outline** headers (and their compact rail top buttons) expose a single `28×28` **Pin/Unpin** action (`_pinFiles`, `_pinOutline`; `\xE718` / `\xE840`, with no separate Close button): clicking it **Pins** the pane open beside the canvas whenever minimum usable canvas width remains (`320` DIP Compose/Source, `440` DIP Split, yielding to `_lastPinnedSide` only when both pinned panes cannot simultaneously fit) or **Unpins** (minimizes) it back to the compact `28`-DIP edge rail, while summary dots show tooltips (Right: hierarchical H1/H2/H3 heading dots with active halo, Find match rings, and click-to-jump; Left: modified/edited file dots with basename disambiguation tooltips and click-to-switch; hovering a dot shows its tooltip
without triggering the edge drawer). In Split view, a slim `30`-DIP pane header strip marks the active editable
pane (`Editing` chip + `2`-DIP top `theme.accent` hairline) versus the passive read-only mirror (`Read-only` chip), and
anchors a centered `28×24`-DIP Subtle Linked-Scroll toggle (`Ctrl+Shift+Y`, UIA `TogglePattern`, default on) over the
Split divider seam. Status shows words, characters, reading time, selection, line/column, encoding, language, and line endings with no bottom-left `"Saved"` status text on save, open, or reload; the document bar and OS window title carry save state. At 800x560 DIP, commands that do not fit move into overflow instead of wrapping or
clipping. Focus mode hides optional chrome (including collapsed rails and hover zones). No overlapping or off-screen
commands at 100/150/200% DPI.

Compose/Source/Split are visible, mutually exclusive underlined view commands with accessible names, mutually
exclusive toggle state exposed to UI Automation, and Ctrl+1/2/3. They are command buttons, not a RadioGroup; the
application enforces exclusivity. Use canonical DxUi Button toggle semantics; add shared support upstream and
consume its public API rather than copying control code into RedTilde. Theme and
preference choices are in a drawer rather than a second native settings app. Commands show labels/tooltips and
shortcut hints (File menu also exposes **Close document** `Ctrl+W`). All five overlay surfaces
(`OverlayKind::FloatingSelectionTools`, `FindBar`, `SettingsDrawer`, `BlockDraftModal`, and `RecoveryModal`) are
mutually exclusive under `SetActiveOverlay(OverlayKind)`, so opening Find or Settings cleanly dismisses the Recovery
surface without overlapping overlays while retaining the pending candidate list. Following Word's quiet
contextual pattern, the floating Mini Toolbar appears above visible selected text only after mouse selection
release when `showSelectionToolbar` is enabled (never on keyboard selections, Find, programmatic selection,
collapsed carets, or off-screen selections), remains inside the viewport, auto-hides when the pointer moves
away (>96 DIP outside the toolbar and selection) or when the editor scrolls without reopening on hover back,
and does not follow every pointer movement. Clicking a table cell exposes contextual table actions in the
right-hand inspector and right-click context menu instead of popping up a floating bar.
Escape dismisses; Alt+F10 or the context-menu key provides explicit keyboard access to both text-selection
and table floating tools. Context menus retain the source
selection and support arrows, Tab, Enter and Esc before returning focus.

Hovering a visible diagram reveals a quiet 32×32 corner trigger (`RedTilde.DiagramTrigger`); clicking it or
pressing `Ctrl+Shift+D` expands the diagram toolbar with compact, themed icon buttons for zoom, fit, full screen
and close. A divider
separates the view controls from the Copy diagram dropdown. Each icon has a localized tooltip and spoken
name. The themed copy menu is anchored to its button and presents Mermaid text, SVG image and PNG image.
Dismissal returns focus to Copy while the toolbar is open. Inline viewing clips to the diagram's visible
placement and keeps adjacent content in place. The pointer indicates when the diagram can be dragged.
Exiting the viewer returns focus to the editor.

Alt+F10 retains its first-action focus intent while native selection geometry is pending, keyed to the exact
source snapshot, selection and view. Fulfill it after preparation only while those keys still match; Escape,
navigation, a different source/selection or a view change cancels it. A prepared source range with no painted
extent is not pending work. Deferred selection-tool and block-draft geometry reconciliation posts
`PostPreparePlacement` (`ReconcilePostPreparePlacement()`) out of `WM_PAINT` so painting never mutates visibility or
re-layouts overlays. Late syntax publication refreshes derived facts without reopening dismissed tools.

## Tokens and behavior

Use 4/8/12/16/24/32 DIP spacing; 6-DIP button corners, 10-DIP overlay corners. Body chrome uses Segoe UI Variable;
Markdown body uses DxUi typography, source uses its monospace role. Target at least 32-DIP compact buttons and
40-DIP primary actions. Colors derive from one host theme; respect high contrast and visible keyboard focus.
Do not communicate dirty/errors/mode only by color. UIA names identify mode buttons, formatting commands and
the Markdown document. Error messages explain the failed action and leave the source editable.
Hot localized status formatting borrows immutable executable resource text for the duration of formatting;
formatted control text remains owned. Resolve resources for each request rather than caching a thread's language.
Missing resource identifiers remain empty, and translated positional placeholders retain their order and meaning.
The pending crash notice uses `MessageBoxResource` in `Common/Resources.h` for its message and caption.

The application theme adapter supplies these default product roles over the pinned DxUi palette. System mode
chooses Light or Dark from the system setting; high contrast replaces product colors with system colors.
Chrome, panes and page correspond to `windowBackground`, `surfaceBackground` and `cardBackground`.

| Role | Light | Paper | Dark |
| --- | --- | --- | --- |
| Chrome / panes / page | `#F0F1F4` / `#F8F8FA` / `#FFFFFF` | `#EDE6D8` / `#F3EDDF` / `#FFFAEF` | `#17191E` / `#1C1F25` / `#22252B` |
| Text / subdued text | `#141414` / `#666666` | same | `#EBEDF2` / `#B3B5BA` |
| Accent / focus / links | `#C83C46` | `#C83C46` | `#FF7778` |
| Accent hover / pressed | `#B6303C` / `#A12A34` | same | `#FF999A` / `#FFABAC` |
| Primary action fill / text | `#C83C46` / white | same | `#C83C46` / white |
| Active and inactive selection / selected label | `#F2CFD3` / `#A12A34` | same | `#A63B46` / white |

Control borders and dividers retain the pinned DxUi roles; Paper assigns `overlayBackground = surfaceBackground` (`#F3EDDF`)
so floating surfaces match the Paper palette. Current Files/outline rows and pressed toggles use
the selection tint; inactive rows retain its product color and contrast-resolved label. Primary actions retain
their explicit darker red fill in Dark mode so their white label stays readable. Windows High Contrast (`IsHighContrastEnabled()`)
maps full system tokens (`GetSysColor`) across window/surface/card/overlay backgrounds, text/subdued/disabled text,
Highlight/HighlightText for active and inactive selection, Hotlight for links/focus, and ButtonFace/BtnText/WindowFrame
for chrome borders, dividers, and subtle pills. Other Find matches use a subtle neutral fill distinct from the current selection.

The merged title bar uses square native-sized caption buttons: neutral hover/press
for minimize and maximize/restore, red paired with white text for close, and system
colors in high contrast. Their pointer lifecycle preserves the document's keyboard
focus and activates once on release inside the pressed button. Release outside,
capture loss and cancellation clear the press without activation. Native
`HTMAXBUTTON` hit testing and default nonclient hover processing remain available
for Snap Layouts; resize borders and draggable title space retain native behavior.
App-owned caption presses route through canonical DxUi button capture/dispatch and
suppress duplicate native activation. Physical Windows Snap interaction remains a
separate foreground acceptance check.

### Motion

Shared controls take their motion from the pinned DxUi. Hover, focus and press looks of buttons, toggles, text fields
and combo boxes ease on its springs, and host tooltips fade in and out.

The Appearance section of Settings offers **Reduced motion** (`reducedMotion`), off by default, with help text. It
applies to the running window. Motion follows this order (`ResolveMotionPolicy`):

1. Setting on: `reducedMotion` with `reducedMotionForm = MotionMode::Reduce`. Short color and opacity fades stay;
   nothing slides, scrolls smoothly or loops.
2. Setting off, hidden harness: `MotionMode::Remove`. Every change lands at once, so captures depend neither on time
   nor on the machine's Windows setting.
3. Setting off, Windows client-area animations off: the same `Reduce` form as the setting. RedTilde follows a change of
   the Windows setting while it runs.
4. Otherwise motion is full.

RedTilde's own transitions follow the same rule through `MotionFor`. Under `Reduce` a side pane opens and closes where
it rests with a `140 ms` opacity fade, and the print-preview waiting card fades in within `140 ms` and is then still.
Under `Remove`, or under `Reduce` with High Contrast, both change at once. A theme change during a transition lands what
the new theme no longer plays. New application motion must use `MotionFor` and be tested in both reduced forms.

Settings and print-preview scroll content is drawn on whole device pixels; app-owned paint inside it draws in DIPs
into the transform it finds and never derives a scale from the device context.

### Document presentation

Compose uses DxUi's opt-in `MarkdownPresentationStyle::Subtle`: H1/H2 have a subtle
neutral separator, tables fit their content and use horizontal row rules, standalone
display equations and diagrams center within their available measure, and quotes
have a shaded surface with six-DIP inner margins on both horizontal sides. Nested lists, tables and callouts
use the shared inset geometry; narrow containers clamp padding to retain text width. Source view keeps literal source styling. Editing, selection,
history and accessible semantic roles are unchanged. The hidden `markdown-style`
capture scenario reproduces the supplied example with invented content; captures
record actual viewport and DPI. Different screenshot scales do not establish a font-size defect.

Compose, Source, the Split source mirror and the equation inspector enable DxUi's native vertical scrollbar.
The lane stays reserved to avoid width jumps; the theme-resolved track/thumb appear only when content exceeds
the viewport. Page clicks, thumb dragging and wheel scrolling share the control's bounded scroll offset.
The lane remains outside the document measure and never covers text. Theme, DPI, view and scroll changes
preserve the authoritative source, selection and undo history. The hidden `quote-scroll-light` and
`quote-scroll-dark` scenarios use an invented overflowing notebook to show margins and the actual scrollbar.

Native arrow labels match the shaded diagram canvas when text reaches 4.5:1 contrast. Otherwise a minimal
neutral light/dark backing improves readability. Opaque backing masks crossing routes; note/group labels
retain their own surface, and selected/high-contrast content retains its resolved theme pair. Hidden
`diagram-label-light` and `diagram-label-dark` notebook scenarios show the actual shared renderer.

Compose body is 16 DIP with a 1.65 line-height multiplier; H1 is 34/1.2 bold and H2 is 23/1.3 bold. List items
have 10-DIP separation and paragraphs retain a line of bottom space. Shared semantic minima credit real source
blank lines: one separator fills the paragraph margin; additional blank lines keep distinct caret sites. Headings and strong text use document
text ink. Split's rich side uses 15-DIP body. Focus uses 18-DIP body in a 680-DIP measure. Source and its
read-only Split mirror use the host Monospace family at 13.5/1.75. The text-size preference scales document
type, including headings and code. Source markers, subdued delimiters and colored URLs are prepared by DxUi;
the mirror enables the same immutable syntax analysis as the authoritative editor.

Chrome uses 14-DIP labels, 13-DIP tree/secondary labels and 12-DIP status text. Section labels are 11-DIP
semibold with 0.88-DIP total tracking. The selection toolbar's keyboard hint is an 11-DIP label in a bordered
shared CardPanel chip. Use 18-DIP Fluent line glyphs and 36-DIP command buttons (32-DIP compact minimum),
with 40-DIP primary actions. The brand is 28 DIP in the document bar; its owned icon source is premultiplied before
D2D upload and retained across device replacement. UTF-8 resource scripts declare code page 65001 explicitly.

In Light, Paper and Dark themes, rich-text links use the theme link color without a persistent underline; underline on
pointer hover or while keyboard focus/caret is within the link. High contrast keeps a persistent underline and
uses the system hyperlink color. Link rendering must retain hit testing, layout metrics,
semantic link exposure and keyboard navigation. The shared rich-text change belongs in canonical DxUi and is
consumed through its reviewed dependency pin; RedTilde must not fork or copy shared control implementation.

The 240-DIP right panel has a shared hierarchical Tree with 42-DIP rows, level indentation, semibold current
section and named UIA current state. Empty headings do not produce blank rows. Current block names its actual
Markdown kind and physical-line character count, or enclosing list kind and item count for list content;
equation controls appear only in current mathematical context.
Its read-only equation preview uses the same shared engine as the document and is labelled explicitly.
When the current-block label or its sidebar is hidden, retain the newest source-localized block facts without
formatting or publishing the label. Publish those facts before the sidebar becomes visible so the first paint and
UI Automation snapshot expose the current selection. The list summary and static current-block title retain their
existing immediate behavior.

Localize and publish the visible Paragraph/Math toolbar caption on initial synchronization and published context
transitions; its accessible command name remains Heading. Pending replacement syntax clears stale math and
temporarily publishes Paragraph, then current ready math restores Math. Repeating unchanged ready facts reuses
the caption while the equation preview still follows the exact current expression.

Derive the current block from the source-current canonical syntax tree's child/sibling links, whose source
order can differ from node-vector order. Descend the containing half-open source ranges; the deepest recognized
category wins, while ordinary paragraph/blank leaves retain their list-item or quote context. Categories include
headings, code, lists/items, tables, quotes, dividers, HTML source, link definitions, metadata, footnote definitions
and active source-edit regions. Mathematical context overrides that category. Pending syntax shows Paragraph
rather than a stale category. At final ACP an unterminated line retains its block; a trailing CR, LF or CRLF exposes
the new empty Paragraph line. Classification must preserve the actual source, ACP selection and undo history.

Publish an outline selection only when the selected or focused heading changes. Surviving rows keep the shared
Tree's reconciliation after model updates, which preserves the viewport rather than scrolling to an unchanged
focus (for example after expanding or collapsing a heading); a real heading change reveals its row. Real heading
changes and focus restoration remain
synchronous, including while the inspector is hidden. Repeated edits within one heading must not repeat the
same selection publication or change source selection/history.

Find/Replace is an overlay at the active editor pane's upper right, with at least 16 DIP left inset. With 660 DIP of
canvas width (measured per active pane in Split view) it uses a 628-DIP wide two-row surface; otherwise its 460-DIP
surface adds a third row for Match case. The first row contains query, current/total count, Previous (Shift+F3),
Next (F3) and Close. Match case sits beside the query in the wide form; the second row contains replacement, Replace
and Replace all. The current match is the exact source selection on the active editable pane. Under the
bidirectional Split contract ([Side panes and bidirectional split editing](../Plans/Done/SidePanesAndSplitEditing_2026-11-22.md)),
Find/Replace targets `ActiveEditor()` exclusively (clearing highlights on the passive mirror and transferring highlights
plus re-anchoring `_findBar` without rebuilding `MatchTable` when switching Split panes). Other source highlights and
nested per-section outline counts are derived from the same cached query/revision/case preference, and disappear from
both panes when Find closes. F3 and Shift+F3 still repeat the retained search without reopening the surface. A single
Replace selects the next match. Find preserves outline collapse choices; collapsed parents still count all nested matches
without exposing hidden descendants.

Enter/Space activation of a formatting button preserves one source transaction after returning editor focus.
The translated activation character must remain owned by that button action; it cannot become a second
editor insertion. The shared DxUi input dispatcher owns this rule for native and embedded consumers.

F2 source editing retains the rendered block's subtle source highlight and places a guarded draft directly
below its native geometry when space permits, clamping the complete panel into the viewport otherwise.
Retry placement after preparation if that geometry is unavailable; a provisional position is not settled
capture evidence. Show exact delimiters in the shared TextField Monospace role with an accent focus stroke,
an Equation source label for mathematical context, Apply (Ctrl+Enter) and Cancel (Escape). Apply is one exact
source transaction; Cancel preserves source revision, selection and undo/redo history. Equations normally do not
use this panel: like code and diagrams, F2 shows their exact source in place in the document while the read-only
inspector keeps rendering the TeX being typed. The panel's Equation source label appears only when that native
region refuses and F2 falls back to the draft.

## Files pane

The Files pane is available, closed by default, and displays up to `16` persistent local workspace folder sections
(automatically disambiguated with parent context when basenames collide) plus up to `8` read-through GitHub sections
(`Open GitHub…`, `Ctrl+Shift+G`). A pull request section is labeled with its repository and PR number and shows changed
Markdown under expandable folders corresponding to its repository-relative paths. Only folders with a changed Markdown
descendant appear, and the Files filter matches the full path of a changed file. When one or more documents in the workspace have unsaved
modifications, the tree also exposes a **Modified documents** group (`WorkspaceGroupId`) keeping those dirty entries in
stable opening order across workspace switches (clean documents remain listed only in the folder hierarchy); clicking a
**Modified documents** row keeps tree selection on that row, clicking a folder row selects that folder row, and collapsing
**Modified documents** falls back to the visible folder row when present. File offers distinct Open File (`Ctrl+O`), Open
Folder (`Ctrl+Shift+O`), Open GitHub (`Ctrl+Shift+G`), and Close document (`Ctrl+W`, passing `activeDocumentOnly = true`
to `ShowSaveConfirmModal`) commands. The folder picker uses the native filesystem folder dialog; accepting it adds the
folder, shows Files, clears its name filter, and focuses the tree without replacing the current document, selection, or
undo history, even when the document is dirty. Local Files rows expose a context menu (**Open**, **Reveal in File Explorer**,
**Reveal in RedSalamander**, **Copy Full Path**, **Copy Relative Path**, **Rename**, **Cut**, **Copy**, **Paste**, and
**Remove from Workspace**) executed safely through `FileOpsService` (refusing surrogate reparse points, reserved DOS
names, self/descendant pastes, and GitHub Paste). GitHub section headers offer **Disconnect Repository** or
**Disconnect Pull Request**. Its first command-row toggle uses
`Ctrl+Shift+E`. The pane width is 280 DIP by default and persists within 200–400 DIP. Opening moves focus into the tree;
Escape or closing returns focus to the authoritative editor with its source selection intact. The folder name is visible;
its full path is a tooltip and UIA help text (with `SanitizeUiText` filtering untrusted path/name/URL text). An empty root
explains Open Folder, Open File, and Open GitHub. The first successfully opened/saved file establishes its parent only when
no root exists. Thereafter Open, Save As and New retain existing roots. Opening a nested file expands its ancestors
without restarting enumeration. A file outside the selected roots clears the previous tree selection while the full root
listing remains available. Minimizing Files to its compact rail stops its worker while collapsed and restarts it when
pinned or overlay-opened while retaining the selected roots; `CollapsedPaneRail` handles `cap == 0` gracefully, renders a
bottom `+N` overflow badge with UIA overflow count, respects High Contrast colors, routes `PinOutline` focus and `VK_DOWN`,
fires `onAnimationStep`/`onCollapseSettled` in every motion form, and labels GitHub rail dots truthfully. Restart
restores roots and pinned visibility; an unavailable folder reports the existing access error and never blocks editing or
silently changes roots.

List `.md` and `.markdown` files. Exclude hidden and system entries. Show a directory only when Markdown exists
below it, directories before files, and natural Explorer-style ordering within each kind. Expand ancestors of the
current file; other directories start collapsed and show their Markdown file count. Reparse points may appear as
entries but are never traversed. A name filter retains matching files and their ancestor directories; Escape
clears the filter before dismissing the pane. The current file uses selection styling and keeps its filename as the
stable TreeItem Name. When edited, its localized state text is exposed through UI Automation ItemStatus. Tree
navigation supports arrows, Left/Right expansion, Home/End and type-ahead;
UI Automation exposes Tree/TreeItem, ExpandCollapse and SelectionItem. A completed single click invokes a file row
on release; the disclosure target continues to expand/collapse only, and keyboard activation remains Enter.
Notification refreshes preserve surviving expansion choices, initialize newly discovered directories collapsed and
retire state for removed directories.

Enumeration runs on a bounded application worker, never on the UI thread. Traverse to depth 8 and visit at most
5,000 total entries. When the visit limit is reached, the footer reports the actual number of Markdown files
returned and that traversal stopped at the 5,000-entry limit; it must not label the entry limit as a file count.
Report every applicable access/watch error and the snapshot's actual entry/depth bounds together; canonically measure
the wrapped footer and reserve its full height, with a 24-DIP minimum for a simple count, even in a 200-DIP pane.
Measure the footer while the Files pane is logically visible, and refresh stale width, text, typography and DPI
keys before arranging a reopened pane. Hidden layout retains its bounded cached geometry without requesting
text resources. Resolve Source and Split's monospace family from the public DxUi typography specification;
layout must not create a graphics device merely to query a font-family name.
Publish only on the UI owner, cancel by request and root identity, and reject stale results. Directory changes
refresh from coalesced change notifications, without a polling timer. Access/offline errors appear in the pane and
do not block editing. Selecting a file follows the ordinary Open flow, including the unsaved-changes prompt and
all file-safety checks.

A saved Files pin stays set when the available width puts Files on its rail. The rail and the drawer's Pin
button offer Unpin while that preference is set. Resizing can dock Files again automatically. Choosing Unpin
while Files is on the rail clears the preference, so a later resize leaves it collapsed. Repeated collapse
requests during the same transition preserve its elapsed time and progress.

## Preferences and focus

When the host handles touch and pen natively, a primary press dismisses outside overlays and a matching
tap can request spelling suggestions. A second contact, pen barrel press, drag, cancellation or hold through
the Windows double-click interval disarms that request. Touch taps also expire at the host's 800 ms hold
threshold. Older hosts use promoted mouse input once.

Settings are a non-modal right edge-attached drawer (`Surface::Kind::DrawerRight`, square flush edges with directional canvas-side shadow) with immediate effect and a pinned top header containing the **Settings** title, muted `"Changes apply right away."` note, top-right `×` close button (`_drawerClose`), and horizontal separator above the scrollable settings body (`Appearance -> Writing -> Proofing -> Markdown syntax -> Privacy -> About & Shortcuts`). Appearance offers System, Light, Dark and Paper as preview tiles. The System tile previews Windows' current light/dark preference independently of the selected appearance; cache that preference at theme changes rather than reading the registry during layout. The hidden Settings capture instead seeds a synthetic System Light preference before layout and rendering, and declares that effective preference and fixture origin in its sidecar. This capture input does not change the normal Windows-derived System preview or write the user's appearance preference. Reading width defaults to 760 DIP and is limited to 480–1040 DIP; text scale defaults to 100% and is limited to 75–200%; dimming inactive blocks is enabled by default.
The Files pane has an open/closed preference (closed by default) and a 200–400-DIP width
(default 280). Focus mode is session-local and is not persisted. Both normal mode and Focus mode display a compact accent dirty dot (`DirtyDot`) immediately to the right of the document filename whenever the document has unsaved edits (and show no header or bottom-left `"Saved"` text when clean), alongside the OS title-bar `• ` prefix and Files-tree dot. Focus mode leaves a 40-DIP strip with dimmed document identity,
dirty dot, an Exit focus action and caption buttons; a bottom pill shows word count and save state. The status
line/column and encoding facts are hidden in Focus mode. Other content
blocks are dimmed when `dimInactiveBlocks` is enabled. Boolean preference rows across Writing, Writing -> Proofing, Markdown syntax, and Privacy use real pill toggle switches (`DxUi::Toggle`) with muted explanations directly beneath items that need clarification (including completed-task strike-through, spell checking, each Markdown syntax extension, always-allow remote images, local-network image access, and image-first paste). Within the scroll area, **Proofing** (`IDS_PROOFINGSECTION`) follows **Writing** and precedes **Markdown syntax** and **Privacy**, providing **Check spelling while typing** (`DxUi::Toggle`) with explanation text, a **Language** `DxUi::ComboBox` dropdown (`Auto (Windows)` or installed languages with truthful missing/unreadable dictionary display), ignore rules (**Ignore words in UPPERCASE**, **Ignore words with numbers**, **Ignore internet addresses and file paths**), custom dictionary filename and count summary (`IDS_SPELL_DICT_PATH_LABEL`), and **Choose file…** / **Use default** actions. Active misspelled prose paints wavy squiggle underlines (`RichTextDecorationKind::Squiggle`, `RichTextDecorationRole::Error`, `RichTextAnnotationKind::SpellingError` on `<= 256` viewport items), surfaces a compact borderless status-bar language `DxUi::ComboBox` (`RedTilde.SpellStatus`, revealing its subtle pill chrome and downward chevron only on pointer hover, keyboard focus, or open popup, and opening upward above the status bar with `Auto (Windows)`, installed languages, and `Spelling off`), and opens a suggestion flyout on either a left click inside the flagged word/underline or via the editor context menu (`Right-click` / `Shift+F10`), offering up to 5 suggestions (or localized **No suggestions**), **Ignore Once**, **Ignore All**, and **Add to Dictionary**. Below **Writing -> Proofing**, **Markdown syntax** has a short intro saying
GFM syntax always works and turned-off syntax stays as typed, then seven full-width toggle switches (highlight,
superscript, subscript, inserted, wiki links, definition lists, abbreviations) each name the family with its marker.
Each toggle exposes switch state and is followed by a dynamically measured muted explanation that is also its tooltip and UIA help
text. All are on by default and apply immediately. Next, **Privacy** offers “Always allow remote images” (with its local-images clarification beneath it), the
independent “Allow images from local networks” (off by default, explaining that local-network permission
still requires image consent), image-first paste, and pending recovery snapshots. A document containing network image sources shows a themed nonmodal bar with its
scope, “Allow here”/“Block here” and “Reload images”; global permission hides the document-only action. Below
600 DIP of page width the caption and actions use separate rows. The bar reserves document/mirror space and
never takes keyboard focus. Permission and reload preserve source/selection/history. Failure messages identify
privacy, size, timeout or generic load refusal while the image retains its alt/source. App workers fetch bounded
anonymous HTTP(S) through admitted numeric endpoints; the shared editor never performs network I/O.
The hidden `image-consent-light` and `image-consent-dark` harness scenes use an invented illustration notebook
with image access disabled. The document-consent regression also captures an actual local-network refusal.
The Settings drawer ends with an **About & Shortcuts** section (`IDS_ABOUTSECTION`) displaying the product version from `Common/Version.h` (`IDS_ABOUTVERSION` with `REDTILDE_PRODUCT_VERSION_WIDE`), the local-editing summary (`IDS_ABOUT`), and the primary keyboard-shortcut reference (`IDS_SHORTCUTS`), captured at its computed scroll offset in `settings-about`.

The `F7` Proofing pane shares the right edge with Settings and replaces other active overlays. It is non-modal and
reserves room beside the editor. Files and Outline lay out within the remaining editing area.
Show the flagged word, its sentence and a keyboard-accessible suggestion selector. Keep Previous issue, Next issue,
Change, Ignore Once, Ignore All, Add to Dictionary and Check again reachable at the minimum client size. Escape
closes an open suggestion list first. Closing the pane returns focus to the active editor.

## Capture scenarios

Native mathematics reserves the full fraction/root/matrix height, aligns inline formulas with prose and uses
the host's text/selection palette. F2 exposes exact delimiters. The inspector is a read-only instance of the same
engine. A recovery sheet shows original location and a scrollable read-only source preview, followed in reading
order by Restore a copy, Discard snapshot and Keep for later. Restore returns focus to the authoritative editor;
the first save asks for a filename with a recovered suffix. Recovery errors remain visible in the document footer.

Additional deterministic scenarios: `compose-paper`, `split-dark`, `math`, `math-dark`, `mermaid`, `recovery`,
`context-selection`, `settings-about`, and `print-preview` (in test-enabled builds). Recovery capture uses an
explicitly seeded synthetic candidate to show the actual sheet; crash/restart tests separately establish storage
behavior.

The app harness owns `compose-light`, `compose-dark`, `compose-paper`, `source`, `split`, `split-dark`,
`context-selection`, `settings`, `settings-about`, `local-source`, `mermaid`, `math`, `math-dark`, `recovery`,
`print-preview`, `narrow`, `high-contrast`, `files`, `find`, `focus`, `equation`, `quote-scroll-light`,
`quote-scroll-dark`, `diagram-label-light`, `diagram-label-dark`, `image-paste-light`, `image-paste-dark`,
`image-consent-light`, `image-consent-dark`, `task-presentation-light`, `task-presentation-dark`, `reference-dark`,
`markdown-style`, `caption-close-hover`, `caption-maximize-hover`, `panel-toggle-hover`, `panes-collapsed-rails-light`,
`pane-hover-reveal-dark`, `split-source-active-light`, `split-unlinked-dark`, `spelling-light`, `spelling-dark`, `spelling-high-contrast`, `spelling-proofing-light`,
`save-confirm-dialog-light`, `files-multi-folder-and-github-light`, `files-context-menu-dark`,
`open-github-autosuggest-light`, and `open-github-autosuggest-dark` (see
[Side panes and bidirectional split editing](../Plans/Done/SidePanesAndSplitEditing_2026-11-22.md) and
[Workspace dialogs, multi-folder sections, and GitHub](../Plans/Done/WorkspaceDialogsFoldersAndGitHub_2026-11-24.md)
for paired proposal art and Release renders under `docs/screenshots/`). Modal cards (`SaveConfirmModal`, `RenameFileModal`,
`FileConflictModal`, and `OpenGitHubModal`) are added in `BuildUi()` after status bar and floating controls so their
input-absorbing `Surface::Kind::ModalBackdrop` sits cleanly above every non-modal control with viewport-clamped centered
layout (`[16, width - 16] x [16, height - 16]`), `HasActiveModalUi()` traps Tab/`Ctrl+Tab`, shortcuts, drops, and backdrop
scroll wheel events, `Surface::Paint` guards null brushes and resets `_dashedStroke`/`_ellipsisSign` across resource
generations and typography revisions, **Settings → Writing** exposes the **Keep unsaved edits on exit without asking**
toggle (`exitUnsavedBehavior`), **Settings → Accounts** manages GitHub Personal Access Tokens (`PasswordRevealMode::Peek`,
cleared on leave/Sign Out) and explicit `gh` CLI opt-in without startup network calls (hiding OAuth Device Flow buttons
while `DefaultGitHubDeviceClientId` is empty), and closing/cancelling modals clears `_saveConfirmSession` cleanly. Files
sidebar displays disambiguated multi-folder collapsible sections, GitHub repo sections, and the full local context
menu (`Reveal in File Explorer`, `Reveal in RedSalamander`, path copy, `Rename`, `Cut`, `Copy`, `Paste`). Captures must be
actual application renders, tagged with dependency SHA, source identity, binary hash, dimensions, theme and scenario.
Proposal art is separately labelled. Physical screen-reader/IME/touch acceptance and real focus restoration require
separate evidence.
