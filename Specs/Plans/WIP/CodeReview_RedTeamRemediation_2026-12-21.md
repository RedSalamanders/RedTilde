# Five-day red-team audit remediation (2026-12-21)

Status: **ACTIVE**
Planned-at commit: `198aef5e4a892d53ae9af5b4b23aff058a28eb41` (`origin/main` at plan creation).
Audit scope: five-day red-team static review covering `cbc2623c7fe71b64cb02521c44ea5820e8f8a54e..198aef5e4a892d53ae9af5b4b23aff058a28eb41` (51 code files, `+2,779 / -237`).
Drift check: inspect `git status --short --branch` and `git diff --stat 198aef5e4a892d53ae9af5b4b23aff058a28eb41..HEAD` before implementing each wave; re-verify every file:line anchor against current bytes.

## Ownership and boundaries

This plan sequences verified defects, simplifications, and missing test coverage from the 2026-12-21 five-day red-team audit. It coordinates with [Scientific paper authoring and export](ScientificPaperAuthoring_2026-12-16.md) (which retains broader manuscript qualification, DOCX/PDF export, and paired performance gates) and upstream `DxUi` manuscript fixes.

Durable product requirements belong in the owning domain specs under `Specs/`, not in this WIP plan. Findings reflect static code inspection only; no builds, unit suites, ASan runs, or interactive captures were executed during the audit.

---

## Wave 1 — High: Security, Lifecycle & BibTeX Correctness

