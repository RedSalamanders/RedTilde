# Build and dependency contract

## Explicit local SDK development builds

After retaining the original local build record and its independent SHA-256, use
`test.ps1 -Configuration Release -SkipBuild -Suites <scopes> -LocalSdkBuildReceipt
<record> -LocalSdkBuildSha256 <digest>`. Supported scopes are Storage, Settings,
Recovery, Editor, Preferences, RecoveryRestart, Performance, Captures and Crash.
The existing application cases, catalog/partition checks, captures, restart and
crash assertions are reused. Full, independent Tooling, Sanitizer, unsupported
scopes, hosted execution and mismatched profiles refuse. The complete shared SDK
runtime reader holds the original build operation, descriptor and payload through
execution and must close successfully before a pass. Local candidate execution
does not suspend or publish the ordinary pinned iteration baseline. Its separate
evidence grants no normal local, main, package or production qualification.

`Tools/Build-LocalSdkCandidate.ps1` accepts an absolute producer snapshot descriptor
and its independently frozen SHA-256. The shared local build broker verifies the
unchanged application API, original producer/library/PDB provenance and actual ABI,
then builds Release into a fresh `.build/local-unpinned/` operation. The explicit
`RedTildeOutputRoot` redirects outputs and intermediates together for this route;
ordinary build wrappers retain their fixed canonical directories and receipts.
The live compiler lease checks actual evaluated directories before writes and
every existing per-file ABI rule. Actual linker tracking must name only the held
SDK archive. Source, engine, descriptor and producer inputs must remain unchanged
through close before any local build record is published.

The command never edits/restores the managed DxUi pin, replaces normal outputs,
launches the application, runs tests or qualifies a product. Its distinct local
role is refused by normal build-reuse, PrePush, qualification and package readers.
Hosted/compiler-free use refuses before discovery. Native linking and application
behavior acceptance remain explicit; command-routing tests provide no such pass.

Visual Studio 2026 C++ v145, SDK 10.0.26100, Unicode, `/std:c++latest`, `/Wall /WX- /sdl /permissive- /utf-8`.
Discover VS through vswhere including installed prerelease instances. Match the pinned library's compiler,
architecture, runtime (/MDd Debug/ASan, /MD Release) and SDK. Outputs are private to this repository under `.build`.

Owned-profile clean and native build calls use the exact pinned shared engine's
`Invoke-CiNativeCommand`. Each child host selects a fresh private MSVC metadata-service
endpoint without changing the caller's environment or directory. Live output, literal
argument boundaries and native exit codes are preserved, including failed clean/build
refusal before receipt publication. Compiler flags, source/SDK checks, incremental
reuse and output ownership remain governed by the contracts below. Restore `.ci-engine`
at the exact `.ci/project.json` commit before native builds, matching hosted CI.
The pinned interactive-lease helper build uses the same launcher; its warning,
desktop ownership, native child identity and restoration checks are unchanged.

A build transaction freezes all non-ignored source files except `Measurements/`, including WIP and prose.
Editing those during compilation causes the full-source guard to refuse the result even when native bytes
are unchanged. Update checklists between operations. Between builds, unchanged compiled inputs may support
receipt-verified incremental reuse; this never relabels an earlier run's full source identity.

`restore-dxui.ps1` validates the exact lock (`apiRevision: 6`), creates an isolated detached checkout and invokes the supported
consumer build-identity and dependency-restore APIs. It never resets/cleans a sibling checkout. Fingerprint source,
API, toolchain, platform and flags. Import the public consumer props/targets and reference the single archive.
API revision 6 is the current DxUi contract consumed by RedTilde. Native code copy requires the
header and library that expose `TrySetNativeCodeCopy` together. The embedded application clock (`EmbeddedCallbacks::nowTickMs`),
`ControlHost::RefreshUserSettings()` on `WM_SETTINGCHANGE`, `DXGI_MWA_NO_ALT_ENTER` window association, block-shared
on-demand `RecordSequence`/`TextSequence` syntax and semantic records (`SliceInBlock`, `SemanticDisplayMap::DisplayText`),
frame-paced presentation, host options, read-only parsed-snapshot reuse, progress-bar animation state, and source-coordinated
headers require matching exact `Dependencies/DxUi.lock.json` headers and static library across a complete consumer rebuild.
An isolated method/layout probe does not substitute for native linking, consumer behavior, platform execution or performance qualification.

