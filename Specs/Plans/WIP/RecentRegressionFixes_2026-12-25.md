# Recent regression fixes (2026-12-25)

Status: **DECISION**. Drafts await owner review. No product code has changed.
Base: `12017e8` (`main`). Source: the review of changes from the five days before 2026-12-25.

Durable requirements belong in the domain specs. This plan owns order, decisions and evidence only.

## Fixes, in landing order

Each fix is one commit with its regression test. The fixes do not depend on each other.

| # | Defect | Draft fix | Regression test |
| --- | --- | --- | --- |
| 1 | Moving a file to another drive copies it, then deletes whatever is at the source path. An edit made in between is lost. A folder move has the same flaw. | File: hold the source against writers from before the copy until its removal. Folder: delete only the exact versions that were copied, and stop at a changed or new file. Keep creation and modified times. | `Files.CaseOnlyRenameAndServiceLifecycle`: edit during a file move, source with an open writer, file edited or created during a folder move, modified time. |
| 2 | Adding a word after the dictionary file was deleted saves only that word. After an external edit, earlier unsaved changes are dropped. | Deleted file: write the in-memory list back. Changed file: merge every unsaved addition and removal. One parser replaces two copies. | `Editor.SpellingAuditIgnoreOnceRemapAndMerge`: deleted file with comments; failed add and removal, then an external edit. |
| 3 | With Source active in Split view, the caret never aligns Compose, because the check needs a shared snapshot and Compose holds a text copy. | Compare with the source last mirrored into Compose. Request alignment after a queued Compose update. Drop requests that nothing can satisfy. | `Editor.SplitFaceToFaceScrollAndCaretSync`: caret move and typing in Source. |
| 4 | A folder with displayed local images cannot be renamed while the document is open. `Core_FileSafety.md` already requires that rename to work. | Let the long-lived watcher share delete access. Short pins for saving and recovery stay strict. | `Storage.ImageFileReadAndWatchOnCurrentRoot`: rename a watched folder. |
| 5 | Printing with an unusable `.bib` file fails while the file is loading, but prints without references afterwards. | Refuse in both cases with one new message. | `Editor.PrintingBibliographyFailureIgnoresLoadTiming` (new): both timings, then a repaired file. |

A sixth draft updates `Core_FileSafety.md`, `Editor_Markdown.md` and the changelog fragment. Split each part into the
commit of the fix it describes.

## Decisions for the owner

1. **Print with an unusable bibliography.** The draft refuses to print. This follows the accepted `AQ-PRINT-01b` decision
   and avoids a paper that silently lacks its references. The alternative is to print and show a warning.
2. **Deleted dictionary file.** The draft restores every word still in memory. The alternative treats deletion as a reset,
   but the running app would still accept the old words until restart.
3. **File being written by another program.** The draft refuses to move it to another drive and leaves both sides unchanged.

## Draft evidence

The drafts were compiled and run in a disposable copy, x64 Debug, against the pinned DxUi library. "Today" is `12017e8`
with the draft tests and only the test hook they need.

| Run | Today | With drafts |
| --- | --- | --- |
| Build | 0 warnings, 0 errors | 0 warnings, 0 errors |
| Storage (42 cases) | 2 failed: fixes 1 and 4 | 42 passed, twice |
| Editor (195 cases) | 3 failed: fixes 2, 3 and 5 | 195 passed, twice |
| Settings (29) and Recovery (26) | not run | all passed |

An earlier draft Editor run failed two cases. One was a mistake in the draft split test, since corrected. The other was
`Editor.FilesCutPasteConflictAndNavigationPolish` ("VK_F2 on local WorkspaceDoc opens RenameFileModal"). It passed in the
two later draft runs and in both runs of today's code. Its cause is not known.

The cross-drive tests simulate the drive boundary on one volume. No real second drive, network share or cloud folder was used.

## Known limits after these fixes

- A cross-drive move does not copy file attributes or alternate data streams, including the downloaded-from-internet mark.
- A read-only file moved to another drive is copied, but its source cannot be removed, so both copies remain.
- Windows still refuses to rename a parent of a watched image folder.
- Out of scope: bibliography formatting (`and others`, name particles, missing years), TOML outline comments, caret cost in
  large documents and the print-to-file wait.

## Gates before merge

- [ ] Owner answers the three decisions.
- [ ] Apply one fix per commit with its test and spec text.
- [ ] Explain or fix the intermittent F2 case. Repeat the Editor partition enough to judge it.
- [ ] Move one file and one folder between two real drives.
- [ ] `validate.ps1`, `format.ps1 -Check` and `Tools/Test-Changelog.ps1` pass.
- [ ] `Test-Changes.ps1 -Mode PrePush` passes: six builds, x64 tests in Debug, Release and ASan Debug.
- [ ] Move this plan to Done and remove its index entry.
