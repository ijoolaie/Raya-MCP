param([switch]$RunSameSidSessionIsolation)

$ErrorActionPreference = 'Stop'
$principal = New-Object Security.Principal.WindowsPrincipal([Security.Principal.WindowsIdentity]::GetCurrent())
if (!$principal.IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)) {
  throw 'Run this focused roots.policy v2 acceptance from an elevated PowerShell session.'
}

$work = Split-Path -Parent $MyInvocation.MyCommand.Path
Push-Location $work
$svc = 'RayaFsBrokerV2Integrated20261128'
$exe = Join-Path $work 'broker-v2.exe'
$configTool = Join-Path $work 'configure-virtual-service-account.exe'
$policyPath = 'C:\ProgramData\RayaFsBrokerV2IntegratedConfig-20261128\roots.policy'
$fixturePaths = @(
  'C:\ProgramData\RayaFsBrokerV2IntegratedRoot-20261128',
  'C:\ProgramData\RayaFsBrokerV2IntegratedRoot2-20261128',
  'C:\ProgramData\RayaFsBrokerV2IntegratedRoot-20261128-original',
  'C:\ProgramData\RayaFsBrokerV2IntegratedConfig-20261128',
  'C:\ProgramData\RayaFsBrokerV2IntegratedBin-20261128'
)

