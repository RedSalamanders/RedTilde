# Architecture and Red-family conventions

Status: intended contract, with implemented scope in `capabilities.json`.

RedTilde edits local Markdown on Windows. It shares the Red family's native C++/Win32, DxUi, WIL, Unicode,
PowerShell build, deterministic harness, theme/settings and local crash-report conventions. It is an independent
repository and executable. It must launch and test without RedXe, RedPrism or RedSalamander present.

| Owner | Responsibility |
| --- | --- |
| Application | Window lifetime, command dispatch, prompts, dirty state, settings and session identity |
| Settings & live reload | JSON5 persistence via `yyjson` (`RedTilde.settings.json` / `RedTilde-debug.settings.json`, `SettingsStore.schema.json`), one-time legacy migration, `SettingsWriter` atomic replacement, and event-driven `SettingsWatcher` ([settings contract](Core_Settings.md)) |
| DxUi ControlHost | Native text services, UIA, retained controls, rendering, device loss and presentation |
| RichTextEditor | Authoritative UTF-16 Markdown source, immutable snapshots, selection and undo history |
| Storage | Strict Unicode codecs, bounded reads, same-directory atomic replacement and file identity |
| Image service | Bounded application-owned decode jobs, COM/WIC, cancellation and owner completion |
| Printing | Owned preview and Windows dialogs, immutable source, shared page recording and driver submission |
| Image file notifications | Shared directory-notification machinery in `Common/Files.*`, one process-counted worker, at most 32 files/eight local directories, coalesced owner notification |
| Mathematics | DxUi source-backed inline/display objects and read-only inspector, native cached glyphs/lines, explicit diagnostics |
| Files navigation | Application-owned bounded directory enumeration/watch worker, cancellation and stale-result identity; the UI opens files through the normal file-safety path |
| Spelling & proofing | Abstract `ISpellProvider` (`Common/SpellProvider.h`), read-only `<spellcheck.h>` STA provider (`Common/WinSpellProvider.*`), `Common/CustomDictionary.*`, `Common/ProseExtractor.*`, lazy event-driven STA `SpellService` (`ProcessWorkLease`, `WorkerPhase`, 128-entry LRU suggestion cache, `SpellRequestKey` cancellation), and `RedTilde/Application.Spelling.cpp` |
| Scientific paper profiles | `RedTilde/PaperProfile.h/.cpp` (YAML front-matter schema, BibTeX parsing/formatting, async `PaperBibliographyLoader`, and DirectWrite font/OpenType `MATH` checks) |
| Harness | Hidden window, direct control commands, render capture and immutable scenario/build receipts |

### Explicit application and worker state machines

Application lifecycle, file transactions, overlays, caches, and background workers use explicit `enum class` phases,
`std::variant` sum types, and invariant helpers rather than ad-hoc boolean tuples:

- **Application lifecycle (`Application::LifecyclePhase`)**: `Uninitialized`, `Initializing`, `Active`, `ClosingAfterSave`,
  `DrainingForClose`, `SessionEnding`, and `Destroyed`, transitioned via `TransitionLifecycle(LifecyclePhase)` and checked
  through `CanAcceptCommand()`, `IsUiAttached()`, and `AreShutdownWorkersSettled()` (`!preferenceWriter.Busy() &&
  recovery.Finished() && !bitmapWriter.Busy() && spellService.Finished() && !fileOps.Busy() && !github.Busy()`).
  `FileOpsService::Stop()` and `GitHubService::Stop()` preserve `_state->window` until `Close()` and post final completion
  so `AreShutdownWorkersSettled()` never stalls (`ClosingAfterSave` restores window visibility cleanly if a close-time save fails
  and resets `_saveConfirmSession` on abort). `DispatchUiMessage()` rechecks `AreShutdownWorkersSettled()` so settlement waits
  for all background services without spurious `PreferencesReady` churn.
