# Adversarial architecture and code quality remediation (2026-12-23)

Status: **DONE**
Anchor baseline: `origin/main` at `c891b46` (PR #286 merged on 2026-12-23). The audit was first written against
`ae5d6a39f2f765b43944c91dd570253f81722626` and PR #286 head `77a6db7f278ac9308216d830dc289fbf427665a8`.

Audit scope: whole-repository static review across `Common/`, `RedTilde/`, `Tests/`, build/tooling scripts and
`Specs/`. A second pass on 2026-12-24 re-read the cited code and measured selected Windows and CRT behavior with a
standalone probe outside the repository. Neither pass built RedTilde or ran its suites, application, or printers.

Drift check before implementing each wave:

```powershell
git status --short --branch
git diff --stat c891b46..origin/main
```

Re-verify every cited `file:line` anchor and check dirty/untracked files before editing.

## Evidence levels

Every row states how far its claim has been proven. Do not promote a level without new evidence.

- **Measured**: the underlying Windows or CRT behavior was reproduced by the standalone probe. The defect itself still
  needs a failing RedTilde test.
- **Read**: the code path was confirmed by reading at the baseline; no failure was reproduced.
- **Hypothesis**: the mechanism is plausible, but the harmful outcome is unproven. Reproduce it before fixing.

Start each fix with a test that fails on the current code. If it cannot be made to fail, record that and drop the row.

## Ownership and boundaries

This plan sequences bug fixes, hardening and focused test improvements. Refactoring and build-policy work moved to
[Module decomposition and build policy](../WIP/ModuleDecompositionAndBuildPolicy_2026-12-24.md) so it cannot hold fixes open.

- Coordinates with [Five-day red-team audit remediation](../WIP/CodeReview_RedTeamRemediation_2026-12-21.md), whose Waves 1–3
  code fixes (`RT-RT-01`–`RT-RT-10`) are already merged on `main` and remain `ACTIVE` only for Release/ASan/ARM64 matrix
  gates. Its deferred Wave 3 #1 (6 parsed-but-unused `PaperFontRole` keys plus `PaperProfile::keywords`) is
  cross-referenced here rather than duplicated.
- Coordinates with [Scientific paper authoring and export](../WIP/ScientificPaperAuthoring_2026-12-16.md) for manuscript
  qualification and export work.
- Durable product requirements belong in owning `Specs/<Domain>/*.md` contracts, not only in this plan.
- Upstream `DxUi` changes remain separate producer PRs.

## Wave 1 — Teardown, shutdown, save and Split fixes

| ID | Severity | Evidence | Location | Defect and fix | Required regression coverage |
| --- | --- | --- | --- | --- | --- |
| `AQ-BUG-01` | High | Read | `RedTilde/Application.cpp:3839-3840,3870-3871`, `RedTilde/Application.Navigation.cpp:1660-1706` | `FrameHitTest` runs before the `IsClosing()` guard. `ControlHost::Detach` resets the root and frees its controls, so the raw `_closeButton`, `_modeButtons` and sibling pointers dangle during `DrainingForClose`. They are null before `BuildUi()`. **Fix:** return `DefWindowProcW` when `! IsUiAttached()`, which already covers closing. | Hidden test sending `WM_NCHITTEST` and `WM_NCLBUTTONDOWN` before `BuildUi()` and after `_host.Detach()`; run it under ASan. |
| `AQ-BUG-02` | High | Read | `RedTilde/Application.Navigation.cpp` (`ShowFilesContextMenuNow` `onClosed`), `RedTilde/Application.cpp` (`OnMenuClosed`) | The callback uses `_filesPane` before the teardown guard in `OnMenuClosed`. For `FilesCtxOpen` it also captures `ActiveEditor()` before the command can switch the active Split editor. **Fix:** guard immediately after clearing `_filesContextMenuOpen`, and pass `nullptr` as `restoreFocus` for `FilesCtxOpen`. | Close while the menu is open; open an inactive document from Split with Source active and check focus. |
| `AQ-CONC-01` | High | Read | `RedTilde/Main.cpp:566-571`, `RedTilde/Application.cpp` (`ExternalLinkWorker`) | The link worker holds a `ProcessWorkLease` across `ShellExecuteExW`. A shell handler that stalls for more than 5 s after a normal exit makes `StopWork(5000u)` fail and calls `FailContract`. **Fix:** keep best-effort shell and network tails apart from durable-I/O leases, and use `KeepForProcessTeardown()` when only those remain. | Shutdown probe with a stalled link handoff: clean exit and no crash report. A stalled durable write must still fail. |
| `AQ-CONC-02` | Low | Hypothesis | `Common/RemoteImage.cpp:125-143,165-220` | When the requester has already returned, the last `AddressResolution` reference drops inside its Winsock callback and calls `WSACleanup` there. No failure has been shown. **Fix, if reproduced:** own `WSAStartup`/`WSACleanup` outside the callback. | Cancelled DNS lookup stress test. |
| `AQ-PR286-01` | High | Read | `RedTilde/Application.SplitView.cpp:435-545` | Both binary searches in `ApplySplitScrollSync` `break` when geometry is unavailable, then continue from a partial `lo` and can set `resolved = true` at the wrong block. **Fix:** record the aborted search and use the anchor fallback. | Split sync with unavailable mid-document geometry uses the anchor fallback and does not snap to the top. |
| `AQ-PR286-02` | Medium | Read | `RedTilde/Application.SplitView.cpp:435-545`, `RedTilde/Application.cpp:1849,2109-2128` | The search computes four spans and an atomic probe per step but compares only the driver top. `IsCaretInTable()` scans all elements and nodes on selection changes. **Fix:** add a driver-top lookup and reuse `CurrentBlockResourceAt` or a binary search. | Counter showing no linear scan on caret movement; paired performance evidence before claiming an improvement. |
| `AQ-SEC-02` | High | Measured | `Common/PathSecurity.h:162-240`, `Common/FileOps.cpp:118-133` | An existing path of `MAX_PATH` or more opened without `\\?\` returns `ERROR_PATH_NOT_FOUND` when system long paths are off, despite the `longPathAware` manifest. With `allowMissingTarget`, a long final target then passes the reparse check. A long intermediate ancestor already fails closed. The component check also accepts `:<>"\|?*`. **Fix:** normalize to `\\?\` or `\\?\UNC\`, reject those characters, and pass `allowMissingTarget = false` for reveal. | Long-path surrogate rejection and `file.md:ads` rejection, with `LongPathsEnabled` off. |
| `AQ-SEC-01` | Medium | Measured | `Common/PathSecurity.h:290,390,408`, `Common/Storage.cpp:304,496` | A pin that shares delete does not stop the pinned folder being renamed. `OpenPinnedDiskEntry` hard-codes that sharing for a final directory, so changing only the `WriteBytesAtomicImpl` argument has no effect. **Fix:** pin directories with `FILE_SHARE_READ \| FILE_SHARE_WRITE` and no `FILE_SHARE_DELETE`. **Do not use `FILE_SHARE_READ` alone:** in the probe it made `ReplaceFileW` (1175) and `MoveFileExW` (32) inside the pinned folder fail. | Pinned parent refuses rename while save, replace and a move into the folder succeed. Do not claim reparse protection from sharing: an empty folder still accepted a junction through `FILE_WRITE_ATTRIBUTES` in every mode; a non-empty one refused it (145). |
| `AQ-FILEIO-01a` | High | Read | `Common/FileOps.cpp:1239-1250` | A single-file cross-volume Move uses `MOVEFILE_COPY_ALLOWED`, which bypasses `MaximumCopyBytes`, cancellation, flushing and the target version check. **Fix:** try a same-volume rename without that flag, then fall back to `CopyFileByHandles` and delete the source by handle. | Cross-volume move cap, cancellation and target-version tests. |
| `AQ-FILEIO-01b` | Low | Read | `Common/FileOps.cpp:643-753` | `DeleteDirectoryBounded` checks cancellation once per directory, not per file. **Fix:** check in the file loop. | Cancel during deletion of a folder with many files. |
| `AQ-FILEIO-01d` | Low | Hypothesis | `Common/FileOps.cpp:643-753` | `DeleteDirectoryBounded` verifies an opened handle, then deletes by path, so a parent folder swapped in between could redirect the delete. Deleting while the handle is open succeeded on NTFS; exFAT, FAT32 and SMB were not tested. **Fix, if reproduced:** delete through the verified handle with `FileDispositionInfo`. | Parent swapped between the check and the delete; folder deletion on exFAT and SMB. |
| `AQ-FILEIO-01c` | Medium | Read | `Common/FileOps.cpp:383-395` | Replacing through `FileRenameInfoEx` with POSIX semantics has no fallback where the file system refuses it, and the copy paths are not extended for long names. **Fix:** add a `FileRenameInfo` or `ReplaceFileW` fallback and use `ExtendedWin32Path`. | Injected unsupported-rename fallback and long-path copy tests. |
| `AQ-FILEIO-02b` | Medium | Read | `Common/Storage.cpp:558-560` | The staging name adds about 35 characters to the parent path without `ExtendedWin32Path`, so a file that opens near `MAX_PATH` can fail to save. The original is kept. **Fix:** extend the staging, metadata and replacement paths together. | Open and save a document whose own path is below `MAX_PATH` while its staging path is above it. |
| `AQ-DATA-01` | Medium | Read | `Common/Storage.cpp:700-712`, `RedTilde/AsyncFiles.h:128-143,166-174` | Save As and conflict checks read the existing target under `DefaultDocumentBytes`, about 1 MiB (`4 * 262144 + 4096`). A larger target is refused with the file-too-large message. No data is lost. **Fix:** compare identity and size first, then use a streaming hash or metadata for oversized targets. | Save over an existing 2 MiB file, and resolve a conflict after the disk file grows beyond the limit. |
| `AQ-CRASH-01` | High | Measured | `Common/CrashHandler.cpp:274-278` | After a stack overflow, `MiniDumpWriteDump` on the faulting thread produced a 0-byte dump and no report. **Fix:** write SEH dumps from a pre-created helper thread, as `DxUiFailureHost` does, and reserve stack with `SetThreadStackGuarantee`. | Isolated stack-overflow probe that requires a readable dump and the pending marker. |
| `AQ-CRASH-02` | Low | Read | `Common/CrashHandler.cpp:321-326,358-365` | A trailing separator survives `lexically_normal`, so a long crash directory gives `\\?\...\\RedTilde-report-...`. `RetainRecentCrashReports` does not extend its path. **Fix:** strip the separator and use `ExtendedWin32Path`. | Trailing-separator and long crash-directory probes. |
| `AQ-DATA-02` | High | Hypothesis | `RedTilde/Printing.cpp` (`print->Close()` to `output.Publish`) | File-port output is published straight after `ID2D1PrintControl::Close()`. `Publish` checks only that the stream is not empty, so an asynchronous driver could still be writing. **First:** reproduce with Microsoft Print to PDF. **Fix, if reproduced:** wait for `IPrintDocumentPackageStatusEvent` completion or cancellation, propagate failure, and cancel `target` before releasing `print`. | Status-sink failure, cancellation order and a complete multi-page PDF. |

## Wave 2 — Contained correctness, privacy and hardening

| ID | Severity | Evidence | Location | Defect and fix | Required regression coverage |
| --- | --- | --- | --- | --- | --- |
| `AQ-SEC-04` | Medium | Read | `RedTilde/Application.cpp` (`SupportedExternalLink`, `RequestOpenLink`) | Links of up to 2048 units are cut to 512 in the confirmation, and `http(s)` userinfo is allowed, so a long `user@` prefix can hide the real host. `mailto:` query keys are not checked. The user must still confirm. **Fix:** reject `@` in the authority, show the parsed host separately, and allow only `subject`, `body`, `cc` and `bcc`. | Userinfo links over 512 units, valid links and disallowed `mailto:` keys. |
| `AQ-SEC-05` | Medium | Read | `RedTilde/GitHubService.cpp:277-287,328,354,457`, `Common/CredentialStore.h:12`, `Common/GitHubClient.cpp` | `activeToken` is set before `credStore->Write`. If the write fails, the UI shows a failed sign-in while the service keeps using the token. Tokens of 1281–4096 characters always fail to store. **Fix:** persist before committing, and share one length limit. | Injected `Write` failure and a 1281-character token leave the UI and service signed out. |
| `AQ-SEC-03` | Low | Read | `Common/GitHubClient.cpp:296-303`, `RedTilde/GitHubService.cpp:30-34,378-396`, `RedTilde/Application.WorkspaceOps.cpp:868` | Device-flow responses and codes are not scrubbed everywhere. Shipped builds cannot reach this: `DefaultGitHubDeviceClientId` is empty. `MemoryCredentialStore` serves only captures and tests. **Fix before a client ID ships:** scrub the transfer buffer, response body, device code and OAuth JSON allocations. | Scrubbing tests; a check that a non-empty default client ID requires them. |
| `AQ-SEC-06` | Low | Read | `Common/BitmapAssets.cpp:60,114-119`, `RedTilde/GitHubService.cpp:378,427`, `Common/GitHubClient.cpp:389-390` | Hardening only. Bitmap assets check only the last folder for reparse points and accept any WIC decoder. `deviceClientId` is not encoded, but is empty in shipped builds. The `gh` pipe name is predictable, though first-instance and remote-client protections are present. **Fix:** pin the asset folder, request the BMP decoder, encode the ID and randomize the pipe suffix. | Asset ancestor-reparse and decoder tests; encoding and pipe tests. |
| `AQ-BUG-04` | Medium | Read | `RedTilde/GitHubService.cpp:679-755`, `RedTilde/Application.WorkspaceOps.cpp:969-976,1244-1267`, `RedTilde/Application.h:655-666` | A `FetchRepoTree` result matches only owner and repository, so an older branch can show briefly and clear `loading` early. One worker drains a FIFO queue, so results do not arrive out of order. `ShowOpenGitHubModal` also submits `LoadSavedAccount` directly via `_github.Submit` instead of `SubmitGitHubAccountRequest`, and `PollDeviceFlow` authorization does not advance `_githubAccountIntent`, so an earlier queued completion/401 can race a newer modal open or Device Flow sign-in. `_collapsedGitHubRepos` is case-sensitive. The worker posts to a copied `HWND` after releasing the lock. **Fix:** match `requestId`, route `LoadSavedAccount` / advance `_githubAccountIntent` on Device Flow authorization, use `OrdinalIgnoreCaseLess`, and post under the lock as `AsyncFiles` does. | Two queued branch requests never show the first tree as current; interleaved account/Device Flow completions; case-differing collapse state. |
| `AQ-BUG-05` | Medium | Read | `RedTilde/Application.Chrome.cpp` (`syncRail` in `Layout`) | With reduced motion, `StartCollapse` calls back synchronously and can re-enter `Layout()` through `RefreshFiles`. The outer pass then continues with stale values because it captures `layoutRequest` only afterwards. **Fix:** capture it before `syncRail` and return when superseded. | Hidden reduced-motion test that forces a nested layout and checks final bounds. |
| `AQ-BUG-06` | Low | Read | `RedTilde/Application.Chrome.cpp`, `RedTilde/Application.SplitView.cpp:163` | Several DxUi callbacks do not use `RunUiAction`. An exception there ends the process through `std::terminate`; `RunUiAction` also ends it, but keeps the original failure context. This improves diagnostics, not survival. **Fix:** bind callbacks through one shared helper. | Source check that UI callback bindings use the helper. |
| `AQ-BUG-07a` | Medium | Read | `RedTilde/Application.cpp:572-593` | Diagram fullscreen can overwrite the saved `normalBounds`. A maximized window should keep its flag because the style change preserves `WS_MAXIMIZE`. **Fix:** skip recording while `_diagramFullscreen` is set. | Close from fullscreen, starting normal and maximized. |
| `AQ-BUG-07b` | Low | Read | `RedTilde/Application.cpp:2457,3079-3084` | `ExecuteCommand` has no `sequentialSaveActive` check. Keyboard shortcuts and the editor context menu are already blocked, so check the remaining toolbar and pane routes first. The single-item confirmation also updates its checkbox without the sync flag. **Fix:** add the guard in `ExecuteCommand` and set the flag. | Toolbar command during sequential save on close. |
| `AQ-BUG-07c` | Medium | Read | `RedTilde/Application.WorkspaceOps.cpp` (`FileOpCompleted`) | A paste collision stops draining results, and leaving the conflict dialog does not resume it. **Fix:** post `FileOpReady` when the dialog closes. | Another operation completes while a collision dialog is open, then the user cancels. |
| `AQ-BUG-07d` | Medium | Read | `RedTilde/Application.FileIo.cpp:783-809`, `RedTilde/ImageLoader.h:94-112` | `Submit` refuses a whole batch when more than 32 jobs would be queued. `ServiceImages()` has already taken the requests and ignores the result. **Fix:** keep the unsubmitted requests until slots are free. | Document with more than 32 distinct images. |
| `AQ-FILEIO-02a` | Medium | Read | `Common/Storage.cpp:280-290`, `Specs/Core/Core_FileSafety.md:51-53` | `ReadBytes` accepts relative paths although the contract requires `E_INVALIDARG`. **Fix:** add the absolute-path check and refuse non-disk handles. | Relative and device-path rejection. |
| `AQ-FILEIO-02e` | Medium | Read | `Common/Recovery.cpp:365-435` | The V2 envelope reader ignores wrong types for `order`, `active`, `bom`, `generation` and `stamp` fields, although the contract calls the envelope strict. A malformed `bom` silently loses the BOM. **Fix:** reject a present field with the wrong type; keep absent optional fields valid. | Malformed-field quarantine and older valid envelopes. |
| `AQ-FILEIO-02x` | Low | Read | `Common/Storage.cpp:770-777`, `Common/Recovery.cpp:96-105,139,808-815`, `Common/Settings.cpp:57-65`, `RedTilde/AsyncFiles.h:199-204`, `Common/Files.cpp:1245-1247`, `Common/FileOps.cpp:755-782` | Robustness only: the replacement retry applies stricter link and reparse rules than its caller and reports a conflict; recovery folders are not reparse-checked; `RecoveryService::Initialize` closes prior state before validating; a same-millisecond settings backup collision skips the reset but keeps the file; `AsyncFiles::Initialize` drops prior state; three `noexcept` helpers lack the allocation boundary. **Fix:** take each with nearby work. | A focused test for each part that is changed. |
| `AQ-PROOF-01a` | Medium | Read | `Common/DocumentInfo.cpp:62-134` | The heading scan does not skip front matter, so a YAML `# comment` appears in the outline. **Fix:** skip the front-matter block. | Front matter with comments, followed by real headings. |
| `AQ-PROOF-01e` | Low | Read | `Common/DocumentInfo.cpp:62-67` | The word count treats every UTF-16 unit from `U+2E80` up as a word character. `U+3000` and CJK punctuation therefore do not separate words, and an emoji alone counts as one. **First:** decide in `Editor_Markdown.md` how CJK text and emoji are counted. **Fix:** exclude spaces, punctuation and symbols to match. | `U+3000`, CJK punctuation and emoji cases under the chosen rule; Greek and Cyrillic counts unchanged. |
| `AQ-PROOF-01b` | Medium | Read | `Common/CustomDictionary.cpp:631-648`, `RedTilde/Application.Spelling.cpp:1591-1598` | `IgnoreOnce` stores a source offset that is never moved, in a list with no limit, so an edit before the word flags it again. It also advances the dictionary generation, which discards a running check for that revision without scheduling another. **Fix:** remap offsets on edits, cap the list, and either keep the generation or always reschedule. | Ignore once, then type before the word; ignore once during a running check. |
| `AQ-PROOF-01c` | Medium | Read | `Common/CustomDictionary.cpp:512-560` | If the dictionary file changes outside RedTilde, later writes fail against the old `_stamp` until it is loaded again. Added words last only for the session and the user is told each time. **Fix:** reload, merge and retry once. | External edit followed by Add word keeps both changes. |
| `AQ-PROOF-01d` | Low | Read | `RedTilde/Application.Spelling.cpp:370-401,1390`, `RedTilde/SpellService.cpp:13-29,619-639`, `Common/CustomDictionary.cpp:512-560` | UI-thread and worker cost, not yet measured: durable dictionary writes of up to 4 MiB, a word-set copy per check (up to 100,000 words), a full source copy in Compose only to read front matter, a suggestion wait of up to 500 ms, an unneeded dictionary generation in the cache key, and repeated secondary-language checks. **Fix:** measure, then change only what matters. | Paired spelling measurements; deduplication test if changed. |
| `AQ-PRINT-01a` | Low | Hypothesis | `RedTilde/Application.Printing.cpp:212-224`, `RedTilde/Printing.cpp:771-796` | A changed collate choice is sent for one copy, and a driver that normalizes it would fail the job with `ERROR_NOT_SUPPORTED`. No such driver has been shown. **Fix:** omit collate for one copy. | One-copy job with collate changed. |
| `AQ-PRINT-01b` | Medium | Read | `RedTilde/Printing.cpp:281-283` | Printing ignores `LoadPaperBibliography` errors, so a paper can print without references and without notice. **Fix:** pass the error to the print result. | Missing and unreadable `.bib` during print. |
| `AQ-PRINT-01c` | Medium | Read | `RedTilde/PaperProfile.cpp:535-590` | A trailing accent escape such as `\'}` takes the closing delimiter as its target. **Fix:** do not consume an unescaped closing `}` or `"`. | Trailing accent in braced and quoted values, with the next entry intact. |
| `AQ-PRINT-01d` | Medium | Read | `RedTilde/PaperProfile.cpp` (`ReadBibliography`, `PaperBibliographyLoader::Request`) | The file time is read after the bytes, so a write between them can make a later check skip the new content when its size is equal. A revalidation request is dropped while the worker is busy. **Fix:** read the stamp from the opened handle, and latch one pending revalidation. | Same-size rewrite between read and stamp; revalidation during a running read. |
| `AQ-PRINT-01e` | Low | Read | `Common/ProseExtractor.cpp:283-300` | A comment after a quoted `lang:` value stays in the value, so the language is not recognized. **Fix:** end the value at its closing quote. | `lang: "en" # note` in YAML front matter. |
| `AQ-PRINT-01f` | Low | Read | `RedTilde/Printing.cpp:369-396,400-440` | `Paginate` asks the editor for source rectangles once per heading, row, image, diagram and math element. The cost on long documents is not measured. **Fix:** measure a long table-heavy print first, then reuse line metrics if it matters. | Paired print-preparation timing; unchanged page breaks. |
| `AQ-PERF-01` | Low | Read | `RedTilde/Application.Chrome.cpp:2162-2222,2485,2831-2834,2936`, `RedTilde/Application.cpp:4664-4716` | `Layout()` rebuilds appearances, updates theme buttons with the drawer hidden and syncs both rails twice. `RefreshRightRailDots()` formats up to 128 tooltips when the current heading changes, even with the rail hidden. Repeated setters may already be cheap in DxUi. **Fix:** measure first, then skip hidden and unchanged work. | Paired Release replay and layout counters. |
| `AQ-BUG-03` | Low | Measured | `RedTilde/SpellService.cpp:355,427-429` | The spelling STA waits without pumping messages, which can delay cross-apartment COM calls. The probe found only a message-only COM window on such a thread, so the earlier `WM_SETTINGCHANGE` hang claim does not hold. **Fix:** use `MsgWaitForMultipleObjectsEx` and drain messages. | Posted message is handled while idle, and shutdown stays clean. |

## Wave 3 — Contracts and scoped tests

| ID | Severity | Evidence | Location | Defect and fix | Required regression coverage |
| --- | --- | --- | --- | --- | --- |
| `AQ-SPEC-01` | Medium | Read | `capabilities.json:7,149`, `Specs/Core/Core_Settings.md:80`, `RedTilde/Main.cpp:228-235`, `package.ps1:174-194`, `Specs/Core/Core_CrashHandling.md`, `Specs/Core/Core_Architecture.md`, `Specs/Plans/WIP/README.md`, `Specs/Plans/WIP/CodeReview_RedTeamRemediation_2026-12-21.md:98,101` | Two contracts say `65536` units while the pinned SDK allows `262144`. `--diagram-clipboard-probe` is missing from the production refusal list, the package smoke and the crash contract. The architecture contract omits `Application.Diagram.cpp` and `PaperProfile`. Five index bullets lack their colon. Two commands say `ASanDebug` instead of `'ASan Debug'`. **Fix:** reconcile each, and check capacity parity in `validate.ps1`. | `validate-specs.ps1`, `validate.ps1`, and a Release refusal smoke that exits `2`. |
| `AQ-TEST-01` | Medium | Read | `Tests/test-scopes.json:130-141,365-368,447-459,674` | The `DesignRefresh`, `Files` and `PaperProfile` rules omit `Recovery` although those files register six `Recovery.*` cases. `Test-MathSampleCaptures.ps1` matches only the general `Tooling` rule and does not select `Captures`. The two `docs/examples` rules are redundant but harmless. **Fix:** add the scopes, remove the duplicate, and check test prefixes against the rules. | `Tooling.Tests.ScopedTesting.ps1` plus `validate.ps1` with no unmapped prefix. |
| `AQ-TEST-02` | Low | Read (sleep loop only) | `Tests/Application.Tests.Core.cpp:1263-1297`, `Tests/test-scopes.json:632-636` | `Recovery.ContinuousTypingCannotStarveCheckpoint` waits 6.2 s because it proves the real five-second deadline. `RedTilde/**` selects every scope. **Fix:** inject the clock or interval for most coverage while keeping one proof of the production deadline, and narrow scopes only for proven leaf modules. | Scoped runner explains each narrowed scope; the production deadline stays covered. |

## Deferred cross-reference

- **Unused `PaperProfile` fields (`PaperProfile.h:8-22,53`, `PaperProfile.cpp:173-196,1517`):** Six of twelve `PaperFontRole` entries (`abstract`, `captions`, `tables`, `footnotes`, `bibliography`, `running-footer`) and `keywords` are parsed and validated without effect. Tracked under [CodeReview_RedTeamRemediation_2026-12-21.md](../WIP/CodeReview_RedTeamRemediation_2026-12-21.md) (Wave 3 #1) and [ScientificPaperAuthoring_2026-12-16.md](../WIP/ScientificPaperAuthoring_2026-12-16.md): either wire them into rendering/byline or diagnose them explicitly as unsupported.

## Checked and rejected hypotheses

From the first pass, not repeated in the second:

- **SSRF / IPv4-mapped IPv6 / DNS rebinding / redirect bypasses in `Common/RemoteImage.cpp`:** Numeric IP pinning via `WINHTTP_OPTION_RESOLUTION_HOSTNAME`, private/reserved/mapped-IPv4 filtering, TLS 1.2/1.3, disabled redirects/cookies/auth/proxy, `identity` encoding check, and 16 MiB cap are intact.
- **`Authorization` header leakage on cross-origin redirect or weakened TLS in `Common/GitHubClient.cpp`:** Host is pinned to `api.github.com`/`github.com`, TLS 1.2/1.3 enforced with no `SECURITY_FLAG_IGNORE_*`, redirects/cookies/autologon disabled, and CR/LF/CTL rejected.
- **Scheme smuggling in `SupportedExternalLink` and remote SVG decoding in `ImageLoader.h`:** `RemoteHttp` decodes strictly via WIC raster, never `DecodeSvg`. Host truncation and `mailto:` keys are tracked in `AQ-SEC-04`.
- **`Common/JsonHelpers.h`, `Common/CrashHandler.cpp` fault-path allocations and `dbghelp.dll` preloading, `Common/DirectoryWatch.h` overlapped drain and bounds checks, `RedTilde/BitmapPaste.h` phase machine, `RedTilde/KeyboardState.h` restoration:** no defect found.
- **Repo-wide C++ hygiene:** no manual `->Release()`, raw `delete`, `TODO`/`FIXME`/`HACK`, `catch (...)`, dead `Resource.h` IDs, or `Common/` -> `RedTilde/` reverse layering.

Claims from the first version of this plan, rejected on 2026-12-24:

- **The crash filter runs `DllMain` in the corrupted process:** a main-thread access violation whose filter returned `EXCEPTION_EXECUTE_HANDLER` ran no process-detach callback in the probe.
- **A worker-thread crash can leave the process running:** with the same filter result, faults on a raw thread, a CRT thread
  and a threadpool callback each ended the whole process with `0xC0000005` (x64). `TerminateProcess` in the filter would be
  harmless but fixes no demonstrated failure.
- **A second faulting thread waits 10 s and fails:** the wait is deliberate. It lets the first thread finish its dump before
  the process ends.
- **Cyrillic, Greek and Arabic count as zero words:** `iswalnum` accepted them, and `ï` and `é`, in the default C locale with both the static and DLL CRT. `Editor.DocumentPositionIndexAndNewlineFacts` also covers Greek. The separate `U+2E80` rule is tracked in `AQ-PROOF-01e`.
- **The dictionary accepts `U+00A0` and `U+3000`:** `iswspace` classifies both as spaces, so such words are already rejected.
- **Deleting through open handles causes sharing violations:** the handles share delete access, and both `DeleteFileW` and `RemoveDirectoryW` succeeded in the probe. This covers NTFS only; the remaining question is tracked in `AQ-FILEIO-01d`.
- **GitHub results arrive out of order:** one worker drains one FIFO queue.
- **Print rejects valid `---` fences with trailing spaces:** the pinned DxUi grammar accepts only an exact marker, so print already agrees with the editor.
- **BibTeX skipping must ignore braces inside quotes:** BibTeX requires balanced braces there, so counting them is correct for brace-delimited entries.
- **Prose boundaries overshoot inside skipped ranges:** only formatting delimiters are skipped, and no reachable line start inside one was found.
- **`UpdatePaperSettings` reads an empty selection:** the orientation and duplex boxes are visible only after a value has been selected.
- **Single `WriteFile` calls are unsafe:** those payloads are bounded far below `DWORD` range, and short writes are detected.
- **A cleared window placement writes `{}`:** no current code path clears `windowPlacement`.
- **`AGENTS.md` is wrong about the read-only Split mirror:** it matches `Editor_Markdown.md` and `UI_DesignSystem.md`.

## Scope not examined

- RedTilde builds, suites, ASan probes and live Windows printer/PDF driver behavior were not run.
- The probe ran on one x64 Windows 11 machine with NTFS; other file systems and ARM64 were not measured.
- Binary brand assets (`res/RedTilde.ico`, `res/RedTilde.png`), `.ci-engine` internals, and historical `Measurements/` archives were not audited.

## Authoritative specs expected to change

- `Specs/Core/Core_Architecture.md`
- `Specs/Core/Core_FileSafety.md`
- `Specs/Core/Core_CrashHandling.md`
- `Specs/Core/Core_Settings.md`
- `Specs/Core/Core_PerformanceAndResources.md`
- `Specs/Editor/Editor_Markdown.md`
- `Specs/Testing/Testing_Validation.md`
- `capabilities.json`

## Verification

Run the applicable checks for each implemented wave (PowerShell 7):

```powershell
pwsh -NoProfile -File .\validate-specs.ps1
pwsh -NoProfile -File .\validate.ps1 -CompilerFree -Base origin/main
pwsh -NoProfile -File .\Tools\Test-Changelog.ps1
pwsh -NoProfile -File .\format.ps1 -Check
pwsh -NoProfile -File .\Test-Changes.ps1
pwsh -NoProfile -File .\Test-Changes.ps1 -Mode PrePush
pwsh -NoProfile -File .\test.ps1 -Configuration 'ASan Debug' -Platform x64
```

For performance-sensitive changes, run paired Release baselines (`performance-paired.ps1`) on the same fixture before
claiming non-regression. Focus-taking interactive tests (`DesignInteractive`) require desktop-owner agreement to the
time. ARM64 runtime execution remains deferred under the owner's 7 November delivery scope.

## Remediation ledger (2026-12-24)

Waves 1–3 plus `AQ-BUILD-02c` and `AQ-BUILD-03` from [Module decomposition and build policy](../WIP/ModuleDecompositionAndBuildPolicy_2026-12-24.md) were implemented and verified on branch `ej/architecture-quality-audit-remediation-20261224` (from `origin/main` `c891b46`).

| ID | Disposition | Summary and verification |
| --- | --- | --- |
| `AQ-BUG-01` | Fixed | `FrameHitTest` and `WM_NCHITTEST`/`WM_NCLBUTTONDOWN` guard `!IsUiAttached()`. Verified in `Editor.AuditTeardownSplitLinksAndModals` (including ASan Debug). |
| `AQ-BUG-02` | Fixed | `ShowFilesContextMenuNow` `onClosed` guards `!IsUiAttached() || IsClosing() || IsSessionEnding()` and passes `restoreFocus = nullptr` for `FilesCtxOpen`. |
| `AQ-CONC-01` | Fixed | `ProcessWorkKind::Durable` vs `BestEffort`; `ProcessWork::Wait` returns `S_FALSE` on timeout when only `BestEffort` remains; `Main.cpp` calls `KeepForProcessTeardown()`. Verified in `Settings.AuditProcessWorkAndCrashPaths` (`best-effort-drain` + existing `worker-drain`). |
| `AQ-CONC-02` | Hardened | Process-scoped Winsock initialization in `Common/RemoteImage.cpp` avoids calling `WSACleanup()` inside `AddressResolution::Completed`. |
| `AQ-PR286-01` | Fixed | `ApplySplitScrollSync` records `searchAborted` on unavailable mid-document geometry and falls back cleanly. |
| `AQ-PR286-02` | Fixed | Lightweight `driverTopFor` lookup in `ApplySplitScrollSync`; `IsCaretInTable()` uses `syntaxCache` / `CurrentBlockResourceAt` / top-level sibling walk. Verified in `Editor.AuditTeardownSplitLinksAndModals`. |
| `AQ-SEC-02` | Fixed | `VerifyPathNoSurrogateReparse` normalizes to extended paths and rejects `:<>"\|?*`; reveal passes `allowMissingTarget = false`. Verified in `Storage.AuditHardeningPathSecurityAndLongStaging`. |
| `AQ-SEC-01` | Fixed | Pinned directories use `FILE_SHARE_READ \| FILE_SHARE_WRITE` without `FILE_SHARE_DELETE`. Verified in `Storage.AuditHardeningPathSecurityAndLongStaging`. |
| `AQ-FILEIO-01a/b/c/d` | Fixed | Single-file Move drops `MOVEFILE_COPY_ALLOWED` with `CopyFileByHandles` + cap + `FileDispositionInfo` fallback; `DeleteDirectoryBounded` checks cancel per file and deletes by handle; `CopyFileByHandles` and `WindowsWorkspaceFileOps::PasteItem` (`normDir`, `sourcePath`, `destination`, `candidate`) use `ExtendedWin32Path` + `FileRenameInfo` fallback. Verified in `Storage.AuditHardeningPathSecurityAndLongStaging`. |
| `AQ-FILEIO-02b` | Fixed | `WriteBytesAtomicImpl`, `CheckGuardedName`, `RefreshPublishedTimestamp`, and both `MoveFileExW` paths use `ExtendedWin32Path`. Verified in `Storage.AuditHardeningPathSecurityAndLongStaging`. |
| `AQ-DATA-01` | Fixed | `ObserveFileStamp` streaming-hash/identity observer handles oversized targets; `WriteBytesAtomicImpl` compares identity and size before reading. Verified in `Storage.AuditHardeningPathSecurityAndLongStaging` (2 MiB overwrite) and `Files.AsyncFilesPhaseTransitionsAndCancelLoad`. |
| `AQ-CRASH-01` | Fixed | Pre-created `SehDumpWriter` thread + `SetThreadStackGuarantee(65536)` + `Interlocked*` handoff (ARM64 `C4746`-clean) + re-entrant handle reuse in `InstallCrashHandler`. Verified in `Settings.AuditProcessWorkAndCrashPaths` (`stack-overflow` non-ASan isolated child producing readable `.dmp` + `pending.txt`). |
| `AQ-CRASH-02` | Fixed | `InstallCrashHandler` strips trailing separators; `RetainRecentCrashReports` uses `ExtendedWin32Path`. Verified in `Settings.AuditProcessWorkAndCrashPaths` and `Crash` suite. |
| `AQ-DATA-02` | Hardened | `PackageStatusSink` (`IPrintDocumentPackageStatusEvent`) attached in `RedTilde/Printing.cpp`, waits for completion/cancellation before `output.Publish`, cancels target before releasing `print`. Live Microsoft Print to PDF hardware was not exercised in this automated pass. |
| `AQ-SEC-04` | Fixed | `SupportedExternalLink` rejects `@` in `authoritySpan`, `\` in `http(s)`, and non-allowlisted `mailto:` query keys; `FormatLinkConfirmationTarget` surfaces parsed origin/recipient. Verified in `Editor.AuditTeardownSplitLinksAndModals`. |
| `AQ-SEC-05` | Fixed | `GitHubService` rolls back `activeToken` on `credStore->Write` failure; token limits unified to `MaximumCredentialSecretChars` (`1280`). Verified in `Editor.GitHubAuditRequestMatchingAndCredentialLimits` and `Editor.GitHubGhCliHardenedImport`. |
| `AQ-SEC-03` | Hardened | Transfer buffer/response/device-code scrubbing, `~MemoryCredentialStore()`, and zeroing `yyjson_alc` for `ParseGitHubDeviceCodeJson`/`ParseGitHubDevicePollJson`. |
| `AQ-SEC-06` | Hardened | `BitmapAssets` uses `EnsurePinnedDiskDirectory` and `GUID_ContainerFormatBmp`/`GUID_VendorMicrosoftBuiltIn`; `deviceClientId` percent-encoded; `CoCreateGuid` pipe suffix. |
| `AQ-BUG-04` | Fixed | `pendingTreeRequestId`, `_githubAccountIntent` routing on `LoadSavedAccount`/`PollDeviceFlow`, `OrdinalIgnoreCaseLess` on `_collapsedGitHubRepos`, `PostMessageW` under lock. Verified in `Editor.GitHubAuditRequestMatchingAndCredentialLimits` (case-insensitive collapse + FIFO `FetchRepoTree` `requestId` & branch ordering). |
| `AQ-BUG-05` | Fixed | `layoutRequest` captured and `updateRailBounds` run before `syncRail` in `Application.Chrome.cpp`. |
| `AQ-BUG-06` | Fixed | Editor callbacks in `Application.Chrome.cpp` and `Application.SplitView.cpp` wrapped in `RunUiAction`. |
| `AQ-BUG-07a/b/c/d` | Fixed | `RecordWindowPlacement` skips `_diagramFullscreen`; `ExecuteCommand` blocks during `sequentialSaveActive`; single-item confirmation sets `_syncingSaveConfirmChecks`; `SetActiveOverlay` re-posts `FileOpReady` on `FileConflictModal` exit; `ImageLoader::Submit` supports partial acceptance retaining unsubmitted requests. Verified in `Editor.AuditTeardownSplitLinksAndModals` (32-image drain, placement, command block, `FileOpReady`) and `Editor.PaperProfile.AuditBibEscapesProseLangAndPrintErrors` (40 live requests -> 32 accepted). |
| `AQ-FILEIO-02a/e/x` | Fixed | `ReadBytes` checks `is_absolute()` + `FILE_TYPE_DISK`; strict V2 recovery field type checks; `RecoveryService::Initialize` validates/stages before `Close()`; `SaveRecoveryProtection::Admit` pins Recovery root; `Scan` uses `ReadBytesNoReparse`; `BackupPathFor` retries on collision; `bad_alloc` boundaries added on `MultiFolderFilesService::Refresh` and `TryAdmitExecutablePath`. Verified in `Storage.AuditHardeningPathSecurityAndLongStaging` and `Recovery.AuditStrictV2TypesAndInitSafety`. |
| `AQ-PROOF-01a` | Fixed | `AnalyzeDocument` skips YAML front matter during heading scan. Verified in `Editor.PaperProfile.AuditBibEscapesProseLangAndPrintErrors`. |
| `AQ-PROOF-01e` | Fixed | Word count uses `GetStringTypeW(CT_CTYPE1)` (`C1_ALPHA \| C1_DIGIT`, excluding whitespace/punctuation/controls/surrogate emoji) and is documented in `Specs/Editor/Editor_Markdown.md`. Verified in `Editor.DocumentPositionIndexAndNewlineFacts`. |
| `AQ-PROOF-01b` | Fixed | `IgnoreOnce` capped at 2048, stops bumping `_generation`, and remaps/clears offsets on edits via `SourceSnapshot::ChangedRangeFrom` (zero overhead when unused). Verified end-to-end in `Editor.SpellingAuditIgnoreOnceRemapAndMerge` (live edit shifts offset `6 -> 13` + unit cap/clear checks). |
| `AQ-PROOF-01c` | Fixed | `CustomDictionary::PersistLocked` reloads, merges, and retries once on `ERROR_REVISION_MISMATCH` when `_stamp.exists` (preserving concurrent-create refusal when `!_stamp.exists`). Verified in `Editor.SpellingAuditIgnoreOnceRemapAndMerge` and `Editor.SpellingCustomDictionaryCodecsAndSafety`. |
| `AQ-PROOF-01d` | Partial / Deferred | Added bounded `secondaryWordCache` in `SpellService.cpp`; retained `dictionaryGeneration` in `BuildSuggestCacheKey` (required by `Editor.SpellingNoDictionaryTruthfulState`). Remaining UI-thread/worker cost items remain deferred pending paired spelling measurements (tracked in `DictionaryAndSpellChecking_2026-11-21.md`). |
| `AQ-PRINT-01a/b/c/d/e` | Fixed | 1-copy print resets/omits `selection.collate` (fixed in `Application.Printing.cpp:226`); `Printing.cpp` propagates `LoadPaperBibliography` errors; `DecodeBibEscape` preserves unescaped closing `}`/`"`; `ReadBibliography` uses `ReadBytesNoReparse` handle stamp; `PaperBibliographyLoader::Request` latches pending revalidation; `ExtractFrontMatterLanguage` strips trailing comments after quoted values. Verified in `Editor.PrintingPreservesRevisionAndHonorsPageRanges` and `Editor.PaperProfile.AuditBibEscapesProseLangAndPrintErrors`. |
| `AQ-PRINT-01f` | Deferred | Print `Paginate` source-rect lookup left unchanged; no unmeasured performance change claimed (paired print-preparation timing pending). |
| `AQ-PERF-01` | Deferred | Chrome/rail layout setter work left unchanged; no unmeasured performance change claimed (paired Release baseline pending). |
| `AQ-BUG-03` | Fixed | Spelling STA uses `MsgWaitForMultipleObjectsEx` and pumps messages. |
| `AQ-SPEC-01` | Fixed | Reconciled `capabilities.json` (`262144`), `Specs/Core/Core_Settings.md`, `Specs/Core/Core_Architecture.md`, `Specs/Core/Core_CrashHandling.md`, `Specs/Build/Build_Toolchain.md`, `Specs/Plans/WIP/README.md`, `Specs/Plans/WIP/CodeReview_RedTeamRemediation_2026-12-21.md`, and added capacity parity check in `validate.ps1`. |
| `AQ-TEST-01` | Fixed | Updated `Tests/test-scopes.json` (`Recovery` on `PaperProfile`/`Files`/`DesignRefresh`, `Captures` on `Test-MathSampleCaptures.ps1`, retained `docs/examples/**/*.md`), synced 22 refusal names across `package.ps1`, `Tools/Invoke-ProjectCi.ps1`, `Tests/Tooling.Tests.ScopedTesting.ps1`, and `Tests/Tooling.Tests.HostedSdk.ps1`, and added prefix-parity check in `validate.ps1`. |
| `AQ-TEST-02` | Retained | `Recovery.ContinuousTypingCannotStarveCheckpoint` keeps its real five-second deadline proof. |
| `AQ-BUILD-02c` | Done | Test-only friend declarations in `Application.h` and `ImageLoader.h` and `keepLegacyTestHook` in `Application.WorkspaceOps.cpp` gated behind `ENABLE_TESTS`. |
| `AQ-BUILD-03` | Done | `Tests/Application.Tests.Performance.cpp`, `PerformanceProbe`, benchmark/perf/diagnostic switches, and test-only `LaunchOptions` fields gated behind `ENABLE_TESTS`; Production Release refuses all 22 gated switches with exit `2` and no data directory; `--capture` and `--redmonitor-probe` documented as approved zero-overhead Production Release exceptions. Also fixed pre-existing `package.ps1` staging link rewrite for `examples/scientific/README.md` and CommonMark `<...>` link delimiter stripping. |

### Verification summary (2026-12-24)

- **Six native builds (0 warning(s), 0 error(s))**: `x64 Debug`, `x64 Release` (`+ ENABLE_TESTS`), `x64 ASan Debug`, `ARM64 Debug`, `ARM64 Release` (`+ ENABLE_TESTS`), and `ARM64 ASan Debug`.
- **`x64` runtime profiles (`291/291` native cases + `54/54` hidden captures + `Crash` each)**:
  - `x64 Debug`: `Storage 42/42`, `Settings 29/29`, `Recovery 26/26`, `EditorContent 70/70`, `EditorRichText 40/40`, `EditorWorkspace 40/40`, `EditorMedia 37/37`, `EditorPerformance 4/4`, `EditorRendering 3/3`, `54/54` captures, `Crash`, `validate.ps1`.
  - `x64 Release + ENABLE_TESTS`: same `291/291` cases, `54/54` captures, `Crash` (re-verified `Settings 29/29` and `Crash` after the ARM64 `C4746` fix).
  - `x64 ASan Debug`: same `291/291` cases, `54/54` captures, `Crash`, failure-report routing (`exit 3`), and real ASan heap-use-after-free detection.
- **Production-Only `x64 Release` package (`!defined(ENABLE_TESTS)`)**: built with zero `Tests/` translation units, `0 warning(s), 0 error(s)`, `smokePassed: true`, `testsEnabled: false`, and all `22/22` `testOnlyEntryPointRefusals` exiting `2` with `dataDirectoryAbsent: true`.
- **Not run**: focus-taking `-Interactive` suites (`DesignInteractive`), native ARM64 runtime execution (deferred under owner's 7 November delivery scope), and paired Release performance studies for deferred measure-first rows (`AQ-PROOF-01d`, `AQ-PRINT-01f`, `AQ-PERF-01`).

## Done criteria

- Every row is fixed with its focused regression test, dropped because it could not be reproduced, or deferred to a
  named owning plan with a reason. Affected domain specs, `capabilities.json` and `docs/` are updated.
- Full required validations pass on the candidate, and a single `Changes/` fragment records each change PR.
- Move this plan to `Specs/Plans/Done/`, add it to `Specs/Plans/Done/README.md`, and remove its row from
  `Specs/Plans/WIP/README.md` only after every claimed in-scope obligation closes.

## STOP conditions

- Stop and re-check line anchors and drift whenever `origin/main` advances across cited files.
- Stop and coordinate upstream `DxUi` PRs separately if a fix requires SDK changes.
- Never hand-edit `CHANGELOG.md`, never force-push `main`, never push or open PRs without explicit authorization, and
  never weaken existing tests or suppress warnings with blanket pragmas to pass checks.
