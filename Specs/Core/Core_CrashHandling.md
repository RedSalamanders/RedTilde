# Local crash handling and process failure boundaries

Status: current normative contract

Settings, theming, live reload, preferences persistence, and Close worker settlement live in [the settings contract](Core_Settings.md). Process ownership and application lifecycle boundaries are summarized in [architecture](Core_Architecture.md).

## Local crash handler and minidump retention

Install local crash handlers before creating UI or starting workers (`InstallCrashHandler` in `Common/CrashHandler.cpp`; rejects empty, relative, or embedded-NUL crash paths with `E_INVALIDARG`). Use fixed buffers for the fault writer. Flush the complete minidump, rename its owned staging handle to a new `.dmp`, and close it before staging the notice. Flush the UTF-16 notice and atomically replace `pending.txt` by handle. Any earlier failure leaves an existing notice intact. If notice publication fails after a complete dump, keep that dump for manual inspection. Failed stages are removed only through their owned handles. DbgHelp must be loaded before a fault occurs. Prepare and validate the absolute drive or UNC path before a fault.
When a staging filename or report exceeds the legacy Win32 path limit, open and rename it through the
extended namespace using fixed storage. The pending notice preserves the normal path spelling.

Handle unhandled SEH exceptions, `std::terminate`, invalid CRT parameters (`_set_invalid_parameter_handler`), pure virtual calls (`_set_purecall_handler`), and `SIGABRT`. A reentrant crash must not recurse: `WriteReport` keys its `ownerThread` CAS on `GetCurrentThreadId()` (retaining `faultThread` for `MINIDUMP_EXCEPTION_INFORMATION`) and waits on the active dump event instead of writing concurrently.

On a healthy interactive launch, claim the pending report (`pending.txt`) once and show its local path (`IDS_CRASHREPORT`). A headless launch leaves a pending notice available. Keep the newest ten files in the post-adoption `RedTilde-report-*.dmp` collection by dump write time and remove each retired dump's regular `.record` sidecar. Legacy and unrelated files remain intact. Keep pruning in healthy interactive startup. Dumps may contain document text and remain local until the user chooses to share them.

The crash handler is a last-resort diagnostic, not a recovery save. Recovery snapshots are written during healthy execution. AddressSanitizer owns sanitizer diagnostics and must still pass a real detection probe before qualification.

## DxUi API-5 protocol-2 reporter

DxUi API 5 uses an explicit process-owned protocol-2 reporter (`DxUiFailureHost`). Prepare the bounded crash path, handles, and loaded DbgHelp before SDK use; start its dedicated writer thread before installing `DxUi::Failure::ProcessHooks`, and roll back `_writer` teardown if hook installation fails.

The app-owned reporter preserves the protocol record's natural `CONTEXT` alignment, places that record first, and explicitly accounts for its scalar tail; a `static_assert` size check forbids implicit member or tail padding on every compile target. Keep compiler warning policy enabled (`/Wall`) rather than suppressing alignment diagnostics.

Copy the fixed `DxUi::Failure::Record` without allocation using module-static crash buffers (keeping the faulting thread stack clean) and keep the faulting thread held while the writer attempts its dump. The dump exception stream and fixed `.record` sidecar retain the original exception, machine context, thread, source site, and frames; the writer's thread and context must never replace them. Record the actual native dump `HRESULT`; report completion has a 15-second bound. Reports use a process-creation identity plus PID/time. A missing or unwritable configured destination remains a checked diagnostic failure; never silently substitute another directory or upload.

## Process-owner lifetime and shutdown drain

Keep the reporter (`DxUiFailureHost`), module registration, and COM owner alive until all admitted callbacks (`ProcessWork`) and retained UIA peers retire. Worker admission is counted before submission, bounded to 256 callbacks, and closes before ordinary process drain. A refused submission releases its lease without publishing a job. A callback releases its lease after owned SDK objects and scopes; a WinHTTP transfer retains its lease until the final native `HANDLE_CLOSING` notification.

The print worker keeps its separate owner through any blocked driver call after relinquishing its application work lease.
Close cancels the print operation, closes file publication, and drains ordinary work. If the driver still owns the
thread-affine print device, transfer the reporter to OS teardown so its dependencies survive without waiting for the driver.

Ordinary drain pumps owner/COM messages, preserves `WM_QUIT`, then disconnects process-wide UIA providers (`UiaDisconnectAllProviders`) and retries failure-host `BUSY` for a cooperative five seconds. A component must not perform that process-wide operation. Timeout is a failed shutdown with fatal diagnostics (`DxUi::Failure::FailContract`), never permission to unload live owners.

