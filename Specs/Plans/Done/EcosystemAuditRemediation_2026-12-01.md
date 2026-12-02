# RedTilde ecosystem audit remediation

**DONE · 2 December 2026 · planned 1 December 2026 at `daee78b9`**

The reviewed main includes post-`v1.0.0` changes. Compare `git diff daee78b9..HEAD` before implementing and compare each proposed hotfix with the exact `v1.0.0` tag at `62800c8`. The admitted Release run at `74ab2d5` passed on x64 and native ARM64. Dedicated spelling, workspace and physical printing acceptance retain their own evidence. Start with **RT-06**, then close the printing lifetime, recovery, remote-document and save-conflict paths on the affected source.

The dictionary plan owns spelling delivery. The DxUi API 6 and proofing plans own receiving pins and adapter removal. Record an audit fix there when it depends on an upstream interface. [Dictionary and spell checking](../WIP/DictionaryAndSpellChecking_2026-11-21.md) · [API 6 adoption](../WIP/DxUiApi6Adoption_2026-11-25.md) · [Release run](https://github.com/RedSalamanders/RedTilde/actions/runs/46263299066)

## 1. Data and document identity

### RT-06 Preserve external settings changes

- [x] Give each queued settings save the accepted disk version and the fields it owns. A live reload may apply only some values, but a later save must preserve valid disk values outside its write set. Reconcile simultaneous edits to owned keys using the settings contract. If a newer disk version wins before commit, defer or re-read and merge explicitly through the existing guarded writer.
- [x] Test an external `filesRoots`, view, or window placement edit followed by unrelated preference changes. Test an external write while save is queued and while publication is staged, preservation of unknown fields, and immediate restart. Keep the existing watcher coalescing and malformed/incompatible-file refusal.
- [x] Arm the watcher through a worker acknowledgment so UI startup does not wait a full second and changes during arming still get a read. Characterize incompatible schema and failed cold backup separately. Submission currently clears the placement dirty flag, so any repeated-save finding needs an independent witness. [Live reload and save submission](../../../RedTilde/Application.cpp#L1849) · [Writer](../../../Common/Settings.cpp#L889) · [Settings contract](../../Core/Core_Settings.md)

### RT-03 Preserve the authoritative editor's undo/redo during recovery

- [x] Decide whether to reuse the current slot using the authoritative editor and workspace/session identity. Preserve Split-Source Redo when a deferred session-resume candidate arrives after an undo to clean text. Apply recovered selection through the editor that owns the recovered source after rebind and use that editor when creating retained recovery snapshots.
- Verify a deferred resume after a Split-Source edit and undo, a document switch during recovery, selection preservation, and an unchanged fresh empty-slot resume. [Recovery](../../../RedTilde/Application.WorkspaceOps.cpp#L226) · [Split authority](../../../RedTilde/Application.SplitView.cpp#L43)

### RT-05 Reject obsolete raw GitHub completions

- [x] Bind the submitted raw request ID to the accepted workspace intent. Supersede it on another raw open or later local open, New, switch, close, or disconnect where that action cancels the intent. Check the ID and workspace intent before applying text, error UI, or focus from a raw completion. Keep authentication results bound to their own request/session.
- Verify delayed A then B, A then local Open/New/switch, and A after disconnect. The later intent stays active, old documents and history remain available as defined by workspace rules, and the current request can still succeed. Use synthetic responses. [Submission](../../../RedTilde/Application.WorkspaceOps.cpp#L1019) · [Completion](../../../RedTilde/Application.WorkspaceOps.cpp#L1279)

### RT-07 End repeated conflicts when a provider lacks file identity

- [x] Distinguish provider identity unsupported from an ordinary changed revision. Keep a bound destination or other provider-supported exclusive proof for safe replacement. Return an explicit unsupported outcome when the provider cannot supply it, and keep the user's content available for a different destination. Resolve UNC share-name comparison according to the supported Windows namespace semantics.
- Verify file index zero, repeat Overwrite, a competing replacement, mixed-case share spelling and a genuinely distinct share. Preserve existing identity-aware save success. [Storage guard](../../../Common/Storage.cpp#L488) · [Network root comparison](../../../Common/Storage.cpp#L303) · [File safety](../../Core/Core_FileSafety.md)

## 2. Printing, responsiveness, and recovery

### RT-01 Own the print device through cancellation

- [x] Trace resource creation, recording, print control, and cancellation teardown across publisher and spooler threads. The per-page handshake sequences recording before AddPage and the spooler state already retains its device. Use a thread-safe isolated print device or keep all calls and release on a serialized owner compatible with the Direct2D factory. Keep command-list and device lifetimes explicit until the print worker finishes or the isolated process exits.
- Exercise normal page ordering, cancellation during record and during a held spooler call, and rapid subsequent print. Verify bounded return to the UI without loss of ownership. The routine overlap and UAF remain hypotheses. [Spooler state and handshake](../../../RedTilde/Printing.cpp#L1268) · [Direct2D threading](https://learn.microsoft.com/en-us/windows/win32/direct2d/multi-threaded-direct2d-apps)

### RT-02 Separate safe file publication from stalled driver work

- [x] Split spooler/temporary file ownership from admission to publish user output. Let shutdown disallow future publication and safely release application runtime ownership while a cancelled driver call still owns its stage. Preserve disposal and cancellation order for driver callbacks, successful output, and a staged file the driver may still be using. Validate with the existing process-work registry rather than merely extending its timeout.
- Verify stalled print-to-file then cancel and ordinary Close, successful PDF output, cancellation before publication with the original intact, and no late publication after shutdown. [Print file lease](../../../RedTilde/Printing.cpp#L820) · [Runtime drain](../../../Common/DxUiFailureHost.cpp#L166) · [Crash and close contract](../../Core/Core_CrashHandling.md)

### RT-04 Bound Split-Source mirror update cost

- [x] Measure full-source materialization and rich mirror reparse with the supported large-document fixture. Reduce the cost via a shared read-only rich snapshot interface or a coalesced revision-aware preview according to the current editor contract. Preserve latest-publication wins, selection, and independent or synchronized scrolling.
- Compare exact resulting text and scroll behavior for rapid typing, edits near document boundaries, and source/compose transitions. Include the current scroll restoration and report whether it actually fails before changing it. [Mirror fallback](../../../RedTilde/Application.SplitView.cpp#L81) · [Performance tests](../../Testing/Testing_Performance.md)

### RT-08 Publish a durable matching crash notice

- [x] Ensure the dump is complete before publishing its pending record, with an owned atomic marker update and consistent failure handling. Keep the crash path bounded and within the existing preallocated or fault-writer policy. Retain the previous valid notice if a new publication fails.
- Verify a dump write or flush failure, marker publication interruption, restart discovery, and the existing simultaneous crash owner path. [Crash reporter](../../../Common/CrashHandler.cpp#L158) · [Crash contract](../../Core/Core_CrashHandling.md)

### RT-09 Make folder collision and UI I/O behavior explicit

- [x] Confirm whether the folder prompt approves merging or replacing a whole directory. If merging is intended, state what happens to old-only children and make the UI and receipt reflect it. If replacing is intended, stage and guard the complete tree, retaining the original on refusal or failed publication. Verify both same-name and old-only children, nested collisions and interruption.
- [x] Move shell discovery and slow path validation out of synchronous UI entry points where they can block. Keep clipboard ownership on the proper thread and transfer data to background work only after safe acquisition. Test a stalled file location and unavailable clipboard without focus or stale-action regressions. [Directory copy](../../../Common/FileOps.cpp#L505) · [File safety](../../Core/Core_FileSafety.md)

## 3. Interaction, recovery hygiene, and metadata

### RT-10 Fix the affected UI paths individually

- [x] Preserve the correct print `ChooseFile` notice by operation generation if another modal blocks immediate presentation. Resume, supersede, or cancel explicitly when that generation changes. Test two print starts and a later dialog close.
- [x] Decide how Pin Files represents too little width, keep the user preference when a pane cannot expand, and avoid restarting an active collapse on duplicate input. Test narrow and restored layouts and a repeat collapse.
- [x] Deduplicate equivalent spell requests where measurements justify it and keep worker retirement/dialog startup waits off the UI timing path. Test cancellation, rescheduling and application close with a held spell worker.
- `SetView` already reaches `RefreshFind` via `SelectionChanged`. Keep that route and add a view-transition coverage case only if the existing path misses a supported transition. [Print notices](../../../RedTilde/Application.Printing.cpp#L299) · [Pane rail](../../../RedTilde/SidePaneRail.cpp#L485) · [Spell service](../../../RedTilde/SpellService.cpp#L541) · [Find refresh](../../../RedTilde/Application.cpp#L1776)

### RT-11 Preserve quarantine records and accurate release metadata

- [x] Use exclusive quarantine names so a repeated recovery failure preserves both records. Verify collision and restart discovery. Consolidate path and whitespace helpers only after proving current path and string semantics match.
- [x] Remove a duplicate installer copy only after verifying the source/destination pair and clean install, upgrade, and rollback outcomes. Distinguish shipped abilities at `v1.0.0` from post-tag features and open ARM64/performance coverage in `capabilities.json`. [Recovery quarantine](../../../Common/Recovery.cpp#L548) · [Installer](../../../Installer/Install-RedTilde.ps1#L1004) · [Capabilities](../../../capabilities.json)

## Delivery and closeout

The remediation merged in [PR #249](https://github.com/RedSalamanders/RedTilde/pull/249). The test-hook build correction merged in [PR #250](https://github.com/RedSalamanders/RedTilde/pull/250). Exact main `4d5d6d35ec731c21309777c54d884450d70b52f5` passed native x64 and ARM64 Release regression and both native production ZIP checks. The local six-profile matrix, Microsoft Print to PDF, installation sequence, crash probes and Split Source measurement are in the [reviewed evidence](../../../Measurements/EcosystemAuditRemediation_2026-12-02/README.md). [Hosted run](https://github.com/RedSalamanders/RedTilde/actions/runs/46976268943)

The tag review distinguished the print and crash paths from the later editor and workspace scope. Physical output and interactive focus keep their release acceptance in the owning records. The print parser retains a borrowed input view, while GitHub callers need an owned mutable string. Storage comparisons keep their handle-derived namespace identity as well as path matching. The audit preserves those boundaries.

- [x] For any shipped hotfix, demonstrate reachability at the tag first. Record the source, app/SDK pin, affected tests and remaining release gates. Preserve the existing native release policy and required physical printer or desktop evidence for those paths.
- [x] Adopt only the reviewed CI-01/02 engine pin. Route CI-04 nested-header coverage through the actual lint lane and retain the compiler-free PR policy. Update the owned contracts for each shipped behavior, then archive this WIP record when its fixes and explicit receiving obligations are resolved. [Run evidence](../../Testing/Testing_RunEvidence.md) · [CI contract](../../Build/Build_UnifiedCI.md)
