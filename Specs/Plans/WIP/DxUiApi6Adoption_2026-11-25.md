# RedTilde DxUi API 6 adoption

**IN PROGRESS (WIP).** RedTilde now pins and compiles against DxUi API 6 at
`912cb21f4ba8a0ad9cae3a5cf8f66d3c210ac58e` (`apiRevision: 6`) in
[the consumer lock](../../../Dependencies/DxUi.lock.json). This plan remains in `WIP/` until the
quiet-host API 5 vs API 6 paired performance study, hosted native x64 and ARM64 Release qualification, and separately
scheduled interactive desktop validation close.

The [v1.0 delivery record](../Done/V1ReleaseReadiness_2026-11-21.md) transferred API 6 adoption and its
paired performance study to post-1.0 work. [RedHome convergence decision D20](https://github.com/RedSalamanders/RedHome/blob/a4fa9486cb36ba82554c336983b233b8cbf98bf9/Specs/Plans/WIP/Convergence_2026-11-17.md#decided)
assigns the exact consumer pin and its qualification to this product. The separate dictionary and spell-checking
plan owns only its own producer dependencies.

## Implementation

1. [x] **Cross-revision paired-study harness and frozen API 5 baseline**: Added `-CrossRevisionAdoption` (`cross-revision-adoption`) and `same-pin` API 6 support across `Build/Performance.psm1`, `performance-paired.ps1`, `performance-observed.ps1`, `Tests/Scope.Tests.Performance.Evidence.ps1`, `Tests/Scope.Tests.Performance.Tooling.ps1`, and [the performance procedure](../../Testing/Testing_Performance.md). Committed on API 5 (`0c371a6197eb8c6b876b4b2843d75078bc21035c`) as `ce9720d` and froze `.build\performance\api5-baseline`.
2. [x] **Pin, restore, build policy, and notices (`CV-5-06`, `CV-6-04`)**:
   - Updated `Dependencies/DxUi.lock.json` to `912cb21f4ba8a0ad9cae3a5cf8f66d3c210ac58e` (`apiRevision: 6`), `restore-dxui.ps1`, `validate.ps1`, and `Tests/Tooling.Tests.HostedSdk.ps1`.
   - Converged `Build/NativeBuildPolicy.targets` from DxUi `912cb21f4`, added `<PreferredToolArchitecture>` default and `<NativeBuildVcpkgTriplet>$(RedTildeVcpkgTriplet)</NativeBuildVcpkgTriplet>` in `Directory.Build.props` (retaining `RedTildeVcpkgTriplet` for `Build/Harness.psm1` and `Tests/Tooling.Tests.SdkInputs.ps1`), and removed duplicate `ValidateMsvcToolsVersion` in `Directory.Build.targets`.
   - Verified `docs/licenses/` in restored DxUi and added `yaml-test-suite.txt` to `THIRD-PARTY-NOTICES.md`.
   - Restored both `x64` and `ARM64` cleanly and verified `Tests/Tooling.Tests.ReleaseBuildPolicy.ps1 -RequirePinnedArchives`.
3. [x] **C++ API 6 port and host/clock verification**:
   - `RedTilde/Printing.cpp`: attached WARP `EmbeddedHost` with `DxUi::EmbeddedCallbacks` supplying monotonic `nowTickMs` (`::GetTickCount64()`).
   - `Common/ProseExtractor.cpp`, `RedTilde/Application.Spelling.cpp`, `RedTilde/Application.cpp`, `RedTilde/Application.FileIo.cpp`, `RedTilde/Application.Chrome.cpp`, `RedTilde/UiControls.h`, `Tests/Application.Tests.Core.cpp`, `Tests/Application.Tests.DesignRefresh.cpp`: migrated to API 6 `RecordSequence`/`TextSequence`/`SemanticDisplayMap::DisplayText`/`SliceInBlock` and public storage-sharing / `markdownPreparationAdvances` checks.
   - `Application` and `PrintPreview` forward `WM_SETTINGCHANGE` through `ControlHost::HandleMessage` (`RefreshUserSettings()`).
   - Added `Window.Api6HostNoAltEnterAndPrintClock` in `Tests/Application.Tests.Core.cpp` and `Tests/native-case-catalog.json` covering `DXGI_MWA_NO_ALT_ENTER` (`DxUi #331` / `H-18`), `EmbeddedHost::Attach` clock enforcement, and `Printing` worker preview rendering.
4. [x] **H-05 / H-14 interface dispositions**:
   - `H-05` (`DxUi::Debug` in DxUi `src/Support/Diagnostics.h`) and `H-14` (`PostedPayload.h` in DxUi `src/Support/PostedPayload.h`) are internal DxUi `src/Support/` headers outside `include/DxUi/`. RedTilde maintains its strict public-header consumer boundary and intentionally does not include or depend on either private header (continuing to use public `<DxUi/Diagnostics.h>`, `<DxUi/Failure.h>`, and public control debug inspection methods).
5. [x] **Contracts and guidance reconciled**: Updated [toolchain](../../Build/Build_Toolchain.md), [architecture](../../Core/Core_Architecture.md), [validation](../../Testing/Testing_Validation.md), and `.agents/skills/consumer-dxui/SKILL.md`.

## Acceptance

- [x] **Local six-profile matrix, x64 runtime suites, and packaging**: Verified via `format.ps1 -Check`, `validate.ps1`, `validate.ps1 -CompilerFree`, `Tests/Tooling.Tests.ReleaseBuildPolicy.ps1 -RequirePinnedArchives`, `Tools/Test-Changelog.ps1 -Base origin/main`, `Test-Changes.ps1 -Mode PrePush` (six builds + x64 Debug/Release/ASan runtime tests + ARM64 cross-builds), `package.ps1 -Platform x64`, `build.ps1 -Platform ARM64 -Configuration Release -ProductionOnly`, and `--resource-probe` in hardware and `--warp` modes.
- [ ] **Hosted Release qualification**: On the API 6 merge, [run 47439288804](https://github.com/RedSalamanders/RedTilde/actions/runs/47439288804) failed `Editor.PrintingWaitingOverlayShowsAfterDelayAndClears` on both native architectures before packaging. The waiting indicator now schedules its own frame request and cancels it when reduced motion takes effect or the indicator hides. The test checks cancellation directly through the public host scheduler inspection API. Requalify native x64 and ARM64 through production packaging on the repaired `main`.
- [x] **Observed shared-host API 5 vs API 6 paired studies (with open quiet-host acceptance)**:
  - Initial run (`api6-paired-study`, `Scope.Tests.Performance.Evidence.ps1` 8,543 checks, AA `890DC03E681FC26B473523BEC811337C4B6F5B8335364710CD0AB0D19854D69C`, AB `510298A7E4D1D2030B34B356E00665D4CBBA767A5699BE52D5B7B2437FA4FCE5`) saw heavy external build contention (`quietCpuWindowVerified: false`; `aa` max 53.6%, `ab` max 100.0% with 2,790.75 s external `cl`/`link`/`MSBuild` CPU), yielding `ownerCpuCycles` `-24.95%` (Compose) / `-18.16%` (Split) alongside contention-induced `commandUs` `+18.79%` / `+15.98%` (`controlsStable: false`).
  - Second run (`api6-paired-study-quiet`, 12 blocks × 64 cycles, `-CrossRevisionAdoption`, `Scope.Tests.Performance.Evidence.ps1` 8,543 checks passed, AA `3B17FABC16337B278FA0111F6B4DCDAC84990533B8E8358C7EF6DC2DF351FD80`, AB `451EFFE5C3EAEEDEB76022F2E789DD56B2FC8DA6C48E189F3C9401A3339C07FE`): **zero `regressed` findings** across all 12 slots (`Compose ownerCpuCycles` **improved** `-26.95%` from `16.25M` to `11.58M`, `adjustedP = 0.00586`; `Split ownerCpuCycles` **improved** `-22.17%` from `20.60M` to `16.06M`, `adjustedP = 0.00586`; `Compose`/`Split` `commandUs`, `completedEditUs`, `cleanCompletedUs`, `privateBytes` `-0.58%`/`-0.75%`, and `workingSetBytes` were `no-resolved-change`). Competing shared-host activity remained present (`aa` max 86.6% / `540.44 s`, `ab` max 100.0% / `1,155.92 s` external `cl`/`link`/`MSBuild`/`RedSalamander` plus active desktop apps at 10–19% CPU), so `quietCpuWindowVerified` is `false` and formal quiet-host (`quietCpuWindowVerified == true`) paired acceptance remains explicitly open.
- [ ] **Quiet-host (`quietCpuWindowVerified == true`) API 5 vs API 6 paired replay**: Deferred to a quiet host (`maxSystemBusyPercent <= 5%`) or hosted benchmark workflow; competing shared-host activity in the collected runs above stays visible per `Specs/Testing/Testing_Performance.md`.
- [ ] **Interactive desktop validation**: Time-authorized `test.ps1 -Interactive` remains separately scheduled.