Final `WM_ENDSESSION(TRUE)` keeps the existing 2,000-ms recovery-only allowance ([Core_Settings.md](Core_Settings.md)); its heap `ApplicationRuntime` process owner stays alive until OS teardown (`KeepForProcessTeardown`) so a held codec callback adds no ordinary drain/join deadline. In `wWinMain` (`RedTilde/Main.cpp`), `ApplicationRuntime` lives outside the inner `try`/`catch` around `Application` initialization and execution so `DxUi::Failure::IsConfigured()` stays active when handling `std::bad_alloc` and unexpected `std::exception` unwinds (without `catch (...)`).

## Checked APIs and allocation failures

Invalid or oversized `SetDocument` input and invalid file metadata leave source, selection, saved facts, recovery and histories intact. Source above `DxUi::RichText::Document::MaximumUnits` produces the localized capacity status. Quote, Code Block and Find refusal preserve the selection and both history directions. Recovery parsing and serialization validate source, path and selection before writing or publishing. Refused serialization preserves its output buffer.

Unexpected C++ allocation failure (`std::bad_alloc`) remains fatal, including at application worker and resource-formatting boundaries.

## Isolated crash, sanitizer, and failure-report probes

Crash and sanitizer probes run only in isolated harness child processes under `ENABLE_TESTS`:

- `--crash-probe`: triggers an unhandled non-continuable exception through the installed crash handler to prove one local minidump (`MDMP`) and `pending.txt` marker are written.
- `--recovery-crash-probe`: stages two dirty workspace documents, waits for settled recovery checkpoints, and triggers `CrashProbe()` so `--recovery-restart-probe` can prove restart restoration.
- `--recovery-restart-probe`: relaunches against the staged `--recovery-crash-probe` directory, verifies both recovered documents, and validates original disk files remain untouched.
- `--linked-save-crash-probe`: interrupts a multi-hardlink save at its controlled partial-write checkpoint (exit 79) with its writer and recovery lease still live so `--linked-save-restart-probe` can prove recovery preservation.
- `--linked-save-restart-probe`: relaunches against the interrupted hardlink fixture and verifies released recovery lease and admitted restoration.
- `--preferences-probe`: cycles appearance themes (`Light`, `Dark`, `Paper`) and exits immediately to prove asynchronous settings flush on close.
- `--failure-host-probe <kind>`: exercises protocol-2 failure-host recording and shutdown drain boundaries in an isolated child process.
- `--asan-probe`: exercises an intentional isolated heap-use-after-free read in `ASan Debug` builds so `test.ps1` verifies real AddressSanitizer instrumentation.
- `--failure-report-self-test`: verifies test-process failure routing (`RedTildeTestFailureReports::RouteAwayFromDialogs()` and `RedTildeTestFailureReports::RunSelfTest()` before `InstallCrashHandler`), ending with stderr diagnostic text and exit code `3` without modal dialogs in Debug / ASan Debug, and exiting `0` in test-enabled Release.

In test-disabled production builds (`!defined(ENABLE_TESTS)`), every test, probe, and benchmark switch (`--self-test`, `--test-scope`, `--list-tests`, `--design-interactive-probe`, `--diagram-clipboard-probe`, `--crash-probe`, `--recovery-crash-probe`, `--recovery-restart-probe`, `--preferences-probe`, `--asan-probe`, `--linked-save-crash-probe`, `--linked-save-restart-probe`, `--failure-host-probe`, `--failure-report-self-test`, `--benchmark`, `--performance-probe`, `--resource-probe`, `--cycles`, and `--control-diagnostics`) refuses immediately with exit code `2` before resolving profile paths, installing the crash handler, or creating a private data directory; `Tests/Application.Tests.Performance.cpp`, `PerformanceProbe`, test-only `friend` declarations, and test-only `LaunchOptions` probe fields are omitted under `!defined(ENABLE_TESTS)`. Only two explicitly approved zero-overhead exceptions remain outside `ENABLE_TESTS` in Production Release: `--redmonitor-probe` (per [RedMonitor integration](Core_RedMonitorIntegration.md)) and `--capture` (clean-extraction smoke in `package.ps1`, carrying zero steady-state memory or CPU cost during ordinary launches). Standalone informational flags (`--version`, `-v`, `--help`, `-h`, `/?`, `-?`) likewise exit without creating profile or `Crashes/` directories. See [validation and evidence](../Testing/Testing_Validation.md).