Deeply nested workspaces can exceed the compiler's path limit while CMake probes the dependency build, even
with Git long paths enabled. Retain the original configure/compiler logs. The pinned SDK's supported
`vcpkg-install.ps1 -OutputRoot <shorter repository-local .build directory>` can populate the normal package cache
using the same discovered installation, default toolset, triplet and manifest. Then rerun `restore-dxui.ps1`
through its canonical output and exact-pin checks. Verify the package ABI matches; do not copy installed packages,
edit generated consumer props or substitute a drive alias/junction to make the failed restore appear successful.

The application's `vcpkg-install.ps1` uses the pinned CI engine to prepare its complete vcpkg checkout, generate
overlays and assemble the manifest arguments. The product supplies the static-md triplets and its existing
binary-cache policy.

Run `./restore.ps1 -Platform <architecture> -Configuration <profile>` to prepare RedTilde and pinned
DxUi dependencies. The defaults are x64 and Debug. ASan Debug restores the instrumented RedTilde triplet.
When dependency preparation or compilation fails, `build.ps1` prints a copyable
`./restore.ps1` command for the selected platform and configuration alongside the original error.

`restore-dxui.ps1` stages the pinned DxUi source beside its canonical directory under a Windows global
mutex. Restore publishes only a verified checkout and cleans up its own stage on failure. It atomically
publishes each platform's props and identity with bounded sharing-violation retries.
`restore-dxui.ps1` prepares `<output root>/vcpkg-tool` as a complete, clean vcpkg checkout at the pinned DxUi's
`vcpkg-tool.json` commit (`Build/VcpkgToolCheckout.psm1`) before it runs that DxUi's `vcpkg-install.ps1`, which then
reuses it. vcpkg reads versioned ports with Git commands whose environment holds only `GIT_INDEX_FILE` and so cannot
reach the network: a partial clone fails the restore with "Could not resolve host". An earlier partial checkout is
completed in place, and a checkout of another repository is refused. A fresh tool checkout is
staged and verified, and failures remove only the current attempt's stage.

