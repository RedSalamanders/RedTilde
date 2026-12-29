# Validation and evidence

Local build, native and tooling identities also bind the actual ignored `.ci-engine`
through the shared `Get-CiPinnedEngineInputsIdentity`. The generated checkout must be
ordinary, independent, clean and at `.ci/project.json`'s exact pin before evidence
reuse. Fresh raw engine bytes participate; generated engine `.build` output does not.
This input is separate from product iteration maps, grants no qualification or CI
delegation, and preserves the current local and main gates.

## Independently completed tooling evidence

The scoped runner verifies each independent Tooling/Format obligation immediately
after all of that scope's commands succeed, then records its original input/tool
identity before native execution. A later native failure, interruption or mutation
does not erase that earlier successful proof. A retry reuses it only while the
complete existing source/environment/tool closure still matches byte for byte.

Failed or input-mutating independent commands publish no reusable success and must
stop before native execution. A later source change invalidates reuse of an earlier
tooling record even when that original record remains preserved. Native receipts
retain their own post-execution verification; a failed or mutated batch never advances
the affected iteration baseline or grants repository/native/platform qualification.

Owned design-capture fixture directory names retain the complete 128-bit GUID in compact `cf-` plus
32-hex form. Fixture writes use absolute extended Windows path spelling for the
target and its atomic staging sibling below nested evidence roots, independently
of the host's legacy long-path setting. This changes neither fixture content nor its file/junction ownership,
rendering, keyboard, focus or theme assertions; it does not establish arbitrary long-path product support.

Storage failure regressions direct write and flush refusal through a thread-local fault under
`ENABLE_TESTS`; production builds contain neither the setter nor the injection branches. Assert
the actual owned staging handle closes before deletion, original bytes/stamp survive, and no `.tmp` remains.
Rejected settings tests cover synchronous/asynchronous persistence and real hidden view changes. Draft and
template tests compare exact LF/CRLF/CR/mixed source, normalized recovery previews, unchanged-draft identity
and one-step history. Find uses invalid precommit UTF-16 admission to prove suppression unwinds and retry works.

Provider-fallback fixtures direct an unsupported result at the actual replacement boundary and distinguish
the same status at flush. Assert independently durable source before mutation, complete file identity/BOM/EOL
preservation, missing-recovery refusal, unchanged saved facts on write/partial-write/flush failure, recoverable
source after restart and conflict revalidation after replacement refusal. The actual local Win32 pipeline and
production-free fault controls establish functional behavior, not native cloud/share/WSL qualification.

Hidden no-activation scenarios observe foreground events filtered to the test process, including brief
activation followed by restoration or window destruction. Subscribe before creating the application,
retain the observation throughout the scenario, and check both queued events and current ownership.
Teardown-specific coverage checks again after destruction of the owned application.
Do not require an unrelated user window to remain foreground: the person may switch or close their own
windows during a hidden run. Keep window-visibility checks and all logical-focus assertions. Observer
negative controls replay its callback privately; they never activate a window or emit a false desktop event.

Hidden shortcut fixtures stage their calling thread's requested keyboard state immediately before each
direct key or wheel dispatch, after any preparation or earlier command that can pump messages. Retain and
restore the original thread state at fixture exit; never inject physical input. A modifier setting before a
sequence of commands does not establish the modifier state of every later command in that sequence.

Editing-boundary consumer tests MUST use the exact adopted SDK's public APIs:
route Source Enter/Shift+Enter through the hidden application's normal window,
verify LF/CRLF/CR source, caret, one-step history and recovery, and exercise native
ACP QueryInsert plus locked overflow/in-range retries at the document ceiling on
the consumer Editor in a headless ControlHost. Do not manufacture an active native
session for a hidden HWND. Independently check the actual hidden application's
last accepted preview, overflow refusal, exact-capacity commit and source mirror,
and check a retained native store after its consumer host is destroyed.
File-paste admission uses owned structured content, including hostile quote/line
break names, and verifies unchanged replacement/source/history on refusal in
every view. Never use the person's clipboard or a private SDK implementation
header. These controlled cases do not establish physical IME or clipboard acceptance.

The hidden `markdown-style` capture scenario uses invented content matching the
heading/flow/equation/table/quote example. The Captures suite runs it at 96, 144
and 192 DPI and preserves each image's actual viewport/DPI provenance. Verify
visible heading rules, neutral horizontal table lines, content-sized columns and
centered display objects; these screenshots supplement geometry/source-affinity
tests and do not establish native-monitor or platform acceptance.
The `caption-close-hover` and `caption-maximize-hover` variants use the same
invented source at all three DPIs and synthesize hover only on the hidden host.
They preserve ordinary scenario/build/DPI provenance without moving the pointer,
taking focus, or opening the native Snap flyout.
Synthetic hover is applied after the final preparation message pump and retained
through readback. At each DPI, resting, close-hover and maximize-hover PNG hashes
must differ, so valid provenance alone cannot qualify a missing visual state.
Interaction probes settle content before staging synthetic input and capture the prepared frame without pumping ambient pointer-leave messages for their hidden HWND. Standalone captures retain their final preparation step.
The bounded application preparation helper drains independent Markdown analysis, source/code ink, line numbers
and whitespace marks for both visible editor surfaces before declaring capture quiescence. Content readiness
alone does not establish completed cosmetic publication. This harness rule never makes cosmetic work a
production input/frame prerequisite; visible production windows continue through their event-driven host wakes.
The large source-guide capture regression preserves exact source/history and proves no desktop activation.
The shared host stages hidden captures before swap-chain presentation; a consumer
must not read the D2D swap-chain target after Present and assume it is the current frame.
Release-policy evaluation uses the pinned SDK's current defaults plus explicit
consumer bindings and compiler/linker negative controls. Its v2 lease-policy
receipt records `sdkDefaultProfiles`; the historical v1 omitted-argument regression
remains historical evidence rather than a requirement to reproduce a repaired SDK bug.