- **File transactions & modal prompts**: `ActiveFileTransaction` (`std::variant<std::monostate, StartupOpenTx,
  PickerOpenTx, FilesPaneOpenTx, HeldOpenTx, SaveTx, ConflictReloadTx>`) binds each in-flight open, held open, save,
  or conflict reload to its exact source snapshot and approvals so failure or close resets atomically to
  `std::monostate{}`. `ModalPromptKind` (`None`, `UnsavedChanges`, `SaveConflict`, `ExternalLink`) prevents overlapping
  prompts. `StartupRestoreState` (`Disabled`, `WaitingForRecovery`, `OpeningLastDocument`, `Completed`) bounds startup
  restoration state.
- **Exclusive overlays & deferred placement**: `OverlayKind` (`None`, `FloatingSelectionTools`, `FindBar`,
  `SettingsDrawer`, `BlockDraftModal`, `RecoveryModal`, `SaveConfirmModal`, `RenameFileModal`, `FileConflictModal`,
  `OpenGitHubModal`) governed by `SetActiveOverlay(OverlayKind)` enforces mutual exclusion across all floating surfaces
  alongside `Surface::Kind::ModalBackdrop` and `std::optional<BlockDraftSession>`, cleans up stale modal sessions
  (`_saveConfirmSession`, `_renameSession`, `_fileConflictSession`, `_pendingPasteQueue`, `_pendingDeviceFlow`, and
  `GitHubDevicePollTimerId`) on overlay exit, and pairs with `HasActiveModalUi()` / `ActiveModalPanel()` for modal Tab/Ctrl+Tab,
  shortcut, drop, and backdrop wheel trapping. Deferred selection-tools and
  draft geometry resolution post `PostPreparePlacement` (`ReconcilePostPreparePlacement()`) out of `WM_PAINT` so painting
  never mutates control visibility or triggers re-layout.
