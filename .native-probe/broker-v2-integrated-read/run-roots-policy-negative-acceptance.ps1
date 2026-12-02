$ErrorActionPreference = 'Stop'
$principal = New-Object Security.Principal.WindowsPrincipal([Security.Principal.WindowsIdentity]::GetCurrent())
if (!$principal.IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)) {
  throw 'Run this disposable roots.policy negative acceptance script from an elevated PowerShell session.'
}
$work = Split-Path -Parent $MyInvocation.MyCommand.Path
Push-Location $work
$svc = 'RayaFsBrokerV2Integrated20261128'
$exe = Join-Path $work 'broker-v2.exe'
$config = Join-Path $work 'configure-virtual-service-account.exe'
$policyPath = 'C:\ProgramData\RayaFsBrokerV2IntegratedConfig-20261128\roots.policy'
$root1 = 'RayaFsBrokerV2IntegratedRoot-20261128'
$root2 = 'RayaFsBrokerV2IntegratedRoot2-20261128'
$nl = [string][char]10
try {
  & .\build.cmd
  if ($LASTEXITCODE -ne 0) { throw "Broker framed build failed: $LASTEXITCODE" }
  if (Get-Service -Name $svc -ErrorAction SilentlyContinue) { throw 'Disposable Broker service already exists; refusing to overwrite.' }
  foreach ($path in @(
    'C:\ProgramData\RayaFsBrokerV2IntegratedRoot-20261128',
    'C:\ProgramData\RayaFsBrokerV2IntegratedRoot2-20261128',
    'C:\ProgramData\RayaFsBrokerV2IntegratedRoot-20261128-original',
    'C:\ProgramData\RayaFsBrokerV2IntegratedConfig-20261128',
    'C:\ProgramData\RayaFsBrokerV2IntegratedBin-20261128'
  )) {
    if (Test-Path -LiteralPath $path) { throw "Disposable fixture already exists; refusing to overwrite: $path" }
  }
  & sc.exe create $svc binPath= ('"' + $exe + '" --service') start= demand
  if ($LASTEXITCODE -ne 0) { throw "sc create failed: $LASTEXITCODE" }
  & $config
  if ($LASTEXITCODE -ne 0) { throw "virtual service-account configuration failed: $LASTEXITCODE" }
  & sc.exe sidtype $svc unrestricted
  if ($LASTEXITCODE -ne 0) { throw "sc sidtype failed: $LASTEXITCODE" }
  & $exe --prepare
  if ($LASTEXITCODE -ne 0) { throw "fixture preparation failed: $LASTEXITCODE" }
  & $exe --install-image
  if ($LASTEXITCODE -ne 0) { throw "protected image installation failed: $LASTEXITCODE" }
  & sc.exe config $svc binPath= ('"' + (Join-Path 'C:\ProgramData\RayaFsBrokerV2IntegratedBin-20261128' 'broker-v2.exe') + '" --service')
  if ($LASTEXITCODE -ne 0) { throw "service image path update failed: $LASTEXITCODE" }

  $expectedSddl = (Get-Acl -LiteralPath $policyPath).Sddl
  # Preserve the exact valid v2 policy emitted by --prepare. Negative cases
  # retain its header/generation and alter only the field under test.
  $validPolicy = [System.IO.File]::ReadAllText($policyPath, [System.Text.Encoding]::ASCII)
  $validPolicyLines = [System.IO.File]::ReadAllLines($policyPath, [System.Text.Encoding]::ASCII)
  if ($validPolicyLines.Count -ne 4 -or $validPolicyLines[0] -ne 'v2' -or
      !$validPolicyLines[1].StartsWith('generation|') -or
      $validPolicyLines[2].Split('|').Count -ne 4 -or
      $validPolicyLines[3].Split('|').Count -ne 4) {
    throw 'The prepared roots.policy fixture does not match the expected two-root v2 format.'
  }
  $policyHeader = $validPolicyLines[0]
  $policyGeneration = $validPolicyLines[1]
  $validRecords = @($validPolicyLines | Select-Object -Skip 2)
  function New-PolicyText([string[]]$records) {
    return ((@($policyHeader, $policyGeneration) + @($records)) -join $nl) + $nl
  }
  function Set-PolicyRecordField([string]$record, [int]$fieldIndex, [string]$value) {
    $fields = $record.Split('|')
    if ($fields.Count -ne 4) { throw 'Unexpected roots.policy v2 record shape.' }
    $fields[$fieldIndex] = $value
    return ($fields -join '|')
  }
  function Assert-PolicyRejected([string]$name, [string]$contents) {
    [System.IO.File]::WriteAllText($policyPath, $contents, [System.Text.Encoding]::ASCII)
    $actualSddl = (Get-Acl -LiteralPath $policyPath).Sddl
    if ($actualSddl -ne $expectedSddl) { throw "roots.policy security descriptor changed while testing: $name" }
    $startOutput = @(& sc.exe start $svc 2>&1)
    $startExit = $LASTEXITCODE
    if ($startExit -notin @(0, 1053, 1067)) {
      throw "Could not exercise service startup for roots.policy case: $name (sc exit=$startExit; $($startOutput -join ' '))"
    }
    $deadline = (Get-Date).AddSeconds(15)
    do {
      Start-Sleep -Milliseconds 250
      $state = (Get-Service -Name $svc).Status
      if ($state -eq 'Running') {
        Stop-Service -Name $svc -Force
        (Get-Service -Name $svc).WaitForStatus('Stopped', [TimeSpan]::FromSeconds(10))
        throw "Broker accepted invalid roots.policy case: $name"
      }
      if ($state -eq 'Stopped') { break }
    } while ((Get-Date) -lt $deadline)
    if ($state -ne 'Stopped') { throw "Service did not fail closed for roots.policy case: $name (state=$state)" }
    $serviceInfo = Get-CimInstance Win32_Service -Filter "Name='$svc'"
    if (!$serviceInfo -or $serviceInfo.ExitCode -eq 0) {
      throw "Service did not report a startup failure for roots.policy case: $name (sc exit=$startExit)"
    }
    Write-Output "PASS roots.policy rejected: $name (service exit=$($serviceInfo.ExitCode))"
  }

  $duplicateFields = $validRecords[1].Split('|')
  $duplicateFields[0] = $validRecords[0].Split('|')[0]
  Assert-PolicyRejected 'duplicate root IDs' (New-PolicyText @($validRecords[0], ($duplicateFields -join '|')))
  Assert-PolicyRejected 'missing separator' (New-PolicyText @('fixture-only'))
  Assert-PolicyRejected 'multiple separators' (New-PolicyText @($validRecords[0] + '|extra'))
  Assert-PolicyRejected 'invalid root ID character' (New-PolicyText @((Set-PolicyRecordField $validRecords[0] 0 'bad id')))
  Assert-PolicyRejected 'path traversal in root leaf' (New-PolicyText @((Set-PolicyRecordField $validRecords[0] 1 '..\Windows')))
  Assert-PolicyRejected 'blank record' (New-PolicyText @($validRecords[0], '', $validRecords[1]))
  Assert-PolicyRejected 'nonexistent root directory' (New-PolicyText @((Set-PolicyRecordField $validRecords[0] 1 'RayaFsBrokerV2IntegratedRootMissing-20261128')))
  $tooMany = @()
  $baseFields = $validRecords[0].Split('|')
  for ($i = 1; $i -le 9; $i++) {
    $fields = $baseFields.Clone()
    $fields[0] = "r$i"
    $fields[1] = "synthetic-root-$i"
    $fields[3] = $baseFields[3].Substring(0, 30) + $i.ToString('x2')
    $tooMany += ($fields -join '|')
  }
  Assert-PolicyRejected 'root count above registry maximum' (New-PolicyText $tooMany)
  Assert-PolicyRejected 'empty policy' ''

  # Restore the exact known-good v2 policy and prove that the same service can start.
  [System.IO.File]::WriteAllText($policyPath, $validPolicy, [System.Text.Encoding]::ASCII)
  if ((Get-Acl -LiteralPath $policyPath).Sddl -ne $expectedSddl) { throw 'roots.policy security descriptor changed after restoring valid policy.' }
  try {
    Start-Service -Name $svc -ErrorAction Stop
    (Get-Service -Name $svc).WaitForStatus('Running', [TimeSpan]::FromSeconds(20))
  } catch {
    $serviceInfo = Get-CimInstance Win32_Service -Filter "Name='$svc'"
    $scOutput = @(& sc.exe queryex $svc 2>&1) -join ' '
    $serviceEvents = @(Get-WinEvent -FilterHashtable @{
      LogName = 'System'
      ProviderName = 'Service Control Manager'
      StartTime = (Get-Date).AddMinutes(-5)
    } -ErrorAction SilentlyContinue | Where-Object { $_.Message -like "*$svc*" } |
      Select-Object -First 5 -ExpandProperty Message) -join ' || '
    throw "Valid roots.policy did not restore service startup: win32Exit=$($serviceInfo.ExitCode); serviceExit=$($serviceInfo.ServiceSpecificExitCode); sc=$scOutput; events=$serviceEvents; error=$($_.Exception.Message)"
  }
  & $exe --client-test
  if ($LASTEXITCODE -ne 0) { throw "two-root framed protocol acceptance failed after negative cases: $LASTEXITCODE" }
  Write-Output 'BROKER_V2_ROOTS_POLICY_NEGATIVE_ACCEPTANCE_PASS'
}
catch {
  $failure = $_
  try { & (Join-Path $work 'cleanup.ps1') } catch { Write-Output "CLEANUP_FAILURE: $_" }
  throw $failure
}
finally {
  if (Get-Service -Name $svc -ErrorAction SilentlyContinue) {
    & (Join-Path $work 'cleanup.ps1')
    if ($LASTEXITCODE -ne 0) { throw "cleanup failed: $LASTEXITCODE" }
  }
  Pop-Location
}