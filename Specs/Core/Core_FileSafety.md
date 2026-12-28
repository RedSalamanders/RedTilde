# File safety

## Image file admission and refresh

Image transport uses `ReadImageFileBytes`, independently bounded to 16 MiB; ordinary document reads keep
their smaller limit. Open only absolute canonical paths. While opening each component, retain checked parent
directory handles that exclude cooperative rename/metadata writers. Open entries without following their reparse
points and reject actual name-surrogate links and mount points; non-name-surrogate cloud/provider tags retain
their provider semantics. Use the final retained file handle for the complete bounded read and stable metadata
check, then publish bytes only after cancellation is checked again. Refusal preserves the caller's bytes.
The component walk admits at most 128 retained parents. This is a cooperative sharing boundary, not a guarantee
against a filesystem/filter that ignores Windows sharing or a privileged provider changing its semantics.

Network-file images require both image permission and the local-network preference. The document must itself
be on the same literal UNC server and share. Compare both names ordinally without case, following the Windows SMB namespace.
Never reinterpret a URI, local `file://localhost` result or another share as same-share authorization. SDK requests
already supply canonical decoded paths. Real OneDrive/cloud, SMB/NAS and WSL qualification remains separate
from these local ordinary-file, owned-junction and lexical policy cases.

`OpenImageDirectoryForNotifications` reuses the same component/reparse admission for worker-side watch setup.
Its final overlapped directory handle permits ordinary writes/rename and observes that opened directory object.
Short pins for saving and recovery instead refuse renaming the pinned directory. Windows still refuses to rename a
parent of a watched directory.
Parent pins end after final handle acquisition; no later path reopen is used for that watch. Notification names
are hints for bounded refresh, never authorization to read a different path.

## Bounded clipboard asset files

`WriteNewBytesDurable` is the shared binary-asset writer. It accepts only absolute paths and an explicit
positive limit no larger than 64 MiB, uses `CREATE_NEW`, and never overwrites an existing entry. Complete
write, flush, final timestamp/flush and full identity/content stamp capture precede publication of the caller's
stamp. Failure removes only the writer's newly created partial file through its held ownership handle.
The ordinary Markdown reader/writer retains its existing smaller encoded-document capacity.

`RemoveCreatedBytesIfUnchanged` opens the exact file without following a reparse entry and holds the
cooperative write/delete exclusion while comparing full identity, size, timestamp and content. Reparse,
directory and multiply linked entries are refused; changed bytes remain even if size/time were restored.
Only an exact match may be marked for deletion. Missing files are already retired. Cleanup never follows
links, widens the document read limit or removes a same-named replacement. Bitmap assets use these helpers
off the UI thread; their source/undo ownership belongs to the [editor contract](../Editor/Editor_Markdown.md).

Atomic staging uses a bounded temporary leaf in the destination directory, independently of the target filename's
length. Regression coverage includes first publication and replacement of a 240-unit target without a leaked temporary;
`Storage.AtomicSaveKeepsLongLeafWithinPathBudget` exercises that boundary and the saved bytes/stamp.