Support x64/ARM64 Debug, Release and ASan Debug. ASan Debug must have compiler instrumentation and the matching
staged runtime. Native tests must execute on the target architecture. `build.ps1` validates `Common/Version.h`
via shared `Get-RedTildeVersionBase` in `Build/Harness.psm1` (`REDTILDE_VERSION_MAJOR` and `REDTILDE_VERSION_MINOR`),
checks that the compiled `RedTilde.exe` `FileVersionInfo`
matches `$versionMajor.$versionMinor.$BuildNumber`, rejects a running executable from its selected output directory,
and does not terminate it. `RedTilde/RedTilde.vcxproj` (`CopySettingsSchema`) stages `SettingsStore.schema.json`
beside `RedTilde.exe` in `$(OutDir)`. Packaging (`package.ps1`) verifies `RedTilde.exe` `FileVersionInfo` against both the build
receipt and `Common/Version.h`, stages `SettingsStore.schema.json`, `README.md` (`docs/Portable.md` with portable-layout
links rewritten), `Diagnostics.md`, `docs/README.md`, `THIRD-PARTY-NOTICES.md` (with staged `.md` links rewritten and all
staged RedTilde `.md` files verified relative to their staged directory, excluding verbatim `Dependencies/DxUi-THIRD-PARTY-NOTICES.md`),
`capabilities.json`, `examples/`, `res/`, `Installer/Install-RedTilde.ps1`, `Dependencies/*.lock.json` and `Dependencies/README.md`
(excluding `Dependencies/RedMonitorClientTools`), and
licenses (`LICENSE.txt`, `THIRD-PARTY-NOTICES.md`, `Dependencies/RedMonitor-LICENSE.txt`, `Dependencies/yyjson-LICENSE.txt`, `Dependencies/WIL-LICENSE.txt`,
`Dependencies/DxUi-LICENSE.txt`, `Dependencies/DxUi-THIRD-PARTY-NOTICES.md`, `Dependencies/docs/licenses/`,
`Dependencies/libfyaml-LICENSE.txt`, `Dependencies/libfyaml-xxHash-LICENSE.txt`, or `Dependencies/DxUiSdk` in SDK-input
packages), writes the staged files, ZIP, receipt and `.sha256` sidecar under `.build/packages`, and runs clean-extraction smoke (`--help`, `--version`, hidden
capture, and all 22 test/probe/benchmark entry refusals). Only `--redmonitor-probe` ([RedMonitor integration](../Core/Core_RedMonitorIntegration.md)) and `--capture` (clean-extraction smoke) remain outside `ENABLE_TESTS` as documented zero-overhead Production Release exceptions; `Tests/Application.Tests.Performance.cpp`, `PerformanceProbe`, test-only `friend` declarations, and benchmark/perf switches require `Release` + `-EnableTests`. [`Installer/Install-RedTilde.ps1`](../../Installer/Install-RedTilde.ps1)
provides non-nesting un-elevated per-user installation to `%LOCALAPPDATA%\Programs\RedTilde` (refusing non-empty directories
without an existing `.redtilde-install.json` manifest marker), Start Menu shortcut creation, non-destructive `[Microsoft.Win32.RegistryKey]`
HKCU Uninstall registration using a resolved full PowerShell path, optional
`.md`/`.markdown` `OpenWithProgids` and `Applications\RedTilde.exe` registration with `SHChangeNotify` preserving pre-existing
HKCU values, and CWD/reparse-safe manifest-only uninstall (pruning empty installed subdirectories) while preserving `%LOCALAPPDATA%\RedTilde`. A local install can find staged folders under
`.build/packages` and earlier packages under `.build/package`. A release cannot depend on an unqualified moving PR branch.

`build.ps1` hashes the compiled first-party source map by file bytes, so restored or preserved timestamps cannot make
changed source appear current. Before MSBuild it verifies the exact DxUi lock commit and a clean pinned source checkout,
binds that dependency identity, its source/package public-header inventories and the resolved consumer properties file,
then evaluates the selected compiler context and verifies the effective output and intermediate directories
are the owned profile paths. Before writing a receipt or restoring the dependency, it rejects reparse points anywhere
in the repository's output, intermediate or dependency-restore path ancestry. A missing or changed prior input identity,
an old receipt, or changed output closure causes an app-project-only `Clean` with project-reference builds disabled
before the normal build. If the clean boundary or required input identity cannot be verified, the build fails closed.
An unchanged compiled-input identity permits incremental reuse, including documentation-only edits; the receipt still
updates its full source identity.

`build.ps1 -Clean` verifies the selected project's evaluated output paths, invalidates its receipt and cleans its
first-party outputs without restoring or building dependencies. `-Rebuild` requests that clean before a normal
verified build. `-MaxCpuCount` accepts an explicit MSBuild and C++ compiler worker limit.

After path preflight, each build attempt revokes the profile's prior successful receipt before dependency restore or
MSBuild. Only a completed build whose source, dependency headers, compiler context, output closure and executable remain
unchanged receives a schema-2 passed receipt. Failed or interrupted attempts leave no reusable success. Test, package
and performance entrypoints admit an existing executable only through that current receipt and matching artifact
closure. Historical evidence retains its original receipt protocol and is not rewritten. The guard binds first-party
compiled-source bytes, the exact clean DxUi source commit, its source/package public headers, resolved consumer-property
bytes and evaluated source/output/lock properties, plus the MSBuild/compiler/linker/resource-compiler context. It uses
the first matching executable in MSBuild's evaluated tool search path and refuses an unowned first match; it does not
claim to fingerprint arbitrary external imports outside those declared inputs.
## MSVC 14.52 Release compilation and linkage