| ID | Severity | Location | Defect & Concrete Fix | Required Regression Coverage |
| --- | --- | --- | --- | --- |
| `RT-RT-01` | High | `RedTilde/Application.Printing.cpp:110, 128-137`, `RedTilde/Printing.cpp:294` vs `RedTilde/Application.cpp:4150-4151` | **Recovered-document bibliography restriction bypassed during Print.** Live Compose withholds `_session.path` when `_session.recovered == true`, but `Application::Print()` unconditionally copies `job.document.path = _session.path;`. Printing from Source view or while `paperProfilePending == true` calls `LoadPaperBibliography(document.path, *profile)` with `_session.path`, resolving `.bib` citations that Compose refused to load. **Fix:** add an explicit `allowBibliography` flag (or separate `bibliographyDocumentPath` cleared when `_session.recovered`) on `Printing::Document` and enforce the exact same gate in `ResolvePendingPaperProfile()`. | Print Preview from Source view and Compose on a recovered manuscript referencing `refs.bib`; assert bibliography is blocked identically in both paths. |
| `RT-RT-02` | High | `RedTilde/Application.cpp:4119-4128, 4143-4156`, `RedTilde/Application.FileIo.cpp:478-500`, `RedTilde/Application.Navigation.cpp:2080-2095` | **`Save As`, Recovery Save, and Rename/Move never re-run `ReconcilePaperProfile()`.** `ReconcilePaperProfile()` computes `pathChanged = (documentPath != _paperDocumentPath)`, but `WM_PAINT` only checks `_editor->GetMarkdownSyntax() != _paperSyntax.lock()`, and `CompleteFileOperation()` / `RebaseWorkspacePathsAfterFileOp()` never post `PostPreparePlacement`. Citations stay unresolved until the user edits or reopens the file. **Fix:** include `((_session.recovered ? emptyPath : _session.path) != _paperDocumentPath)` in `WM_PAINT`'s `placementPending` condition and/or post `PostPreparePlacement` in `CompleteFileOperation()` and `RebaseWorkspacePathsAfterFileOp()`. | Save an untitled/recovered manuscript next to `refs.bib` via `Save As`, and rename/move it via the Files pane; assert citations resolve without editing or reopening. |
| `RT-RT-03` | High | `RedTilde/PaperProfile.cpp:402-450` | **`BibAuthors` emits invalid UTF-16, mangles hyphenated initials, and corrupts corporate names.** (1) `initials += given.front()` slices one UTF-16 code unit, emitting lone high surrogates for non-BMP given names; (2) `find_first_of(L" .-")` does not skip consecutive delimiters (`J.-P.` -> `J. -. P.`); (3) `shortLabel.resize(shortLabel.find(L" & "))` truncates inside any first author containing `" & "` (`AT & T` -> `AT et al.`); (4) `names.find(L" and ")` is case-sensitive (breaks IEEE/DBLP uppercase `AND`); (5) stripping grouping braces before splitting authors breaks corporate authors (`{{World Health Organization}}` -> `Organization, W. H.`). **Fix:** copy full surrogate pairs, trim leading ` .-` delimiters, store `firstFamily` explicitly instead of searching for `" & "`, and split authors case-insensitively on `and` at brace depth 0 before removing grouping braces. | Unit tests covering non-BMP author names, `J.-P.` / `A. - B.`, `AT & T`, uppercase `AND`, and `{{World Health Organization}}` / `{{National Academies of Sciences and Medicine}}`. |
| `RT-RT-04` | High | `RedTilde/PaperProfile.cpp:351-599, 709-744` | **BibTeX parser executes `@comment{...}` entries and drops/corrupts real-world `.bib` files.** (1) `@comment`, `@string`, `@preamble` do not skip to their matching closing brace/paren, so `input.find(L'@')` parses `@comment{ @article{old, ...} }` as a live citation; (2) `TakeBibValue` fails above 4,096 chars even on ignored fields (`abstract`/`annote`), dropping the whole citation; (3) `#` concatenation (`month = jan # " 2020"`), multiline `@article{\n key,`, and `/` in keys (`10.1145/1234`) drop entries; (4) LaTeX accents (`{\"o}` -> `"o`) are corrupted into punctuation; (5) `doi = {https://doi.org/10.1000/x}` renders with a double `https://doi.org/` prefix; (6) `ReadBibliography` silently caps `.bib` files at 128 KiB with no diagnostic; (7) `PaperBibliographyLoader::Request` caches solely by path string, so editing `references.bib` on disk never reloads it. **Fix:** skip balanced bodies for `@comment`/`@string`/`@preamble`; skip ignored field values without the 4 KiB cap; support `#`, multiline keys, `/` in keys, and `http(s)://` DOI check; surface size/load errors; include file stamp or watcher invalidation in `PaperBibliographyLoader`. | Dedicated `PaperProfile` unit suite exercising every listed BibTeX case plus >128 KiB `.bib` diagnostic and on-disk `.bib` reload. |

---

## Wave 2 — Medium & Low: Recovery, Appearance, Images, Spelling & Typography

