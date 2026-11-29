$ErrorActionPreference = 'Stop'
$principal = New-Object Security.Principal.WindowsPrincipal([Security.Principal.WindowsIdentity]::GetCurrent())
if (!$principal.IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)) {
  throw 'Run this disposable protocol acceptance script from an elevated PowerShell session.'
}
$work = Split-Path -Parent $MyInvocation.MyCommand.Path
Push-Location $work
try {
  & .\run-snapshot-protocol-codec-tests.cmd
  if ($LASTEXITCODE -ne 0) { throw "Snapshot protocol codec acceptance failed: $LASTEXITCODE" }
  & .\build.cmd
  if ($LASTEXITCODE -ne 0) { throw "Broker framed build failed: $LASTEXITCODE" }
  & .\mutation-ops-test.exe
  if ($LASTEXITCODE -ne 0) { throw "Native mutation primitive acceptance failed: $LASTEXITCODE" }
  $svc = 'RayaFsBrokerV2Integrated20261128'
  $exe = Join-Path $work 'broker-v2.exe'
  $config = Join-Path $work 'configure-virtual-service-account.exe'
  if (Get-Service -Name $svc -ErrorAction SilentlyContinue) { throw 'Disposable Broker service already exists; refusing to overwrite.' }
  foreach ($path in @('C:\ProgramData\RayaFsBrokerV2IntegratedRoot-20261128','C:\ProgramData\RayaFsBrokerV2IntegratedRoot2-20261128','C:\ProgramData\RayaFsBrokerV2IntegratedRoot-20261128-original','C:\ProgramData\RayaFsBrokerV2IntegratedConfig-20261128','C:\ProgramData\RayaFsBrokerV2IntegratedBin-20261128')) {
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
  $fixtureRoot = 'C:\ProgramData\RayaFsBrokerV2IntegratedRoot-20261128'
  $fixtureRoot2 = 'C:\ProgramData\RayaFsBrokerV2IntegratedRoot2-20261128'
  New-Item -ItemType Directory -Path (Join-Path $fixtureRoot 'dir-test') | Out-Null
  $deniedDirectory = Join-Path $fixtureRoot 'dir-test\denied'
  New-Item -ItemType Directory -Path $deniedDirectory | Out-Null
  $serviceIdentity = 'NT SERVICE\' + $svc
  $deniedAcl = Get-Acl -LiteralPath $deniedDirectory
  $denyRule = New-Object System.Security.AccessControl.FileSystemAccessRule -ArgumentList @(
    $serviceIdentity,
    [System.Security.AccessControl.FileSystemRights]::FullControl,
    [System.Security.AccessControl.AccessControlType]::Deny
  )
  $deniedAcl.AddAccessRule($denyRule)
  Set-Acl -LiteralPath $deniedDirectory -AclObject $deniedAcl
  $reparseTarget = Join-Path $fixtureRoot2 'search-reparse-target'
  New-Item -ItemType Directory -Path $reparseTarget | Out-Null
  [IO.File]::WriteAllText((Join-Path $reparseTarget 'marker.txt'), 'junction-only-hit', (New-Object Text.UTF8Encoding($false)))
  & cmd.exe /c mklink /J (Join-Path $fixtureRoot 'dir-test\reparse-link') $reparseTarget
  if ($LASTEXITCODE -ne 0) { throw "Could not create disposable directory junction: $LASTEXITCODE" }
  Start-Service -Name $svc
  (Get-Service -Name $svc).WaitForStatus('Running', [TimeSpan]::FromSeconds(20))
  $info = Get-CimInstance Win32_Service -Filter "Name='$svc'"
  if ($info.StartName -ne ('NT SERVICE\' + $svc) -or $info.State -ne 'Running') { throw "service identity/state mismatch: $($info.StartName) / $($info.State)" }
  $security = Join-Path $work 'broker-v2-security-negative.exe'
  & $security
  if ($LASTEXITCODE -ne 0) { throw "restricted-token root/image write and hard-link denial acceptance failed: $LASTEXITCODE" }
  $configDir = 'C:\ProgramData\RayaFsBrokerV2IntegratedConfig-20261128'
  $privateDirs = @(Get-ChildItem -LiteralPath $configDir -Directory -Filter 'read-snapshots-*' -Force)
  if ($privateDirs.Count -ne 1) { throw "Expected one active private snapshot directory; found $($privateDirs.Count)." }
  $privateAcl = Get-Acl -LiteralPath $privateDirs[0].FullName
  $expectedOwner = 'NT SERVICE\' + $svc
  $expectedIdentities = @('NT AUTHORITY\SYSTEM', $expectedOwner) | Sort-Object
  $actualIdentities = @($privateAcl.Access | ForEach-Object { $_.IdentityReference.Value } | Sort-Object)
  if ($privateAcl.Owner -ne $expectedOwner -or !$privateAcl.AreAccessRulesProtected -or
      $privateAcl.Access.Count -ne 2 -or ($actualIdentities -join '|') -ne ($expectedIdentities -join '|') -or
      @($privateAcl.Access | Where-Object {
        $_.AccessControlType -ne [System.Security.AccessControl.AccessControlType]::Allow -or
        $_.FileSystemRights -ne [System.Security.AccessControl.FileSystemRights]::FullControl
      }).Count -ne 0) {
    throw "Virtual-service-account snapshot directory owner/DACL mismatch: owner=$($privateAcl.Owner); protected=$($privateAcl.AreAccessRulesProtected); ACEs=$($privateAcl.Access.Count)."
  }
  Write-Output 'PASS actual virtual-service-account snapshot directory owner and protected DACL'
  & $exe --client-test
  if ($LASTEXITCODE -ne 0) { throw "binary framed protocol acceptance failed: $LASTEXITCODE" }
  $repoRoot = (Resolve-Path (Join-Path $work '..\..')).Path
  $nativeClientBuild = Join-Path $repoRoot 'packages\raya-local-mcp\native\broker-client\build.cmd'
  & $nativeClientBuild
  if ($LASTEXITCODE -ne 0) { throw "Node Broker client native build failed: $LASTEXITCODE" }
  $cancellationAcceptance = Join-Path $work 'node-broker-client-cancellation-acceptance.mjs'
  & node $cancellationAcceptance
  if ($LASTEXITCODE -ne 0) { throw "Node-to-Broker MCP cancellation acceptance failed: $LASTEXITCODE" }
  $httpDisconnectAcceptance = Join-Path $work 'node-http-broker-disconnect-acceptance.mjs'
  & node $httpDisconnectAcceptance
  if ($LASTEXITCODE -ne 0) { throw "Node-to-Broker HTTP disconnect acceptance failed: $LASTEXITCODE" }
  $nodeAcceptance = Join-Path $work 'node-broker-client-acceptance.mjs'
  & node $nodeAcceptance
  if ($LASTEXITCODE -ne 0) { throw "Node-to-Broker client acceptance failed: $LASTEXITCODE" }
  $httpAcceptance = Join-Path $work 'node-http-broker-snapshot-acceptance.mjs'
  & node $httpAcceptance
  if ($LASTEXITCODE -ne 0) { throw "HTTP Node-to-Broker snapshot acceptance failed: $LASTEXITCODE" }
  & $exe --client-snapshot-hold-test
  if ($LASTEXITCODE -ne 0) { throw "Failed to leave an authenticated snapshot active for forced-termination acceptance: $LASTEXITCODE" }
  $runningService = Get-CimInstance Win32_Service -Filter "Name='$svc'"
  $brokerPid = [int]$runningService.ProcessId
  if ($brokerPid -le 0) { throw 'Could not resolve the live Broker service process for forced-termination acceptance.' }
  Stop-Process -Id $brokerPid -Force
  $processDeadline = (Get-Date).AddSeconds(10)
  while ((Get-Process -Id $brokerPid -ErrorAction SilentlyContinue) -and (Get-Date) -lt $processDeadline) {
    Start-Sleep -Milliseconds 100
  }
  if (Get-Process -Id $brokerPid -ErrorAction SilentlyContinue) { throw 'Forced Broker process termination was not confirmed.' }
  Start-Sleep -Milliseconds 500
  $orphanedSnapshotDirs = @(Get-ChildItem -LiteralPath $configDir -Directory -Filter 'read-snapshots-*' -Force)
  if ($orphanedSnapshotDirs.Count -ne 1) { throw "Forced termination should leave exactly one private directory for startup recovery; found $($orphanedSnapshotDirs.Count)." }
  $orphanedSnapshotPaths = @($orphanedSnapshotDirs | ForEach-Object { $_.FullName })
  Write-Output 'PASS forced Broker process termination leaves its private snapshot directory for startup recovery'
  Start-Service -Name $svc
  $restartDeadline = (Get-Date).AddSeconds(15)
  do {
    Start-Sleep -Milliseconds 200
    $serviceState = (Get-Service -Name $svc).Status
  } while ($serviceState -ne 'Running' -and (Get-Date) -lt $restartDeadline)
  if ($serviceState -ne 'Running') { throw "Broker did not restart to reap orphaned snapshots; state=$serviceState." }
  $remainingAfterRecovery = @(Get-ChildItem -LiteralPath $configDir -Directory -Filter 'read-snapshots-*' -Force)
  foreach ($oldPath in $orphanedSnapshotPaths) {
    if (Test-Path -LiteralPath $oldPath) { throw "Broker startup did not remove orphaned snapshot directory: $oldPath" }
  }
  if ($remainingAfterRecovery.Count -ne 1) { throw "Broker restart should create exactly one fresh private snapshot directory; found $($remainingAfterRecovery.Count)." }
  Write-Output 'PASS Broker startup reaps the orphaned private snapshot directory before creating a fresh one'
  Stop-Service -Name $svc
  $stopDeadline = (Get-Date).AddSeconds(15)
  do {
    Start-Sleep -Milliseconds 200
    $serviceState = (Get-Service -Name $svc).Status
  } while ($serviceState -ne 'Stopped' -and (Get-Date) -lt $stopDeadline)
  if ($serviceState -ne 'Stopped') { throw "Broker graceful shutdown did not complete; state=$serviceState." }
  $remainingAfterShutdown = @(Get-ChildItem -LiteralPath $configDir -Directory -Filter 'read-snapshots-*' -Force)
  if ($remainingAfterShutdown.Count -ne 0) { throw "Graceful Broker shutdown left $($remainingAfterShutdown.Count) private snapshot directories behind." }
  Write-Output 'PASS graceful Broker shutdown deletes its active private snapshot directory'
  Write-Output 'BROKER_V2_BINARY_FRAMED_PROTOCOL_ACCEPTANCE_PASS'
}
catch {
  $failure = $_
  try {
    $svcState = Get-CimInstance Win32_Service -Filter "Name='RayaFsBrokerV2Integrated20261128'" -ErrorAction SilentlyContinue
    if ($svcState) { Write-Output ("BROKER_FAILURE_SERVICE state={0} win32Exit={1} serviceExit={2} pid={3}" -f $svcState.State, $svcState.ExitCode, $svcState.ServiceSpecificExitCode, $svcState.ProcessId) } else { Write-Output 'BROKER_FAILURE_SERVICE absent' }
    & sc.exe queryex RayaFsBrokerV2Integrated20261128 2>&1 | ForEach-Object { Write-Output ("BROKER_FAILURE_SC " + $_) }
  } catch { Write-Output ("BROKER_FAILURE_DIAGNOSTIC_ERROR " + $_) }
  try { & (Join-Path $work 'cleanup.ps1') } catch { Write-Output "CLEANUP_FAILURE: $_" }
  throw $failure
}
finally {
  if (Get-Service -Name 'RayaFsBrokerV2Integrated20261128' -ErrorAction SilentlyContinue) {
    & (Join-Path $work 'cleanup.ps1')
    if ($LASTEXITCODE -ne 0) { throw "cleanup failed: $LASTEXITCODE" }
  }
  Pop-Location
}
