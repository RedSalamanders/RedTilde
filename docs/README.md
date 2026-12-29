# RedTilde User Guide

**RedTilde** is a native Windows Markdown editor built with Win32, Direct2D, DirectWrite, and DxUi. It keeps a single authoritative UTF-8 Markdown source, selection, and undo/redo history across **Compose**, **Split**, and **Source** views—with native LaTeX mathematics, bounded Mermaid diagrams, local crash recovery, and Windows printing. All editing stays local and requires no account.

> [!NOTE]
> RedTilde `1.0.0` is a **production release** (`capabilities.json`). Documents remain bounded to `65,536` UTF-16 units and `128` undo steps; explicit post-1.0 deferrals (such as documents over 65,536 units, full LaTeX/Mermaid parity, wiki navigation, and physical East Asian IME/Narrator/Touch checks) are listed under `deferred` in [the capability status](../capabilities.json).

## Contents

- [Editing Views](#editing-views)
- [Contextual Formatting & In-Place Semantic Editing](#contextual-formatting--in-place-semantic-editing)
- [Mathematics & Supported Mermaid Diagrams](#mathematics--supported-mermaid-diagrams)
- [Images, Clipboard Paste & Network Privacy](#images-clipboard-paste--network-privacy)
- [Files Pane, Workspace & Modified Documents](#files-pane-workspace--modified-documents)
- [Find & Replace](#find--replace)
- [Printing & Print Preview](#printing--print-preview)
- [Themes, Typography, Zoom & Accessibility](#themes-typography-zoom--accessibility)
- [Automatic Crash Recovery & Safe File Saving](#automatic-crash-recovery--safe-file-saving)
- [Command-Line Options & Portable Installation](#command-line-options--portable-installation)
- [Keyboard Shortcuts](#keyboard-shortcuts)
- [Related Documentation](#related-documentation)

---

## Editing Views

The [scientific paper examples](examples/scientific/README.md) include small, medium and large manuscripts with figures,
formulas, Mermaid diagrams and bibliographies. The [starter manuscript](examples/scientific-paper.md) shows the leading
YAML `paper` mapping and a formatted Abstract in ordinary Markdown. Compose and Split display the paper's pages,
columns and fonts. Print Preview uses the same paper size and typography. A document can contain up to
262,144 UTF-16 units, including its YAML header.

Use `paper: {columns: 2}` for a two-column manuscript. Page numbers and justified column prose are on
by default. Set `page-numbers` or `justify` to false inside `paper` to turn either off for that
document. **Underline scientific paper titles** is a global appearance preference and starts off.
Author affiliations and optional correspondence appear below the byline. Select `csl: apa`, `ieee`,
`vancouver` or `none` for `@key_name` and `[@key_name]` citations with a local BibTeX file.
Use labeled figures, native local SVG plots, numbered section footnotes, and themed Note, Information,
Warning and Stop callouts in the Markdown body. [Scientific paper syntax](../Specs/Editor/Editor_Markdown.md#scientific-paper-layout)

Switch between **Compose**, **Source**, and **Split** from the document bar or with `Ctrl+1`, `Ctrl+2`, and `Ctrl+3`. Every view shares the exact same Markdown source, selection, and undo/redo history—switching views never re-serializes your document.

- **Compose (`Ctrl+1`):** Distraction-free rich Markdown rendering with subtle separators, shaded blockquotes, compact tables, task checkboxes, syntax-colored fenced code (`C/C++`, `JSON`, `PowerShell`, `diff`), inline and display math, and Mermaid diagrams.
- **Split (`Ctrl+3`):** Compose on the left paired with exact Markdown source on the right sharing one document and `128`-step undo history ([design & verification record](../Specs/Plans/Done/SidePanesAndSplitEditing_2026-11-22.md)). Click either pane or press `F6` to transfer active editing between Compose and Source (with the top header marking `Editing` vs. `Read-only`), use the center seam button (or `Ctrl+Shift+Y`) to link or unlink vertical scrolling, and keep quick heading jump/tooltip dots accessible in the collapsed right edge rail.
- **Source (`Ctrl+2`):** Monospace exact-source editor with syntax coloring, preserved `LF`/`CRLF`/`CR`/mixed line endings, and optional UTF-8 BOM preservation.
- **Focus Mode (`F11`):** Collapses toolbars and side panes into a minimal top strip with `Exit focus · Esc`, dims inactive blocks (configurable in Settings), and displays a bottom word-count pill.

![Compose view in Light theme](screenshots/compose-light.png)

![Compose view in Dark theme](screenshots/compose-dark.png)

![Compose view in Paper theme](screenshots/compose-paper.png)

![Split view in Light theme](screenshots/split.png)

![Split view in Dark theme](screenshots/split-dark.png)

![Bidirectional Split view with right Source pane active and Find targeting Source](screenshots/split-source-active-light.png)

![Unlinked Split view in Dark theme with independent scroll and dot match rings](screenshots/split-unlinked-dark.png)

![Source view in Light theme](screenshots/source.png)

![Focus mode](screenshots/focus.png)

---

## Contextual Formatting & In-Place Semantic Editing

- **Floating Mini Toolbar:** Selecting visible text with the mouse in **Compose** or **Split** displays a contextual toolbar right above the selection (`Text style`, `Bold`, `Italic`, `Code`, `Link`, and the `Alt+F10` keyboard hint), controlled by **Show formatting toolbar on text selection** in Settings. It auto-hides when you move the pointer away or scroll. Press `Alt+F10` anytime to open and focus it from the keyboard, or `Esc` to dismiss it.
- **Text style and links**. Open **Text style** to preview Paragraph and Heading 1–6. Choose **Link** to edit the selected text and its destination together, then press `Ctrl+Enter` to apply. Press `Esc` to cancel. Applying a heading or link keeps your reading position in Compose and both Split panes, even if you scrolled away from the selection.
- **Tables**. Choose **Insert → Table** and use the pointer or arrow keys to select the column and row count, including the header. Press Enter to insert the table. Click in a cell for **Select row**, **Select column**, **Select table** and the row and column insertion and deletion controls in the right-hand block inspector. The right-click menu has the same selection commands and a **Table options** submenu, which also inserts a row above or a column to the right, moves rows and columns, and sets the column alignment. Clear a cell selection with Esc before changing rows or columns. From the keyboard, press `Alt+F10` to open the floating table toolbar, whose last button opens **Table options**, navigate with Tab or the arrow keys, and press Enter to choose an action or Esc to return to the cell. Select column and Select table include the header. Delete clears the contents of selected cells and keeps the table structure. Press `Ctrl+Z` once to undo the edit.
- **Command row and context menu.** The top toolbar also provides Undo/Redo, Bold (`Ctrl+B`), Italic (`Ctrl+I`), Inline code (`Ctrl+E`), Link (`Ctrl+K`), lists, and **Insert**. Right-clicking or pressing the context-menu key exposes Strikethrough, Numbered lists, table actions, **Edit block source (`F2`)**, and **Open link** when on a link.
- **Wrap Selection in Quote or Code Block:** Selecting prose and choosing **Insert → Quote** or **Insert → Code block** wraps the selected lines directly in Compose, Source, or Split as a single undoable edit while preserving original line endings.
- **In-Place Semantic Source (`F2`):** Pressing `F2` inside a code block, Mermaid diagram, HTML/metadata block, or inline/display equation opens its exact delimited source **in place** while the rest of the document stays rendered. Press `F2`, `Esc`, or `Ctrl+Enter` to return to the rendered block. For ordinary prose, `F2` opens a local source draft (`Ctrl+Enter` or **Apply source** commits one undoable transaction; `Esc` cancels).

![Contextual selection toolbar](screenshots/context-selection.png)

![In-place equation source editing alongside the live Equation inspector](screenshots/local-source.png)

---

## Mathematics & Supported Mermaid Diagrams

### Native LaTeX Mathematics

RedTilde renders mathematics natively in the document and in the read-only **Equation** inspector in the right sidebar without any external TeX installation or network fonts:

- **Inline math:** `$...$` (non-space content edges, does not close before a digit) or `\(...\)`.
- **Display math:** Put `$$` or `\[` / `\]` on lines of their own above and below the formula, or use a closed `math` / `latex` fenced code block. A single-line `$$x$$` remains literal text.
- **Supported notation:** Fractions (`\frac`), indexed roots (`\sqrt`), simultaneous sub/superscripts, Greek symbols and operators, named functions, upright `\text{...}`, alphabets, accents, scalable paired delimiters, matrices (`&` cells and `\\` rows), `cases`, and `aligned` / `gathered` blocks.
- **Bounds & Fallback:** Bounded to `16,384` source units, `4,096` AST nodes, `64` nesting levels, `64` rows/columns, and `1,024` matrix cells per equation (`32,768` total math records and `128` combined native objects per document). Unsupported or malformed notation stays exact editable source with an accessibility diagnostic.

![Native inline and display mathematics](screenshots/math.png)

### Bounded Native Mermaid Diagrams

RedTilde renders **nine** bounded Mermaid diagram families directly in native C++ onto the document canvas (and onto paper in Print Preview):

1. **Flowchart** (`flowchart` / `graph` — defaults to top-to-bottom when no direction is specified)
2. **State diagram** (`stateDiagram` / `stateDiagram-v2`)
3. **Class diagram** (`classDiagram`)
4. **Sequence diagram** (`sequenceDiagram` — including `actor` figures, plain aliases, `Note left of`/`right of`/`over`, bare `autonumber`, and solid/dotted/open/headless messages)
5. **Pie chart** (`pie`)
6. **Entity Relationship diagram** (`erDiagram`)
7. **Gantt timeline** (`gantt`)
8. **Mind map** (`mindmap`)
9. **[Timeline](examples/mermaid-supported-families.md#timeline)** (`timeline`) with sections, repeated periods and multiple events in source order.

The [field survey examples](examples/field-survey-diagrams.md) show how to use color in a
flowchart. The editor supplies the default diagram colors. A readable `classDef`, `style`
or `linkStyle` can override them. Windows high contrast takes priority.

Diagrams fit the Compose column, including the Compose pane in Split. Hover a diagram to reveal a quiet
corner trigger button, then click it or press **Ctrl+Shift+D** with the caret on it to expand the icon
toolbar. Zoom keeps the current diagram area in place.
The wheel zooms around the pointer. Drag an overflowing diagram to see its edges, use **Fit** to see
the whole drawing, or open **Full screen**. Open **Copy diagram** for **Mermaid text**, **SVG image**,
or **PNG image**. Mermaid text copies the code inside the fence. Either image format copies the entire
diagram with a transparent background. **Esc** closes the menu or returns from the viewer to the editor.

**Security & Static Rendering Boundaries:**
- Diagrams render as **static native vector graphics**—no webview, JavaScript runtime, arbitrary CSS, or `click`/interaction directives ever run.
- Arrow labels automatically add a subtle contrast-aware light or dark backing when crossing lines or low-contrast backgrounds, without modifying your Markdown source.
- Unsupported constructs (such as sequence loops, activation bars, creation/destruction, or unsupported diagram families) keep their exact editable fenced Markdown source rather than drawing a partial diagram.

![Native Mermaid diagrams](screenshots/mermaid.png)

See [examples/mermaid-supported-families.md](examples/mermaid-supported-families.md) and [examples/mermaid-sequence.md](examples/mermaid-sequence.md) for runnable sample documents.

---

## Images, Clipboard Paste & Network Privacy

- **Local Images:** Relative image paths resolve from the saved document's folder (save an untitled document first if you want relative paths). Supported formats—**PNG, JPEG, BMP, GIF (first frame), and TIFF**—decode asynchronously off the UI thread. Modified local image files refresh automatically (up to `32` watched paths across `8` directories).
- **Clipboard Bitmap Paste:** Pasting a bitmap in Compose or Split saves a durable PNG in `%LOCALAPPDATA%\RedTilde\Assets` and inserts its `file://` reference in a single undoable step. When the clipboard contains both Unicode text and an image, **text wins by default**; enable **Settings → Privacy → Prefer images when pasting** to prefer images. Note that copying or moving the `.md` file elsewhere does not automatically copy files out of `Assets`.
- **Network Privacy (Default Off):** Remote `http(s)://` images, UNC network paths, `data:` URIs, and `![[wiki]]` embeds are blocked by default. Documents containing remote images show a non-modal consent bar where you can choose **Allow here** (for that document only) or **Block here**, or enable **Always allow remote images** in Settings. **Allow images from local networks** is a separate opt-in (off by default) for private/loopback addresses and the document's own network share. Remote fetches use direct TLS `1.2`/`1.3` connections with no cookies, redirects, credentials, or proxy auto-discovery.
- **Safe Links:** Ordinary clicks in Compose keep editing. Hold `Ctrl+Click` on a link—or place the caret in a link and choose **Open link** from the context menu—to review the destination in a confirmation prompt before opening `http:`, `https:`, or `mailto:` links in your default app. Local `#heading` links scroll in-document. Markdown HTML and scripts never execute.

![Remote image consent bar](screenshots/image-consent-light.png)

---

## Files Pane, Workspace & Modified Documents

- **Files Pane, Multi-Folder Sections & Context Menu (`Ctrl+Shift+E`):** Choose **File → Open Folder…** (`Ctrl+Shift+O`, or click **+ Folder** in the Files pane header) to open up to `16` local workspace folders side-by-side in collapsible sections (colliding folder names like `docs` automatically show parent context such as `docs (ProjectA)`), or **File → Open File…** (`Ctrl+O`). The pane lists `.md` and `.markdown` files (up to `5,000` visited entries and depth `8` per root), excludes hidden/system items, never traverses reparse points, and supports live filename filtering. Right-clicking any local row opens a context menu with **Open**, **Reveal in File Explorer**, **Reveal in RedSalamander**, **Copy Full Path**, **Copy Relative Path**, **Rename**, **Cut**, **Copy**, **Paste**, and **Remove from Workspace**. When minimized, the pane remains visible as a compact `28`-DIP left rail displaying dots (with disambiguated tooltips) for open modified files—clicking a dot switches directly to that file without prompting. Click the rail's top Pin button (or the pane header **Pin/Unpin** button) to keep the pane docked beside the document or minimize it back to the rail, or hover or click any free zone on the compact rail to pop the flush edge drawer open over the canvas (closing automatically on mouse leave or after invoking a file; [collapsed side rails specification](../Specs/Plans/Done/SidePanesAndSplitEditing_2026-11-22.md)).
- **Open from GitHub (`Ctrl+Shift+G`).** Choose **File → Open GitHub…** or click **+ GitHub** in the Files pane. Paste a repository, branch, or Markdown file URL, or enter `owner/repo`. RedTilde supports up to eight GitHub sections. Under **Settings → Accounts** or inside the dialog, sign in optionally with a personal access token stored in Windows Credential Manager or **Import gh CLI Token** to enable live repository suggestions as you type. **Sign in with GitHub** also appears when the build has an OAuth App client ID configured. If you switch documents or disconnect while a file is downloading, RedTilde discards that download. GitHub files open as editable documents. Press **Save** (`Ctrl+S`) to save a local copy with **Save As…**.
- **Open Markdown from a pull request.** Paste the PR link (`https://github.com/owner/repo/pull/123`) or its **Files changed** link into **Open GitHub…**. In the **GitHub** group of the Files pane, expand the folders under the PR number to open changed `.md` and `.markdown` files. A file marked **removed** opens its previous contents. Paste the PR link again to refresh the list for the current session.
- **Closing Documents & Hot Exit (`Keep & Exit`):** **File → Close document** (`Ctrl+W`) prompts only if the active document has unsaved changes, then switches to the adjacent open document (or resets to an empty `Untitled.md` if it was the last document). Explicit **Open File**, **Open Folder**, **New**, and manual window close (`Alt+F4` / top-right **Close** button) protect every modified workspace document with RedTilde's in-window **Save confirmation** dialog showing each modified file's name and folder-relative path with **Save** / **Save Selected**, **Keep & Exit** (on window close — saves unsaved drafts seamlessly and restores them ready to edit and save on relaunch), **Don't Save** / **Discard All**, and **Cancel**. Enable **Keep unsaved edits on exit without asking** under **Settings → Writing** to always skip the dialog on manual close too. Windows shutdown and logoff always preserve and resume unsaved drafts automatically without blocking.

![Multi-folder workspace and GitHub sections in the Files pane](screenshots/files-multi-folder-and-github-light.png)

![DxUi save confirmation modal with folder-relative paths and Keep & Exit](screenshots/save-confirm-dialog-light.png)
- **Drag-and-Drop:** Drag and drop a `.md`, `.markdown`, or `.txt` file onto the RedTilde window to open it (dropping multiple files or unsupported types reports a clear status without altering your document).
- **Multi-Document Workspace & Modified Documents:** RedTilde keeps up to `64` open documents in memory—preserving each document's edits, selection, undo/redo history, and remote-image grant—so clicking between rows in the Files pane switches instantly without prompting. When documents have unsaved edits, a **Modified documents** group appears at the top of the Files tree in opening order (keeping untitled and recovered copies distinct and keeping tree selection on the clicked row); dirty documents also display a compact accent dot beside the filename in the document bar and OS window title.

![Auto-collapsed left and right edge rails showing modified-file dots and heading dots](screenshots/panes-collapsed-rails-light.png)

---

## Find & Replace

Press `Ctrl+F` to open the **Find & Replace** bar (and `Esc` to close it):

- Searches the **exact Markdown source** (including hidden syntax) using ordinal Unicode comparison. In **Split** view, Find & Replace searches, highlights, and anchors strictly on the currently active pane (**Compose** or **Source**), transferring highlights immediately when you switch Split sides.
- **Match case** toggles case-sensitive vs. case-insensitive search.
- Shows the current/total match counter (`2 of 3`), highlights matches in the document, and displays **per-section match counts** as badges in the Outline sidebar.
- `F3` (Next) and `Shift+F3` (Previous) wrap at document ends and continue to work even after closing the Find bar.
- **Replace** updates the current match as one undoable edit and advances to the next match; **Replace all** replaces all matches in one undoable transaction.

![Find and Replace overlay with Outline section counts](screenshots/find.png)

---

## Printing & Print Preview

Choose **File → Print…** or press `Ctrl+P` from Compose, Source, or Split to open the **Print Preview** window:

- Renders formatted dark-ink-on-paper pages independent of the editor's theme, view, or zoom level (including unsaved edits and rendered Mermaid diagrams/equations).
- Select any installed Windows printer or **Microsoft Print to PDF** from the **Printer** dropdown; pagination updates automatically when you switch printers, **Paper size** (e.g., Letter, A4), or **Orientation** (Portrait, Landscape).
- Configure **Pages to print** (blank for all, single pages like `3`, ranges like `4-6`, or lists like `1, 4-6`), **Current page**, **Print sides**, **Copies**, **Collate copies**, and **Print to file** when supported by the selected driver.
- Navigate sheets with `←` / `→`, typing a page number and pressing `Enter`, `Page Up` / `Page Down`, mouse wheel, or **Fit width** / **Fit page**.
- If a printer takes time to respond, the waiting indicator leaves the printer selector and Close available. It stays still when **Reduced motion** is on or Windows animation effects are off.

![Print preview window](screenshots/print-preview.png)

---

## Themes, Typography, Zoom & Accessibility

Open **Settings** from the gear button or `Ctrl+,`:

- **Appearance:** Choose **System** (follows Windows Light/Dark mode), **Light**, **Dark**, or **Paper** (`#EDE6D8` / `#F3EDDF` / `#FFFAEF`), all with immediate preview and live updates. **Windows High Contrast** automatically overrides custom theme colors with system `Window`/`Highlight`/`Hotlight` colors and persistent link underlines.
- **Reading Width & Text Size:** Adjust reading width (`480–1040` DIPs, default `760`) and text scale (`75%–200%`, default `100%`) using the steppers or `Ctrl++` / `Ctrl+-` / `Ctrl+0` / `Ctrl+Mouse Wheel`.
- **Reduced motion:** Off by default. Turn it on to replace sliding and looping motion with short fades. When it is off, RedTilde still reduces motion if animation effects are off in Windows.
- **Writing & Markdown Syntax:** Toggle **Show outline**, **Focus mode**, **Dim other blocks in focus mode**, **Strike through completed tasks** (visual presentation only; Markdown stays unchanged), and seven optional RichMarkdown syntax switches (`==highlight==`, `^superscript^`, `~subscript~`, `++inserted++`, `[[wiki links]]`, definition lists, and `*[abbr]:` abbreviations).
- **About & Shortcuts:** The bottom of Settings displays the installed version (`RedTilde 1.0.<build>`) and a built-in keyboard shortcuts reference.
- **Preferences File & Live Reload:** Settings are stored as UTF-8 JSON5 in `%LOCALAPPDATA%\RedTilde\RedTilde.settings.json` (`RedTilde-debug.settings.json` in debug builds, described by `SettingsStore.schema.json`), with lossless one-time migration from legacy text settings and live reload when edited externally. Changes you make in the app save their own preferences. Other settings on disk survive, including startup values for the workspace and window.
- **Outline & Current Block Inspector (`Ctrl+Shift+L`):** The right sidebar lists ATX headings hierarchically (with collapsible sections), tracks the active section, identifies the **Current block** (e.g., `Heading`, `Bulleted list · 3 items`, `Equation`), hosts the live read-only **Equation** preview, and includes a single header **Pin/Unpin** action matching the Files pane. When unpinned or when horizontal space is tight (or in **Split** view when `Auto`), the sidebar smoothly minimizes into a compact `28`-DIP right dot rail summarizing headings vertically centered inside the rail with interactive tooltips that jump directly to each section; click the rail's top Pin button to pin it open, or hover or click any free zone on the rail to slide the flush edge drawer open over the canvas (closing automatically on mouse leave or when you click a heading).

![Hovering the right edge rail reveals the Outline floating overlay without reflowing text in Dark theme](screenshots/pane-hover-reveal-dark.png)

![Settings drawer](screenshots/settings.png)

---

## Spell Checking & Dictionaries

Both panes in Split show underlines for the same mistakes. Check the
[dictionary examples](examples/complex-dictionary.md) for heading boundaries,
formatted words and the difference between ignoring a term and saving it.

RedTilde checks Markdown prose continuously on an off-UI STA worker using Windows Spell Checking dictionaries (`ISpellChecker`) strictly read-only alongside an app-owned custom dictionary:

- **Markdown-aware prose extraction:** Inline code, fenced code blocks, inline/display LaTeX equations, Mermaid diagrams, HTML blocks, metadata envelopes, link destinations, autolinks, bare URLs, e-mail addresses, and Windows/UNC file paths are excluded automatically without drifting source offsets. Contractions (`don't`, `won't`) and French elisions (`l'arbre`, `aujourd'hui`, `peut-être`) stay intact.
- **Right-click, left-click & `Shift+F10` corrections:** Flagged words receive crisp wavy squiggles and `SpellingError` UI Automation annotations. Left-click an underlined word (or open the context menu via right-click / `Shift+F10`) for up to 5 suggestions, **Ignore once**, **Ignore all** (session-only), or **Add to dictionary** (atomic disk save). Replacing a word formatted mid-word (such as `**re**commnd`) preserves outer formatting and undoes in a single `Ctrl+Z` step.
- **Review with F7.** Open Proofing to see a flagged word in its sentence and choose from up to eight suggestions. Move through issues with **Previous issue** and **Next issue**, or use **Check again** to rescan the document. Press `Esc` or `F7` to return to the editor.
- **Custom dictionary & Word `CUSTOM.DIC` interoperability:** Words are saved atomically to `%LOCALAPPDATA%\RedTilde\custom-dictionary.txt` or a chosen freestanding `CUSTOM.DIC` (UTF-8, UTF-8 BOM, UTF-16LE BOM, UTF-16BE BOM), preserving original encoding, line endings, comments, and letter casing while matching NFC and decomposed NFD text consistently.
- **Truthful language status & Proofing settings:** The status bar shows the active proofing language unobtrusively at rest, reveals hover pill chrome with a dropdown arrow on hover, and opens an upward switcher (`Auto (Windows)`, installed languages, or `Spelling off`), matching the **Language** dropdown in **Settings → Proofing** (`Ctrl+,`), or truthfully reporting `(no dictionary)` / `(dictionary unreadable)` without silently falling back to English.

![Spell checking squiggles and proofing status bar in Light theme](screenshots/spelling-light.png)

![F7 Proofing pane with the selected issue, its sentence and a suggestion](screenshots/spelling-proofing-light.png)

![Spell checking squiggles in Dark and Windows High Contrast themes](screenshots/spelling-dark.png)

![Spell checking squiggles in High Contrast theme](screenshots/spelling-high-contrast.png)

---

## Automatic Crash Recovery & Safe File Saving

- **Session Recovery & Seamless Exit Resume:** Unsaved edits (including unapplied local drafts and multiple workspace documents) are checkpointed to `%LOCALAPPDATA%\RedTilde\Recovery` after `750 ms` of idle time (or at most every `5` seconds during continuous typing). When clicking **Keep & Exit**, exiting with **Keep unsaved edits on exit without asking** enabled, or during Windows shutdown/logoff, RedTilde saves `SessionResume` checkpoints and silently restores your dirty documents ready to keep editing and save on relaunch. After an unexpected crash, RedTilde shows the source preview sheet with **Restore a copy**, **Discard snapshot**, **Keep for later**, and **Restore all copies**. Corrupt or oversized recovery snapshots are quarantined as `.quarantine` instead of failing startup.
- **Atomic & Conflict-Safe Saving:** Saves write to a temporary file in the target folder, flush, and replace atomically while preserving UTF-8 BOM and line endings. If the file changed externally on disk, RedTilde presents one task dialog with **Reload from disk**, **Save as…**, **Overwrite**, and **Cancel**. Files with multiple hardlinks or storage providers that disallow replacement use a recovery-protected in-place write.
- **Close-During-Save Protection:** Closing the window while a save is running hides the window until the write settles; if the write fails, the window restores with the error message and your edits intact.

![Recovery sheet on startup](screenshots/recovery.png)

---

## Command-Line Options & Portable Installation

```text
redtilde [<document>]
redtilde --document <document> [--data-dir <path>] [--headless]
redtilde --capture <image.png> --scenario <name> [--document <document>]
         [--capture-dpi <96|144|192>] [--viewport-width <px>] [--viewport-height <px>]
         [--data-dir <path>]
redtilde --version | -v
redtilde --help | -h | /?
```

- `--redmonitor`: Launches or connects diagnostics to an independently installed RedMonitor viewer (see [Diagnostics.md](Diagnostics.md)).
- **Portable & Per-User Installation:** Extract a portable release ZIP anywhere, or run [`Installer/Install-RedTilde.ps1`](../Installer/Install-RedTilde.ps1) to install to `%LOCALAPPDATA%\Programs\RedTilde`, create a Start Menu shortcut, register per-user Uninstall metadata, and optionally register `.md`/`.markdown` file associations (`-RegisterFileAssociation`). See [Portable.md](Portable.md) for full instructions.

---

## Keyboard Shortcuts

| Shortcut | Action |
| --- | --- |
| `Ctrl+N` | New workspace document |
| `Ctrl+O` | Open file |
| `Ctrl+Shift+O` | Add folder to Files pane |
| `Ctrl+Shift+G` | Open a GitHub repository, Markdown file, or pull request |
| `Ctrl+S` | Save |
| `Ctrl+Shift+S` | Save As |
| `Ctrl+W` | Close active document |
| `Ctrl+P` | Open Print Preview (and submit Print inside preview) |
| `Ctrl+1` / `Ctrl+2` / `Ctrl+3` | Switch to Compose / Source / Split view |
| `Ctrl+B` / `Ctrl+I` / `Ctrl+E` | Toggle Bold / Italic / Inline code |
| `Ctrl+K` | Insert or edit Link |
| `Ctrl+Z` / `Ctrl+Y` | Undo / Redo |
| `Ctrl+F` | Find & Replace |
| `F3` / `Shift+F3` | Find next / previous match (works when Find bar is closed) |
| `F7` | Open or close Proofing |
| `F2` | Edit block source in place (or open local source draft) |
| `Ctrl+Enter` / `Esc` | Apply / cancel local source draft |
| `Ctrl+Shift+E` | Toggle Files pane |
| `Ctrl+Shift+L` | Toggle Document outline panel |
| `F6` | Switch active editing pane in Split view |
| `Ctrl+Shift+Y` | Toggle Linked scrolling in Split view |
| `Ctrl+,` | Toggle Settings drawer |
| `F11` | Toggle Focus mode (`Esc` exits) |
| `Alt+F10` | Focus selected-text floating toolbar |
| `Ctrl++` / `Ctrl+-` / `Ctrl+0` | Zoom text size +5% / -5% / reset 100% (`Ctrl+Wheel` also zooms) |
| `Page Up` / `Page Down` | Navigate sheets (or pan in Fit width) in Print Preview |
| `Esc` | Dismiss active overlay, floating toolbar, draft, Focus mode, or Files filter/pane |

---

## Related Documentation

- [Portable Usage & Per-User Installer Guide](Portable.md)
- [Diagnostics & RedMonitor Guide](Diagnostics.md)
- [Sample Markdown Documents](examples/README.md) (including [starter example](examples/example.md), [local images](examples/local-images.md), [syntax options](examples/syntax-options.md), and [Mermaid family gallery](examples/mermaid-supported-families.md))
- [Screenshot Provenance & Inventory](screenshots/README.md)
- [Repository Root README](../README.md) · [Markdown & Editor Contract](../Specs/Editor/Editor_Markdown.md) · [Design System](../Specs/UI/UI_DesignSystem.md) · [Capabilities](../capabilities.json)