Open and save local `.md`, `.markdown` and text files using strict UTF-8. Preserve BOM and original line endings;
invalid UTF-8/NUL/oversized files fail before replacing the current document. New documents use UTF-8 without BOM.
The source limit in UTF-16 units comes from `DxUi::RichText::Document::MaximumUnits` in the exact SDK used for the build.
The document I/O ceiling allows four bytes per admitted unit plus 4,096 bytes to diagnose bounded oversized input.
A valid UTF-8 recovery body needs at most three bytes per admitted unit. Both recovery envelopes use that body ceiling
and bound their metadata independently. Checkpoint publication and recovery discovery use the resulting envelope limit.
Recovery validates each selection endpoint at a UTF-16 scalar and CRLF boundary before writing or restoring it.
Shared bounded helpers `ReadBytes` and `WriteBytesAtomic` accept an explicit `maximumBytes` cap while
permitting settings callers to enforce `16 MiB` (`MaximumSettingsFileBytes`) and rejecting relative paths (`E_INVALIDARG`) and
embedded NULs. `Storage.cpp`, `Files.cpp`, `FileOps.cpp`, and `CustomDictionary.cpp` share `Common/PathSecurity.h`
(`VerifyPathNoSurrogateReparse`, `VerifyDiskHandle`, `NormalizeRootPath`, `SameRootPath`, `IsValidWin32PathString`) alongside
explicit `FlushFileBuffers` staging durability and protected `ReplaceFileW` fallback semantics. Printing (`Printing.cpp`) uses
matching reparse-safe staging for print-to-file destinations.
File pickers label `.txt` as UTF-8 only. Unsupported encoding/NUL has a localized UTF-8 explanation; oversized
input and editing/command capacity refusals report a localized limit explanation (`IDS_FILETOOLARGELIMIT`, including
the actual decoded UTF-16-unit count when bounded valid input can be counted, or `MaximumUnits` for in-editor command
refusals). Do not scan arbitrarily large files just to invent a precise count. Caller source/BOM/stamp remain unchanged
on rejection.

An ordinary, singly linked file save stages a unique sibling temporary file with `CREATE_NEW`, writes all bytes, flushes and closes it,
then uses `ReplaceFileW` for an existing destination or `MoveFileExW` for a new destination. When an actual `ReplaceFileW`
operation returns `ERROR_NOT_SUPPORTED`, `ERROR_INVALID_FUNCTION`, or `ERROR_CALL_NOT_IMPLEMENTED`, single-link atomic publication
first attempts `MoveFileExW(..., MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)` so providers such as WSL 2 `9P` that
support atomic POSIX rename without `ReplaceFileW` succeed atomically. Remove only the
owned temporary file on failure. Never clear dirty state on failed/cancelled storage or change path/BOM prematurely.
An existing document whose atomic replacement (including any `MoveFileExW` retry) returns `ERROR_NOT_SUPPORTED`,
`ERROR_INVALID_FUNCTION` or `ERROR_CALL_NOT_IMPLEMENTED` may use the same recovery-protected in-place writer
as a hardlink save. Reopen under the cooperative writer/deletion lock and recheck the expected identity/content
before admitting an independently durable recovery copy of the complete intended source. Preserve the existing
file object and publish its new stamp only after complete write, truncation, flush and identity verification.
This fallback is non-atomic: failure may leave partial target bytes, but must retain the old saved baseline and
complete recovery copy. Missing or unavailable recovery declines before target mutation. Only provenance from
the replacement operation authorizes fallback; an equal HRESULT from staging, flush, readback or metadata does
not. Access/sharing failures never authorize fallback. Raw settings/recovery atomic writes retain their ordinary
failure result. Real cloud/share/WSL qualification remains separate from directed local provider refusals.
Close the exclusive staging handle (`guard.reset()`) before failure cleanup or `MoveFileExW` fallback, including failed
`WriteFile` and `FlushFileBuffers` paths. Directed atomic-staging faults must leave the target bytes/stamp unchanged and no owned `.tmp` behind.
A transient `ReplaceFileW` refusal with `ERROR_UNABLE_TO_REMOVE_REPLACED` (1175) permits at most
two further replacement attempts. Keep the original write guard. Before each retry, verify both
names, stable file identities, single-link status, the absence of a surrogate reparse point and
the complete staged bytes. A renamed destination, changed stage or added alias is a conflict.
Preserve competing bytes and the last accepted stamp. This refusal never authorizes in-place
publication. Ordinary document and settings writes retry immediately after verification.
Only the recovery worker may introduce a delay.

