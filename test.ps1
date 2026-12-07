<#
.SYNOPSIS Runs affected or explicitly selected RedTilde tests with source-bound evidence.
.DESCRIPTION Ordinary calls run Test-Changes.ps1. Use Full for the complete direct profile or Suite/Suites for explicit coverage.
.PARAMETER Full Run every applicable direct suite for the selected profile.
.PARAMETER Interactive Run the existing desktop-lease suite with the selected profile and agreed time.
.PARAMETER InteractiveAutoStart Enable the visible Start countdown. Requires Interactive and prior agreement.
.PARAMETER ParallelSuites
Maximum suite concurrency. RedTilde executes its application suites serially.
.PARAMETER LocalSdkBuildReceipt
Original local SDK candidate build record. Requires Release, SkipBuild and explicit application Suites.
.PARAMETER LocalSdkBuildSha256
Independently retained SHA-256 of that original record. Current source, engine, SDK ABI and complete runtime bytes must match.
.NOTES Local SDK checks retain separate local-only evidence and never qualify normal pinned, main or package gates. Full, Tooling, Sanitizer and unsupported scopes refuse in this mode.
#>
[CmdletBinding()]
param([ValidateSet('x64','ARM64')][string] $Platform='x64',
      [ValidateSet('Debug','Release','ASan Debug')][string] $Configuration='Debug',
      [ValidateSet('Core','Captures','Crash','All')][string] $Suite='Core',[switch] $SkipBuild,[string[]]$Suites=@(),[switch]$Full,[switch]$SkipTooling,
      [switch]$Interactive,[switch]$InteractiveAutoStart,
      [ValidateRange(1,8)][int]$ParallelSuites=1,
      [string]$LocalSdkBuildReceipt='', [string]$LocalSdkBuildSha256='')