- **On-demand GitHub transport & credential storage**: `GitHubService` (`IGitHubTransport` + redirect-disabled async TLS `1.2`/`1.3`
  `WINHTTP_FLAG_ASYNC` `WinHttpGitHubTransport` with CRLF/CTL header rejection and `abortEvent` cancellation, plus `ICredentialStore`
  backed by Windows Credential Manager target `RedTilde/GitHub/api.github.com` and `ScrubbedWideSecret` RAII zeroing)
  launches its worker only on demand, issues zero network calls at startup or automatically for `gh` CLI, deletes stored
  credentials only on HTTP `401`, validates branch names and raw blob traversal (`IsValidGitHubBranchName` / `IsValidGitHubRelativePath`),
  gates/hides OAuth Device Flow while `DefaultGitHubDeviceClientId` is empty (enforcing RFC 8628 `+5 s` `slow_down`, `expiresInSeconds`,
  and `flowId` filtering when configured), and runs PAT, off-UI hardened `gh auth token` opt-in (system/program-files search,
  `PROC_THREAD_ATTRIBUTE_HANDLE_LIST`, `NUL` stderr, bounded concurrent pipe drain), repository tree and pull request file queries, and raw Markdown
  blob fetches solely on explicit user action (`Settings → Accounts` or `Ctrl+Shift+G` Open GitHub modal).
  Pull request file queries page through GitHub's changed-file list with a bounded response size and up to 3,000 files,
  counting all file types toward that limit. The worker constructs each page and blob request on the GitHub API host
  from the validated repository, pull request number, page number, and blob SHA. The Files pane publishes a listing
  only for the current request ID of its still-connected section. [GitHub changed-file API](https://docs.github.com/en/rest/pulls/pulls#list-pull-requests-files)
- **Workspace session, Find, outline & reentrant publications**: `DocumentSessionMetadata` and `DerivedDocumentCaches`
  bundle per-document metadata and derived caches so `SwitchWorkspaceDocument()` swaps metadata atomically alongside
  `ExchangeDocumentState()` before reentrant UI callbacks. `OutlinePreviewBaseline` preserves committed outline collapse
  choices across transient IME previews. `FindController` owns one `MatchTable` shared across open Find-bar presentation
  and closed `F3`/`Shift+F3` navigation plus derived `Projections`. `ReentrantPublication<T>` provides monotonic-token
  cache invalidation for `appliedCaption`, `currentBlockPublishedFacts`, `listSummaryFacts`, and
  `selectionCaptionPublishedEquationContext`.
- **Responsive side panes & bidirectional Split state** ([Side panes and bidirectional split editing](../Plans/Done/SidePanesAndSplitEditing_2026-11-22.md)):
  `CollapsedPaneRail` / `SidePaneState` governs per-side `PaneDisplayMode` (`Hidden`, `Docked`, `CollapsedRail`, `HoverOverlay`) and
  zero-polling `Control::Tick` `PaneAnimationPhase` (`Settled`, `Collapsing`, `Expanding`, `HoverDwell`, `LeaveGrace`),
  keeping collapsed `28`-DIP dot rails event-idle when settled. `SplitActivePane` (`Compose`, `Source`) routes single-document
  ownership across Split panes via `ExchangeDocumentState()`, and Split scroll sync guards bidirectional
  source-offset alignment behind `_splitScrollSyncInProgress` (with `splitScrollSync` toggling independent scroll).
- **Worker & diagnostic phases**:
  - `AsyncFiles::Phase`: `Idle`, `Loading`, `Saving`, `Completed`, `Closed` (with `CancelInFlightLoad()`).
  - `BitmapPasteWriter::Phase`: `Idle`, `Encoding`, `Ready`, `Leased`, `Retiring`, `Stopped`.
  - `RecoveryService::State::WorkerPhase`: `Scanning`, `Running`, `Stopping`, `Finished`, governed by `SettledLocked()` /
    `UpdateSettlementLocked()` (`pending.empty() && discards.empty() && !writingBatch`), paired with UI
    `RecoveryDisposition` (`Available`, `Discarding`).
  - `FilesService` (`FilesPhase`): `Idle`, `Scanning`, `Watching`, `CoalescingWatch`, `Failed`, `Closed`, enabling
    clean re-initialization when switching away from a failed root.
  - `SettingsWriter::State::WorkerPhase`: `Idle`, `Active`, `Closed`.
  - `SettingsWatcher`: single `ProcessWorkItem<State>` worker using `Common/DirectoryWatch.h` OVERLAPPED `ReadDirectoryChangesW` paired with a
    manual-reset `_stopEvent`, `250 ms` burst coalescing, and non-blocking `Close()` + non-writing live reload on the UI thread ([settings contract](Core_Settings.md)).
  - `FileOpsService`: `Idle`, `Working`, `Stopping`, `Closed` (with `Stop()` retaining `_state->window` until `Close()`).
  - `GitHubService`: `Idle`, `Working`, `Stopping`, `Closed` (demand-driven worker, WinHTTP session reuse, `Stop()` retaining `_state->window` until `Close()`).
  - `RichImageLoader::State::WorkerPhase`: `Idle`, `Active`, `Closing`, `Stopped`.
  - `Application::ExternalLinkState::Phase`: `Idle`, `LaunchingSta`, `CompletedPendingDrain`, `Closed`.
  - `EditDiagnostics::SelectionPhase`: `Disarmed`, `Armed`, `InInvocation`, `InComponent`, `Invalid`.
  - `SpellService::WorkerPhase`: `Idle`, `Initializing`, `Checking`, `Closing`, `Stopped` (lazy-launched only when enabled non-empty prose requires checking, draining via `SpellReady` on close without UI-thread joins).
  - `PrintPreview` `_pendingAction` (`std::optional<Action>`, where `Action::Close` overrides pending `Action::Print`
    without queuing a duplicate submission).

### Code conventions and allowed write locations

- **Member naming (`H-27`) & `.clang-tidy`**: Private and protected non-static class/struct members MUST use
  `_camelCase` (`_[a-z][A-Za-z0-9]*`, member-scope only; no `name_`, bare private fields, `_Uppercase`, `__`, or global
  `_name`; public `struct`/DTO fields remain `camelCase`), configured in root `.clang-tidy`
  (`readability-identifier-naming`, `bugprone-reserved-identifier`) and enforced compiler-free in `validate.ps1` by
  `Tests/Tooling.Tests.NamingStyle.ps1`.
- **Settings persistence & JSON5 (`H-10`, `H-15`, `H-26`)**: `Common/Settings.cpp` parses UTF-8 JSON5 via `yyjson`
  (`YYJSON_READ_JSON5 | YYJSON_READ_ALLOW_BOM`, `16 MiB` read budget), performs lossless one-time migration from legacy
  `RedTilde.Settings/1`, preserves unknown properties and newer integral `schema` versions via tree merge, and backs up
  malformed cold files to `.invalid-*`. See [the settings contract](Core_Settings.md).
- **Allowed Write Locations Only (Fail Closed)**: Code, tools, tests, scripts, and agents MUST NOT create, modify, or
  delete files outside (1) this repository working tree and `.build/`, (2) an explicitly owner-authorized
  `RedTilde.Perf` drive-root root with its verified ownership marker, or (3) a manifest-declared dedicated `selftest`
  root strictly inside a unique `redtilde-run-<guid>` subfolder with exit cleanup and no junction traversal. Opt-in
  real-location testing (`Tools/Test-RealLocations.ps1`) fails closed before disk mutation on drive roots,
  `%USERPROFILE%`, Desktop, Documents, undeclared OneDrive folders, non-selftest network shares (`\\fileserver.example.invalid\Multimedia`),
  relative/`. `/`..`/shallow UNC paths, and surrogate symlinks/junctions.

### Shared infrastructure headers and command entry points

- **Shared `Common/` utilities & `Application` split**: `Common/TextUtilities.h` (ordinal/case-insensitive string helpers and
  BCP-47/character classification), `Common/JsonHelpers.h` (`yyjson` RAII and `YYJSON_READ_ERROR_MEMORY_ALLOCATION` fatal
  mapping), `Common/PathSecurity.h` (root normalization, DOS/Win32 name checks, ancestor-and-self reparse checks, and disk handle
  verification), `Common/DirectoryWatch.h` (shared OVERLAPPED `ReadDirectoryChangesW` loop), and `Common/RemoteImageImports.h`
  (`EnsureWinHttpImports()`) serve shared callers without duplicated helpers. `RedTilde/Application` is partitioned across
  `Application.cpp` (window/lifecycle/commands), `Application.Chrome.cpp`, `Application.Navigation.cpp`, `Application.FileIo.cpp`,
  `Application.WorkspaceOps.cpp`, `Application.SplitView.cpp`, `Application.Diagram.cpp`, `Application.Spelling.cpp`, `Application.Printing.cpp`,
  `Application.Harness.cpp`, and `Application.CaptureScenarios.cpp`.
- **Versioning (`Common/Version.h`)**: Single source of truth for `REDTILDE_VERSION_MAJOR`, `REDTILDE_VERSION_MINOR`,
  `REDTILDE_BUILD_NUMBER`, and `REDTILDE_PRODUCT_VERSION` used by resources, About UI, `--version`, and `build.ps1` /
  `package.ps1` validation.
- **Resource strings (`Common/Resources.h`)**: Provides `LoadEmbeddedStringResourceView`, `LoadEmbeddedStringResource`,
  and `FormatEmbeddedStringResource` (plus `LoadStringResource*` / `FormatStringResource` aliases) with positional
  `std::vformat` placeholders, raw-pattern fallback on `std::format_error`, and `DxUi::Failure::FailAllocation()` on
  `std::bad_alloc`.
- **Keyboard modifier state (`RedTilde/KeyboardState.h`)**: Centralizes modifier queries (`Held`, `Read`, `Write`,
  `ScopedSynthetic`) so hidden self-tests inject synthetic key state while keeping Win32 thread state synchronized.
- **Workspace close & file drop**: `Command::CloseDocument` (`CloseActiveDocument`, `Ctrl+W`) protects dirty documents
  via `AskThen`, switches to an adjacent retained workspace document (retiring the closed document's recovery slot), or
  resets the final closed document to a clean untitled buffer. `WM_DROPFILES` delegates single-file drops through
  `OpenDroppedFile()` after checking command admission and extension eligibility (`.md`, `.markdown`, `.txt`).

Library objects remain inside the executable. No plugin ABI is introduced. The native host is used directly;
RedTilde must not allocate a competing swap chain or render over an uncoordinated chrome HWND.

Application command admission, menu completion, Win32 dispatch and message-loop completion share an explicit
API-6 (retaining API-5 protocol-2) failure boundary. Expected refusal uses checked HRESULT, source or command results, logs its cause locally
and retains the document/history. Unexpected C++ exceptions, including allocation failure, require fatal local
diagnostics and termination; they cannot resume a partially executed UI action. A declined Close stays handled
and never falls through to default window destruction. Checked completion refusal cancels stale deferred file
actions, keeps the pending result and permits an explicit later retry. Status publication never recursively
retries UI after another failure. Native message dispatch and synchronous COM/Win32 calls use audited native
boundaries so native internally handled exceptions stay native and reentrant application/SDK callbacks regain
their own scopes. Direct construction is scoped; the outer message loop and final process drain stay outside.
Menu completion revalidates root lifetime after the command and keeps focus in a newly opened local/Link draft,
drawer or Find/Recovery surface. Hidden supplied-message/callback tests exercise these same entry points without
opening a desktop menu or injecting input.

The process owner starts local crash storage and a dedicated report writer, installs SDK protocol-2 hooks, then
opens worker admission before constructing the application. One counted lease covers each admitted callback
through its owned data, SDK objects and scopes. Files, recovery, preferences, bitmap creation/cleanup, image
decoding, printing, link dispatch, optional monitor launch and final WinHTTP notification retirement participate.
Closing a view does not uninstall the failure host. Ordinary process shutdown closes producers, destroys app
owners, closes admission and drains work on the COM-initialized owner before process-wide UIA cleanup and the
failure-host BUSY drain. Each cooperative drain has a five-second deadline; a blocked callback cannot be
interrupted by it. Timeout is a failed shutdown with fatal diagnostics, never permission to unload live owners.
The final OS session-end path retains its existing recovery allowance and transfers the process owner to OS
teardown instead of adding these ordinary shutdown waits. See [crash/shutdown ownership](Core_CrashHandling.md).

RedTilde owns its Win32 non-client frame policy and caption behavior. The merged document bar is app-owned client
content coordinated with that frame; the native window title remains the filename plus dirty marker for taskbar
and Alt+Tab identity. The app handles non-client sizing/hit testing, drag regions, caption buttons, DPI and their
UI Automation behavior. The app applies its custom frame before attaching DxUi so the first layout reads the final
native client size. `ControlHost` owns and renders the coordinated client area only, associates its HWND
swap chain with `DXGI_MWA_NO_ALT_ENTER` (`DxUi #331`) so `Alt+Enter` never triggers an uncoordinated exclusive
fullscreen transition, and refreshes user settings (`RefreshUserSettings()`) when `Application` and `PrintPreview`
forward `WM_SETTINGCHANGE` through `_host.HandleMessage`. Any shared caption,
button or rich-text behavior is implemented in canonical DxUi and consumed through its public API and reviewed pin;
consumer code must not copy shared controls or reach into library internals. In particular, DxUi's private
`src/Support/Diagnostics.h` (`H-05` `DxUi::Debug` helpers) and `src/Support/PostedPayload.h` (`H-14`) remain internal
to DxUi and are intentionally not included or consumed by RedTilde, which consumes only public `include/DxUi/` headers.

External link opening is an explicit application action, delegated by DxUi's Ctrl+click/Ctrl+Enter/UIA
activation callback or a source-context Open link command. Ordinary clicks never launch a destination.
Only bounded http, https and mailto targets without control characters, whitespace, embedded NUL or quotes
may reach confirmation; executable/file/custom schemes and unresolved wiki targets remain inert. This is an
application scheme/argument policy over canonical semantic destinations, not a competing Markdown/URL parser.
Copy the destination before confirmation, default to No, and preserve the exact source snapshot, selection,
workspace key and owner lifetime across that reentrant boundary. A changed/closed owner declines dispatch.
Bind an asynchronously completed Open link menu choice to its original source/selection as well.
Admit at most one dispatch. A fresh value-owned STA worker initializes COM and calls ShellExecuteEx without
requesting a browser process handle or displaying shell error UI. No shell/filesystem wait occurs on the UI
thread. Publish only a bounded status through the owning notification binding; Close clears that binding
without joining an arbitrary external handler. The worker retains no Application/control pointer. Hidden
tests use explicit confirmation/handoff seams and owned gates, exercise real STA initialization and complete
teardown, and never open a real external application or contact the network.
Native control-focus requests require the app's visible, non-minimized foreground window. Retain logical
focus without activating a hidden/background owner, including delayed startup/recovery completion.

The Files pane provides listing/activation; the application retains each opened document's source, oriented
selection, Undo/Redo history, saved baseline and recovery identity through the same editor's document exchange.
It lists `.md` and
`.markdown` paths from a persistent application-owned selected root using an application worker with depth-8 and
5,000-total-visited-entry limits. This limit counts entries examined, including names that are not Markdown files.
The worker publishes only to the UI owner;
request/root identities cancel obsolete work and reject stale completions. Coalesced directory notifications
refresh the view without polling. Reparse points are never traversed. The pane can open a Markdown path only by
submitting it to the workspace file path, preserving path validation, per-document recovery and conflict checks.
Switching retained documents does not prompt; explicit New/Open File/Open Folder/Close protect all dirty documents.
Directory enumeration and notification handles follow WIL ownership and close during cancellation/teardown.

The pinned DxUi `RichTextEditor` admits up to `DxUi::RichText::Document::MaximumUnits` UTF-16 units and
128 history transactions. File admission and editing commands must reject over-limit source in full and
report localized rejection (`ReportCapacityLimit()`, `IDS_FILETOOLARGELIMIT`). Preserve exact source for unsupported Markdown.

No periodic autosave/polling timer: edited revisions arm one debounced recovery write; subsequent idle work sleeps.
File/decode results carry a worker generation or request identity and are applied only on the UI owner. Closing
invalidates the window binding before workers can post. Image decoding must not join a blocked codec on UI teardown.
Pruning cancelled image work signals the network-abort event only for a cancelled current remote transfer.
An empty current request must not wake that event. Pruning still releases completion reservations and schedules
valid queued work; a cancelled transfer must not prevent a later admitted request from completing.

Network images have two application-owned admission layers: a live workspace-document grant or the persisted
always-allow preference, followed by a separate local-network preference. Only the authoritative editor issues
requests; neither permission nor reload changes its source/history. DNS lookup and WinHTTP callbacks retain
process-work leases and their native buffers through their own completion, including after owner cancellation.
The selected numeric endpoint is pinned per request while HTTP authority and TLS use the original hostname.
The direct-only transport does not discover proxies or run PAC scripts, and never silently falls back to a
different transport. A network requiring a proxy receives a visible load failure with preserved alt/source.
This delivery choice resolves Q19; adding proxy configuration is a separately specified feature.

Local image refresh reuses the shared directory-notification implementation, rather than adding a polling
timer or a second directory enumerator. Admit at most 32 canonical current image paths in eight directories.
Watch setup and native cancellation/drain stay on the retained worker; source-tagged completion and all editor
calls stay on the owner. Match bounded notification names and coalesce an active burst for at most 250 ms.
Overflow refreshes only the existing bounded image set. A first refresh after arming closes the initial decode/
notification gap. Changes and explicit Reload use the existing bounded SDK reload; network images are retried
only under their current independent permissions. This does not change source, selection, history or saved state.
Successful decode marks its request cancelled to retire work; this must not remove the displayed file's watch.
Watch ownership follows exact image destinations/wiki classification and the current document base, separately
from decode request identities. Compare destinations only on immutable semantic publication changes. Unchanged
image references retain their paths across prose edits and reloads without rearming I/O. Removed/retargeted
references or a changed document base retire the old paths and notification generation before obtaining fresh
SDK-admitted canonical paths. Never use a hash alone as authority for that equality.
The shared image-chrome classification excludes HTTP(S), network-file, data and wiki references from local-watch
invalidation. A remote-only edit must preserve unchanged local watches; otherwise their initial refresh can
duplicate an opted-in HTTP request. This lexical classification grants no permission, resolves no path and
performs no I/O: only SDK-admitted LocalFile requests can supply actual watched paths. Keep diagnostic wait
stages and actual request/resource counters so a completed image cannot be mistaken for a slow worker.
Over-capacity/failed automatic watching retains editing and explicit Reload rather than admitting extra watchers.
Closing invalidates publication and wakes the worker; UI teardown never waits for directory I/O. The process-work
owner still counts that worker until its buffers and overlapped operations have actually drained.

Native window captions cache only successfully applied identity text. Skip identical writes during an already-dirty
typing sequence, but apply filename and dirty-state transitions synchronously. Invalidate the cache before entering
Win32 and after a failed or reentrantly superseded write, so later requests remain retryable. Require the own-window
`WM_SETTEXT` receiver's positive acknowledgment before caching a value. Do not defer caption
work beyond the measured source transaction merely to reduce command latency.

Application-derived text is cached against the editor's immutable source snapshot, never a revision number alone.
Keep at most one cached string/snapshot and one last-mirrored source snapshot within the admitted document bound.
Dirty-state checks compare exact source with the last successful save, including same-length edits, undo and
direct document resets that bypass the change callback. Recovery consumes that current source and still stages
an unapplied local draft only in its proposed recovery copy. A cached view never becomes an editable authority.

`AnalyzeDocument` builds line starts/content lengths and the newline-kind facts with the other derived facts
for one immutable source revision. The owner retains that value with the revision it analyzed and replaces it
on a source change; caret-only movement never rebuilds it. `DocumentPositionAt` uses binary search over that
index without scanning/copying source or allocating. Line and column are one-based source UTF-16 positions;
line content length excludes CR/LF. Empty source has one empty line and a final newline adds an empty final
line. A CRLF pair is one terminator: an invalid ACP inside the pair clamps to the preceding content end, and
the next line begins only after both units. Oversized offsets clamp to source end. Newline facts distinguish
none, LF, CRLF, lone CR and mixed kinds. The line count agrees with the index, and the heading limit remains 128.
The prior revision's physical line count may hint the next index allocation, bounded by the incoming source's
UTF-16 length plus one and the vector's representable capacity. This hint changes no metadata: scan the complete
incoming source and publish the completed replacement as before. Do not retain the predecessor's large index
storage after a small replacement or keep a second document-analysis/text cache. Reuse the current refresh's
heading-identity comparison for ordinary commit reconciliation; an active preview still compares against its
saved committed outline so cancellation, collapse restoration and result commits retain their existing behavior.

Refresh the read-only source mirror only while Split is visible and its source snapshot has changed. Entering
Split synchronizes source and selection before revealing it without resetting the editable history. Ordinary
source changes refresh counts and heading offsets. Heading labels/levels/count refresh the Tree model and its
rows without recalculating the fixed application regions. Resize, view, theme and explicit panel commands retain
their own layout paths. Outline navigation always uses the latest offsets even if the displayed heading labels
keep their existing bounds.

Before visible Source-mirror preparation, the app may supply the primary's completed canonical Markdown syntax
through the pinned SDK's read-only adoption API. Both editors must still share the exact immutable source,
parent/host/root and compatible grammar on the UI owner thread. The app adapter borrows the primary behind a
weak lifetime token and rechecks both editors and the owning root after scheduling. It retains no second
editable authority. The SDK shares immutable parse storage under the mirror's own revision and document identity;
literal glyph geometry, source coloring, source ACPs, history and selection/scroll behavior remain unchanged.
Unavailable/incompatible syntax uses ordinary independent parsing. Hidden mirrors stay deferred, and Rich-view
mirrors retain the independent fallback. This reuse does not change math/Mermaid language support.

Source/selection/view/analysis identity changes refresh persistent position facts and visible Split selection.
A later syntax-only publication refreshes syntax-derived formatting, current block and equation context without
repeating unchanged position formatting or mirror selection/scroll work. Same-ACP text-service previews and
cancellation still change source identity and synchronize the visible mirror before applying selection; no
history or recovery transaction is introduced. Retain deterministic work counters beside source/history,
outline navigation and settled rendering checks so reduced work cannot hide stale presentation.

Construct and publish the localized current-block label only when its resource category or physical-line
character count changes, using `ReentrantPublication<CurrentBlockLabelFacts>` (`currentBlockPublishedFacts`).
Invalidate the publication cache via `BeginPublish()` before calling the control and `CommitPublish()` only while
its monotonic token matches, retaining newer nested publication facts. This cache does not suppress source/syntax
analysis, inline-format toggles, equation source, command enablement or preview/cancellation synchronization. Reset it
(`Invalidate()`) when creating the label.

Performance qualification uses paired Release measurements on the same machine and fixture, recording source,
dependency, binaries, WARP/hardware mode, dimensions, dirty/idle/hidden memory and CPU. Initial app measurements
establish a baseline; library receipts do not establish application non-regression.

## Printing

The app owns the preview window, the output filename dialog and one outstanding print session (confirming in-flight
cancellation via `TaskDialogIndirect` when closing during active submission). The worker owns its
COM apartment, an independent DxUi embedded host attached with explicit `DxUi::EmbeddedCallbacks` supplying a
monotonic `nowTickMs` clock (`::GetTickCount64()`), paper-width layout, Direct2D page lists (with `Pages` strictly
single-threaded on Thread A, streaming per-page `ID2D1CommandList` objects to Thread B and reusing WARP/editor/decoded-image
state across paper/printer changes via `Pages::SetPaper()`, enforcing soft non-transitive `Band::keepWithNext`), and Windows print
package target. Keep the prepared document and approved image pixels through preview and submission.
Rasterize a single bounded preview sheet from the same command list sent to the printer when selected.
Transfer its pixel bytes and geometry to the UI. The worker also enumerates installed queues immediately so the UI
populates and enables queue selection up front, and runs Win32 driver configuration queries (`RunPrinterConfigProbe`) and
spooler submissions (`RunSpoolerSubmit`) on isolated, bounded helper threads without holding a `ProcessWorkLease` or
`DxUi::Failure::Scope` across blocking OS spooler/WinSpool/COM calls (`InvokeNative`). Wait against both the
helper completion and incoming UI requests (`RequestPrinter`/`Cancel`) up to the preview fallback timeout so slow
or offline WSD/IPP drivers promote a browsable Letter fallback, keep page navigation and Printer switching responsive,
and never block preview close or application shutdown; late or superseded printer configurations are discarded by
request/printer epoch. Paper changes rebuild the prepared layout on the worker.
Resolve the print-specific Windows imports on first use and report missing imports as ordinary print failures.
The worker obtains the selected printer's complete DEVMODE, including private data. It asks the driver to
validate per-job choices without updating printer defaults and reads back the accepted configuration. Reuse
settings only for the matching queue. Prepare and submit against the same paper geometry. The preview supplies
validated ranges and final copy and collation choices. The job PrintTicket carries the accepted driver settings,
including its defaults for options the preview does not expose. Draw and submit each selected page in document order, releasing
the command list after submission. Sleep on an event between preview requests. Closing shuts notification
admission, requests cancellation and releases waits for preview commands or a destination filename.
Job state contains an immutable document snapshot and owned inputs. Failure completion carries the failed
stage, relevant page and selected destination back to the UI owner. A failed submission is never retried
automatically.

For a file port or Print to file, collect the chosen filename through the UI owner (`FileOutput` acquires a `ProcessWorkLease`
and drains cancellation cleanly), spool into an owned sibling staging stream,
and publish that file after successful submission. A cancelled choice, failed job or changed destination
leaves an earlier file in place. Publication rechecks the destination entry and metadata immediately before its
atomic replacement. Driver-managed destinations follow their own spool and delivery rules.