After staging an existing-file save, open the selected file for read and delete access with only read and delete sharing.
Keep this write guard open across the expected-version check and the replacement. Recheck that the final name still
selects the guarded object, including before a provider fallback. A different file object is a conflict
even if its size, timestamp and bytes match. A timestamp-only touch of the same object with identical size and
fingerprint does not require a conflict choice. Save As to the current path, an alias of its saved object, or an
alias of the currently replaced original still checks the original saved baseline for an ordinary save. After the path
picker returns an existing destination, the file worker observes its version before the application asks for overwrite
consent. A newly selected missing destination is admitted as a non-replacing creation. A provider with no stable file identity returns `ERROR_FILE_IDENTITY_NOT_PERSISTENT` for replacement. Keep the document editable and offer Save As to a different file without another Overwrite question.
Keep the complete 64-bit volume serial and 128-bit identifier returned by
[`FileIdInfo`](https://learn.microsoft.com/en-us/windows/win32/api/winbase/ns-winbase-file_id_info), including
ReFS identifiers. When `FileIdInfo` or legacy `BY_HANDLE_FILE_INFORMATION` reports a non-zero file index with
`volumeSerialNumber == 0` (such as WSL 2 `9P`), `CompleteIdentity` derives a non-zero `VolumeRootFingerprint` from the
normalized handle volume/share root (`GetFinalPathNameByHandleW`) so object identity checks (`HasStableIdentity`/`SameObject`)
remain sound without masking metadata failures. Unsupported extended information or an all-zero extended identifier permits a valid legacy handle identity; other metadata failures propagate. A missing identity never establishes automatic overwrite consent. Native
NTFS/ReFS diagnostics compare the actual complete handle identity independently of stamp equality.
An uncooperative rename can still occur between the final name check and a pathname operation. If the guard or name check
refuses the replacement, preserve the accepted document state and leave the newer target intact. Publishing a new file
refuses a competing creation. Native OneDrive/cloud, SMB/NAS and WSL retain their independent qualification.

Saving through a symbolic link resolves its final followed target using a cooperative `GENERIC_READ` share lease and
handle-derived identity and path (`ResolveSymbolicTarget`). Keep
the symbolic entry intact and protect that chosen entry against cooperative replacement while saving the target.
Relative targets, Unicode paths and a symbolic link to a hardlinked target use the same target policy. A dangling
link fails without replacing the link entry. Non-name-surrogate provider reparse tags retain their provider path.
This does not claim an atomic transaction against retargeted ancestor directories or a chain of changed links.

When the followed file has multiple hardlinks, preserve its native identity and all aliases by writing in place.
Atomic replacement would split the aliases and is therefore not used. Recheck link count immediately before an
ordinary staged publication; if a new alias appeared, discard that owned temporary and reevaluate once. Check the
expected source baseline under the cooperative read/write/delete exclusion of the in-place writer before any
mutation. Save As still applies its ordinary destination-consent and alias conflict rules.

In-place saves require an independently durable recovery snapshot of the exact admitted source, original requested
path, BOM, selection and generation before the first target write. The file worker owns that immutable context.
The checkpoint uses its own random identity and exclusive lease, outside the ordinary coalesced document slots;
newer edits and ordinary clean retirement cannot overwrite or delete it. Recovery admission validates the envelope,
bounds its directory examination to 512 entries and flushes/publishes the checkpoint before target mutation. Missing,
invalid, full or unavailable recovery storage declines the save with original target bytes and caller stamp intact.

Hardlink writes are explicitly non-atomic: a write, truncate or flush failure can leave partial target bytes in every
alias. Retain dirty state and the previous saved baseline, and keep the complete independent recovery copy. Never
attempt to write recovery from a crash handler. A successful complete write, truncation, flush and final identity
check publishes the known-byte stamp, pinning the explicit final write timestamp with `SetFileTime` and flushing
before closing the write handle, then retires only its own checkpoint. Failed retirement logs a warning and
retains an extra valid recovery copy without changing the successful save result. Interruption releases the lease;
ordinary restart offers the retained snapshot through the existing Restore a copy flow and never overwrites originals.

Read handles allow cooperative read/write/delete sharing. Compare metadata on the same object before and after
the bounded content read; an observed unstable read returns `ERROR_RETRY` without changing caller outputs.
This does not promise a coherent snapshot against an uncooperative writer that changes bytes without an observed
metadata change. An ordinary atomic save derives the successful stamp from the owned staging object after its exclusive writer
closes and before publication, combined with the known written bytes. It does not reopen published content to
decide success. Publication returns that stamp only after Replace/Move succeeds, so an immediately denied read
cannot report a completed save as failed or poison the next baseline. Because remote SMB/cloud providers can adjust a
published file's final `ftLastWriteTime` when rename/close completes, `WriteBytesAtomic`, `WriteNewBytesDurable`, and
`SaveProtectedDocument` perform a best-effort metadata-only (`0` access) timestamp refresh after publication and close,
updating `modified` only when the returned object identity (`SameObject`) and byte length match the completed write
(never opening content, failing a completed write, or adopting a foreign replacement or size change). A later external
edit conflicts normally.

An ordinary save conflict has one surface with **Reload / Save As / Overwrite / Cancel**, defaulting to Cancel.
Cancel, closing the question and cancelling Save As preserve source, selection, history, path, dirty state and
recovery without another generic error question. Duplicate Close requests keep the existing question.
An explicit Overwrite adopts the conflicting version that the worker observed before the question for that destination
and immutable document context. Without a stable observation, the choice is unavailable. A later destination change
requires a new decision. Choice/picker continuations revalidate workspace identity, source revision, baseline, location,
BOM and recovered state before admission. A changed context retains its newer edits and shows a localized status.
Reload reads asynchronously and replaces only the current document after validating the exact approved source
and workspace identity again; other retained documents and the root stay intact. Failed or stale Reload retains
the editable source/history/dirty protection. Closing during an admitted save retains the separate failure
contract below and does not automatically retry Overwrite or Close.
Checked refusal before taking a completed worker result retains that pending result and dirty source for later
processing, cancels older continuations/Close and reports a localized action failure. An unexpected C++ exception
takes the process-owned fatal diagnostic path. After a successful write
has been admitted to application state, publish its path, saved text and stamp together before callbacks or
fallible view refresh; a later UI failure cannot leave a new saved baseline paired with the old file stamp.

Use API-5 checked source and codec admission for user, file and recovery content. Invalid or over-capacity source
does not reset the current source, selection, saved baseline, workspace identity or undo/redo. Validate document
metadata before replacing source. A new Files slot whose content is refused restores the previous active
document and removes only its empty provisional slot. A rejected explicit Open does not retire the existing
workspace. Native I/O failure remains an ordinary checked result; unexpected C++ allocation failure is fatal.

New/explicit Open File/Open Folder/Close/Close Document (`Command::CloseDocument`, `Ctrl+W`) prompt Save, Discard,
Cancel for dirty workspace documents. `CloseActiveDocument` protects only the active document via `AskThen`: if other
retained documents exist in the workspace, it switches atomically to the adjacent workspace document in key order,
retires the closed document's recovery slot (`recovery.SubmitDocument(closedKey, std::nullopt, true)`), and drops its
slot/approvals without disturbing disk files; closing the last workspace document resets to a clean untitled buffer.
Files-pane activation retains each document and never prompts. Discard approval is staged until the requested
action is admitted; cancelling a later question or picker retains even earlier approved documents. An approval
is specific to the document's workspace identity and immutable source, so later edits are protected again.
Save As cancellation cancels the original action. Undo
back to saved text clears dirty; the saved baseline is exact source content, not just a transaction counter.
While the Save/Discard/Cancel question (`ModalPromptKind::UnsavedChanges`) is open, duplicate native or command Close
requests are ignored. They keep the original prompt and continuation; they neither cancel it nor queue another Close.
Cancel leaves the current source, selection and history intact. A later fresh Close may ask again normally.

Drag-and-drop (`WM_DROPFILES` / `OpenDroppedFile`) accepts one absolute `.md`, `.markdown`, or `.txt` path at a time
when commands are available and no modal, print preview, block draft, or open/save owns the route. Syntax and extension
checks are immediate. The Files worker checks existence and rejects directories before the ordinary unsaved-change
question. Invalid paths preserve the active document. A later workspace choice retires the pending drop, so its
completion cannot open a document, prompt, or move focus. The admitted file still follows normal UTF-8 and capacity
validation and workspace switching.

`AsyncFiles` uses explicit `AsyncFiles::Phase` (`Idle`, `Loading`, `Saving`, `Completed`, `Closed`) and
`CancelInFlightLoad()`, while `Application` binds every open, save, or conflict reload inside `ActiveFileTransaction`.
Failed `OpenPath()` submissions, failed async open completions, and `WM_CLOSE` open cancellation reset `activeFileTx`
to `std::monostate{}` atomically so no stale `entrySource`, `approvals`, `HeldOpenTx`, or `ConflictReloadTx` survives.

Close during an admitted save hides the window and keeps its notification owner, file worker and recovery
alive until the actual write/replace completes. Duplicate Close requests and queued editing commands are ignored
while waiting. Close supersedes an older New/Open continuation attached to that save.
The host still receives native hide, focus-loss, capture-cancellation and size/DPI lifecycle notifications;
waiting must not strand text input, logical focus, prepared content or window geometry.
Success updates the saved baseline to the admitted text; close and retire recovery only when the current source is clean. If edits made
after admission remain, restore the window and apply the ordinary Save/Discard/Cancel protection to those edits.
Failure cancels the pending Close, preserves source/path/history and recovery, and restores the previous window
placement without activation with the storage error visible in the status area. It does not automatically retry
an overwrite or the Close; another explicit Save remains available. Hidden harness windows remain hidden.
An Open in flight is abandoned without a busy-operation prompt or filesystem join. Invalidate its worker/session
before asking about any edits made during Open, so Cancel retains those edits and a late Open cannot replace them.
An affirmative Save in that question can admit a new operation independently of the abandoned reader.

The application may reuse that exact dirty result only for the same immutable source revision, saved baseline
and recovered-copy state. Replacing the saved baseline invalidates the result, including successful asynchronous
save completion without another live edit. Equal-length replacements, direct resets, undo/redo and text-service
previews/cancellation must still compare exact content when the fact is no longer current. Length mismatch may
short-circuit that comparison; source revision alone never establishes that a document is clean.

Recovery is an independent per-session UTF-8 snapshot under LocalAppData, containing document path/encoding and
source. It must never replace the user's Markdown file automatically. A clean save retires the matching snapshot.
Restart offers a read-only source preview with Restore a copy, Discard snapshot and Keep for later. When several
copies are available, **Restore all copies** retains them as independent documents without overwriting the current
workspace. Capacity is checked before starting. Restored documents with identical original paths and untitled
copies remain dirty and separately reachable through **Modified documents**. The settings
drawer can reopen pending snapshots. Restored source retains BOM, line endings, original location for relative
images and source selection; it is dirty and Save requires Save As. It never silently overwrites the original.

Restore captures the clicked candidate's identity and immutable snapshot before asking about unsaved changes.
After the prompt or a successful admitted save, revalidate that exact identity before changing the editor.
If it is no longer offered, stop with a localized explanation; retain the current source revision, selection,
history, path and dirty/recovered state and every other candidate. Never substitute the next list entry.
A later explicit Restore may choose another available copy. Successful retirement names only the captured id.

Each process owns a random session identity and up to 64 distinct, exclusively leased document identities.
A single event-driven worker coalesces one immutable latest value per document and writes after 750 ms of quiet,
or admits a checkpoint after at most five seconds of continuous submissions. The bound concerns admission to
filesystem I/O, not an unbounded filesystem completion time. Explicit checkpoints and shutdown bypass debounce.
Continuous typing in one document cannot postpone another's due checkpoint. Retirement and storage errors remain
document-specific; a later successful write to a different document cannot clear an outstanding snapshot failure.
It never writes from the crash handler. A clean save/undo retires only this session's snapshot. Edits made during
an admitted save remain dirty and retain recovery. Clean/discard shutdown waits asynchronously for retirement.
The leased recovery worker waits 5 and 20 ms respectively before the two guarded
replacement retries described above. These delays do not extend the session-end wait.
Recovery failure is visible and leaves editing and explicit Save available.
All dirty retained documents are checkpointed independently. After a crash/relaunch, the last durable source,
selection, BOM and original location of each copy remain available; live Undo/Redo histories are not serialized.
An isolated child-process regression edits two actual files through Files navigation, checkpoints them, crashes,
then relaunches and restores both exact sources while proving both originals unchanged and requiring Save As.
An unapplied local source draft is checkpointed as a proposed replacement in the recovery copy. The live source
and history remain unchanged. Restart previews that proposed text before Restore; Cancel retires it when the
authoritative source is clean. Invalid or oversized drafts retain the last valid checkpoint and show failure.
Queue the immutable source revision and directed selection for an ordinary dirty document. The worker flattens
and serializes the admitted revision when its checkpoint is due. A clean document with no changed,
snapshot-guarded local draft submits an immediate null retirement request. A changed valid draft supplies the
same validated proposed source and selection that Apply would commit.

Recovery parsing bounds decoded UTF-16 units independently of encoded UTF-8 byte lengths. A checksum-valid
payload beyond the editor's unit capacity returns invalid-data status from the noexcept boundary, preserving
every caller output field. Startup quarantines complete original bytes without truncation; if the quarantine
name already exists, move the new envelope into an exclusive suffixed quarantine and preserve the earlier record. If movement fails, retain the input at its original path. Other valid full-capacity snapshots
remain available. Expected malformed/oversized input must never terminate the parser or recovery worker.
Snapshots are strict versioned UTF-8 envelopes with bounded path/source lengths, BOM, selection, generation and
a payload checksum. Partial/corrupt or newer-version data is renamed `.quarantine` without overwriting it.
Startup examines at most 512 directory entries, counting unrelated names and entry types before filtering for
session envelopes. A directory filled with unrelated files cannot bypass that bound. It offers at most 64 valid
inactive sessions; remaining files are retained. The worker publishes the examined-entry count and whether the
entry limit stopped a nonempty remainder under the service mutex before reporting Ready. Those counters measure
actual startup work; they do not assert a filesystem completion-time bound or change snapshot ownership.
Another live session's leased snapshot is never offered or deleted. Candidate retirement after Restore happens
only after the new session's replacement is durable. The checksum detects corruption, not hostile tampering.

## Session resume, save confirmation, and workspace file operations

- **`RedTilde.Recovery/2` (`SessionResume` vs `CrashRecovery`):** JSON-encoded checksummed recovery envelopes add
  `snapshotKind` (`CrashRecovery` or `SessionResume`), `workspaceOrder`, `wasActive`, `recovered` (`bool`), `savedBaselineStamp`, and
  `DocumentOriginInfo` (`Local`, `Untitled`, or `GitHub` with `owner`/`repo`/`branch`/`relativePath`/`blobSha`/`htmlUrl`),
  while continuing to migrate legacy `RedTilde.Recovery/1` envelopes.
- **Hot exit (`Keep & Exit`) & non-blocking session end:** Clicking **Keep & Exit** inside `SaveConfirmModal`, enabling
  `ExitUnsavedBehavior::KeepAndResume`, or receiving `WM_QUERYENDSESSION`/`WM_ENDSESSION(TRUE)` (always non-blocking
  even when `"prompt"` is active) checkpoints dirty workspace documents as `SessionResume` without blocking exit. On
  next launch (without `CrashRecovery` precedence), valid `SessionResume` entries reopen silently once `_files.Busy()`
  clears into the editable workspace with their dirty state, `recovered` flag, original `DocumentOriginInfo`, and
  `savedBaselineStamp`. An explicit CLI document or a later workspace choice stays active while deferred recovery
  populates inactive slots. Recovery reuses an untouched slot only when the authoritative editor has no Undo or Redo.
  The editor bound to the recovered source receives its stored directional selection. **Ctrl+S** saves directly to disk
  while detecting external edits made while closed.
- **DxUi save confirmation (`SaveConfirmModal`)**: Under default `ExitUnsavedBehavior::Prompt` on manual close or
  non-exit document-replacing commands, dirty documents show an in-app centered modal listing each file name (`filename`)
  alongside its disambiguated folder section (`sectionLabel`) and folder-relative or repo-relative path (`relativePath`),
  offering **Save** / **Save Selected**, **Keep & Exit** (on window close), **Don't Save** / **Discard All**, and **Cancel**.
  `Ctrl+W` (`Command::CloseDocument`) passes `activeDocumentOnly = true` to protect only the active document without
  closing unrelated workspace documents.
- **Safe workspace file operations (`FileOpsService`):** Renames and clipboard `CF_HDROP` Cut/Copy/Paste validate single
  file/folder names (rejecting empty names, `.`/`..`, separators, invalid Win32 characters, trailing dots/spaces, and
  space-trimmed reserved DOS device names via `IsReservedDosName`), check fail-closed ancestor-and-self reparse points
  (`HasAnyReparseAncestorOrSelf`), refuse self or descendant folder pastes and destination symlinks, walk directories with
  bounded Win32 enumeration, carry `DropEffectKind` and worker-probed `destinationIsDirectory` in `WorkspaceFileOpResult`,
  handle case-only renames safely via `FileIdInfo` + `FILE_CS_FLAG_CASE_SENSITIVE_DIR` (without `MOVEFILE_REPLACE_EXISTING`),
  support cross-volume/provider directory moves via copy-then-delete fallback and refuse Paste onto GitHub rows.
  A file collision offers **Replace**. A folder collision offers **Merge folders**, keeping destination-only children
  and updating same-name eligible files within the existing tree bounds. Both offer **Keep Both** and **Cancel**.
  Each copied file streams into an exclusive sibling, flushes, validates any preexisting target's identity and revision,
  and publishes through one same-directory rename. A cancellation or failure before that rename preserves the current
  child. Earlier successful children and created directories remain, with the published-file count shown when a merge
  stops or completes. A directory move copies all eligible children before attempting source deletion. A move that
  copies and then deletes never removes bytes that it did not copy. A file move holds its source against writers from
  before the copy until its removal, and refuses a source that another program is writing. A folder move deletes only
  the exact file versions it copied, and stops at a file that changed or appeared later. Both keep creation and
  modified times. Rebase open
  workspace and recovery paths only after a successful rename or move.
  The Files menu reads clipboard format availability. An explicit Paste acquires the file-drop data on the UI owner,
  verifies that the action is still current, and submits owned paths to the worker. **Reveal in RedSalamander**
  discovers the executable when requested on the worker, reports an unavailable install, and uses the quoted
  `--select=` argument. **Reveal in File Explorer** also runs on the worker.
- **GitHub read-through origin (`DocumentOriginInfo::Kind::GitHub`):** Opening a Markdown blob via GitHub fetches
  UTF-8 content read-only (capped at `DxUi::RichText::Document::MaximumUnits`), binds `DocumentOriginInfo`, marks
  `RequiresSaveAs() == true`, and routes **Save** through **Save As…** to a local path with zero write-back to GitHub.
  **Open GitHub…** accepts `https://github.com/<owner>/<repo>/pull/<number>` and its Files, Changes, Commits, and
  Checks tab links. Each pull request has its own Files section for the current session. It lists changed `.md` and
  `.markdown` paths from the pull request under their repository folders and opens the exact blob returned for each path. Removed files are labeled
  and open their previous contents. An empty Markdown result or a fetch failure appears in the status area.
  Apply raw output only for the current admitted request and workspace intent. A newer raw open, local open, New,
  workspace switch, close, source disconnect or reconnect, or account sign-out supersedes the earlier open. Obsolete raw
  responses leave source, focus and error UI alone. Account work and OAuth flows retain their own request identities.