| ID | Severity | Location | Defect & Concrete Fix | Required Regression Coverage |
| --- | --- | --- | --- | --- |
| `RT-RT-05` | Medium | `Common/Recovery.cpp:68-85, 209, 708-724, 857`, `RedTilde/Application.cpp:1308` | **Deferred recovery `U+0000` admission vs. worker serialization mismatch.** `SubmitDocument` admits a `SourceSnapshot` containing `U+0000` (`S_OK`), then 750ms later the worker runs `TrySerializeRecovery` -> `IsValidUtf16`, rejecting `U+0000` with `E_INVALIDARG` and latching a recovery error in `snapshotStatuses[document]`. **Fix:** align `ValidSnapshot` and `ParseRecovery` on one consistent UTF-16 predicate at both admission and worker serialization. | Deferred recovery test submitting a `SourceSnapshot` containing `U+0000`, coalescing with a `BlockDraft` edit, and settling on `WM_ENDSESSION`. |
| `RT-RT-06` | Medium | `RedTilde/Application.cpp:1302-1366`, `RedTilde/Application.Navigation.cpp:979-1058`, `RedTilde/Application.Chrome.cpp:2170-2179` | **Stale `_paperAppearance` bleeds across `SetDocument` and `SwitchWorkspaceDocument`.** Neither clears `_paperSyntax`, `_paperAppearance`, `_paperIssue`, `_paperDocumentIdentity`, `_paperDocumentPath`, or `_paperBibliography` before `SetView()` / `Layout()`, briefly applying the previous manuscript's columns/title/citations to newly opened ordinary documents. **Fix:** reset all paper state and call `_paperBibliography.Clear()` before `SetView()` / `Layout()`. | Switch from a formatted manuscript to an ordinary Markdown file and assert no stale paper layout or bibliography is applied on the first frame. |
| `RT-RT-07` | Medium | `RedTilde/ImageLoader.h:164, 209, 355-367, 383` | **`RichImageLoader` miscounts SVG memory as 0 bytes and drops SVG decoding on `NetworkFile`.** Tracks its 64 MiB completion budget via `image->Pixels().size()` (empty for SVGs) instead of `image->RetainedBytes()`, and omits the `.svg` -> `DecodeSvg` branch on `RichImageSourceKind::NetworkFile`. **Fix:** switch lines `164, 209, 383` to `image->RetainedBytes()` and route `.svg` in `NetworkFile` through `RichImage::DecodeSvg` with `RichImage::MaximumSvgBytes`. | Image loader test asserting SVG `resultBytes` accounting against the 64 MiB cap and `.svg` decoding on authorized same-share UNC paths. |
| `RT-RT-08` | Medium | `RedTilde/PaperProfile.cpp:583` | **`BibliographyPath` silently rejects extended `\\?\C:\...` local paths.** `path.root_name().native().size() == 2u` fails on `\\?\C:\...` even though `OpenPinnedDiskEntry` supports them. **Fix:** validate local drive roots via `RootNameEnd()` / explicit `X:` or `\\?\X:` check while continuing to reject UNC / `\\?\UNC\` and `DRIVE_REMOTE`. | Unit tests for `\\?\C:\...` accepted and `..`, absolute, `C:rel.bib`, ADS `refs.bib:stream`, UNC, and symlink/junction rejected. |
| `RT-RT-09` | Medium | `RedTilde/Application.cpp:1389-1390, 1446-1450`, `RedTilde/Application.Spelling.cpp:643-683` | **Early return in `Application::Changed()` on `SynchronizeMirror(true)` failure leaves stale `_spell.issues` offsets.** `ProjectVisibleSpellDecorations()` does not verify `_spell.appliedKey->sourceSnapshot.IsSameRevision(expectedSource)` for `editor == activeEditor`, so scrolling projects stale squiggle offsets onto edited text. **Fix:** guard `editor == activeEditor` with `IsSameRevision(expectedSource)` and invalidate `_spell.appliedKey`/`_spell.issues` before `SynchronizeMirror(true)`. | Split-view spelling regression test simulating `SynchronizeMirror` failure followed by scroll. |
| `RT-RT-10` | Low | `RedTilde/PaperProfile.cpp:198, 305, 447, 514, 536-540`, `RedTilde/Application.cpp:4190-4200` | (a) Line `305` uses `U+02D2` (IPA phonetic half-ring) as the superscript affiliation separator; (b) `ReadFonts` copies the entire `PaperFont` (including `request`) into child roles instead of only `.family`; (c) `ReconcilePaperProfile()` omits `Title` and `RunningHeader` from font fallback reporting; (d) `et al.`, `n.d.`, `vol.`, `no.`, `pp.` are hardcoded in C++ — either localize or document the APA/IEEE/Vancouver style exception. | Unit test verifying `request` inheritance and fallback status reporting for `Title` and `RunningHeader`. |

---

## Wave 3 — Simplifications & Unit Test Coverage

1. **Resolve dead parsed YAML fields (`RedTilde/PaperProfile.h:13-20, 63`, `PaperProfile.cpp:175-186, 790`):** Six of twelve `PaperFontRole` entries (`Abstract`, `Captions`, `Tables`, `Footnotes`, `Bibliography`, `RunningFooter`) and `PaperProfile::keywords` are parsed and validated into `PaperProfile` but never read anywhere. Wire them into `BuildPaperAppearance` or drop/defer them.
2. **Finish deferred recovery copying (`RedTilde/Application.Navigation.cpp:1126`):** `CheckpointWorkspaceRecovery()` still synchronously copies `document.state.Text()` on the UI thread for up to 63 inactive dirty documents (~32 MiB UTF-16 during `BeginClose`/`WM_ENDSESSION`). Pass `document.state.Snapshot()` via `SubmitDocument`'s `source` parameter.
3. **Prune obsolete feature-macro fallbacks (`PaperProfile.cpp:870-900`, `Application.cpp`, `Printing.cpp`, `Application.SplitView.cpp`):** Remove dead `#if ! defined(DXUI_HAS_MANUSCRIPT_TYPESETTING)` branches now that `0d5bdf6` pins the merged DxUi manuscript SDK.
4. **Add missing unit and integration coverage:**
   - Dedicated unit suite for `PaperProfile.cpp` (`ReadPaperProfile`, `ParseBibliography`, `BibAuthors`, `BibliographyPath`, `LoadPaperBibliography`, `PaperBibliographyLoader`).
   - Invalid YAML preserving prior valid `_paperAppearance` and reporting `IDS_PAPER_INVALID_LAYOUT`.
   - Strengthen `Tests/Application.Tests.Printing.cpp:116-127` (`headerHasNumber` currently checks only whether any single pixel in a top-right rectangle has `RGB < 128`).

