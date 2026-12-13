[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$ProjectRoot,
    [Parameter(Mandatory)][string]$Executable,
    [Parameter(Mandatory)][string]$OutputRoot
)
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'

Import-Module (Join-Path $ProjectRoot 'Build/Harness.psm1') -Force
$buildRoot = Join-Path $ProjectRoot '.build'
Assert-RedTildeNoReparseAncestry -Base $buildRoot -Target $OutputRoot -AllowMissing -RequireDirectories
if (Test-Path -LiteralPath $OutputRoot) { throw 'Mermaid sample captures require a fresh output directory.' }
[void][IO.Directory]::CreateDirectory($OutputRoot)

$fallbacks = @{X07='unsupported'; X08='unsupported'; X09='unsupported'; X10='unsupported'; X11='unsupported'; X12='malformed'; X14='malformed'}
$seenFallbacks = [Collections.Generic.HashSet[string]]::new([StringComparer]::Ordinal)
$files = git -C $ProjectRoot -c core.quotepath=false ls-files -- docs/examples
if ($LASTEXITCODE -ne 0) { throw 'Could not enumerate the shipped samples.' }
$fences = '(?ms)^ {0,3}(?<marker>`{3,}|~{3,})(?<info>[^\r\n]*)\r?\n.*?^ {0,3}\k<marker>[ \t]*(?=\r?$)'
$neighbor = @'

```mermaid
flowchart LR
Source[Exact source] --> Ready([Ready to edit])
```
'@
$cases = [Collections.Generic.List[object]]::new()
$positives = 0
$sample = 0
foreach ($file in $files | Where-Object { $_ -match '\.(md|markdown)$' }) {
    $path = Join-Path $ProjectRoot $file
    Assert-RedTildeNoReparseAncestry -Base (Join-Path $ProjectRoot 'docs/examples') -Target $path
    $source = [IO.File]::ReadAllText($path)
    $sourceHash = (Get-FileHash -LiteralPath $path).Hash
    foreach ($fence in [regex]::Matches($source, $fences)) {
        if ($fence.Groups['info'].Value.Trim() -cne 'mermaid') { continue }
        $sample++
        $prefix = $source.Substring(0, $fence.Index)
        $line = 1 + [regex]::Matches($prefix, '\n').Count
        $heading = [regex]::Matches($prefix, '(?m)^#{1,6} (?<heading>[^\r\n]+)') | Select-Object -Last 1
        $section = if ($heading) { $heading.Groups['heading'].Value } else { '' }
        $refusal = ''
        if ($file -ceq 'docs/examples/rendering-fallback-cases.md' -and $section -match '^(X\d{2})\b') {
            $key = $Matches[1]
            if ($fallbacks.ContainsKey($key) -and $seenFallbacks.Add($key)) { $refusal = $fallbacks[$key] }
        }
        $fixture = Join-Path $OutputRoot ("sample-$sample.md")
        $text = "# Mermaid sample`n`n" + $fence.Value + "`n`nThe surrounding prose remains in the document.`n"
        if ($refusal) { $text += $neighbor } else { $positives++ }
        [IO.File]::WriteAllText($fixture, $text)

        $scenarios = if ($refusal) { "diagram-$refusal" } else { 'diagram-sample-compose', 'diagram-sample-split' }
        foreach ($scenario in $scenarios) {
            $isSplit = $scenario -ceq 'diagram-sample-split'
            $dpi = if ($isSplit) { 144 } else { 96 }
            $width = 900 * $dpi / 96
            $height = 1040 * $dpi / 96
            $case = Join-Path $OutputRoot ("sample-$sample-$scenario")
            $png = $case + '.png'
            $exit = Invoke-RedTildeHarness -Executable $Executable -Arguments @(
                '--warp','--capture',$png,'--scenario',$scenario,'--document',$fixture,
                '--viewport-width',"$width",'--viewport-height',"$height",'--capture-dpi',"$dpi",'--data-dir',($case+'-data')
            ) -LogPrefix $case
            $geometry = $null
            if ($exit -eq 0 -and (Test-Path -LiteralPath $png -PathType Leaf) -and (Test-Path -LiteralPath ($png+'.scenario.json') -PathType Leaf)) {
                $geometry = Get-Content -LiteralPath ($png+'.scenario.json') -Raw | ConvertFrom-Json
            }
            $cases.Add([ordered]@{
                file=$file; line=$line; section=$section; sourceSha256=$sourceHash; case=$scenario; expectedRefusal=$refusal; exit=$exit;
                dpi=$dpi; passed=($null -ne $geometry -and $geometry.hidden -and $geometry.scenario -ceq $scenario -and $geometry.actualHostDpi -eq $dpi)
            })
        }
    }
}
$failed = @($cases | Where-Object { -not $_.passed })
$summary = [ordered]@{
    positives=$positives; fallbacks=$seenFallbacks.Count; binarySha256=(Get-FileHash -LiteralPath $Executable).Hash;
    passed=($failed.Count -eq 0 -and $positives -ge 47 -and $seenFallbacks.Count -eq $fallbacks.Count); cases=$cases;
}
$summary | ConvertTo-Json -Depth 6 | Set-Content -Encoding utf8 -LiteralPath (Join-Path $OutputRoot 'samples.json')
if ($failed.Count) {
    $details = ($failed | ForEach-Object { "$($_.file):$($_.line) $($_.case) (exit $($_.exit))" }) -join '; '
    throw "Mermaid sample preparation or capture failed. $details"
}
if (-not $summary.passed) { throw 'The Mermaid sample corpus is missing reviewed positive or intentional fallback examples.' }
$summary
