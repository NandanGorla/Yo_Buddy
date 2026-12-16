param(
    [string] $CasesFile = (Join-Path $PSScriptRoot "geometry_cases.json")
)

$ErrorActionPreference = "Stop"
$checker = Join-Path $PSScriptRoot "check_geometry.ps1"
$resolvedCases = (Resolve-Path -LiteralPath $CasesFile -ErrorAction Stop).Path
$caseData = Get-Content -LiteralPath $resolvedCases -Raw | ConvertFrom-Json -ErrorAction Stop
$baseDirectory = Split-Path -Parent $resolvedCases
$shell = (Get-Command powershell.exe -ErrorAction Stop).Source
$failures = 0

foreach ($case in $caseData.cases) {
    $resultFile = Join-Path $baseDirectory ([string] $case.resultsFile)
    $expectedOutcome = [string] $case.testOutcome
    $expectedDescription = [string] $case.relationship
    if ($case.requireUnequalRadii) {
        $expectedDescription += ", unequal radii"
    }
    if ($case.markerShape) {
        $expectedDescription += ", marker=$($case.markerShape)"
    }
    if ($case.contactPointMarkerMaxRadius) {
        $expectedDescription += ", contact-point circle"
    }

    $output = @(& $shell -NoProfile -ExecutionPolicy Bypass -File $checker `
        -ResultsFile $resultFile `
        -CaseId ([string] $case.id) `
        -CasesFile $resolvedCases 2>&1)
    $exitCode = $LASTEXITCODE
    $actualOutcome = switch ($exitCode) {
        0 { "pass" }
        1 { "fail" }
        default { "checker error (exit $exitCode)" }
    }
    $detail = ($output | ForEach-Object { [string] $_ }) -join " | "
    $match = $actualOutcome -eq $expectedOutcome
    if (-not $match) {
        $failures++
    }
    $status = if ($match) { "OK" } else { "UNEXPECTED" }
    Write-Output "$status [$($case.id)]: expected=$expectedOutcome ($expectedDescription); actual=$actualOutcome; $detail"
}

if ($failures -gt 0) {
    Write-Output "FAIL: $failures of $($caseData.cases.Count) regression expectations did not match."
    exit 1
}

Write-Output "PASS: all $($caseData.cases.Count) regression expectations matched."
exit 0