Use `validate.ps1` for links/spec indexes, skill metadata, dependencies, resource string parity/usage/placeholder-formatting (`Tests/Tooling.Tests.ResourceStrings.ps1`), naming style with C++14 digit separators/attributes/elaborated types/reserved checks (`Tests/Tooling.Tests.NamingStyle.ps1`), fail-closed real-location contract requiring `testsEnabled -eq $true` build receipts (`Tests/Tooling.Tests.RealLocations.ps1` covering opt-in `Tools/Test-RealLocations.ps1`), per-user installer behavioral regressions (`Tests/Tooling.Tests.Installer.ps1`), and build inventory; aggregate all failures.
The [skill package contract](Testing_SkillPackages.md) defines structural, package-reference and root-guidance
checks. The engine owns the negative fixtures, which run without native builds or desktop access.
`Tools/Test-RealLocations.ps1` is strictly opt-in (never invoked by default headless tests or hosted CI) and fails
closed before creating any file unless given an absolute non-reparse manifest declaring enabled `selftest` roots (rejecting forward/back-slash device/NT paths, dangling reparse links, and Known Folder Move profile Desktop/Documents paths).
Use `format.ps1 -Check` for C++. Scoped iteration uses `Test-Changes.ps1 -Explain` then the affected default.
The `Captures` scope reads at least 47 positive Mermaid fences from `docs/examples`, including
the Timeline with repeated periods, S03's review cycles, C03's reciprocal links and T01–T05 (mind map, theme colors, cardinalities, reversed joins and nested groups). Each positive
fence must produce a visible native diagram with complete bounds in Compose at 96 DPI and Split at
144 DPI. Each reviewed unsupported or malformed fence must retain its complete literal envelope,
report its expected diagnostic kind, and leave an independent supported diagram intact. The run
retains the sample path, fence line, source digest, capture provenance and exact binary.
X14 rejects a Timeline continuation after a new section as malformed. The private desktop
clipboard probe requires three passing cases including `Editor.MixedMathCapacityPasteAndPrint`.
That case also runs headlessly with text admission, checks the first visible equation, the last
displaced fraction and recovery across the shared object limit in both views, and verifies
native print submissions across a page boundary. Editor runs also exercise heading and link
commit, cancellation and Undo away from the caret and contextual row, column and table selection.
PrePush plans all six profiles with runtime execution on x64. Its exact reuse rules account for successful
matching local evidence. Hosted CI retains its separate qualification policy.

Mock build/admission fixtures use an explicit version matching their synthetic executable, independently of
the inherited hosted product version. Every positive and negative admission probe receives that same explicit
version in an isolated child process. A separate negative probe requests a different version and must be refused.
Keep source-byte, installed-header, compiler-context and resolved-dependency refusals under the matching
version so an unrelated inherited-version mismatch cannot make those negative controls pass vacuously.
Fixture tests never change the application's real build-admission or version policy.

The reviewed Core catalog keeps Storage, Settings, Recovery and Editor ownership. The complete Editor list
is checked before execution. The public runner uses six hidden child processes
(`EditorContent`, `EditorRichText`, `EditorWorkspace`, `EditorMedia`, `EditorPerformance`, `EditorRendering`).
Each child retains its 90-second watchdog in Debug and Release and 180 seconds in ASan Debug.
Every child must execute exactly its declared cases, and their
unique union must equal the full Editor catalog before recording a successful Editor result.
Each case MUST create its own input files in its assigned data root. A case MUST NOT rely on another case's
capture, execution order or a shared child process; resource tests must create their image fixture before
admitting its relative reference, including when the full catalog is partitioned.
Direct `Editor` and `All` selection retain their complete case sets; legacy `EditorBehavior` retains all non-Performance/non-Rendering
Editor cases. Media ownership is selected first by the case-sensitive tokens `Image`, `Bitmap`, `Mermaid`,
`Diagram`, `Math`, `Equation`, `CodeHighlighting` and `Http`. Remaining Window/Outline cases and the
Editor DesignRefresh/Files/PersistentFolder/Workspace/Startup prefixes belong to Workspace.
Of the remaining cases, names starting with `Editor.Compose`, `Editor.Split`, `Editor.Spelling` or
`Editor.Print` belong to RichText. Content owns the rest. Native listing and execution must match these
independently reviewed case unions.
Empty/duplicate groups, omissions, duplicates, catalog-only
execution and failed/timeout children cannot qualify a group. This separates expensive independent scenarios
from the behavioral batch; it changes no case assertion or performance acceptance band. Preserve earlier
whole-Editor and whole-behavior timeouts with their original source, binary and raw reports. Before each
executed case, flush its name to the partial report; flush the result and diagnostic `elapsedMs` afterward.
Elapsed case times are diagnostic observations, not performance-policy acceptance or new assertion limits.
When original working input bytes differ from governed checkout text conversion, retain originals and
their per-file map/archive hash. A Git commit alone does not recreate those working bytes. Label later
Git-derived checkouts as reconstructed and verify actual identity before reuse; never rewrite historical
receipts or guess line endings to satisfy a source hash.

Native test filenames use `Scope.Tests.Behavior.cpp/.h`. Cover strict Unicode and EOL/BOM round trips, invalid
input/capacity rejection, atomic write failure, external conflict, dirty-state/undo, view history/selection,
semantic formatting, local source, search/outline, image decoding/cancellation, Mermaid literal fallback,
equation parsing/unsupported input, settings fallback/live application and isolated crash reports. Native math
tests require both inline/display objects, matrix/delimiter geometry, local source/undo and device replacement.
File-lifecycle regressions hold the real worker at an event barrier before I/O, then execute the ordinary Close
command in a hidden window. Cover save success, actual replacement failure, retained recovery and original bytes,
duplicate Close, later edits, a usable retry, Open abandonment and stale-result refusal after Cancel.
If a user edits during Save and cancels Close, verify the admitted text in the original file. Wait for
the existing recovery write to settle without requesting a new checkpoint. Check that the only retained
recovery copy contains the later text and original path. Test-only
barriers and picker substitution are excluded from production; release them on every fixture exit and retain
source-bound failing receipts before changing runtime behavior. Pump only the owned HWND, including its shutdown
notifications after host retirement, without acquiring desktop focus or clipboard.
State/class diagrams must become native objects with exact local source access. Recovery checks strict Unicode
envelopes, corruption/future versions, live-session leases, coalescing, cancellation, dirty Save As restoration,
unapplied drafts, original-file preservation and a real process crash followed by restart.
The crash/restart probe edits two actual Markdown files through ordinary Files activation, checkpoints both,
crashes the isolated child, then restores both exact sources as independent dirty Save As copies. It also proves
both original files unchanged. Native workspace cases cover Compose/Source/Split histories and oriented selection,
external file changes while inactive, all-document prompt cancellation, duplicate original paths, untitled copies,
64-document refusal, active leases, independently retired checkpoints, continuous typing's five-second admission
bound, cancelled/final session termination and holding a completed Open behind a local draft. These hidden cases
do not acquire desktop focus or claim OS restart, physical IME/AT or real-location qualification.

App-derived work has behavioral coverage: hidden mirrors retain their revision through Compose/Source edits;
entering Split and subsequent Split edits synchronize source/selection without resetting editable history.
Attached hidden text-service import/app-callback integration covers growing previews, equal-length scalar and
CRLF boundary replacement, cancellation retaining seeded undo/redo, and one result commit followed by undo/redo.
It uses the actual editor and installed application callbacks; it does not qualify OS IME message delivery or
physical composition. Hidden native-message attempts that the host correctly refuses remain failed fixtures.
Prose edits do not relayout chrome, but shifted outline targets still navigate correctly and changed heading
labels/levels update their controls. Dirty state must survive direct resets and same-length edit/undo. Inspector
tests distinguish code from current math syntax and retain the oversized-source guard. Native completed-frame
and default/WARP resource probes run through the same executable as Core, with their paired study protocol in
[Testing_Performance.md](Testing_Performance.md).