---

## Authoritative specs expected to change

- `Specs/Editor/Editor_Markdown.md`
- `Specs/Core/Core_FileSafety.md`
- `Specs/Core/Core_Architecture.md`
- `Specs/UI/UI_DesignSystem.md`

---

## Remediation ledger (2026-12-21, branch `ej/redteam-remediation-20261221`)

All Wave 1 (`RT-RT-01`–`RT-RT-04`), Wave 2 (`RT-RT-05`–`RT-RT-10`), and bounded Wave 3 items are implemented locally and verified on `x64 Debug` (0 warnings, 0 errors):

| ID | Status | Summary & Verification |
| --- | --- | --- |
| `RT-RT-01` | Fixed | Added fail-closed `Printing::Document::allowBibliography` (`Printing.h`), set to `! _session.recovered` in `Application::Print()` (`Application.Printing.cpp`), and enforced in `ResolvePendingPaperProfile()` (`Printing.cpp`). Verified by `Editor.PaperProfile.AppLifecycleRecoverySaveAsSwitchAndFallbacks`. |
| `RT-RT-02` | Fixed | Updated `WM_PAINT` `placementPending` (`Application.cpp`) to detect paper path/recovery changes when syntax is present, and posted `PostPreparePlacement` in `CompleteFileOperation()` (`Application.FileIo.cpp`) and `RebaseWorkspacePathsAfterFileOp()` (`Application.Navigation.cpp`). Verified by `Editor.PaperProfile.AppLifecycleRecoverySaveAsSwitchAndFallbacks`. |
| `RT-RT-03` | Fixed | Rewrote `BibAuthors` (`PaperProfile.cpp`) to split case-insensitively on `and` at brace depth 0 before stripping grouping braces, preserve UTF-16 surrogate pairs in initials, trim consecutive ` .-` delimiters, and retain `firstFamily` explicitly. Verified by `Editor.PaperProfile.BibAuthorsFormattingAndUnicode`. |
| `RT-RT-04` | Fixed | Updated `ParseBibliography`/`TakeBibAtom`/`TakeBibValue`/`PaperBibliographyLoader` (`PaperProfile.cpp`, `PaperProfile.h`, `res/Resource.h`, `res/RedTilde.rc`) to skip balanced `@comment`/`@preamble`/`@string` bodies, skip oversized ignored fields without the 4 KiB cap, support `#` concatenation (with trailing-space preservation across atoms), multiline keys, `/` in keys, common LaTeX accents/escapes/wrappers, `http(s)://` DOI checks, on-disk stamp+hash reload in `PaperBibliographyLoader`, and localized diagnostics (`IDS_PAPER_BIBLIOGRAPHY_TOO_LARGE`, `IDS_PAPER_BIBLIOGRAPHY_FAILED`). Follow-up audit fix eliminated per-keystroke `.bib` disk reads via `_paperBibliographyRevalidatePending` + `WM_ACTIVATE`/save/rename triggers and a `GetFileAttributesExW` stat check before reading file bytes. Retained 128 KiB / 512-entry caps. Verified by `Editor.PaperProfile.BibTexParserFeaturesAndLimits` and `Editor.PaperProfile.BibliographyLoaderReloadOnDiskEdit`. |
| `RT-RT-05` | Fixed | Changed `ValidSnapshot` text check (`Common/Recovery.cpp`) from `IsValidUtf16` to `IsValidSourceUtf16` (keeping `IsValidUtf16` for path/origin metadata) to align admission, worker serialization, and reload parsing on `U+0000`. Verified by `Recovery.DeferredNullCharAdmissionAndRoundTrip`. |
| `RT-RT-06` | Fixed | Added `Application::ClearPaperState()` and invoked it before `SetView()`/`Layout()` in `SetDocument()` (`Application.cpp`) and `SwitchWorkspaceDocument()` (`Application.Navigation.cpp`). Verified by `Editor.PaperProfile.AppLifecycleRecoverySaveAsSwitchAndFallbacks`. |
| `RT-RT-07` | Fixed | Switched `RichImageLoader` (`RedTilde/ImageLoader.h`) byte accounting from `Pixels().size()` to `RetainedBytes()` and added `.svg` -> `DecodeSvg` with `RichImage::MaximumSvgBytes` for authorized `NetworkFile`s. Verified by `Editor.ImageLoader.SvgRetainedBytesAndNetworkPolicy` (local SVG `RetainedBytes()` accounting and unauthorized `NetworkFile` denial; live authorized SMB loopback share not exercised in this isolated run). |
| `RT-RT-08` | Fixed | Updated `BibliographyPath` (`PaperProfile.cpp`) to accept extended local `\\?\X:\` paths via `RootNameEnd()` while rejecting UNC, `\\?\UNC\`, `DRIVE_REMOTE`, `..`, absolute/rooted paths, `C:rel.bib`, and ADS `:`. Verified by `Editor.PaperProfile.BibliographyPathSecurity`. |
| `RT-RT-09` | Fixed | Invalidated `_spell.appliedKey`/`_spell.issues` only when `! SynchronizeMirror(true)` fails (`Application.cpp`, coordinator follow-up fix avoiding unconditional clearing on every `Changed()`) and gated `ProjectVisibleSpellDecorations()` (`Application.Spelling.cpp`) with `_spell.appliedKey->sourceSnapshot.IsSameRevision(activeEditor->Snapshot())`. Verified by `Editor.Spelling.ProjectionRejectsStaleRevisionAndInvalidatesOnChange`. |
| `RT-RT-10` | Fixed | Replaced `U+02D2` affiliation separator with `,` (`PaperProfile.cpp`, updated `Editor.ScientificPaperHeader` in `Tests/Application.Tests.SplitEditing.cpp`), copied only `.family` on inherited font roles in `ReadFonts`, added `Title` and `RunningHeader` to fallback reporting (`Application.cpp`), and documented APA/IEEE/Vancouver style tokens in `PaperProfile.cpp` and `Specs/Editor/Editor_Markdown.md`. Verified by `Editor.PaperProfile.FontsInheritanceAndAffiliationSeparator`, `Editor.PaperProfile.AppLifecycleRecoverySaveAsSwitchAndFallbacks`, and `Editor.ScientificPaperHeader`. |
| Wave 3 #1 | Deferred | Retained the 6 reserved `PaperFontRole` entries and `PaperProfile::keywords` per `Specs/Editor/Editor_Markdown.md`. |
| Wave 3 #2 | Fixed | Deferred inactive dirty document text copies in `CheckpointWorkspaceRecovery()` (`Application.Navigation.cpp`) via `document.state.Snapshot()`. |
| Wave 3 #3 | Fixed | Confirmed `DXUI_HAS_RICH_PAPER_LAYOUT`, `DXUI_HAS_MANUSCRIPT_TYPESETTING`, and `DXUI_HAS_POINTER_DETAILS` are unconditionally defined to `1` in the pinned `DxUi` (`d913ddae3`); removed all 61 remaining `DXUI_HAS_*` `#if` wrappers and dead `#else`/`#if ! defined(...)` fallback branches across 13 files in `RedTilde/` and `Tests/` (0 remaining occurrences). |
| Wave 3 #4 | Fixed | Added `Tests/Application.Tests.PaperProfile.h/.cpp` (registered in `RedTilde.vcxproj`, `Application.Tests.Core.cpp`, `Tests/NativeInventory.json`, `Tests/test-scopes.json`, and all 9 new cases in `Tests/native-case-catalog.json`) and strengthened `measureHeaderInk` placement assertions in `Tests/Application.Tests.Printing.cpp`. |

