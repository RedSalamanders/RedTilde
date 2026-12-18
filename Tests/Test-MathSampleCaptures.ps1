[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$ProjectRoot,
    [Parameter(Mandatory)][string]$Executable,
    [Parameter(Mandatory)][string]$OutputRoot
)

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
Import-Module (Join-Path $ProjectRoot 'Build/Harness.psm1') -Force
Assert-RedTildeNoReparseAncestry -Base (Join-Path $ProjectRoot '.build') -Target $OutputRoot -AllowMissing -RequireDirectories
if (Test-Path -LiteralPath $OutputRoot) { throw 'Math sample captures require a fresh output directory.' }
[void][IO.Directory]::CreateDirectory($OutputRoot)

# Extract authored envelopes from the sample files and skip surrounding code.
# The hidden application checks admission and native geometry for each envelope.
$envelopes = @'
(?mx)
    ^[ ]{0,3}(?<fence>\x60{3,}|~{3,})(?<info>[^\r\n]*)\r?\n
    (?s:.*?)^[ ]{0,3}\k<fence>[ \t]*(?=\r?$)
  | (?<ticks>\x60+)[^\x60\r\n]*\k<ticks>
  | (?<block>
        ^[ ]{0,3}\$\$[ \t]*\r?\n(?s:.*?)^[ ]{0,3}\$\$[ \t]*(?=\r?$)
      | ^[ ]{0,3}\\\[[ \t]*\r?\n(?s:.*?)^[ ]{0,3}\\\][ \t]*(?=\r?$)
    )
  | (?<standalone>^[ ]{0,3}(?:(?:>[ \t]?|[-+*][ \t]+))?\$\$(?!\$)
        (?<mathBody>(?:\\[^\r\n]|[^\\$\r\n]|\$(?!\$))+?)\$\$[ \t]*(?=\r?$))
  | (?<inline>
        (?<![\\$])\$(?![\s$])(?:\\[^\r\n]|[^\\$\r\n])+?(?<!\s)\$(?![\d$])
      | (?<!\\)\\\((?:\\(?!\))[^\r\n]|[^\\\r\n])+?\\\)
    )
'@
$expectedRejections = @{ X01=1; X02=1; X03=1; X04=1; X05=1; X06=2; X13=1 }
# Keep the 77 gallery cases and cover the starter, small, medium and large manuscripts.
$expectedPositives = 77 + 4 + 20 + 15 + 35
$rejections = @{}
$cases = [Collections.Generic.List[object]]::new()
$positives = 0
$sample = 0
$files = git -C $ProjectRoot -c core.quotepath=false ls-files -- docs/examples
if ($LASTEXITCODE -ne 0) { throw 'Could not enumerate the shipped samples.' }

foreach ($file in $files | Where-Object { $_ -match '\.(md|markdown)$' }) {
    $path = Join-Path $ProjectRoot $file
    Assert-RedTildeNoReparseAncestry -Base (Join-Path $ProjectRoot 'docs/examples') -Target $path
    $source = [IO.File]::ReadAllText($path)
    $sourceHash = (Get-FileHash -LiteralPath $path).Hash
    foreach ($match in [regex]::Matches($source, $envelopes)) {
        $isInline = $match.Groups['inline'].Success
        $isMathFence = $match.Groups['info'].Value.Trim() -cin @('math', 'latex', 'equation')
        $isStandalone = $match.Groups['standalone'].Success -and $match.Groups['mathBody'].Value.Trim().Length -ne 0
        if (-not ($match.Groups['block'].Success -or $isStandalone -or $isInline -or $isMathFence)) { continue }
        $sample++
        $prefix = $source.Substring(0, $match.Index)
        $line = 1 + [regex]::Matches($prefix, '\n').Count
        $heading = [regex]::Matches($prefix, '(?m)^#{1,6} (?<heading>[^\r\n]+)') | Select-Object -Last 1
        $section = if ($heading) { $heading.Groups['heading'].Value } else { '' }
        $refusal = $file -ceq 'docs/examples/rendering-fallback-cases.md' -and
            $section -match '^(X0[1-6]|X13)\b'
        if ($refusal) { $rejections[$Matches[1]]++ } else { $positives++ }

        $expression = $match.Value
        if ($isInline) {
            # Keep quote and list container prefixes used by the inline samples.
            $linePrefix = $prefix.Substring($prefix.LastIndexOf([char]10) + 1)
            $container = [regex]::Match($linePrefix, '^(?:>[ \t]?|[-+*][ \t]+)').Value
            $expression = "$($container)Before $expression after."
        }
        $fixture = Join-Path $OutputRoot "sample-$sample.md"
        $body = @('# Math sample', '', $expression, '', 'Ordinary text stays visible.', '') -join [char]10
        if ($refusal) { $body += 'A separate supported equation is $y^2$. ' }
        [IO.File]::WriteAllText($fixture, $body)

        $scenarios = if ($refusal) { 'math-sample-fallback' } else { 'math-sample-compose', 'math-sample-split' }
        foreach ($scenario in $scenarios) {
            $dpi = if ($scenario -ceq 'math-sample-split') { 144 } else { 96 }
            $width = 900 * $dpi / 96
            $height = 1040 * $dpi / 96
            $case = Join-Path $OutputRoot "sample-$sample-$scenario"
            $png = "$case.png"
            $exit = Invoke-RedTildeHarness -Executable $Executable -Arguments @(
                '--warp', '--capture', $png, '--scenario', $scenario, '--document', $fixture,
                '--viewport-width', "$width", '--viewport-height', "$height", '--capture-dpi', "$dpi", '--data-dir', "$case-data"
            ) -LogPrefix $case
            $geometry = $null
            if ($exit -eq 0 -and (Test-Path -LiteralPath $png -PathType Leaf) -and (Test-Path -LiteralPath "$png.scenario.json" -PathType Leaf)) {
                $geometry = Get-Content -LiteralPath "$png.scenario.json" -Raw | ConvertFrom-Json
            }
            $cases.Add([ordered]@{
                file=$file; line=$line; section=$section; sourceSha256=$sourceHash; case=$scenario; expectedRefusal=$refusal; exit=$exit; dpi=$dpi
                passed=($null -ne $geometry -and $geometry.hidden -and $geometry.scenario -ceq $scenario -and $geometry.actualHostDpi -eq $dpi)
            })
        }
    }
}

$failed = @($cases | Where-Object { -not $_.passed })
$wrongRejections = @($expectedRejections.Keys | Where-Object { $rejections[$_] -ne $expectedRejections[$_] })
$summary = [ordered]@{
    positives=$positives; fallbacks=($sample - $positives); binarySha256=(Get-FileHash -LiteralPath $Executable).Hash
    passed=($failed.Count -eq 0 -and $positives -eq $expectedPositives -and $wrongRejections.Count -eq 0); cases=$cases
}
$summary | ConvertTo-Json -Depth 6 | Set-Content -Encoding utf8 -LiteralPath (Join-Path $OutputRoot 'samples.json')
if ($failed.Count) {
    $details = ($failed | ForEach-Object { "$($_.file):$($_.line) $($_.case) (exit $($_.exit))" }) -join '; '
    throw "Math sample preparation or capture failed. $details"
}
if (-not $summary.passed) {
    throw "Expected $expectedPositives positive math samples and eight reviewed refusals. Found $positives positive samples and $($summary.fallbacks) refusals."
}
$summary