PowerShell evidence tooling has independent numerical oracles under `Tests/` and is syntax-checked with the
other scripts. Retain the full v2 study audit and adversarial rejection receipts alongside the raw studies.
Independent scope commands pass their manifest `arguments` to a child PowerShell with `-File`. The shared
engine's fixtures cover empty argument arrays and named switches. RedTilde's product fixtures cover its source
rules, native partition and receipt admission.
Native-v2 diagnostics also require cheap settled-memory snapshots, complete command CPU/processor arrays and
observer coverage. Observation tests cover process disappearance and single reads of volatile properties, CPU
classification and UTC/local/JSON date representations. An incomplete trace is retained as a failed collection;
its native measurements can be audited independently without qualifying host quiet or pooling attempts.
Optional command diagnostics require complete ordered phases, bounded subphase wall/CPU, reconstructed full
owner CPU and actual rendered-frame counters. Refuse missing/reordered/negative samples, early global inventory
and a missing late thread count. Replay older native-v1/native-v2 receipts without optional diagnostics unchanged.
The hidden native Core probe exercises both views with diagnostics enabled and checks idle quiescence after
the primary memory observation. New instrumentation requires a common baseline before the production repair.
Caption regressions cover Unicode names, immediate clean/dirty transitions, same-value dirty edits, source/history
restoration after a burst, failed Win32 writes and reentrant identity replacement on the app-owned hidden window.
Validator-owned evidence regressions replay the retained small fixture and reject six integrity-consistent
semantic corruptions for their expected reasons; they never substitute fixture replay for native execution.
Declared current diagnostics cannot downgrade to the readable legacy prototype to omit caption evidence.

Preference-persistence tests await the SettingsWriter's bounded idle boundary and require its successful status
before opening the settings file once. Polling LoadSettings while the writer is active can hold a read handle
that blocks atomic replacement. The nested-view regressions retain their two-second wait budget, exact persisted
view and source/history assertions; do not retry a failed write or change production file-sharing policy to make
the observer pass. Retain the writer HRESULT on failure. A controlled held-reader reproduction establishes that
interference mechanism; it does not attribute an earlier failure whose worker result was not recorded.

Keep compiler-change failures and new-toolchain builds distinct from earlier successful receipts. A later
documentation/tooling edit requires a fresh source-bound build receipt even if the native binary stays identical.
Retain the original runtime receipt/source identity when closing documentation or validation-tool changes. Reuse
its native result only after proving identical compiled inputs, native harness, dependency, compiler, binary,
profile, environment and scope; run the changed validation tools separately. Never rewrite a historical receipt
as new execution. A changed native artifact requires the affected native execution again.

Current build receipts are schema 2 and bind the full source identity, byte-hashed compiled first-party inputs,
exact clean DxUi lock commit and source tree, source/package public-header inventories, resolved consumer-properties
bytes and evaluated dependency paths, selected compiler context, and complete output artifact closure. Before touching
the receipt or restoring dependencies, `build.ps1` rejects reparse points in the output, intermediate and
dependency-restore ancestry. It then revokes the prior successful receipt; every failure leaves the profile ineligible
for `-SkipBuild`. Unknown or mismatched build inputs require a verified
app-profile clean before compilation; documentation-only changes may reuse identical compiled outputs while updating
the full source binding. Tests, packaging and performance runs must use the shared artifact admission check. Old
receipts remain historical evidence only and cannot admit a current executable.

The app's `--self-test` and `--capture <path> --scenario <name>` never activate a window, read/write the system
clipboard or synthesize desktop input. Drive the same app/control commands as the UI. Native rendering captures
come from the public host's diagnostic bitmap hook and WIC; record the exact binary/dependency/scenario identity.
No desktop screenshot or Computer Use capture establishes app correctness.
The Compose and Split heading Backspace cases send two ordinary key presses to
the hidden application window before preparing the new frame. They check the
exact source and caret, the rendered paragraph, separate undo steps and the
Split mirror's source and input ownership. The boundary replays also cover a quoted ATX heading,
joining two sibling task items after a pending grapheme deletion, forward Delete through a combining
grapheme and its link wrapper, and a second Backspace in a just-emptied table cell. Each checks exact
source, caret, Undo and the current Split mirror.

`Editor.EncodedDuplicateHeadingAnchor` exercises jump, return, heading rename and Undo in Compose and
Compose-active Split. Check the original reversed selection, scroll and focus after return, including
from Split Source. A rename retires the saved origin and makes the old fragment unresolved. After Undo,
follow the restored link again to create a fresh return. Check the exact source and Split mirror.

`Editor.ComposeAndSplitGraphicalTableRange` drives Shift+Arrow, Delete, Undo and Redo through the
editable view. Keep the same visible cell rectangle after resizing, then clear it with Escape and type into
a cell. Invoke the contextual row insertion and check its separate Undo step. Verify the exact CRLF
Markdown, alignment, neighboring cells, keyboard focus and the Split mirror. Save and reopen the file
in a fresh hidden editor to verify one native table with exact source and empty history.

`Editor.SpellingProseExtractionAndExclusions` checks formatted prose, contractions, accents, code and link
boundaries plus a word at the chunk limit. `Editor.SpellingMidWordFormattingAtomicReplaceAndUndo` checks
one issue on two source fragments in Compose and Split's source pane, with a single correction and undo.

`Editor.ComposeAndSplitGraphicalKeyboardAndCodeCopy` drives arrows, Home, End, page movement,
Shift selection, Ctrl word and paragraph movement, Ctrl+Shift extension and Ctrl+Backspace/Delete
through the normal key route in both graphical views. Include a combining mark and a word spanning
formatted and ordinary text. Check the visible caret,
exact Undo and the current Split mirror. Compare the code Copy button's pixels before and during hover.
At 90 percent text size, compare the first and last glyph positions of `Quantity`, `Samples` and
`Complete` in the shipped table fixtures. The private clipboard child also clicks each view's Copy code button and checks the exact
Unicode payload, selection and focus on its isolated Windows station.

Custom invented documents use `--document <path> --scenario sample-document` for Light or
`sample-document-dark` for Dark. These scenarios preserve the loaded document rather than substituting a
built-in fixture. Saved preferences do not choose a hidden capture's theme. Sidecars record the rendered
appearance separately from the ambient System preference and bind the document's fixture basename.
Image-paste and image-consent captures each verify their explicit Light/Dark appearance independently of the
clipboard priority preference. A light consent scenario must not inherit the dark expectation from a paste-only guard.
`Tests/Fixtures/reference-dark.md` is a runtime input to the reference-dark DPI captures;
its edits select `Captures` in addition to normal Tooling/Format validation, rather than prose-only coverage.

