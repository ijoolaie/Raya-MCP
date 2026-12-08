[CmdletBinding()]
param([int]$OverlappedRepeatCount = 5, [int]$IocpRepeatCount = 5)
$ErrorActionPreference = 'Stop'
$testDir = $PSScriptRoot
$vswhere = 'C:\Program Files (x86)\Microsoft Visual Studio\Installer\vswhere.exe'
if (-not (Test-Path -LiteralPath $vswhere)) { throw "vswhere.exe not found: $vswhere" }
$vsInstall = & $vswhere -latest -products '*' -property installationPath
if ($LASTEXITCODE -ne 0 -or -not $vsInstall) { throw 'Visual Studio Build Tools installation was not found.' }
$vcvars = Join-Path $vsInstall 'VC\Auxiliary\Build\vcvars64.bat'
if (-not (Test-Path -LiteralPath $vcvars)) { throw "x64 vcvars script not found: $vcvars" }

$builds = @(
    'build-and-test.cmd',
    'build-handle-chain-tests.cmd',
    'build-directory-enumeration-tests.cmd',
    'build-root-registry-context-tests.cmd',
    'build-root-security-policy-tests.cmd',
    'build-io-lifecycle-model.cmd',
    'build-deadline-tests.cmd',
    'build-overlapped-pipe-lifetime-tests.cmd',
    'build-overlapped-pipe-reaper-tests.cmd',
    'build-read-frame-tests.cmd',
    'build-request-error-tests.cmd',
    'build-message-pipe-frame-transport-tests.cmd',
    'build-overlapped-message-frame-tests.cmd',
    'build-iocp-message-pipe-transport-tests.cmd'
)
$stamp = Get-Date -Format 'yyyyMMdd-HHmmss'
$logDir = Join-Path $env:TEMP "raya-broker-v2-test-suite-$stamp"
New-Item -ItemType Directory -Path $logDir -Force | Out-Null
$results = [System.Collections.Generic.List[object]]::new()

function Invoke-NativeCheck([string]$Name, [string]$Command) {
    $safeName = $Name -replace '[^a-zA-Z0-9._-]', '_'
    $log = Join-Path $logDir ($safeName + '.log')
    Write-Host ''
    Write-Host ("=== " + $Name + " ===") -ForegroundColor Cyan
    $full = 'call "' + $vcvars + '" >nul && ' + $Command
    & cmd.exe /d /c $full 2>&1 | Tee-Object -FilePath $log
    $code = $LASTEXITCODE
    $state = if ($code -eq 0) { 'PASS' } else { 'FAIL' }
    $results.Add([pscustomobject]@{ Name=$Name; Result=$state; ExitCode=$code; Log=$log })
    Write-Host ($state + ' : ' + $Name + ' (exit ' + $code + ')') -ForegroundColor $(if ($code -eq 0) { 'Green' } else { 'Red' })
    return ($code -eq 0)
}

$failed = $false
foreach ($build in $builds) {
    $scriptPath = Join-Path $testDir $build
    if (-not (Test-Path -LiteralPath $scriptPath)) {
        $results.Add([pscustomobject]@{ Name=$build; Result='FAIL'; ExitCode=2; Log='' })
        $failed = $true
        continue
    }
    if (-not (Invoke-NativeCheck $build ('call "' + $scriptPath + '"'))) { $failed = $true }
}

$overlappedExe = Join-Path $testDir 'overlapped-message-frame-tests.exe'
if (Test-Path -LiteralPath $overlappedExe) {
    for ($i = 1; $i -le $OverlappedRepeatCount; $i++) {
        if (-not (Invoke-NativeCheck ("overlapped-repeat-" + $i) ('"' + $overlappedExe + '"'))) { $failed = $true }
    }
} else {
    $results.Add([pscustomobject]@{ Name='overlapped-repeat'; Result='FAIL'; ExitCode=2; Log='' })
    $failed = $true
}

Write-Host ''
$iocpExe = Join-Path $testDir 'iocp-message-pipe-transport-tests.exe'
if (Test-Path -LiteralPath $iocpExe) {
    for ($i = 1; $i -le $IocpRepeatCount; $i++) {
        if (-not (Invoke-NativeCheck ("iocp-repeat-" + $i) ('"' + $iocpExe + '"'))) { $failed = $true }
    }
} else {
    $results.Add([pscustomobject]@{ Name='iocp-repeat'; Result='FAIL'; ExitCode=2; Log='' })
    $failed = $true
}
Write-Host '=== CONSOLIDATED SUMMARY ===' -ForegroundColor Cyan
$results | Format-Table -AutoSize
$summary = Join-Path $logDir 'summary.csv'
$results | Export-Csv -NoTypeInformation -Encoding UTF8 -Path $summary
Write-Host ("Logs: " + $logDir)
Write-Host ("Summary: " + $summary)
$passCount = @($results | Where-Object Result -eq 'PASS').Count
$failCount = @($results | Where-Object Result -eq 'FAIL').Count
Write-Host ("TOTAL: " + $passCount + " passed / " + $failCount + " failed")
if ($failed -or $failCount -gt 0) { exit 1 }
exit 0
