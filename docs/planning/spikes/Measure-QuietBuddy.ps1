$ErrorActionPreference = 'Stop'
$testProfileName = 'StageZero-' + [guid]::NewGuid().ToString('N')
$scratchProfile = Join-Path $env:LOCALAPPDATA ('Buddy-' + $testProfileName)
$exePath = (Resolve-Path 'build/msvc-debug/buddy.exe').Path
$cache = Get-Content -LiteralPath 'build/msvc-debug/CMakeCache.txt'
if ($cache -notcontains 'CMAKE_BUILD_TYPE:STRING=Debug') { throw 'Use the MSVC Debug preset for isolated profiles.' }
$null = New-Item -ItemType Directory -Path $scratchProfile
Set-Content (Join-Path $scratchProfile 'settings.json') -Value '{"version":1,"muted":true,"hotkey":"Ctrl+Alt+Shift+F10","provider":"local"}' -Encoding ascii
Write-Output "Disposable test data: $scratchProfile"
function Get-BuddyProcessSnapshot([int]$rootId) {
    $relations = @(Get-CimInstance Win32_Process -Property ProcessId,ParentProcessId)
    $family = [System.Collections.Generic.HashSet[int]]::new()
    $null = $family.Add($rootId)
    do {
        $countBefore = $family.Count
        foreach ($item in $relations) {
            if ($family.Contains([int]$item.ParentProcessId)) { $null = $family.Add([int]$item.ProcessId) }
        }
    } while ($countBefore -ne $family.Count)
    foreach ($number in $family) {
        $proc = Get-Process -Id $number -ErrorAction SilentlyContinue
        if ($proc) {
            [pscustomobject]@{Id=$number; Name=$proc.ProcessName; WorkingMB=$proc.WorkingSet64 / 1MB; PrivateMB=$proc.PrivateMemorySize64 / 1MB; CpuSeconds=$proc.TotalProcessorTime.TotalSeconds}
        }
    }
}
$priorProfile = $env:BUDDY_PROFILE
try {
    $env:BUDDY_PROFILE = $testProfileName
    $hostProc = Start-Process -FilePath $exePath -WindowStyle Hidden -PassThru
} finally {
    $env:BUDDY_PROFILE = $priorProfile
}
try {
    Start-Sleep -Seconds 12
    $first = @(Get-BuddyProcessSnapshot $hostProc.Id)
    $clock = [Diagnostics.Stopwatch]::StartNew()
    Start-Sleep -Seconds 15
    $last = @(Get-BuddyProcessSnapshot $hostProc.Id)
    $clock.Stop()
    if ($hostProc.HasExited -or $last.Count -lt 1) { throw 'Test host exited before sampling finished.' }
    $last | Format-Table -AutoSize
    $stable = @(Compare-Object ($first.Id | Sort-Object) ($last.Id | Sort-Object)).Count -eq 0
    $cpuDelta = ($last | Measure-Object CpuSeconds -Sum).Sum - ($first | Measure-Object CpuSeconds -Sum).Sum
    [pscustomobject]@{Processes=$last.Count; StableSet=$stable; LogicalProcessors=[Environment]::ProcessorCount; Seconds=$clock.Elapsed.TotalSeconds; CpuOneCorePct=100*$cpuDelta/$clock.Elapsed.TotalSeconds; WorkingSetSumMiB=($last | Measure-Object WorkingMB -Sum).Sum; PrivateCommitSumMiB=($last | Measure-Object PrivateMB -Sum).Sum} | Format-List
} finally {
    if (-not $hostProc.HasExited) { $hostProc.Kill(); $hostProc.WaitForExit(5000) | Out-Null }
}