`docs/examples/` is copied into production packages and contains the paired-performance input. It is a native
runtime/package input even for Markdown and README files; edits select conservative full coverage. Explicit
native manifest rules override documentation exclusions in both selection and native source identities,
including non-Markdown assets. Ordinary non-shipped documentation retains independent validation. A native
scope pass does not substitute for paired performance or production package acceptance.

Final gates: validator/format, x64 Debug/Release/ASan tests, real sanitizer detection, all ARM64 builds, native
ARM64 execution for runtime claims, paired Release resource/latency evidence, WARP/device-loss/hidden/dirty
render checks, physical IME/AT, and time-authorized interactive keyboard/focus restoration. Separate application
results from upstream library evidence. Keep failed receipts; a focused pass does not close a broader gate.

## Scoped iteration and exact evidence

`Test-Changes.ps1` loads the shared engine selected by `.ci/project.json`. RedTilde's
`Tests/test-scopes.json` version 2 owns the native inventory, suites, source mappings and profile matrix.
The [shared command contract](https://github.com/RedSalamanders/.github/blob/main/Specs/ProjectCommands.md#scoped-testing)
owns planning, status tokens and receipt admission. Shipped Markdown examples and the reference-dark fixture
are native inputs. Ordinary guide files select independent checks, and unknown build or source inputs widen
to every applicable scope.

The root `test.ps1` command delegates ordinary runs to Affected mode. Use `test.ps1 -Full`
for the complete direct profile or specify `-Suite Core` to retain the named Core set.
Use `Test-Changes.ps1 -Explain` for the read-only plan and `-Scopes A,B` to select scopes explicitly. Affected mode uses the
local merge base of `origin/main` by default and discovers staged, working, renamed, deleted and untracked
paths without fetching. A successful ordinary affected run can advance the source and index baseline for up
to 24 hours. A build or test attempt revokes the old baseline first. Explicit base selection, `-Force`, CI,
instrumentation, failures and capability skips prevent ordinary baseline reuse or advancement as applicable.

`-Mode Full` covers one profile. `-Mode PrePush` validates the committed changelog and runs x64 Debug,
Release and ASan Debug runtime profiles, then ARM64 Debug, Release and ASan Debug cross-builds. Use PrePush
without profile arguments. Native runtime tests require a matching host. The scoped runner lists
`INTERACTIVE_NOT_RUN` for the real keyboard and focus obligation. Execute that separate suite through
`test-interactive.ps1` after desktop admission. The ordinary direct and hosted suite sets keep their existing
hidden behavior and interactive refusal control.

The checkout/profile lease protects the scoped runner and direct build and test entry points. A held lease
refuses competing operations and accepts the owning process's children. Reusable native results bind
current source, exact engine, toolchain, environment, build outputs, profile and options, and require a
fresh per-suite report with zero exit and no skips. Failed runs and changed inputs refuse reuse. Format and
Tooling remain independent. The product's canonical input snapshots, complete runtime closure check,
production role and separate local SDK receipts remain the artifact admission authority.

The [unified CI contract](../Build/Build_UnifiedCI.md) owns hosted qualification. PR checks are compiler-free
tooling, formatting and security checks; they do not establish native acceptance. Main Release qualification
starts after five continuous quiet minutes and requires both native x64 and ARM64 test branches before either
production branch. Extended Debug, Release and ASan qualification uses the explicit manual workflow and its
selected architecture. The owner's x64-runtime/ARM64-compilation delivery scope does not change the normal
two-architecture production gate. Cross-compilation alone never establishes native ARM64 behavior.
Verify every required check on the exact PR head before merging, including where protection cannot enforce it.
Changed source, pin, runner, profile, an environment investigation or an unresolved failure requires its own
applicable qualification; an earlier source's green result cannot close that obligation.

The first HTTP case directly supplies synthetic Windows/MSVC ABI records to the internal remote-image import
filter, without raising exceptions or changing DLLs. Independent encoded expectations cover module/procedure
fallbacks, captured access-denied errors, zero/missing/malformed error metadata, and unchanged output plus
continued search for unrelated access-violation/C++ exceptions. Early URI/limit/cancel/abort checks preserve
caller bytes and existing network-module identities before the owned loopback request exercises real first use.
These record oracles establish error mapping, not recovery from an actually missing Windows system DLL.

Physical focus/IME/AT, release/package acceptance, hardware-specific qualification and paired resource/performance studies retain their owning gates. Hidden/scoped/native CI passes never close those gates. Native test basenames use contextual `Scope.Tests.Something.h/.cpp`; inventories cover active files only. Immutable historical receipts, archived source and legacy references are not renamed or rewritten.

`Storage.RecoveryCheckpointReplacement` injects refusal to remove an existing recovery snapshot.
Check a transient refusal, a persistent refusal, a competing target and staging bytes changed
with the same timestamp and length. Verify the retry bound, intact competing bytes, cleanup
and separate immediate retries for ordinary writes. A competing rename during Save must
preserve both documents and leave the accepted baseline unchanged.

RedTilde partitions its 295 registered native cases into Storage (42), Settings (30), Recovery (26) and Editor (197), including `Tests/Application.Tests.Settings.{h,cpp}` for JSON5 syntax/schema merge, one-time legacy migration, `.invalid-*` backup, 16 MiB size cap, and `SettingsWatcher` coalesced non-writing live reload, held watcher arming, field-owned staged-save conflicts, and cold backup refusal. Registration scanning includes reviewed Core `.cpp` and `.h` files from the native inventory. Native listing and execution must equal Tests/native-case-catalog.json, reject unknown/duplicate/non-self-test scope arguments, and never count a catalog listing as execution. A Full run executes each partition once in an isolated process/data root and checks the complete union; the legacy --self-test default still names All. When all four native groups run together, `test.ps1` also verifies `InteractiveProbeRefusal` and `FailureReportRouting` (`--failure-report-self-test`: exit `3` with stderr diagnostics and no modal dialog in Debug / ASan Debug, exit `0` in test-enabled Release). Editor observations remain non-cacheable because they include native resource/render measurements. Preferences, recovery-restart, captures, process-crash, performance smoke and real ASan detection are separately selectable obligations. The paired S5/S6 studies retain their unchanged source/fixture/judge and remain separate from these functional scopes.

`Recovery.StartupScanCountsUnrelatedEntries` seeds 576 unrelated files, runs the actual recovery worker, and
requires its synchronized examined-entry count to stay within 512 with a remaining-entry limit indication.
It verifies that no unrelated file becomes a candidate and all fixture bytes remain intact. The measured
old-guard counterexample and corrected worker results are separate evidence; a catalog listing does not prove
that the scan ran, and an entry-count bound does not establish filesystem latency or physical-provider support.

The shipped `redtilde --help` and `redtilde --version` commands print usage or version to stdout and exit `0` before initializing the editor,
settings, or recovery (creating no profile or `Crashes/` directory). The clean-extraction package smoke verifies both outputs and exit statuses with a system-only
`Path`, then verifies the hidden capture and production refusals. WinGet runs the same command through its installed alias.

Production packaging separately executes sixteen refusal cases against the actual clean-extracted executable:
self-test, scope, listing, interactive test, crash, recovery crash/restart, preferences, sanitizer, linked-save
crash/restart, failure-host probe, failure-report self-test (`--failure-report-self-test`), and missing operands for failure-host, scope, and interactive test. Each owned hidden child must return 2 and leave
its initially absent private data directory absent. Retain every observed result in `testOnlyEntryPointRefusals`
in the package receipt, bound to the same original executable/version/ZIP as the positive hidden capture smoke.
A failure retains its raw process logs and blocks packaging acceptance; catalog or source inspection alone
does not substitute for these executions. Compiler-free public-command fixtures also verify that default
packaging requests ProductionOnly and that SkipBuild/default paths reject test-enabled artifacts before staging.
Exercise the actual production adapter phase with complete, missing, mismatched, incomplete, duplicate,
failed, data-writing, wrong-platform, test-enabled and unsuccessful-smoke original receipts.
Successful forwarding preserves the receipt bytes; refusal occurs before emitting a successful summary or
forwarded proof. Hosted review verifies the original per-switch results and ZIP/binary bindings, alongside
every canonical native payload member and capture hash. Original green runs that omitted detailed proof
remain recorded with that limitation; never reconstruct their missing receipts from a later run.

RecoveryRestart also runs test-only `--linked-save-crash-probe` and `--linked-save-restart-probe` children in one
explicit absolute harness directory. The first exits with exactly 79 after an admitted hardlink write has changed
only part of the shared target, while its writer and independent recovery lease are still live. The second proves
the OS released that lease and the ordinary scanner offers the complete admitted source/BOM/path/selection/generation.
Both aliases must contain the same actual partial bytes. A durable checkpoint marker distinguishes this controlled
interruption from a setup failure; no destructor or fault-handler recovery write may supply the missing content.
The commands are absent from test-disabled production builds and never create a window or acquire desktop input.

File-seeding fixtures create their owned parent directories explicitly before writing. Application initialization only admits asynchronous recovery setup; tests must not depend on its worker having created a fixture directory before the first storage call.

`Recovery.DuplicateCloseKeepsUnsavedPrompt` uses an owned hidden window and a test-only prompt callback.
The callback sends a second window Close and command Close while the original choice is pending. Assert one
prompt, no queued continuation, unchanged dirty source/history after Cancel, and a fresh prompt whose Discard
can finish closing. The callback does not run in production builds and does not replace physical dialog coverage.

`Recovery.RestoreKeepsClickedIdentityAcrossUnsavedPrompt` removes the clicked candidate through the normal
Discard command and worker completion while the hidden unsaved question is open. Cover both another candidate
remaining and an empty list: Restore must preserve the exact dirty revision, selection and undo history,
leave the other copy available, and allow a fresh explicit Restore of that copy. Keep the original unchanged-code
wrong-copy failure separate from successful fixed runs. The hidden scenario preserves foreground focus.
Evaluate the recovery wait's terminal facts after pumping hidden UI: ready, settled and the expected candidate
count must agree, with successful worker status. Publishing retirement can refresh the drawer and submit a
new checkpoint. Do not pump again after accepting the wait and then assert its earlier settled observation.

The hidden responsive-layout/DPI case retains the exact initial foreground and hidden-window assertions. A failure records which predicate changed, whether the observed foreground is the test window or another process-owned window, and whether the original window still exists. These observations do not attribute a historical foreground change or permit activation; preserve the failed run separately from later qualification.

Hidden startup coverage enables ordinary startup policy only through a test-build-only LaunchOptions field,
retains WS_EX_NOACTIVATE, and uses actual recovery scanning, file workers and coalesced preference writes.
Owned I/O barriers distinguish edits before the scan, edits during read and an explicit New that abandons the
old notification state. Catalog listing and syntax-only compilation never establish runtime startup acceptance.
External-link cases use explicit confirmation and handoff seams with owned gates. They exercise real fresh-STA
COM initialization, the shared activation route, source/selection/history preservation, failure publication and
application destruction before a delayed handoff retires. They never launch a real browser/mail app or contact
the network. Native shell association and physical interaction acceptance remain with their release/input gates.

The Files dirty-transition regression uses a nontrivial invented folder model, a separately selected/focused row
and a nonzero scroll position. Dirty/undo must change only the visible current-file badge without rebuilding the
model or altering selection, focus, scroll, footer or watcher snapshot. The canonical native TreeItem providers
must expose stable filename Name and empty/Edited/empty ItemStatus across dirty/undo, while a neighboring folder's
count status stays unchanged. SDK subscribed-client tests separately cover status event delivery. Filtered and
absent snapshots update bookkeeping; root changes retain full refresh. Context-caption coverage checks first synchronization, math entry,
same-context syntax changes and cancellation, with transition-bounded construction and the command's stable
accessible Name. These registered obligations require fresh execution for the source/pin under qualification.

CI's native-scope job binds compiled inputs, test/build/workflow code, the version stamp and hosted image descriptor. A documentation-only continuation may retain the original native qualification only from an exact matching producer with all six actual successful Full native steps; skipped, failed, cancelled, incomplete or unavailable evidence cannot authorize it. The original source/profile/binary/environment evidence remains the observation; inherited rows explicitly claim no new execution, resource measurement or clipboard/environment result. Manual dispatch always executes fresh native qualification. Each native checkout verifies the descriptor before building. This also permits a documentation/Done closeout without repeating an identical already-qualified native matrix.

Reusable tooling/formatting evidence also binds the actual selected formatter path and binary hash. Installing a different formatter invalidates that evidence even when source, PATH spelling and Visual Studio metadata are unchanged. This does not change formatter selection or native behavior.


## Test-run retention

[Generated test-run evidence](Testing_RunEvidence.md) owns completed, failed and interrupted output storage and verification.

## Design refresh scenarios

The hidden capture suite runs 53 PNG/sidecar pairs (`38` base scenarios including `compose-light`, `compose-dark`,
`source`, `split`, `context-selection`, `local-source`, `settings`, `math`, `math-dark`, `mermaid`, `recovery`,
`narrow`, `high-contrast`, `files`, `find`, `focus`, `equation`, `quote-scroll-light`, `quote-scroll-dark`,
`diagram-label-light`, `diagram-label-dark`, `image-paste-light`, `image-paste-dark`, `image-consent-light`,
`image-consent-dark`, `panes-collapsed-rails-light`, `pane-hover-reveal-dark`, `split-source-active-light`,
`split-unlinked-dark`, `spelling-light` / `spelling-dark` / `spelling-high-contrast` / `spelling-proofing-light` under `ENABLE_TESTS`,
`save-confirm-dialog-light`, `files-multi-folder-and-github-light`, `files-context-menu-dark`,
`open-github-autosuggest-light`, and `open-github-autosuggest-dark`, plus `narrow`, `reference-dark`,
`markdown-style`, `caption-close-hover`, and `caption-maximize-hover` at 96/144/192 DPI). The harness additionally supports `compose-paper`, `split-dark`,
`settings-about`, and `print-preview` (under `ENABLE_TESTS`) for documentation and preview inspection. Each sidecar records requested,
native and host DPI, actual pixels/DIP, simulation state and invented fixture basename; the runner verifies PNG
IHDR dimensions and binds both hashes, toolchain, binary, source and pin in the receipt. Captures never activate
or publish environment-derived identifiers. The Files fixture freezes its proved model and retires only its
owned junction leaf before sealing evidence; the target and synthetic ordinary files remain in the run.
The Settings capture fixes its System preview to synthetic Light, independently of the ambient Windows
preference, before final layout/render. Its sidecar declares `effectiveSystemPreference=light` and
`systemPreferenceSource=synthetic-fixture`; other captures identify the Windows-preference-or-Light-fallback
origin. The existing theme regression starts the Settings fixture from both cached preference values,
requires identical actual PNG bytes and explicit provenance, and retains source/selection/history and
hidden-window focus assertions. Historical ambient captures remain unchanged observations with that limitation;
their missing preference provenance cannot establish a registry change or read failure.

Hidden preparation reconciles newly published immutable syntax with derived chrome before declaring the
scene settled, and paints that chrome on a following native frame. Device-replacement checks compare exact
pixels from the same settled scene and normalized client viewport; stale context labels are a failure.
Syntax-only reconciliation must preserve an explicit dismissal of the selected-text toolbar.
Spacing assertions measure full semantic frames or equal-font caret-top advances against the configured
line advance. DirectWrite caret hit-test height may be shorter than the line box; subtracting its bottom
cannot establish a paragraph or list margin. Viewport-clipped element bounds require explicit full-visibility
checks. Keep exact ACP, selection and history checks alongside the geometry oracle.
Hidden toolbar regressions use the canonical pretranslation hook with a native activation message and inspect
the real message queue across the callback's editor-focus transition. Command activation must generate no
character, preserve exact formatted source and remain one undo; a same-owner editor Space must still produce
its ordinary translated character. Real keyboard coverage must exercise the same pump. A direct keydown-only
control invocation does not establish translation ownership.

Hidden composition regressions reuse `Tests/Support/Support.Tests.TextServices.h` to call the canonical protected
text-service import on the actual editor through its base member pointer. They construct no derived editor,
replace no callback and acquire no visible IME session. Preview, successive same-ACP revision, cancellation and
result tests retain exact source/selection plus both history directions and committed-change/recovery counts.

`test.ps1 -Interactive` is the root entry point for the time-authorized desktop suite. It forwards the platform,
configuration, build reuse and countdown options to the existing `test-interactive.ps1` runner. Callers can still use
that command directly. Ordinary affected and full commands preserve the existing unattended test selection.
It compiles the canonical exact-pinned DxUi InteractiveLease target into the consumer's fingerprint output and
uses that library's runner/protocol for consent, warning, session ownership, watchdog and verified restoration.
Before that direct MSBuild invocation, it forwards the receipt-pinned compiler, SDK, host architecture and
configuration-specific whole-program policy through the shared build-argument helper described in
[the build contract](../Build/Build_Toolchain.md). Helper project references must not overwrite the consumer's
policy-fingerprinted SDK archive with different defaults. Evaluated lease/archive profile regressions run without
compilation, activation or input and do not replace the real authorized keyboard obligation.
The child verifies its visible direct-parent warning and held session mutex before showing or injecting; each
input sequence also checks process-owned foreground. `-InteractiveAutoStart` requires prior explicit agreement
and records the visible 30-second countdown. The stages exercise ordinary shortcut routing, preserve source and
history, and check native focus including close. The F2 stage waits for the current rendered equation before each
entry. The spelling stages exercise F7, Tab, Next issue, Escape, Shift+F10, and a right-click inside the owned
window. An independent Windows UI Automation client reads the focused editor's Text pattern and verifies
`AnnotationType_SpellingError` on a typo and its absence on correctly spelled prose. Spoken Narrator output,
physical IME and touch require their own observations. Failed children, absent stages or unverified restoration
cannot pass.

Hidden diagram checks drive the toolbar and wheel through the application, compare zoom anchors, and
verify mouse capture, pan limits and release. A repeated mouse position after full-screen dismissal keeps the toolbar
hidden. A moved pointer reveals the inline toolbar and keeps editor focus. The diagram sample captures require a visible native diagram
from the supplied fixture in Compose or Split. The full gallery includes F01–F04 and the four-link dense
join in both views. For a routing pin change, compare the exact fixture and matched viewport captures with
the previous pin. Use the independent DxUi geometry checks for crossing count, label clearance, authored
direction and straight links. Retain the product captures on the managed pin.

The diagram stage opens the toolbar with Ctrl+Shift+D, opens the native Copy menu, and checks that Escape
returns focus to Copy. It zooms the inline diagram and checks that a real mouse drag pans it
and releases capture. It then enters full screen and verifies that Escape restores the original window frame,
native editor focus, selection and source. A second authorized child creates a dedicated desktop in the
system-named noninteractive window station. Its worker attaches before initializing COM or creating windows.
Math paste, diagram export and code copy each require an empty private clipboard with no owner before
writing. While the writing window is still alive, each probe checks ownership under the clipboard lock,
clears only its own formats and verifies zero formats and no owner. Cleanup also runs on assertion failure.
The math and code probes repeat this check independently in Compose and Split.
The child pastes Unicode Mermaid into a standard Windows Edit control, imports SVG with Direct2D and decodes
PNG with WIC to verify alpha. Dismissed and stale choices must preserve the clipboard sequence number.
Both processes keep the person's clipboard untouched. The receipt binds both child results to the application,
pin and lease executable.

The case-sensitive storage fixture exercises both distinct-file and hardlink collisions before changing
the uppercase names to unique archive names. Keep the four entries in the evidence directory so the
Windows archive verifier can check the original test receipt without a case-insensitive path collision.

Before invoking that unchanged pinned native lease, the wrapper enters the shared
engine's `Invoke-CiInteractiveDesktopOperation` admission with
`RequiresInteractiveDesktop=true`. It takes Root's existing session mutex before
the native DxUi mutex, so canonical Root and consumer foreground work serialize.
Hold it only around the interactive entry; build and metadata evaluation remain
outside. Managed DxUi source and its protocol are not edited. Consent, warning,
child watchdog, all required stages and restoration remain verified by the wrapper.
`Tooling.Tests.DesktopAdmission.ps1` executes the actual call branch at recording
boundaries and checks its literal arguments, result, failure and release flow.
Those compiler-free controls perform no foreground input and grant no native pass.

An observed helper-induced archive-policy mismatch requires retention of the actual archive/command evidence and
a controlled stop before primary performance collection. An unchanged, already linked static app executable
does not prove the current archive still matches its fingerprinted policy. Preserve all prior runtime identities,
failures and uncollected study declarations; restore the canonical archive and obtain the required new-source
qualification before a newly declared continuation. Never retag prior runs or issue a primary permit to bypass it.

Tooling and Format receipt identity includes PowerShell, the selected formatter and the actual toolchain/runtime inputs. It does not discover or launch Python or inspect PyYAML: neither is a dependency of these scopes. Unrelated Python installation changes must not add a dependency to their receipt contract.

## Printing

The hidden Editor suite substitutes queue discovery, printer configuration and print submission while running the actual
application command, snapshot capture, preview controls, pagination and Direct2D page recording. Check distinct
rendered sheets, left and right navigation with boundary controls, and a preview window that preserves foreground
ownership. Exercise fractional wheel input in Fit page and the transition between sheets in Fit width. Verify the
sidebar lists synthetic physical and PDF destinations, reflows the paper and preserves the entered range. Verify a
single Print action sends the selected destination, prepared geometry, copies and collation. Assert zero submission
for cancellation, invalid ranges or copy counts, unavailable destinations and paper changes awaiting confirmation.
Verify Current page inserts the displayed number and that a retained range needs correction when paper changes
make it invalid. Check dirty and untitled documents in all three views, single-page and overlapping or disjoint
ranges, immutable admission across a later document switch, an empty page, stage-specific preview, page and
finalization failures, successful retry and cancellation at close. Compare the margin of a native graph with
the adjacent editor canvas and the white sheet in actual raster captures. Require visible printed diagram ink.
Compare the print raster of a named hyperlink with the same plain label to check that the link has no underline.
The math print case verifies native inline and display identities, checks the fraction rule and ink on both sides
in the recorded preview, and submits the same sheet through Print. A same-line double-dollar control prints as
literal text. Preview and submission preserve the original source revision.

`Editor.MixedMathF2AndPrint` opens the exact refused inline envelope through the F2 shortcut, repairs it,
and undoes the repair in narrow Compose and Split. The fraction, sum, matrix and adjacent heading link
stay native. Preview and submit the restored mixed source on the synthetic narrow paper, retaining each
sheet capture and the exact source revision and caret.

`Editor.MixedMathCapacityPasteAndPrint` fills all 128 shared slots with 127 equations and one
diagram in Compose and Split. Paste one more equation at the start, inspect the displaced fraction
in F2 and remove its denominator. Undo must restore the capacity diagnostic, then the original
source, caret and visible first equation. Print the opening paragraphs and matrix separately to
locate the page break. On the recovered document, the same sheet must carry all three rows at
the same vertical positions, with no partial rows elsewhere in that prefix. Submit every sheet
to the synthetic printer in order.

`Editor.ComposeAndSplitMathMatrixCellLimit` checks the same generated document in Compose and Split.
An exact 64-by-16 matrix prepares with finite native bounds. A 25-by-41 matrix exceeds only the
1,024-cell limit. Its display remains literal and has a `MathCapacity` diagnostic for the entire exact
envelope, while an adjacent inline equation and heading link stay native. Open the refused envelope with
F2, remove its last row and verify native recovery when leaving F2. Undo once to restore the exact source,
diagnostic and clean state. Check the live Split source and input ownership at each rendered state.

The capture scope inventories the shipped math envelopes. Require 157 positive native objects in both
Compose and Split and eight typed fallbacks. Each positive has finite visible bounds. Each fallback retains
its exact source and explanation while a separate supported equation still draws. The Editor tests also
exercise F2 repair, undo, redo, live inline and display preview, and print submission of the ruled
array from M36. Check the style gallery and table menu with keyboard input and verify source, focus,
history and dismissal in Compose and Split. Repeat rapid list joins and inline deletion before the next
preparation frame as well as after layout, including Ctrl, Shift and the 96 and 144 DPI editing paths.

For real-destination qualification, record the OS, driver, paper dimensions, exact source and fixture. Inspect
physical sheets and reopen the output from Microsoft Print to PDF and another installed virtual destination.
Check the preview against the output, including the page count, size, orientation and content. Exercise a
single page and a range, changed paper settings, focus restoration and filename cancellation. A hidden driver
probe can supply a synthetic filename and verify actual driver output and PDF annotation metadata. Manual
focus and filename-dialog checks require an agreed desktop time and retain distinct evidence from hidden fixtures.
When a host has the stock Microsoft Print to PDF queue on `PORTPROMPT:`, set
`REDTILDE_TEST_NATIVE_PDF=1` for the hidden Editor suite to exercise the application-owned file stream and
verify the complete output from the Windows driver. The fixture supplies the filename inside its data directory
and checks the exact queue and port before submission. Record the opt-in separately from the ordinary synthetic
blocking-driver and cancellation cases.

## Mocked build version isolation

Build-input guard fixtures that write a text stand-in for the executable explicitly select build number zero.
They exercise a nonzero inherited product build number in the child environment and verify the fixture receipt
retains zero. Hosted qualification version inputs must not leak into this stand-in. The production executable's
frozen-version validation remains enabled; this fixture does not establish native PE version coverage.

Wide-layout assertions explicitly size and verify their owned hidden viewport through the existing Resize helper.
CreateWindow with default placement can be constrained by a small hosted desktop; a requested initial size is not
proof of the actual viewport. Contextual-equation coverage starts at 1024 DIP, verifies deferred hidden preview,
then reveals and validates native math at 1440 DIP. Persistent sidebar-label checks use a declared 1440-DIP viewport.
No fixture changes the desktop mode, foreground window or production responsive policy.

## API-5/API-6 failure owner and checked refusal

`Window.Api6HostNoAltEnterAndPrintClock` exercises the API 6 host contracts in hidden execution: dispatching synthetic
`Alt+Enter` (`WM_SYSKEYDOWN`/`WM_SYSCHAR`/`WM_SYSKEYUP`) to the main HWND verifies `DXGI_MWA_NO_ALT_ENTER` (`DxUi #331`)
leaves the swap chain, window style, and hidden client geometry unchanged without activation; direct `EmbeddedHost::Attach`
confirms `E_INVALIDARG` without `nowTickMs` and `S_OK` with a monotonic clock; and `Printing::Start` exercises `Printing.cpp`'s
embedded host attachment and page preview rendering on API 6. Split mirror tests (`Editor.HiddenMirrorSynchronizesWithoutEditingSource`,
`Editor.SplitMirrorFallbackRecoversAfterHiddenEdits`) verify block-shared storage via public `SliceInBlock` buffer identity
and `DebugGetState().markdownPreparationAdvances`.

The Settings suite launches isolated `--failure-host-probe` children with explicit absolute data roots. Direct
and tracked-worker C++ throws and an escaping audited native throw must terminate with exactly one dump,
protocol-2 sidecar and pending marker. Verify the original thread, exception/address, instruction/stack pointers
and matching running EXE CodeView GUID/age against the actual minidump streams. A native internally handled
exception must return normally without a report. Debug/Release also exercise actual CRT allocation refusal;
ASan retains its separate actual detector rather than treating an allocator abort as the SDK allocation route.
The worker-drain case holds an SDK owner behind a real native-thread barrier: premature settlement times out,
explicit release permits full retirement and closed admission refuses another callback. The session-end child
holds a real bitmap callback, delivers WM_ENDSESSION(TRUE), and measures the terminal allowance from the final
session message rather than process startup. Its process owner remains alive until OS teardown; the held
callback must not add an ordinary five-second drain. All children remain hidden and never use desktop input.
Only the held process created by a case may be terminated on its explicit test deadline.

Editor cases cover malformed/oversized source, invalid metadata, near-capacity Quote/Code Block and read-only
Find replacement. Assert unchanged source identity, selection, dirty/saved facts and both history directions on
refusal, then a successful retry. Recovery serialization must reject malformed envelopes before mutation and
preserve its output buffer. Production packages exclude the new test entry point and refuse both complete and
missing-value invocations before creating the profile; the package and CI smoke require all sixteen cases.

## Side panes, dot rails, and bidirectional Split editing

Validation requirements covered by [Side panes and bidirectional split editing](../Plans/Done/SidePanesAndSplitEditing_2026-11-22.md):

- **Right panel toggle chrome (`P1`)**: Hidden `panel-toggle-hover` capture proves resting vs. hovered `_panelToggle`
  PNG hashes differ and paint Subtle hover/selection fills matching `_filesToggle`, paired with UIA `TogglePattern` checks.
- **Animated side panes & dot rails (`P1`)**: Verify `24`-DIP resize hysteresis prevents `Docked <-> CollapsedRail`
  chatter, `Control::Tick` settles within `200 ms` (`0` post-settle ticks, `idleProcessCpu100ns == 0`), `Remove`
  snaps immediately, `Reduce` fades in place for at most `140 ms` (`Window.SidePaneReducedMotionFadesInPlace`), dot hover shows tooltips without opening `HoverOverlay`, outer `6`-DIP edge dwell (`180 ms`) opens
  `HoverOverlay` without altering editor/mirror layout width (`0` reflow), Left dot activation performs zero-prompt
  `SwitchWorkspaceDocument` (respecting draft/busy/IME guards), and Right dot activation scrolls to the heading without
  expanding the pane.
- **Edge-attached drawers, Pin/Unpin, and hover UX polish**: `Window.SidePaneEdgeDrawersAndPinOpenBehavior` verifies sharp `0`-DIP flush edge drawers (`Surface::Kind::DrawerLeft`/`DrawerRight`), symmetric header `Pin` and `Close` buttons at minimum `200`-DIP width, `Pinned` docking in Compose and Split with `320`/`440`-DIP canvas minimum, `Unpinned` collapse to dot rail, persistence/live reload of `filesPinMode`/`outlinePinMode`, and `Unpinned -> Auto` reset on re-open. `Window.SidePaneHoverPolishReversalAndFocusHold` verifies expand-chevron/dot-gap/inner-scrollbar-margin dwell suppression, lower outer empty-rail dwell, Settings-drawer dwell suppression, mid-collapse pointer re-entry reversal (`Collapsing -> Expanding`), keyboard-focus overlay hold, explicit click-open persistence across mouse leave, and unpinned click-to-navigate dismissal vs. pinned persistence.
- **Bidirectional Split editing, linked scroll, and Find (`P2`–`P3`)**: Verify clicking either Split text viewport or
  pressing `F6` preserves exact `128`-step unified Undo/Redo across interleaved Compose and Source edits, scrollbar
  clicks preserve the active pane, leaving Split restores `_editor` authority, linked scrolling maps matching source
  scopes without ping-pong loops (`_splitScrollSyncInProgress`), unlinked scrolling (`splitScrollSync == false` via seam
  toggle, `Ctrl+Shift+Y`, or live JSON5 reload) leaves the passive pane offset untouched across scrolls and edits, and
  Find/Replace switches active highlights and `_findBar` placement without rebuilding `MatchTable`.
- Workspace dialogs, multi-folder sections, safe FileOps, and read-through GitHub (`Settings.MultiFolderGitHubAndExitBehaviorRoundTrip`,
  `Editor.WorkspaceSaveConfirmSingleMultiAndChecklist`, `Editor.WorkspaceKeepAndExitResumeAndShutdown`,
  `Recovery.SessionResumeSnapshotRoundTripAndCleanup`, `Files.MultiFolderDisambiguationAndLocationResolver`,
  `Files.SafeRenamePasteCollisionAndReparseGuard`, `Editor.FilesMultiFolderSectionsAndContextMenuOps`, and
  `Editor.WorkspaceGitHubUrlAutosuggestAuthAndOpen`, offline loopback WinHTTP/CredentialStore/`gh`-CLI/RFC-8628 suites in
  `Tests/Application.Tests.GitHub.{h,cpp}`, expanded `Tests/Application.Tests.{MultiFolderFiles,SaveDialog,Settings,Spelling}.cpp`,
  kernel-hive (`RegLoadAppKeyW`) installer tests in `Tests/Tooling.Tests.Installer.ps1`, complete scope mapping in
  `Tests/test-scopes.json`, and the five hidden 96-DPI Release scenarios `save-confirm-dialog-light`,
  `files-multi-folder-and-github-light`, `files-context-menu-dark`, `open-github-autosuggest-light`, and
  `open-github-autosuggest-dark`): prove DxUi single/multi-document save prompts with relative paths, default
  `KeepAndResume` and non-blocking `WM_QUERYENDSESSION`/`WM_ENDSESSION` relaunch restoration, colliding-basename
  folder disambiguation (`"<leaf> (<parentLeaf>)"`), non-reparse/collision-safe rename/copy/move and workspace
  path rebasing, mock/loopback-transport GitHub URL parsing/autosuggest/credential scrubbing/`gh` opt-in/RFC-8628 backoff & gating/read-through opening
  requiring `Save As…` with zero unsolicited startup network calls.
- `Editor.WorkspaceGitHubPullRequestFiles` drives a private pull request URL through the hidden Open GitHub dialog.
  The fixture verifies pagination, repository folder hierarchy, path filtering, independent folder expansion,
  exact blob opens for current and removed files, local Save As, empty results, and independent disconnect behavior
  for sections from the same repository.