All native profiles require the installed default MSVC **14.52.x** family with the v145 platform toolset. Discovery remains installation-independent. Restore rejects another default family before dependency compilation; MSBuild validates the selected family before compilation. Record exact patch/compiler/linker identities; GL archives and their final links require exactly matching tools.

Release explicitly uses /Gy and /GL, /OPT:REF and full /LTCG, with ordinary incremental linking disabled. Debug/ASan diagnostic optimization settings are unchanged. Preserve existing project-specific size/speed, warning, ISA, CRT and subsystem choices. Evaluated-profile tests check all six native configurations, pinned archives, and negative compiler/linker controls; resource-only satellites contain no C++ bodies.

Native object and tracking files use `.build/Intermediate/<Platform>/<Configuration>/RedTilde`. The
compiler-profile reader follows the checked-out build policy for current and earlier sources. It keeps each
original tracking log's digest and normalizes the common object and PDB directory in the comparison profile.

Project references explicitly forward WholeProgramOptimization and VCToolsVersion into the adopted DxUi archive. Dependency identity includes releaseOptimizationPolicy=Gy-REF-GL-LTCG-full-v1 and is rehashed before choosing writable outputs. This separates the new archive policy without changing the adopted API/source pin. Keep header/library/compiler/CRT identities matched.

Direct SDK helper builds that use this fingerprinted output must preserve the same policy. The interactive lease
entrypoint uses `Get-RedTildePinnedBuildArguments` with its receipt-verified dependency identity to forward exact
VCToolsVersion, PlatformToolset, WindowsTargetPlatformVersion and PreferredToolArchitecture globals, plus
WholeProgramOptimization=true for Release and false for Debug/ASan Debug. SDK project defaults are not that
consumer policy. A helper's project reference can rebuild the archive even when LinkLibraryDependencies=false;
never let it replace a policy-fingerprinted archive using default non-GL settings. Missing or malformed pinned
policy/compiler metadata refuses before invoking MSBuild.

The evaluated ReleaseBuildPolicy regression covers the real lease and referenced pinned SDK in all six profiles
using the same argument factory as the entrypoint. It preserves Debug/ASan behavior and exact toolchain properties,
checks the adopted SDK's governed default /GL Release settings, and verifies that an evaluated
SDK toolset-default override cannot replace the pinned VCToolsVersion global. Evaluation compiles and
launches nothing; actual archive restoration and source-bound runtime qualification remain separate obligations.
Accepted configuration casing must select the same policy. Lease evaluations use the actual restored dependency
identity when present, independently rechecked through canonical dependency discovery, including its compiler host;
application-project evaluator defaults are not a substitute for that identity. Mixed-case Release controls cover
both lease and archive targets with those same identity arguments.

LTO is scoped to each final EXE/DLL and does not guarantee reduced size or improved speed. Retain baseline/candidate image hashes, sizes, build/link durations, fixture and dependency identities, every runtime/resource sample and concurrent-activity observations. Different compiler policies are an intentional experiment, not identical-profile evidence reuse. Cross-built ARM64 and headless functional passes cannot close native ARM64, interactive, or existing product/performance acceptance gates.

### CI toolchain preparation and audit evidence

Active Windows compilation and tooling workflows run setup-msvc from the pinned CI engine. It reads RequiredMsvcToolsVersion, verifies the discovered default compiler, linker, ASan target libraries, SDK and x64 LLVM scanner tools, and provisions Visual Studio 2026 Insiders only on GitHub-hosted runners when necessary. The Microsoft-signed bootstrapper runs under RUNNER_TEMP; existing installations are retained. A channel that no longer supplies 14.52 fails rather than accepting another compiler. Local -VerifyOnly is read-only; automatic local installation is refused. Hosted provisioning remains a separate unexecuted branch until its actual CI receipt exists.