Set-StrictMode -Version Latest
$ErrorActionPreference='Stop'
if ($Interactive -or $InteractiveAutoStart) {
    if (-not $Interactive) { throw 'Use -InteractiveAutoStart with -Interactive.' }
    $noninteractiveOptions = @('Suite','Suites','Full','SkipTooling','ParallelSuites','LocalSdkBuildReceipt','LocalSdkBuildSha256')
    if (@($PSBoundParameters.Keys | Where-Object { $_ -in $noninteractiveOptions }).Count) {
        throw 'Use -Interactive with only the profile, SkipBuild and InteractiveAutoStart options.'
    }
    $global:LASTEXITCODE = 0
    & (Join-Path $PSScriptRoot 'test-interactive.ps1') -Platform $Platform -Configuration $Configuration `
        -SkipBuild:$SkipBuild -InteractiveAutoStart:$InteractiveAutoStart
    exit $LASTEXITCODE
}

$profileOptions = @('Platform', 'Configuration', 'SkipBuild', 'ParallelSuites', 'Full')
if (-not $Full -and @($PSBoundParameters.Keys | Where-Object { $_ -notin $profileOptions }).Count -eq 0) {
    $global:LASTEXITCODE = 0
    & (Join-Path $PSScriptRoot 'Test-Changes.ps1') -Mode Affected -Platform $Platform -Configuration $Configuration -SkipBuild:$SkipBuild -ParallelSuites $ParallelSuites
    exit $LASTEXITCODE
}
$localSdkMode=[bool]($LocalSdkBuildReceipt -or $LocalSdkBuildSha256)
if($localSdkMode -and (-not $IsWindows -or $env:GITHUB_ACTIONS -ceq 'true' -or $env:CI_NATIVE_BUILDS_DISABLED -ceq 'true')){
    throw 'Local SDK runtime requires local Windows native execution.'
}
if($Suites.Count){$Suites=@($Suites|ForEach-Object{$_ -split ','}|ForEach-Object{$_.Trim()}|Where-Object{$_}|Sort-Object -Unique)}
$localSdkSuites=@('Storage','Settings','Recovery','Editor','Preferences','RecoveryRestart','Performance','Captures','Crash')
if($localSdkMode -and (-not $LocalSdkBuildReceipt -or $LocalSdkBuildSha256 -cnotmatch '^[a-f0-9]{64}$' -or
    $Configuration -cne 'Release' -or -not $SkipBuild -or $Full -or -not $Suites.Count -or @($Suites|Where-Object{$_ -cnotin $localSdkSuites}).Count)){
    throw 'Local SDK runtime requires the original build record/digest, Release, SkipBuild and explicit supported application Suites.'
}
Import-Module (Join-Path $PSScriptRoot 'Build/ScopedTesting.psm1') -Scope Local -ErrorAction Stop
$iterationLease=$null;$runtimeInput=$null;$runtimeFailure=$null
$scopedManifest=$null
try {
if(-not $localSdkMode){
    $iterationLease=Enter-ScopedProfileLease -Root $PSScriptRoot -Platform $Platform -Configuration $Configuration
    $scopedReports=Get-ScopedReportRoot -Root $PSScriptRoot -Platform $Platform -Configuration $Configuration
    Remove-ScopedIteration -Path (Join-Path $scopedReports 'iteration.json') -Root $PSScriptRoot
    $scopedManifest=Read-ScopedTestManifest -Root $PSScriptRoot -SkipProjectRules
}
$available=@('Storage','Settings','Recovery','Editor','Preferences','RecoveryRestart','Performance','Captures','Crash','Sanitizer','Tooling')
if($Full -or (-not $Suites.Count -and $Suite -eq 'All')){$Suites=$available}
elseif(-not $Suites.Count){$Suites=if($Suite -eq 'Core'){@('Storage','Settings','Recovery','Editor','Preferences','RecoveryRestart','Performance','Sanitizer')}else{@($Suite)}}
$Suites=@($Suites|ForEach-Object{$_ -split ','}|ForEach-Object{$_.Trim()}|Where-Object{$_}|Sort-Object -Unique)
foreach($name in $Suites){if($name -notin $available){throw "Unknown suite '$name'."}}
if($SkipTooling){$Suites=@($Suites|Where-Object{$_ -ne 'Tooling'})}
if($Configuration -ne 'ASan Debug'){$Suites=@($Suites|Where-Object{$_ -ne 'Sanitizer'})}
if(-not $localSdkMode){
    Import-Module (Join-Path $PSScriptRoot '.ci-engine/Tools/Modules/Ci.Policy.psm1')
    # Invalidate previous reusable results for suites entered directly as well as through the shared runner.
    foreach($scope in $scopedManifest.scopes | Where-Object {$_.native -and $_.name -in $Suites}){
        $previous=Assert-CiContainedPath -Root $PSScriptRoot -Path (Join-Path $scopedReports ($scope.name+'.json'))
        if([IO.File]::Exists($previous)){[IO.File]::Delete($previous)}
    }
}
if('Tooling' -in $Suites){& (Join-Path $PSScriptRoot 'validate.ps1')}
if(-not @($Suites|Where-Object{$_ -ne 'Tooling'}).Count){Write-Host 'Independent tooling passed; native coverage NOT_EVALUATED';exit 0}
if (-not $SkipBuild) { & (Join-Path $PSScriptRoot 'build.ps1') -Platform $Platform -Configuration $Configuration -EnableTests }
$architecture=[Runtime.InteropServices.RuntimeInformation]::OSArchitecture.ToString()
if ($Platform -eq 'ARM64' -and $architecture -ne 'Arm64') { throw 'ARM64 runtime tests require a native ARM64 host.' }
Import-Module (Join-Path $PSScriptRoot 'Build/Harness.psm1') -Force
if($localSdkMode){
    Import-Module (Join-Path $PSScriptRoot 'Build/Toolchain.psm1')
    Import-Module (Join-Path $PSScriptRoot '.ci-engine/Tools/Modules/Ci.LocalSdkRuntime.psm1')
    $runtimeInput=Open-CiLocalSdkApplicationRuntimeInput -ProjectRoot $PSScriptRoot -BuildReceipt $LocalSdkBuildReceipt `
        -ExpectedBuildSha256 $LocalSdkBuildSha256 -MSBuildPath (Get-RedTildeMSBuild)
    if($runtimeInput.Build.platform -cne $Platform){throw 'Local SDK runtime platform differs from its held native build.'}
    $exe=$runtimeInput.Build.executable
    $sourceIdentity=Get-RedTildeSourceIdentity -Root $PSScriptRoot
    $binarySha256=$runtimeInput.Build.executableSha256
}else{
    $artifact=Assert-RedTildeTestArtifact -Root $PSScriptRoot -Platform $Platform -Configuration $Configuration -RequireTests
    $exe=$artifact.Executable
    $built=$artifact.Build
    $sourceIdentity=$artifact.SourceIdentity
    $binarySha256=$built.binarySha256
}
if($ParallelSuites -gt 1){Write-Verbose 'RedTilde executes native suites serially.'}
$instrumented=$null -ne $scopedManifest -and @(Get-ScopedInstrumentation -Manifest $scopedManifest).Count -gt 0
Import-Module (Join-Path $PSScriptRoot 'Build/TestRunEvidence.psm1') -Force
$evidence=Start-TestRunEvidence -Repository $PSScriptRoot -LocalSdkCandidate:$localSdkMode -Context @{project='RedTilde';platform=$Platform;configuration=$Configuration;suites=$Suites;sourceIdentity=$sourceIdentity;binarySha256=$binarySha256;localSdkCandidate=$localSdkMode}
$run=$evidence.Path
$receipt=$null
try {
$pin=Get-Content (Join-Path $PSScriptRoot 'Dependencies/DxUi.lock.json') -Raw | ConvertFrom-Json
$receipt=[ordered]@{schemaVersion=1; sourceIdentity=$sourceIdentity;
    binarySha256=(Get-FileHash $exe).Hash;
    platform=$Platform; configuration=$Configuration; hostArchitecture=$architecture;
    suite=($Suites -join ','); interactive=$false; environment=@{osVersion=[Environment]::OSVersion.VersionString;processor=$env:PROCESSOR_IDENTIFIER;
    logicalProcessors=[Environment]::ProcessorCount;renderMode='hidden native ControlHost, default device'};
    startedUtc=[DateTime]::UtcNow.ToString('o'); passed=$false; results=@()}
if($localSdkMode){
    $receipt.role='LocalUnpinnedApplicationRuntimeResult';$receipt.recipe='LocalUnpinnedReleaseSdk'
    $receipt.buildReceipt=$LocalSdkBuildReceipt;$receipt.buildReceiptSha256=$LocalSdkBuildSha256
    $receipt.sourceBytes=$runtimeInput.Build.sourceBytes;$receipt.engineInputs=$runtimeInput.Build.engineInputs
    $receipt.dependency=$runtimeInput.Build.dependency;$receipt.runtimeBytesDigest=$runtimeInput.Build.runtimeBytes.digest
    $receipt.testsExecuted=$false;$receipt.repositoryQualified=$false;$receipt.productionQualified=$false
}else{
    $receipt.dependency=$pin.commit;$receipt.buildReceiptSha256=$artifact.ReceiptSha256;$receipt.toolchain=$built.dependency.Identity
}
$receiptPath=Join-Path $run 'receipt.json'
try {
    $nativeGroups=@('Storage','Settings','Recovery','Editor'|Where-Object{$_ -in $Suites})
    if($nativeGroups.Count){
        $catalog=Get-Content -LiteralPath (Join-Path $PSScriptRoot 'Tests/native-case-catalog.json') -Raw|ConvertFrom-Json
        foreach($group in $nativeGroups){
            $listing=Join-Path $run ('catalog-'+$group)
            $exit=Invoke-RedTildeHarness -Executable $exe -Arguments @('--self-test','--test-scope',$group,'--list-tests','--data-dir',$listing) -LogPrefix (Join-Path $run ('catalog-'+$group))
            if($exit -ne 0){throw "Native catalog failed: $group"}
            $listed=Get-Content (Join-Path $listing 'tests.json') -Raw|ConvertFrom-Json
            $expected=@($catalog.cases|Where-Object scope -ceq $group|ForEach-Object name)
            if(-not $listed.catalogOnly -or $listed.passed -ne 0 -or $listed.failed -ne 0 -or
                $listed.registered -ne $catalog.cases.Count -or $listed.selected -ne $expected.Count -or
                (Compare-Object $expected @($listed.tests.name))){throw "Native catalog/partition differs from its reviewed contract: $group"}
        }
        $execute=$nativeGroups
        foreach($group in $execute){
            $expected=@($catalog.cases|Where-Object{$group -ceq 'All' -or $_.scope -ceq $group}|ForEach-Object name)
            $partitions=@(Get-RedTildeCoreTestPartitions -Group $group -Cases $catalog.cases)
            $executed=@()
            foreach($partition in $partitions){
                $core=Join-Path $run ('core-'+$partition.scope)
                $partitionTimeout=if($Configuration -eq 'ASan Debug'){180}else{90}
                $exit=Invoke-RedTildeHarness -Executable $exe -Arguments @('--self-test','--test-scope',$partition.scope,'--data-dir',$core) -LogPrefix (Join-Path $run ('core-'+$partition.scope)) -TimeoutSeconds $partitionTimeout
                if($exit -ne 0){throw "Behavioral tests failed: $($partition.scope) ($exit). Read '$core/tests.json'."}
                $summary=Get-Content (Join-Path $core 'tests.json') -Raw|ConvertFrom-Json
                if($summary.catalogOnly -or $summary.failed -ne 0 -or $summary.passed -ne $partition.cases.Count -or
                    $summary.selected -ne $partition.cases.Count -or $summary.registered -ne $catalog.cases.Count -or
                    (Compare-Object $partition.cases @($summary.tests.name) -CaseSensitive) -or @($summary.tests|Where-Object{-not $_.passed}).Count){throw "Incomplete or catalog-only behavioral execution: $($partition.scope)"}
                $executed+=@($summary.tests.name)
                Write-Host "$($summary.passed) behavioral tests passed ($($partition.scope))."
            }
            if($executed.Count -ne $expected.Count -or @(Compare-Object $expected $executed -CaseSensitive).Count -or
               @($executed|Sort-Object -Unique).Count -ne $executed.Count){throw "Incomplete behavioral group union: $group"}
            $receipt.results+=@{scope=$group;passed=$executed.Count;failed=0;cases=$executed;partitions=@($partitions.scope)}
        }
        if($nativeGroups.Count -eq 4){
            foreach($bad in @(
                @{name='unknown';arguments=@('--self-test','--test-scope','Unknown')},
                @{name='not-self-test';arguments=@('--test-scope','Storage')},
                @{name='duplicate';arguments=@('--self-test','--test-scope','Storage','--test-scope','Editor')},
                @{name='clipboard-without-lease';arguments=@('--diagram-clipboard-probe')}
            )){
                $exit=Invoke-RedTildeHarness -Executable $exe -Arguments ($bad.arguments+@('--data-dir',(Join-Path $run ('bad-'+$bad.name)))) -LogPrefix (Join-Path $run ('bad-'+$bad.name))
                if($exit -ne 1){throw "Native scope argument refusal failed: $($bad.name) ($exit)"}
            }
            $refusal=Join-Path $run 'interactive-refusal.json'
            $exit=Invoke-RedTildeHarness -Executable $exe -Arguments @('--design-interactive-probe',$refusal,'--data-dir',(Join-Path $run 'interactive-refusal-data')) -LogPrefix (Join-Path $run 'interactive-refusal')
            $refused=Get-Content -LiteralPath $refusal -Raw|ConvertFrom-Json
            if($exit -ne 1 -or $refused.passed -or $refused.leaseGuarded -or $refused.realKeyboardInput -or
                $refused.injectedEvents -ne 0 -or @($refused.tests).Count -ne 1 -or $refused.tests[0].name -cne 'Lease.Setup'){
                throw 'An unleased interactive child did not refuse before showing or injecting input.'
            }
            $receipt.results+=@{scope='InteractiveProbeRefusal';noLeaseNoInput=$true;childSha256=(Get-FileHash -LiteralPath $refusal).Hash}
            $failureReportPrefix=Join-Path $run 'failure-report-self-test'
            $failureReportExit=Invoke-RedTildeHarness -Executable $exe -Arguments @('--failure-report-self-test') -LogPrefix $failureReportPrefix
            $failureReportStderr=[IO.File]::ReadAllText($failureReportPrefix+'.stderr.log')
            if($Configuration -ceq 'Release'){
                if($failureReportExit -ne 0){throw "FailureReportRouting failed in Release: expected exit code 0, got $failureReportExit."}
            }else{
                if($failureReportExit -ne 3 -or [string]::IsNullOrWhiteSpace($failureReportStderr)){
                    throw "FailureReportRouting failed in ${Configuration}: expected exit code 3 with diagnostic stderr text, got $failureReportExit."
                }
            }
            $receipt.results+=@{scope='FailureReportRouting';exitCode=$failureReportExit;stderrLength=$failureReportStderr.Length}
            Write-Host "Failure report routing verified ($Configuration, exit $failureReportExit)."
        }
    }
    if('Preferences' -in $Suites){
        $preferences=Join-Path $run 'preferences-exit'
        $exit=Invoke-RedTildeHarness -Executable $exe -Arguments @('--preferences-probe','--data-dir',$preferences) -LogPrefix (Join-Path $run 'preferences')
        if ($exit -ne 0) { throw 'Preference shutdown probe failed.' }
        $settingsFile=if($Configuration -eq 'Release'){'RedTilde.settings.json'}else{'RedTilde-debug.settings.json'}
        $savedPreferences=Get-Content (Join-Path $preferences $settingsFile) -Raw | ConvertFrom-Json
        if ([int]$savedPreferences.schema -ne 1 -or $savedPreferences.appearance -ne 'paper') { throw 'Latest preferences were not durable after process exit.' }
        $receipt.results+=@{scope='PreferencesProcessExit';latestStateDurable=$true}
    }
    if('RecoveryRestart' -in $Suites){
        $recovery=Join-Path $run 'recovery-restart'
        $exit=Invoke-RedTildeHarness -Executable $exe -Arguments @('--recovery-crash-probe','--data-dir',$recovery) -LogPrefix (Join-Path $run 'recovery-crash')
        if ($exit -eq 0 -or $exit -eq 6) { throw 'Recovery crash probe failed to durably checkpoint before its intentional crash.' }
        $snapshots=@(Get-ChildItem (Join-Path $recovery 'Recovery') -Filter '*.rtd' -File)
        if ($snapshots.Count -ne 2) { throw 'Expected two independently leased document snapshots after crash.' }
        $exit=Invoke-RedTildeHarness -Executable $exe -Arguments @('--recovery-restart-probe','--data-dir',$recovery) -LogPrefix (Join-Path $run 'recovery-restart')
        if ($exit -ne 0) { throw 'Restart did not restore both exact unsaved sources as independent dirty Save As copies.' }
        $receipt.results+=@{scope='RecoveryCrashRestart';restoredDocumentCount=2;exactSourceRestored=$true;originalProtectedBySaveAs=$true}
        $linked=Join-Path $run 'linked-save-interruption'
        $exit=Invoke-RedTildeHarness -Executable $exe -Arguments @('--linked-save-crash-probe','--data-dir',$linked) -LogPrefix (Join-Path $run 'linked-save-crash')
        if($exit -ne 79){throw 'Linked save child did not stop at the protected partial-write checkpoint.'}
        $exit=Invoke-RedTildeHarness -Executable $exe -Arguments @('--linked-save-restart-probe','--data-dir',$linked) -LogPrefix (Join-Path $run 'linked-save-restart')
        if($exit -ne 0){throw 'Interrupted linked save did not retain its complete independently leased recovery copy.'}
        $verified=Get-Content (Join-Path $linked 'linked-save-restart.json') -Raw|ConvertFrom-Json
        if(-not $verified.recoveryComplete -or -not $verified.partialSharedTarget -or -not $verified.releasedLease){throw 'Incomplete linked save restart verification.'}
        $receipt.results+=@{scope='LinkedSaveCrashRestart';completeAdmittedSource=$true;partialSharedTarget=$true;crashedLeaseReleased=$true}
    }
    if('Performance' -in $Suites){
        $performance=Join-Path $run 'performance.json'
        $exit=Invoke-RedTildeHarness -Executable $exe -Arguments @('--benchmark',$performance,'--data-dir',(Join-Path $run 'benchmark-data')) -LogPrefix (Join-Path $run 'performance')
        if ($exit -ne 0) { throw 'Application performance fixture failed.' }
        $metrics=Get-Content $performance -Raw | ConvertFrom-Json
        $receipt.results+=@{scope='PerformanceBaseline';metrics=$metrics}
        Write-Host ("Native forced render: {0:N1} FPS; private memory {1:N1} MiB; dirty edit/render {2:N2} ms. Initial app baseline only." -f $metrics.cleanRenderFps,($metrics.privateBytes/1MB),$metrics.dirtyEditAndRenderMs)
    }
    if ('Captures' -in $Suites) {
        $sampleCaptures=Join-Path $run 'mermaid-samples'
        $mermaid=& (Join-Path $PSScriptRoot 'Tests/Test-MermaidSampleCaptures.ps1') -ProjectRoot $PSScriptRoot -Executable $exe -OutputRoot $sampleCaptures
        $receipt.results+=@{scope='MermaidSampleCaptures';positives=$mermaid.positives;fallbacks=$mermaid.fallbacks;
            sha256=(Get-FileHash -LiteralPath (Join-Path $sampleCaptures 'samples.json')).Hash}
        Write-Host "$($mermaid.positives) Mermaid samples rendered in Compose and Split. $($mermaid.fallbacks) intentional refusals retained literal source."
        $mathCaptures=Join-Path $run 'math-samples'
        $math=& (Join-Path $PSScriptRoot 'Tests/Test-MathSampleCaptures.ps1') -ProjectRoot $PSScriptRoot -Executable $exe -OutputRoot $mathCaptures
        $receipt.results+=@{scope='MathSampleCaptures';positives=$math.positives;fallbacks=$math.fallbacks;
            sha256=(Get-FileHash -LiteralPath (Join-Path $mathCaptures 'samples.json')).Hash}
        Write-Host "$($math.positives) math samples rendered in Compose and Split. $($math.fallbacks) intentional refusals retained literal source."
        $scenarios=@('compose-light','compose-dark','source','split','context-selection','local-source','settings','math','math-dark','mermaid','recovery','narrow','high-contrast','files','find','focus','equation','quote-scroll-light','quote-scroll-dark','diagram-label-light','diagram-label-dark','image-paste-light','image-paste-dark','image-consent-light','image-consent-dark','panel-toggle-hover','panes-collapsed-rails-light','pane-hover-reveal-dark','split-source-active-light','split-unlinked-dark','spelling-light','spelling-dark','spelling-high-contrast','save-confirm-dialog-light','files-multi-folder-and-github-light','files-context-menu-dark','open-github-autosuggest-light','open-github-autosuggest-dark')
        $captures=@($scenarios|ForEach-Object{@{name=$_;scenario=$_;arguments=@()}})
        $captures+=@{name='spelling-proofing-light';scenario='spelling-proofing-light';arguments=@('--capture-dpi','96')}
        $captures+=@(96,144,192|ForEach-Object{@{name="narrow-dpi-$_";scenario='narrow';arguments=@('--capture-dpi',"$_")}})
        $captures+=@(96,144,192|ForEach-Object{@{name="reference-dark-dpi-$_";scenario='reference-dark';arguments=@('--capture-dpi',"$_",'--document',(Join-Path $PSScriptRoot 'Tests/Fixtures/reference-dark.md'))}})
        $captures+=@(96,144,192|ForEach-Object{@{name="markdown-style-dpi-$_";scenario='markdown-style';arguments=@('--capture-dpi',"$_")}})
        foreach($hover in @('caption-close-hover','caption-maximize-hover')) {
            $captures+=@(96,144,192|ForEach-Object{@{name="$hover-dpi-$_";scenario=$hover;arguments=@('--capture-dpi',"$_")}})
        }
        foreach ($capture in $captures) {
            $scenario=$capture.scenario
            $name=$capture.name
            $output=Join-Path $run ($name+'.png')
            $exit=Invoke-RedTildeHarness -Executable $exe -Arguments (@('--capture',$output,'--scenario',$scenario,'--data-dir',(Join-Path $run ('capture-data-'+$name)))+$capture.arguments) -LogPrefix (Join-Path $run $name)
            if ($exit -ne 0 -or -not (Test-Path -LiteralPath $output)) { throw "Capture '$scenario' failed ($exit)." }
            $sidecar=$output+'.scenario.json'
            $geometry=Get-Content -LiteralPath $sidecar -Raw|ConvertFrom-Json
            if($geometry.schemaVersion -ne 1 -or $geometry.scenario -cne $scenario -or -not $geometry.hidden -or
                $geometry.actualWidthDip -lt 800 -or $geometry.actualHeightDip -lt 560 -or
                ($geometry.requestedDpi -and $geometry.requestedDpi -ne $geometry.actualHostDpi)) { throw "Capture '$name' has invalid geometry provenance." }
            if($scenario -in @('image-paste-light','image-paste-dark','image-consent-light','image-consent-dark') -and
                ($geometry.imageFirstPaste -ne ($scenario -ceq 'image-paste-light') -or
                 $geometry.renderedAppearance -cne $(if($scenario.EndsWith('-light',[StringComparison]::Ordinal)){'light'}else{'dark'}))) { throw "Capture '$name' has inconsistent clipboard/theme policy." }
            if($scenario -in @('spelling-light','spelling-dark','spelling-high-contrast','spelling-proofing-light')){
                $expectedTheme=if($scenario -ceq 'spelling-high-contrast'){'high-contrast'}elseif($scenario -ceq 'spelling-dark'){'dark'}else{'light'}
                if($geometry.renderedAppearance -cne $expectedTheme){throw "Spelling capture '$name' rendered '$($geometry.renderedAppearance)' instead of '$expectedTheme'."}
            }
            $png=[IO.File]::ReadAllBytes($output)
            if($png.Length -lt 24 -or [Convert]::ToHexString($png[0..7]) -cne '89504E470D0A1A0A'){throw "Capture '$name' has no PNG header."}
            $width=[uint32]$png[16]*16777216+[uint32]$png[17]*65536+[uint32]$png[18]*256+[uint32]$png[19]
            $height=[uint32]$png[20]*16777216+[uint32]$png[21]*65536+[uint32]$png[22]*256+[uint32]$png[23]
            if($width -ne $geometry.actualWidthPx -or $height -ne $geometry.actualHeightPx) { throw "Capture '$name' pixels differ from their scenario provenance." }
            $receipt.results+=@{scope='Capture';name=$name;scenario=$scenario;sha256=(Get-FileHash $output).Hash;
                provenanceSha256=(Get-FileHash $sidecar).Hash;geometry=$geometry}
        }
        foreach($dpi in @(96,144,192)) {
            $rest=(Get-FileHash -LiteralPath (Join-Path $run "markdown-style-dpi-$dpi.png")).Hash
            $close=(Get-FileHash -LiteralPath (Join-Path $run "caption-close-hover-dpi-$dpi.png")).Hash
            $maximize=(Get-FileHash -LiteralPath (Join-Path $run "caption-maximize-hover-dpi-$dpi.png")).Hash
            if($rest -eq $close -or $rest -eq $maximize -or $close -eq $maximize){throw "Caption hover captures must differ from resting pixels and each other at $dpi DPI."}
        }
        $composeLightHash=(Get-FileHash -LiteralPath (Join-Path $run 'compose-light.png')).Hash
        $panelHoverHash=(Get-FileHash -LiteralPath (Join-Path $run 'panel-toggle-hover.png')).Hash
        if($composeLightHash -eq $panelHoverHash){throw 'panel-toggle-hover capture must differ from resting compose-light pixels.'}
        $relCaptureDir=Join-Path $run 'rel-capture-check'
        [void][IO.Directory]::CreateDirectory($relCaptureDir)
        try{
            $relExit=Invoke-RedTildeHarness -Executable $exe -Arguments @('--capture','rel-capture.png','--scenario','compose-light','--data-dir','rel-capture-data') -LogPrefix (Join-Path $run 'rel-capture') -WorkingDirectory $relCaptureDir
            $relPng=Join-Path $relCaptureDir 'rel-capture.png'
            $relSidecar=$relPng+'.scenario.json'
            if($relExit -ne 0 -or -not(Test-Path -LiteralPath $relPng) -or -not(Test-Path -LiteralPath $relSidecar)){
                throw "Relative --capture + --data-dir regression check failed ($relExit)."
            }
            $relBytes=[IO.File]::ReadAllBytes($relPng)
            if($relBytes.Length -lt 24 -or [Convert]::ToHexString($relBytes[0..7]) -cne '89504E470D0A1A0A'){
                throw 'Relative --capture regression check produced an invalid PNG header.'
            }
            foreach($emptyFlag in @('--capture','--benchmark','--performance-probe','--resource-probe')){
                $emptyData=Join-Path $relCaptureDir ('empty-'+$emptyFlag.TrimStart('-'))
                $emptyExit=Invoke-RedTildeHarness -Executable $exe -Arguments @($emptyFlag,'','--data-dir',$emptyData) -LogPrefix (Join-Path $run ('empty-'+$emptyFlag.TrimStart('-'))) -WorkingDirectory $relCaptureDir
                if($emptyExit -ne 1 -or (Test-Path -LiteralPath $emptyData)){throw "Empty path flag '$emptyFlag' did not cleanly refuse with exit 1."}
            }
        }finally{
            if(Test-Path -LiteralPath $relCaptureDir){Remove-Item -LiteralPath $relCaptureDir -Recurse -Force -ErrorAction SilentlyContinue}
        }
        Write-Host "$($captures.Count) actual hidden application captures generated with viewport/DPI provenance."
    }
    if ('Crash' -in $Suites) {
        $crashData=Join-Path $run 'crash-probe'
        $exit=Invoke-RedTildeHarness -Executable $exe -Arguments @('--crash-probe','--data-dir',$crashData) -LogPrefix (Join-Path $run 'crash')
        $dumps=@(Get-ChildItem (Join-Path $crashData 'Crashes') -Filter 'RedTilde-report-*.dmp' -File)
        if ($exit -eq 0 -or $dumps.Count -ne 1 -or -not (Test-Path (Join-Path $crashData 'Crashes/pending.txt'))) { throw 'Crash probe did not produce one local dump and marker.' }
        $markerName=[IO.File]::ReadAllText((Join-Path $crashData 'Crashes/pending.txt'),[Text.Encoding]::Unicode)
        if($markerName -cne $dumps[0].FullName){throw 'The crash marker did not name the dump from this probe.'}
        $signature=[IO.File]::ReadAllBytes($dumps[0].FullName)
        if ([Text.Encoding]::ASCII.GetString($signature,0,4) -ne 'MDMP') { throw 'Crash report has no minidump signature.' }
        $markerPath=Join-Path $crashData 'Crashes/pending.txt'
        $headlessExit=Invoke-RedTildeHarness -Executable $exe -Arguments @('--self-test','--test-scope','Settings','--list-tests','--data-dir',$crashData) -LogPrefix (Join-Path $run 'crash-headless-restart')
        if($headlessExit -ne 0 -or [IO.File]::ReadAllText($markerPath,[Text.Encoding]::Unicode) -cne $markerName){
            throw 'A headless restart must preserve the pending crash notice.'
        }
        $previousDumpHash = (Get-FileHash -LiteralPath $dumps[0].FullName).Hash
        $flushVariable = 'REDTILDE_TEST_CRASH_DUMP_FLUSH'
        $previousFlushSetting = [Environment]::GetEnvironmentVariable($flushVariable, 'Process')
        try {
            [Environment]::SetEnvironmentVariable($flushVariable, '1', 'Process')
            $flushFailure = Invoke-RedTildeHarness -Executable $exe -Arguments @('--crash-probe','--data-dir',$crashData) -LogPrefix (Join-Path $run 'crash-dump-flush-refusal')
        } finally {
            [Environment]::SetEnvironmentVariable($flushVariable, $previousFlushSetting, 'Process')
        }
        $afterFlushRefusal = @(Get-ChildItem (Join-Path $crashData 'Crashes') -Filter 'RedTilde-report-*.dmp' -File)
        if ($flushFailure -eq 0 -or $afterFlushRefusal.Count -ne 1 -or [IO.File]::ReadAllText($markerPath,[Text.Encoding]::Unicode) -cne $markerName) {
            throw 'Dump flush failure must leave the previous complete dump and pending marker.'
        }
        $markerReader = [IO.File]::Open($markerPath, [IO.FileMode]::Open, [IO.FileAccess]::Read, [IO.FileShare]::Read)
        try {
            $markerFailure = Invoke-RedTildeHarness -Executable $exe -Arguments @('--crash-probe','--data-dir',$crashData) -LogPrefix (Join-Path $run 'crash-marker-publish-refusal')
        } finally {
            $markerReader.Dispose()
        }
        $afterMarkerRefusal = @(Get-ChildItem (Join-Path $crashData 'Crashes') -Filter 'RedTilde-report-*.dmp' -File)
        $stages = @(Get-ChildItem (Join-Path $crashData 'Crashes') -File | Where-Object { $_.Name -match '\.(dump|pending)-stage$' })
        if ($markerFailure -eq 0 -or $afterMarkerRefusal.Count -ne 2 -or $stages.Count -ne 0 -or
            (Get-FileHash -LiteralPath $dumps[0].FullName).Hash -cne $previousDumpHash -or
            [IO.File]::ReadAllText($markerPath,[Text.Encoding]::Unicode) -cne $markerName) {
            throw 'Blocked marker publication must retain the previous notice and both complete dumps without leftover stages.'
        }
        $newDump = $afterMarkerRefusal | Where-Object FullName -CNE $markerName
        if ([Text.Encoding]::ASCII.GetString([IO.File]::ReadAllBytes($newDump.FullName),0,4) -ne 'MDMP') { throw 'A blocked marker must leave the new complete minidump.' }
        $longCrashData = Join-Path $run ('long-crash-' + ('x' * 120))
        $longCrashExit = Invoke-RedTildeHarness -Executable $exe -Arguments @('--crash-probe','--data-dir',$longCrashData) -LogPrefix (Join-Path $run 'crash-long-path')
        $longDumps = @(Get-ChildItem -LiteralPath (Join-Path $longCrashData 'Crashes') -Filter 'RedTilde-report-*.dmp' -File)
        $longMarker = Join-Path $longCrashData 'Crashes/pending.txt'
        if ($longCrashExit -eq 0 -or $longDumps.Count -ne 1 -or $longDumps[0].FullName.Length -lt 260 -or
            [IO.File]::ReadAllText($longMarker,[Text.Encoding]::Unicode) -cne $longDumps[0].FullName -or
            [Text.Encoding]::ASCII.GetString([IO.File]::ReadAllBytes($longDumps[0].FullName),0,4) -ne 'MDMP') {
            throw 'The crash writer must publish the complete dump and matching notice beyond the legacy Win32 path limit.'
        }
        $receipt.results+=@{scope='Crash';exitCode=$exit;dumpSha256=$previousDumpHash;pendingMarker=$true;headlessNoticePreserved=$true;dumpFlushRefused=$true;markerReplaceRefused=$true;longPath=$true}
        Write-Host 'The isolated crash notice survives headless restart, a failed dump flush, and a blocked marker update. The long-path probe published a matching complete dump.'
    }
    if ($Configuration -eq 'ASan Debug' -and 'Sanitizer' -in $Suites) {
        $exit=Invoke-RedTildeHarness -Executable $exe -Arguments @('--asan-probe','--data-dir',(Join-Path $run 'asan-probe')) -LogPrefix (Join-Path $run 'asan')
        $diagnostic=(Get-Content (Join-Path $run 'asan.stderr.log') -Raw)+(Get-Content (Join-Path $run 'asan.stdout.log') -Raw)
        if ($exit -eq 0 -or $diagnostic -notmatch 'AddressSanitizer: heap-use-after-free') { throw 'ASan detection gate failed; an ordinary crash or unsanitized build is insufficient.' }
        $receipt.results+=@{scope='AddressSanitizer';heapUseAfterFreeDetected=$true;exitCode=$exit}
        Write-Host 'Real AddressSanitizer heap-use-after-free detection verified.'
    }
    if ($sourceIdentity -cne (Get-RedTildeSourceIdentity -Root $PSScriptRoot)) { throw 'Source changed during testing; this receipt cannot qualify the new source.' }
    if($localSdkMode){
        $receipt.testsExecuted=$receipt.results.Count -gt 0
        Close-CiLocalSdkApplicationRuntimeInput $runtimeInput
    }else{
        if($built.artifactIdentity -cne (Get-RedTildeArtifactIdentity -Root $PSScriptRoot -Platform $Platform -Configuration $Configuration)){
            throw 'The native artifacts changed during testing; suite reports were not published.'
        }
        $suffix=if($instrumented){'.instrumented.json'}else{'.json'}
        foreach($scope in $Suites | Where-Object {$_ -ne 'Tooling'}){
            # Every selected harness branch must complete its checks above before it reaches publication.
            $suiteReport=[ordered]@{schemaVersion=1;suite=$scope;platform=$Platform;configuration=$Configuration;exitCode=0;skips=@()}
            Publish-TestRunEvidenceReceipt -Run $evidence -Name "$scope-$Platform-$Configuration$suffix" -Receipt $suiteReport
        }
    }
    $receipt.passed=$true
} catch {
    if($localSdkMode){$receipt.error=$_.Exception.Message}
    throw
} finally {
    if($localSdkMode){$receipt.testsExecuted=$receipt.results.Count -gt 0}
    $receipt.finishedUtc=[DateTime]::UtcNow.ToString('o')
    $receipt | ConvertTo-Json -Depth 9 | Set-Content -LiteralPath $receiptPath -Encoding utf8
    Write-Host "Receipt: $receiptPath"
}

} finally { Complete-TestRunEvidence -Run $evidence -Passed ([bool]($receipt -and $receipt.passed)) }
}catch{$runtimeFailure=$_;throw}
finally{
    try{
        if($null -ne $runtimeInput -and -not $runtimeInput.Closed){
            try{Close-CiLocalSdkApplicationRuntimeInput $runtimeInput}
            catch{if($null -eq $runtimeFailure){throw};Write-Warning ('Local SDK runtime close also failed: '+$_.Exception.Message)}
        }
    }finally{if($null -ne $iterationLease){Exit-ScopedProfileLease -Lease $iterationLease}}
}
if($localSdkMode){Write-Host 'LOCAL_UNPINNED_RUNTIME: ordinary local/main, repository and production gates remain NOT_EVALUATED.'}
$global:LASTEXITCODE=0