Post-review verification (`x64 Debug`, 0 warnings, 0 errors):
- `format.ps1 -Check`: passed (117 files).
- `validate-specs.ps1`: passed.
- `validate.ps1 -CompilerFree -Base origin/main`: passed.
- `test.ps1 -Platform x64 -Configuration Debug -Suites Editor,Recovery`: **213 passed, 0 failed** (`Recovery`: 25, `EditorContent`: 66, `EditorRichText`: 38, `EditorWorkspace`: 40, `EditorMedia`: 37, `EditorPerformance`: 4, `EditorRendering`: 3).

Remaining gates before moving this plan to `Done`:
- `x64 Release`, `x64 ASan Debug`, and `ARM64` `Debug`/`Release`/`ASan Debug` builds (and `x64` Release/ASan runtime test passes).
- Live authorized same-share UNC SVG decode test (if tested against a dedicated local share fixture).

## Verification

- `pwsh -NoProfile -File .\validate-specs.ps1`
- `pwsh -NoProfile -File .\validate.ps1 -CompilerFree -Base origin/main`
- `.\test.ps1 -Configuration Debug -Platform x64`
- `.\test.ps1 -Configuration Release -Platform x64`
- `.\test.ps1 -Configuration 'ASan Debug' -Platform x64`
- `.\build.ps1 -Configuration Debug -Platform ARM64`
- `.\build.ps1 -Configuration Release -Platform ARM64`
- `.\build.ps1 -Configuration 'ASan Debug' -Platform ARM64`

ARM64 runtime execution remains deferred under the owner's 7 November delivery scope. Do not claim pending CI or unexecuted tests as passed.

## Done criteria

- All Wave 1 (`RT-RT-01`–`RT-RT-04`) and Wave 2 (`RT-RT-05`–`RT-RT-10`) items fixed with regression tests and owning spec updates.
- Wave 3 items completed or explicitly deferred into [Scientific paper authoring and export](ScientificPaperAuthoring_2026-12-16.md).
- Move this plan to `Specs/Plans/Done/` and remove its bullet from `Specs/Plans/WIP/README.md` only once every claimed in-scope obligation closes.

## STOP conditions

- Stop and coordinate with upstream `DxUi` if a fix requires SDK behavior changes (tracked separately in the local `DxUi` audit remediation plans).
- Stop and re-check drift if `origin/main` advances across anchored lines before starting a wave.
- Never hand-edit `CHANGELOG.md`, never force-push `main`, and never weaken existing assertions to pass checks.
