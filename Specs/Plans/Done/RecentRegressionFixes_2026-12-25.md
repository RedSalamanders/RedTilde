# Recent regression fixes (2026-12-25)

Status: **DONE** on 2026-12-25. All five fixes are implemented and tested.
Base: `12017e8` (`main`). Source: the review of changes from the five days before 2026-12-25.

Durable requirements belong in the domain specs. This plan owns order, decisions and evidence only.

## Fixes

Each fix is one commit with its regression test and spec text.

| # | Defect | Fix | Regression test |
| --- | --- | --- | --- |
| 1 | Moving a file to another drive copies it, then deletes whatever is at the source path. An edit made in between is lost. A folder move has the same flaw. | File: hold the source against writers from before the copy until its removal. Folder: delete only the exact versions that were copied, and stop at a changed or new file. Keep creation and modified times. | `Files.CaseOnlyRenameAndServiceLifecycle`: edit during a file move, source with an open writer, file edited or created during a folder move, modified time. |
| 2 | Adding a word after the dictionary file was deleted saves only that word. After an external edit, earlier unsaved changes are dropped. | Deleted file: write the in-memory list back. Changed file: merge every unsaved addition and removal. One parser replaces two copies. | `Editor.SpellingAuditIgnoreOnceRemapAndMerge`: deleted file with comments; failed add and removal, then an external edit. |
| 3 | With Source active in Split view, the caret never aligns Compose, because the check needs a shared snapshot and Compose holds a text copy. | Compare with the source last mirrored into Compose. Request alignment after a queued Compose update. Drop requests that nothing can satisfy. | `Editor.SplitFaceToFaceScrollAndCaretSync`: caret move and typing in Source. |
| 4 | A folder with displayed local images cannot be renamed while the document is open. `Core_FileSafety.md` already requires that rename to work. | Let the long-lived watcher share delete access. Short pins for saving and recovery stay strict. | `Storage.ImageFileReadAndWatchOnCurrentRoot`: rename a watched folder. |
| 5 | Printing with an unusable `.bib` file fails while the file is loading, but prints without references afterwards. | Refuse in both cases with one new message. The print worker alone decides, and rereads the file after a failed load. | `Editor.PrintingBibliographyFailureIgnoresLoadTiming` (new): both timings, then a repaired file. |

## Owner decisions (2026-12-25)

1. An unusable bibliography stops the print, with a clear message for the user.
2. Adding a word after the dictionary file was deleted restores the words still in memory.
3. A move to another drive refuses a file that another program is writing.

## Evidence

- Each regression test failed on `12017e8` with only the test hook it needs, and passes with its fix.
- `Test-Changes.ps1 -Mode PrePush` passed at the last code commit: six builds with 0 warnings and 0 errors, and 292 native
  cases plus the other native suites in x64 Debug, Release and ASan Debug. ARM64 was built, not run.
- A local probe of `PasteItem` moved files and folders between an NTFS and a ReFS drive in both directions. A file edit
  during the copy was blocked, and an edit during a folder move survived in the source.
- The Release run found a flaw in the first print draft: a remembered load failure could refuse a file already repaired.
  The final test prints a repaired file before the editor rechecks it.
- `Editor.FilesCutPasteConflictAndNavigationPolish` failed once during drafting. Its F2 step read the real keyboard. A held
  Ctrl key reproduces the same failure, and the test now uses the isolated keyboard. The original run did not record keys.
- One matrix attempt hit the 90-second `EditorContent` limit while another build used every core. A run on 2026-12-24
  already took 89 seconds, so that limit has little margin.

## Known limits after these fixes

- A cross-drive move does not copy file attributes or alternate data streams, including the downloaded-from-internet mark.
- A read-only file moved to another drive is copied, but its source cannot be removed, so both copies remain.
- Windows still refuses to rename a parent of a watched image folder.
- Out of scope: bibliography formatting (`and others`, name particles, missing years), TOML outline comments, caret cost in
  large documents and the print-to-file wait.