try {
  # This runner always starts from a clean state because cleanup removes generated binaries.
  # Build its disposable test binaries before checking fixtures or creating the service.
  & (Join-Path $work 'build.cmd')
  if ($LASTEXITCODE -ne 0) { throw "Broker v2 test build failed: $LASTEXITCODE" }
  if (!(Test-Path -LiteralPath $exe)) { throw 'Broker v2 build completed without producing broker-v2.exe.' }
  if (Get-Service -Name $svc -ErrorAction SilentlyContinue) {
    throw 'Disposable Broker service already exists; refusing to overwrite.'
  }
  foreach ($path in $fixturePaths) {
    if (Test-Path -LiteralPath $path) {
      throw "Disposable fixture already exists; refusing to overwrite: $path"
    }
  }

  & $exe --roots-policy-inventory-planner-test
  if ($LASTEXITCODE -ne 0) { throw "roots.policy inventory planner tests failed: $LASTEXITCODE" }
  & $exe --roots-policy-gate-test
  if ($LASTEXITCODE -ne 0) { throw "roots.policy shared gate tests failed: $LASTEXITCODE" }
  & $exe --roots-policy-replace-outcome-test
  if ($LASTEXITCODE -ne 0) { throw "roots.policy ReplaceFileW outcome tests failed: $LASTEXITCODE" }
  & $exe --roots-policy-candidate-generation-test
  if ($LASTEXITCODE -ne 0) { throw "roots.policy candidate generation test failed: $LASTEXITCODE" }
  & $exe --roots-policy-parser-test
  if ($LASTEXITCODE -ne 0) { throw "roots.policy parser tests failed: $LASTEXITCODE" }
  & $exe --roots-policy-identity-test
  if ($LASTEXITCODE -ne 0) { throw "roots.policy filesystem identity test failed: $LASTEXITCODE" }

  & sc.exe create $svc binPath= ('"' + $exe + '" --service') start= demand
  if ($LASTEXITCODE -ne 0) { throw "sc create failed: $LASTEXITCODE" }
  & $configTool
  if ($LASTEXITCODE -ne 0) { throw "virtual service-account configuration failed: $LASTEXITCODE" }
  & sc.exe sidtype $svc unrestricted
  if ($LASTEXITCODE -ne 0) { throw "sc sidtype failed: $LASTEXITCODE" }

  & $exe --prepare
  if ($LASTEXITCODE -ne 0) { throw "fixture preparation failed: $LASTEXITCODE" }
  & $exe --roots-policy-registry-duplicate-test
  if ($LASTEXITCODE -ne 0) { throw "registry duplicate physical identity test failed: $LASTEXITCODE" }
  if (!(Test-Path -LiteralPath $policyPath)) { throw 'roots.policy fixture was not created.' }

  $originalPolicy = [IO.File]::ReadAllText($policyPath, [Text.Encoding]::ASCII)
  if ($originalPolicy -notmatch '^v2\ngeneration\|[0-9a-f]{16}\nfixture\|') {
    throw 'Fixture roots.policy does not contain the expected strict v2 header and first root.'
  }
  $policyLines = $originalPolicy.Split([char]10)
  if ($policyLines.Count -lt 4) { throw 'Fixture roots.policy does not contain two root records.' }
  $firstFields = $policyLines[2].TrimEnd([char]13).Split('|')
  if ($firstFields.Count -ne 4 -or $firstFields[0] -ne 'fixture' -or $firstFields[3].Length -ne 32) {
    throw 'Fixture roots.policy first root record is malformed.'
  }

  & $exe --roots-policy-inventory-fixture-test
  if ($LASTEXITCODE -ne 0) { throw "roots.policy fixture inventory diagnostic failed: $LASTEXITCODE" }
  & $exe --install-image
  if ($LASTEXITCODE -ne 0) { throw "protected image installation failed: $LASTEXITCODE" }
  & sc.exe config $svc binPath= ('"' + (Join-Path 'C:\ProgramData\RayaFsBrokerV2IntegratedBin-20261128' 'broker-v2.exe') + '" --service')
  if ($LASTEXITCODE -ne 0) { throw "service image path update failed: $LASTEXITCODE" }

  & $exe --roots-policy-update-preflight
  if ($LASTEXITCODE -ne 0) { throw "read-only updater preflight failed: $LASTEXITCODE" }
  & $exe --roots-policy-candidate-fixture-test
  if ($LASTEXITCODE -ne 0) { throw "roots.policy candidate fixture test failed: $LASTEXITCODE" }

  Start-Service -Name $svc
  (Get-Service -Name $svc).WaitForStatus('Running', [TimeSpan]::FromSeconds(20))
  $serviceInfo = Get-CimInstance Win32_Service -Filter "Name='$svc'"
  if ($serviceInfo.State -ne 'Running' -or $serviceInfo.StartName -ne ('NT SERVICE\' + $svc)) {
    throw "v2 roots.policy startup failed identity/state validation: $($serviceInfo.StartName) / $($serviceInfo.State)"
  }
  Write-Output 'PASS service startup admits roots only after v2 policy, NTFS, volume/file identity and protected DACL validation'

  Stop-Service -Name $svc
  (Get-Service -Name $svc).WaitForStatus('Stopped', [TimeSpan]::FromSeconds(20))

  $clientPolicyPath = 'C:\ProgramData\RayaFsBrokerV2IntegratedConfig-20261128\client.policy'
  if (!(Test-Path -LiteralPath $clientPolicyPath)) { throw 'client.policy fixture was not created.' }
  $originalClientPolicy = [IO.File]::ReadAllText($clientPolicyPath, [Text.Encoding]::ASCII)
  $malformedClientPolicy = [string]::Concat('v2', [char]10, 'S-1-5-18', [char]10, 'trailing-data', [char]10)
  [IO.File]::WriteAllText($clientPolicyPath, $malformedClientPolicy, [Text.Encoding]::ASCII)
  $clientStartError = $null
  try { Start-Service -Name $svc -ErrorAction Stop } catch { $clientStartError = $_ }
  $clientDeadline = (Get-Date).AddSeconds(15)
  do {
    Start-Sleep -Milliseconds 200
    $clientState = (Get-Service -Name $svc).Status
  } while ($clientState -eq 'StartPending' -and (Get-Date) -lt $clientDeadline)
  $clientFailedInfo = Get-CimInstance Win32_Service -Filter "Name='$svc'"
  if ($clientState -eq 'Running' -or $clientState -ne 'Stopped' -or
      ($clientFailedInfo.ExitCode -eq 0 -and $clientFailedInfo.ServiceSpecificExitCode -eq 0)) {
    throw "Broker did not fail closed on malformed client.policy: state=$clientState win32Exit=$($clientFailedInfo.ExitCode) serviceExit=$($clientFailedInfo.ServiceSpecificExitCode)"
  }
  Write-Output "PASS service startup fails closed on malformed client.policy (win32Exit=$($clientFailedInfo.ExitCode), serviceExit=$($clientFailedInfo.ServiceSpecificExitCode))"
  [IO.File]::WriteAllText($clientPolicyPath, $originalClientPolicy, [Text.Encoding]::ASCII)
  Start-Service -Name $svc
  (Get-Service -Name $svc).WaitForStatus('Running', [TimeSpan]::FromSeconds(20))
  Stop-Service -Name $svc
  (Get-Service -Name $svc).WaitForStatus('Stopped', [TimeSpan]::FromSeconds(20))
  Write-Output 'PASS restored client.policy starts the Broker successfully after malformed-policy rejection'
  $tamperedFields = $firstFields.Clone()
  $last = $tamperedFields[3].Substring(31, 1)
  $tamperedFields[3] = $tamperedFields[3].Substring(0, 31) + $(if ($last -eq '0') { '1' } else { '0' })
  $policyLines[2] = [string]::Join('|', $tamperedFields)
  $tamperedPolicy = [string]::Join([string][char]10, $policyLines)
  [IO.File]::WriteAllText($policyPath, $tamperedPolicy, (New-Object Text.UTF8Encoding($false)))

  $startError = $null
  try { Start-Service -Name $svc -ErrorAction Stop } catch { $startError = $_ }
  $deadline = (Get-Date).AddSeconds(15)
  do {
    Start-Sleep -Milliseconds 200
    $state = (Get-Service -Name $svc).Status
  } while ($state -eq 'StartPending' -and (Get-Date) -lt $deadline)
  $failedInfo = Get-CimInstance Win32_Service -Filter "Name='$svc'"
  if ($state -eq 'Running' -or $state -ne 'Stopped' -or
      ($failedInfo.ExitCode -eq 0 -and $failedInfo.ServiceSpecificExitCode -eq 0)) {
    throw "Broker did not fail closed on a root File ID mismatch: state=$state win32Exit=$($failedInfo.ExitCode) serviceExit=$($failedInfo.ServiceSpecificExitCode)"
  }
  Write-Output "PASS service startup fails closed on a root File ID mismatch (win32Exit=$($failedInfo.ExitCode), serviceExit=$($failedInfo.ServiceSpecificExitCode))"

  [IO.File]::WriteAllText($policyPath, $originalPolicy, (New-Object Text.UTF8Encoding($false)))
  Start-Service -Name $svc
  (Get-Service -Name $svc).WaitForStatus('Running', [TimeSpan]::FromSeconds(20))
  Write-Output 'PASS restored v2 policy starts the Broker successfully after the negative startup test'
  if ($RunSameSidSessionIsolation) {
    $clientBuild = Join-Path $work '..\..\packages\raya-local-mcp\native\broker-client\build.cmd'
    & $clientBuild
    if ($LASTEXITCODE -ne 0) { throw "Broker native client build failed: $LASTEXITCODE" }
    $node = (Get-Command node.exe -ErrorAction Stop).Source
    $sessionRunner = Join-Path $work 'node-broker-two-windows-session-acceptance.mjs'
    & $node $sessionRunner --mode A
    if ($LASTEXITCODE -ne 0) { throw "same-SID two-Windows-session isolation acceptance failed: $LASTEXITCODE" }
  }
  Stop-Service -Name $svc
  (Get-Service -Name $svc).WaitForStatus('Stopped', [TimeSpan]::FromSeconds(20))
  Write-Output 'ROOTS_POLICY_V2_ELEVATED_ACCEPTANCE_PASS'
}
finally {
  try {
if (Get-Service -Name $svc -ErrorAction SilentlyContinue) {
      & (Join-Path $work 'cleanup.ps1')
      if ($LASTEXITCODE -ne 0) { throw "cleanup failed: $LASTEXITCODE" }
    } elseif ($fixturePaths | Where-Object { Test-Path -LiteralPath $_ }) {
      & (Join-Path $work 'cleanup.ps1')
      if ($LASTEXITCODE -ne 0) { throw "fixture cleanup failed: $LASTEXITCODE" }
    }
  } finally {
    Pop-Location
  }
}
