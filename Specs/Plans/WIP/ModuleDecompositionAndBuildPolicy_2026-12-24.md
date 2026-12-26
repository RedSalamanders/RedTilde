# Module decomposition and build policy (2026-12-24)

Status: **ACTIVE** — Wave 1 (and Waves 2–3) of
[Adversarial architecture and code quality remediation](../Done/ArchitectureAndQualityAudit_2026-12-23.md) closed on
2026-12-24, along with `AQ-BUILD-02c` and `AQ-BUILD-03` below. `AQ-ARCH-02a` completed on 2026-12-26; remaining
structural and build-policy items proceed one PR at a time as scheduled.

This work was split from that audit because it changes structure and policy, not incorrect behavior. Counts below were
taken at `origin/main` `12017e8` unless marked otherwise; refresh them before starting the next item.

## Work items

| ID | Evidence | Location | Observation and proposal | Acceptance |
| --- | --- | --- | --- | --- |
| `AQ-BUILD-01` | Read | `build.ps1:135-153`, `Specs/Build/Build_Toolchain.md:114-119`, `RedTilde/RedTilde.vcxproj` | `build.ps1` cleans first-party outputs whenever any compiled source changes. This is the documented contract, so allowing incremental Debug builds is a policy decision that must keep its stale-output guarantees. There is no shared precompiled header. The project lists 20 `<ClInclude>` items for 40 headers in `Common/` and `RedTilde/`. | Contract updated first; receipt tests show unchanged objects are kept while dependency, flag and toolchain changes still clean; measured build times. |
| `AQ-BUILD-02a` | Read | `.clang-tidy`, `Tests/Tooling.Tests.NamingStyle.ps1` | No script or workflow runs `clang-tidy`; the naming test checks only its configuration and source patterns. Add a real lane, then further checks one at a time. | The lane runs and reports zero findings. |
| `AQ-BUILD-02b` | Read | `Directory.Build.props`, `Build/NativeBuildPolicy.targets` | Release does not set `/guard:cf` or `/CETCOMPAT`. This follows the shared native build profile, so coordinate with `RedSalamanders/.github` and DxUi. | Shared policy agreed; clean Release build and paired performance check. |
| `AQ-BUILD-02c` | **Done (2026-12-24)** | `RedTilde/Application.h`, `RedTilde/ImageLoader.h`, `RedTilde/Application.WorkspaceOps.cpp` | Test-only friend declarations (`DesignRefreshProbe`, `CloseProbe`, `PaperProfileProbe`, `PerformanceProbe`) and `keepLegacyTestHook` are now gated behind `ENABLE_TESTS`. Verified with zero warnings in Production-Only `x64 Release` and all 6 builds. | Release and test builds have no warnings and no unguarded test-only friends. |
| `AQ-BUILD-03` | **Done (2026-12-24)** | `RedTilde/RedTilde.vcxproj`, `RedTilde/Application.h`, `RedTilde/Main.cpp`, `package.ps1`, `Tools/Invoke-ProjectCi.ps1` | **Enforced `ENABLE_TESTS` separation in Production Release.** `Tests/Application.Tests.Performance.cpp`, `PerformanceProbe`, test-only `LaunchOptions` fields, and `--benchmark`/`--performance-probe`/`--resource-probe`/`--cycles`/`--control-diagnostics`/`--diagram-clipboard-probe` are gated behind `ENABLE_TESTS`; Production Release compiles zero `Tests/` translation units and refuses all 22 gated switches with exit `2` before creating any data directory. `--capture` (portable smoke) and `--redmonitor-probe` remain documented zero-overhead Production Release exceptions. | Production Release (`build.ps1 -Configuration Release -ProductionOnly` / `package.ps1`) verified with `testsEnabled: false`, `smokePassed: true`, and 22/22 exit-`2` refusals; Release + `ENABLE_TESTS` passes 291/291 tests. |
| `AQ-ARCH-01` | Read | `RedTilde/Application.h`, `RedTilde/Application*.cpp`, `RedTilde/PrintPreview.cpp` | `Application` spans about 18,900 lines across its header and 11 sources, has 36 includes in its header, and grants friendship to 16 test entry points and `PrintPreview`. Toolbar buttons use numeric indices. `BeginClose` does not close the compose popup explicitly. Extract one state-owning controller at a time, name the toolbar buttons, and use one route to dismiss transient UI. | Behavior and capture suites pass unchanged after each extraction. |
| `AQ-ARCH-02a` | **Done (2026-12-26)** | `RedTilde/ImageLoader.h`, `RedTilde/ImageLoader.cpp`, `RedTilde/RedTilde.vcxproj` | Moved `RichImageLoader` implementation and `State` definition out of `ImageLoader.h` (427 → 73 lines) into `ImageLoader.cpp`, keeping `#if defined(ENABLE_TESTS)` probe helpers out-of-line behind `ENABLE_TESTS` and updating `DesignRefresh.cpp` / `PaperProfile.cpp`. Single-sample clean rebuild (`-SkipRestore -Rebuild`): `x64 Debug` `00:00:25` → `00:00:25`, `x64 Release -ProductionOnly` `00:00:37` → `00:00:41` (`0 warning(s), 0 error(s)`). | Behavior unchanged; build time measured before and after. |
| `AQ-ARCH-02b` | Read | `Common/GitHubClient.cpp`, `Common/RemoteImage.cpp` | Both contain a similar asynchronous WinHTTP transfer core. Extract a shared one only if the image loader's stricter address and redirect rules stay explicit. | Existing security and cancellation tests pass for both. |
| `AQ-ARCH-02c` | Read | `Common/Storage.cpp`, `Common/FileOps.cpp`, `Common/Files.cpp` | Volume fingerprint and file identity code exists twice, and case-sensitivity probing exists in two files. Centralize them. | File-safety suites pass, including remote and legacy identity fallbacks. |
| `AQ-ARCH-02d` | Read | `Common/Settings.h:235`, `RedTilde/AsyncFiles.h:199`, `RedTilde/SpellService.h:96` | These `Initialize` functions return `void`. Return `[[nodiscard]] HRESULT` and stage new state before closing the old. | Failed initialization keeps the prior state and is reported. |
| `AQ-ARCH-02e` | Read (sizes only) | `RedTilde/Printing.cpp`, `RedTilde/PaperProfile.cpp`, `RedTilde/GitHubService.cpp` | Large files with separable parts: print session and pagination (2,011 lines), the BibTeX parser (within 1,641 lines), and the GitHub request switch. Split them only alongside related work. | Existing suites pass unchanged. |
| `AQ-TEST-03` | Read | `Tests/Application.Tests.Core.cpp:286-304`, `Build/Harness.psm1:566-573`, `Tests/Application.Tests.Settings.cpp:597`, `Tests/Application.Tests.DesignRefresh.cpp` | The `Editor` partition rules are written once in C++ and again in PowerShell. Test helpers such as `Require` are redefined across test files, and two files each carry a loopback server. `DesignRefresh.cpp` has 6,642 lines and `Core.cpp` 3,555. The watcher burst test uses 5 ms sleeps. Keep one partition source, share the helpers, then split the large files by domain. | The case catalog union is unchanged and every existing case still runs exactly once. |

## Specs expected to change

- `Specs/Core/Core_Architecture.md`
- `Specs/Core/Core_CrashHandling.md`
- `Specs/Build/Build_Toolchain.md`
- `Specs/Testing/Testing_Validation.md`

## Done criteria

- Each item is completed with its acceptance evidence, or declined here with a reason.
- Update `Tests/NativeInventory.json` and `Tests/test-scopes.json` with every file move.
- Keep each change to one item. Do not combine a structural move with a behavior fix.