[Full evaluated settings and differences](../../Measurements/Toolchain/2026-10-23-msvc1452/Settings.md) include both platform/configuration matrices and exact per-file metadata. [Microsoft installation guidance](https://learn.microsoft.com/en-us/cpp/overview/acquire-msvc) documents channel-specific acquisition. The published [runner image inventory](https://github.com/actions/runner-images/blob/main/images/windows/Windows2025-VS2026-Readme.md) does not establish that the required toolset is installed; runtime versions alone are also not compiler proof.

RedMonitor is installed independently. Builds verify the local pinned client header/license and never compile or package the helper; see [RedMonitor integration](../Core/Core_RedMonitorIntegration.md).

Hosted setup (`.ci-engine/.github/actions/setup-msvc/Setup.ps1`) discovers Visual Studio with `vswhere.exe` and enforces a 260-UTF-16-unit guard on the planned bootstrapper
path before downloading (`$installer.Length -ge 260`), bounds bootstrapper download (`180` seconds) and installer
execution (`1800` seconds, killing the owned installer tree and waiting up to `15` seconds on timeout), waits with
both `--wait` and `Start-Process`/`WaitForExit`, reads the explicit exit code (`0` or `3010`), and rechecks the
required compiler family and complete target tools. Ambient `LASTEXITCODE` cannot establish installer success. Paths
with spaces stay one argument; installer stdout, stderr and fresh `dd_*` logs remain downloadable on failure.
Delayed-GUI, stale-exit, wrong-family, missing-tool, signature and local/read-only refusal controls exercise the
actual setup script without running an installer. `Tests/Tooling.Tests.ResourceStrings.ps1` checks `res/RedTilde.rc`
(`#pragma code_page(65001)`), forward and reverse `res/Resource.h` parity under strict UTF-8, production references and formatted-placeholder discipline, positional placeholders without printf specifiers, and C++
`IDS_*` definitions during `validate.ps1`. `Tests/Tooling.Tests.NamingStyle.ps1` validates root `.clang-tidy`
(`bugprone-reserved-identifier`, `readability-identifier-naming` requiring `_camelCase` private/protected non-static
members, anchored single-segment `HeaderFilterRegex` excluding `.build` and `ThirdParty`) and scans `Common/`, `RedTilde/`, and `Tests/` compiler-free during `validate.ps1`.
`Build/Harness.psm1` centralizes `Get-RedTildeVersionBase` and `Assert-RedTildeNoReparseAncestry` for `build.ps1`, `package.ps1`,
and `validate.ps1`, while `Tests/Tooling.Tests.ReleaseBuildPolicy.ps1` uses `Get-RedTildeMSBuild` from `Build/Toolchain.psm1`.
`RedTilde/Main.cpp` keeps `ApplicationRuntime` outside the inner `try`/`catch`, canonicalizes `--data-dir`, rejects empty or
duplicate `--document` paths, uses non-throwing `directory_iterator::increment(ec)` in `cleanupHarnessData`, and gates test-only
`LaunchOptions` probes and `CoreTestScope` under `ENABLE_TESTS`.
`Tests/Tooling.Tests.RealLocations.ps1` and `Tests/Tooling.Tests.Installer.ps1` verify compiler-free in `validate.ps1` that the opt-in
`Tools/Test-RealLocations.ps1` harness and `Installer/Install-RedTilde.ps1` enforce `testsEnabled -eq $true` receipt checks, non-nesting upgrades, ownership markers, and fail-closed exclusions before touching disk on drive roots, `%USERPROFILE%`, Desktop,
Documents (including Known Folder Move paths), undeclared OneDrive, non-selftest UNC shares, forward/back-slash device/NT paths, relative/`. `/`..`/shallow UNC paths, and dangling or surrogate
symlink/junction paths. `Build/ScopedTesting.psm1` exposes `Resolve-ScopedIterationDisposition`
(`BaselineAdvanced`, `PartialRunRetained`, `FailedRetained`, `MutatedWorktreeRetained`, `CiPending`, `NothingSelected`)
to enforce explicit iteration-baseline dispositions.

### Pinned vcpkg dependencies and formatting (`yyjson`, `CV-6-05`)

- **Manifest & tool pin**: `vcpkg.json` declares `yyjson` (`>= 0.13.0`) at `builtin-baseline` `9eec002df1cd109f8f104cd966a763daf9751489`, matching `vcpkg-tool.json` (`9eec002df1cd109f8f104cd966a763daf9751489`) and verified both in compiler-free `validate.ps1` checks and dynamically before restore.
- **Triplets & isolated `.build/` restore**: `Build/vcpkg-triplets/` defines `x64-windows-static-md.cmake`, `arm64-windows-static-md.cmake`, `x64-windows-static-md-asan.cmake`, `arm64-windows-static-md-asan.cmake`, and `asan-toolchain.cmake` (stripping `/RTC1` for `/fsanitize=address`). `vcpkg-install.ps1` discovers Visual Studio, checks `RequiredMsvcToolsVersion` (`14.52`), clears ambient `VCPKG_*` override environment variables, pins `VCPKG_VISUAL_STUDIO_PATH` and `VCPKG_PLATFORM_TOOLSET_VERSION` into `.build/vcpkg-triplets/` via `Build/VcpkgToolset.psm1`, and runs `vcpkg install --vcpkg-root=<tool-checkout>` strictly inside `.build/` (`.build/vcpkg-tool`, `.build/vcpkg_installed`, `.build/vcpkg_buildtrees`, `.build/vcpkg_packages`) with `--binarysource=clear`, `VCPKG_DISABLE_METRICS=1`, and `VCPKG_DOWNLOADS` set to `.build/vcpkg-downloads`.
- **Build identity binding & policy convergence (`CV-5-06`, `CV-6-04`)**: `Get-RedTildeBuildInputSnapshot` and `Get-RedTildeSdkBuildInputSnapshot` hash the restored `yyjson.h` and `yyjson.lib` into `vcpkgSha256` inside schema-2 build receipts alongside `VcpkgInstalledDir` and `RedTildeVcpkgTriplet`. `Build/NativeBuildPolicy.targets` is converged with DxUi (`ValidateNativeBuildMsvcToolsVersion`, `NativeBuildReleaseOptimization`, `NativeBuildVcpkgTriplet`), while `Directory.Build.props` sets `<PreferredToolArchitecture>` default before `Microsoft.Cpp.props` and defines `<NativeBuildVcpkgTriplet>$(RedTildeVcpkgTriplet)</NativeBuildVcpkgTriplet>` while retaining `RedTildeVcpkgTriplet` for `Build/Harness.psm1` and `Tests/Tooling.Tests.SdkInputs.ps1`. `Directory.Build.targets` delegates Release LTCG/ICF/toolset validation to `NativeBuildPolicy.targets` via `<NativeBuildReleaseOptimization>true</NativeBuildReleaseOptimization>`.
- **Formatting (`CV-6-05`)**: Root `.clang-format` uses RedHome's shared 155-line C++23 style; `format.ps1 -Check` invokes the pinned CI formatter (`Install-CiFormatter`) under `.build/shared-format`.

The [native policy, console and dependency-path contract](Build_ConsoleAndPaths.md) owns /Wall without /WX, zero-warning acceptance, Debug/ASan symbols, Release-only ICF, common terminal results and verified short dependency folders.

The API-6 migration uses the exact commit in `Dependencies/DxUi.lock.json`, retaining protocol-2 process ownership (`H-01`/`H-02`),
checked source/codec/configuration adapters, input-state continuity, embedded monotonic clock (`EmbeddedCallbacks::nowTickMs`),
`WM_SETTINGCHANGE` `RefreshUserSettings()`, `DXGI_MWA_NO_ALT_ENTER`, and block-shared on-demand `RecordSequence`/`TextSequence`
syntax and semantic readers across the full rebuilt closure. The earlier diagram, math,
selection-insertion, parser and Unicode-first clipboard repairs remain included. Each changed pin requires fresh
source-bound consumer qualification; API-4 and API-5 evidence cannot qualify an API-6 migration.
The [API-5 adoption closeout](../Plans/Done/Api5ConsumerAdoption_2026-11-08.md) records the prior `v1.0.0` API-5 pin,
six local builds and all three hosted x64 runtime profiles. API-6 adoption progress and remaining gates stay tracked in
[the API-6 adoption plan](../Plans/WIP/DxUiApi6Adoption_2026-11-25.md).
Physical input, provider locations, performance and product publication retain their separate gates.
The local cache is a clean independent detached Git checkout,
validated and built through the ordinary public consumer interface. No sibling archive or copied source is linked.
API revision 6 changes source contracts and object layouts. Restore and rebuild every profile from its matching
headers and archive; profile qualification remains explicit. Rolling back to API 5 (`0c371a6197eb8c6b876b4b2843d75078bc21035c`)
restores the API-5 lock, adapters, and build-policy state together rather than changing only the lock; rolling back
to API 4 also restores its adapters and host ownership, rather than changing only the lock. `ba94f4eb0cd8bbdeecb0b96d5e21fb325fe2d9c9` is the historical clipboard-policy rollback;
`703a96c788a79c1e7b28097226a2ca0a735f11bc` is the historical quote-margin rollback;
`2e775e8d81ff415587a4d885366566ed89df655f` is the earlier spacing/task rollback;
`9ed15504fd481421388ab2dd1380374ff70c112a` is the earlier stroke rollback;
`33ce97ce2b29aed4eadb9270bf66e7080d56b9fc` precedes syntax expansion;
`5fc4d4c383bfa4891ee57a138924107bbbf11a2e` precedes the display fix. The older
`6ed0512c68743c57ac209e22010679d211c4a42b` predates the 2 November adapters and is restored only with those adapters. Packaging
carries the pin's third-party notices and their `docs/licenses` texts. The indexed
[historical DxUi delivery adoption plan](../Plans/Done/DxUiDeliveryAdoption_2026-11-02.md) records earlier adapters.
The [completed v1.0.0 delivery plan](../Plans/Done/RemainingWork_2026-11-04.md) records the qualification rules; a pin selection alone
is not a green product receipt.

## Qualified pinned SDK inputs

An explicit Release SDK descriptor may replace source compilation of the exact
unchanged DxUi pin. Tilde supports the qualified v2 recipe because its transactional
build snapshots require portable actual tool/header/library proof. An older v1
reader is closed and retains source fallback. Debug/ASan and default local builds
retain source. The native MSBuild host is explicit: amd64 on x64, arm64 on ARM64.

The exact clean pinned shared controller authenticates the original producer,
archive, input key/manifest and every payload byte. Actual application imports
and per-file ABI guards remain mandatory; source and SDK imports cannot mix.
SDK snapshots preserve compiled-source, selected compiler/environment and owned
output/intermediate checks before and after the build. The authenticated whole
payload manifest conservatively binds the packaged header closure. The actual
linker tlog must name the verified SDK archive. Close rechecks inputs and must
succeed before publishing a passed schema-2 receipt; source and output bytes are
checked again after finalization.

The accepted receipt retains the independent descriptor path/hash, original
recipe and archive/link-command hashes. Test/package admission reopens it through
the trusted reader, compares the original key/manifest and recomputes actual SDK
inputs. Missing descriptors, unsupported recipes, moved inputs, changed tools or
failed close cannot accept an existing artifact. Full-source, binary, runtime
closure, build-number and test-mode checks remain.

Production packaging reopens and leases the original SDK to stage its complete
verified notices, then closes successfully before publishing package acceptance.
Hidden extraction smoke and all production test-entry refusals remain required.
Dependency inputs supply no native product verdict. Controlled-origin local
qualification and live hosted-origin acceptance remain separate.
