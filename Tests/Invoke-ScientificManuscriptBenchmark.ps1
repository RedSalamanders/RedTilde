<#
.SYNOPSIS Compares hidden native Compose and Split on one frozen manuscript.
.DESCRIPTION Randomizes ABBA or BAAB in each block. Uses the same
UTF-8 input, WARP adapter, cycle count and clean data directory for each child.
Retains raw reports, executable hashes and the input in the worktree's build tree.
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$Baseline,
    [Parameter(Mandatory)][string]$Candidate,
    [switch]$Control,
    [ValidateRange(1, 16)][int]$Blocks = 3,
    [ValidateRange(4, 64)][int]$Cycles = 12,
    [int]$ScheduleSeed = [Random]::Shared.Next()
)
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
Import-Module (Join-Path $root 'Build/Harness.psm1') -Force

$executables = @{
    baseline = (Get-Item -LiteralPath $Baseline -ErrorAction Stop).FullName
    candidate = (Get-Item -LiteralPath $Candidate -ErrorAction Stop).FullName
}
$hashes = @{}
foreach ($role in $executables.Keys) {
    $hashes[$role] = (Get-FileHash -LiteralPath $executables[$role]).Hash
}
if ($Control -and $hashes.baseline -cne $hashes.candidate) {
    throw 'The control requires identical executable bytes.'
}
if (!$Control -and $hashes.baseline -ceq $hashes.candidate) {
    throw 'The comparison needs distinct baseline and candidate binaries. Use -Control for identical executables.'
}
$output = Join-Path $root ".build/scientific-paper/benchmark-$([guid]::NewGuid().ToString('N'))"
New-Item -ItemType Directory -Path $output -Force | Out-Null
$source = [Text.StringBuilder]::new()
[void]$source.Append("# Sampling intervals and signal recovery`r`n`r`n## Abstract`r`n`r`nS5_EDIT_HERE begins the *formatted* abstract with **signal recovery** and a [protocol](https://example.invalid/protocol).`r`n`r`n")
for ($case = 1; $case -le 134; ++$case) {
    if (($case - 1) % 20 -eq 0) {
        [void]$source.AppendFormat("## Experiment {0}`r`n`r`n", $case)
    }
    [void]$source.AppendFormat("Case {0:000}. Researchers in 東京 and Montréal measured reconstruction error on a common time grid. Their **primary outcome** was identical for each independent run. The report retains the original acquisition settings, standard units and the comparison window so the next researcher can repeat the study. An instrument in Αθήνα and a reference waveform contribute repeat observations to the estimate. The appendix tracks repeat observations and documents acquisition settings.`r`n`r`n", $case)
}
$document = Join-Path $output 'manuscript.md'
[IO.File]::WriteAllText($document, $source.ToString(), [Text.UTF8Encoding]::new($false))
$sourceHash = (Get-FileHash -LiteralPath $document).Hash
if ($source.Length -ne 63975) {
    throw 'The same-document benchmark fixture changed size.'
}

function Get-Percentile([double[]]$Values, [double]$Fraction) {
    $sorted = @($Values | Sort-Object)
    [double]$sorted[[int][math]::Ceiling($Fraction * $sorted.Count) - 1]
}

$random = [Random]::new($ScheduleSeed)
$measurements = foreach ($view in 'Compose', 'Split') {
    $identity = $null
    for ($block = 1; $block -le $Blocks; ++$block) {
        $slot = 0
        $order = if ($random.Next(2) -eq 0) { 'baseline', 'candidate', 'candidate', 'baseline' }
                 else { 'candidate', 'baseline', 'baseline', 'candidate' }
        foreach ($role in $order) {
            ++$slot
            $prefix = Join-Path $output "$view-$block-$slot-$role"
            $report = "$prefix.json"
            $exitCode = Invoke-RedTildeHarness -Executable $executables[$role] -LogPrefix $prefix -Arguments @(
                '--performance-probe', $report, '--document', $document, '--data-dir', "$prefix-data",
                '--scenario', $view.ToLowerInvariant(), '--cycles', "$Cycles", '--warp')
            if ($exitCode -ne 0) {
                throw "The benchmark child failed. See $prefix.stderr.log."
            }
            $data = Get-Content -LiteralPath $report -Raw | ConvertFrom-Json
            if (-not $data.completed -or $data.sourceUnits -ne $source.Length -or $data.view -cne $view -or
                $data.cycles -ne $Cycles -or $data.samples.completedEditUs.Count -ne 2 * $Cycles -or -not $data.recoverySettledAtMemory) {
                throw "Incomplete or mismatched benchmark report $report."
            }
            $profile = @($data.renderer, $data.adapter, $data.driverVersion, $data.dpi, $data.widthPx, $data.heightPx) -join '|'
            if ($null -eq $identity) { $identity = $profile }
            if ($identity -cne $profile) {
                throw "Renderer or viewport changed within the $view comparison."
            }
            [pscustomobject]@{
                view = $view
                role = $role
                block = $block
                slot = $slot
                report = Split-Path $report -Leaf
                editMedianUs = Get-Percentile $data.samples.completedEditUs 0.5
                editP95Us = Get-Percentile $data.samples.completedEditUs 0.95
                finalPrivateBytes = $data.final.privateBytes
                privateGrowthBytes = $data.final.privateBytes - $data.initial.privateBytes
                finalWorkingSetBytes = $data.final.workingSetBytes
                workingSetGrowthBytes = $data.final.workingSetBytes - $data.initial.workingSetBytes
            }
        }
    }
}
$comparisons = foreach ($view in 'Compose', 'Split') {
    $a = @($measurements.Where({ $_.view -eq $view -and $_.role -eq 'baseline' }))
    $b = @($measurements.Where({ $_.view -eq $view -and $_.role -eq 'candidate' }))
    foreach ($metric in 'editMedianUs', 'editP95Us', 'finalPrivateBytes', 'privateGrowthBytes', 'finalWorkingSetBytes', 'workingSetGrowthBytes') {
        $before = Get-Percentile $a.$metric 0.5
        $after = Get-Percentile $b.$metric 0.5
        [pscustomobject]@{
            view = $view
            metric = $metric
            baseline = $before
            candidate = $after
            delta = $after - $before
            noIncrease = $after -le $before
        }
    }
}
foreach ($role in $executables.Keys) {
    if ((Get-FileHash -LiteralPath $executables[$role]).Hash -cne $hashes[$role]) {
        throw "The $role executable changed during the benchmark."
    }
}
if ((Get-FileHash -LiteralPath $document).Hash -cne $sourceHash) {
    throw 'The benchmark input changed during the run.'
}
$receipt = Join-Path $output 'comparison.json'
@{
    executableSha256 = $hashes
    sameExecutableControl = $Control.IsPresent
    documentSha256 = $sourceHash
    sourceUnits = $source.Length
    osArchitecture = [Runtime.InteropServices.RuntimeInformation]::OSArchitecture.ToString()
    blocks = $Blocks
    cycles = $Cycles
    scheduleSeed = $ScheduleSeed
    runs = $measurements
    comparisons = $comparisons
} | ConvertTo-Json -Depth 6 | Set-Content -LiteralPath $receipt -Encoding utf8NoBOM
$comparisons | Format-Table -AutoSize
Write-Host "Paired measurements in $receipt"
if (!$Control -and @($comparisons.Where({ -not $_.noIncrease })).Count -ne 0) {
    throw 'At least one measured same-document median increased.'
}
