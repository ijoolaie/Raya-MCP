$ErrorActionPreference = 'Stop'
function Invoke-BrokerServiceStopAcceptance {
  param(
    [Parameter(Mandatory=$true)][ValidateSet('file_write','file_write_chunk','search_filename','search_content','workspace_list','create_directory','move_file','snapshot','read_tail','get_file_info','list_directory','read_multiple_files','create_snapshot')][string]$Mode,
    [Parameter(Mandatory=$true)][string]$ServiceName,
    [Parameter(Mandatory=$true)][string]$Executable,
    [Parameter(Mandatory=$true)][string]$NodeScript,
    [Parameter(Mandatory=$true)][string]$ConfigDirectory
  )
  if ($Mode -in @('file_write','file_write_chunk','create_directory','move_file')) {
    $watcherArgument='--mutation-response-event-watcher'; $readyToken='MUTATION_TEST_EVENTS_READY'; $responseReadyToken='MUTATION_RESPONSE_READY'; $responseDoneToken='MUTATION_RESPONSE_DONE'
  } elseif ($Mode -eq 'snapshot') {
    $watcherArgument='--snapshot-response-event-watcher'; $readyToken='SNAPSHOT_TEST_EVENTS_READY'; $responseReadyToken='SNAPSHOT_RESPONSE_READY'; $responseDoneToken='SNAPSHOT_RESPONSE_DONE'
  } else {
    $watcherArgument='--request-context-stop-event-watcher'; $readyToken='REQUEST_CONTEXT_TEST_EVENTS_READY'; $responseReadyToken='REQUEST_CONTEXT_STOP_READY'; $responseDoneToken='REQUEST_CONTEXT_STOP_DONE'
  }
  $suffix = [guid]::NewGuid().ToString('N')
  $watcherOut = Join-Path $env:TEMP ("raya-stop-watcher-$suffix.out")
  $watcherErr = Join-Path $env:TEMP ("raya-stop-watcher-$suffix.err")
  $nodeOut = Join-Path $env:TEMP ("raya-stop-node-$suffix.out")
  $nodeErr = Join-Path $env:TEMP ("raya-stop-node-$suffix.err")
  $watcher = $null
  $node = $null
  try {
    $watcher = Start-Process -FilePath $Executable -ArgumentList @($watcherArgument) -PassThru -WindowStyle Hidden -RedirectStandardOutput $watcherOut -RedirectStandardError $watcherErr
    $deadline = (Get-Date).AddSeconds(10)
    while ((Get-Date) -lt $deadline) {
      $watcherText = Get-Content -LiteralPath $watcherOut -Raw -ErrorAction SilentlyContinue
      if ($watcherText -and $watcherText.Contains($readyToken)) { break }
      if ($watcher.HasExited) { throw "Broker $Mode stop-event watcher exited early: $(Get-Content -LiteralPath $watcherErr -Raw -ErrorAction SilentlyContinue)" }
      Start-Sleep -Milliseconds 50
    }
    if (!$watcherText -or !$watcherText.Contains($readyToken)) { throw "Broker $Mode stop-event watcher did not become ready." }

    $node = Start-Process -FilePath 'node.exe' -ArgumentList @($NodeScript, $Mode) -PassThru -WindowStyle Hidden -RedirectStandardOutput $nodeOut -RedirectStandardError $nodeErr
    $deadline = (Get-Date).AddSeconds(15)
    while ((Get-Date) -lt $deadline) {
      $watcherText = Get-Content -LiteralPath $watcherOut -Raw -ErrorAction SilentlyContinue
      if ($watcherText -and $watcherText.Contains($responseReadyToken)) { break }
      if ($node.HasExited) { throw "Broker $Mode request exited before reaching its in-flight response barrier: $(Get-Content -LiteralPath $nodeErr -Raw -ErrorAction SilentlyContinue)" }
      if ($watcher.HasExited) { throw "Broker $Mode watcher exited before response barrier: $(Get-Content -LiteralPath $watcherErr -Raw -ErrorAction SilentlyContinue)" }
      Start-Sleep -Milliseconds 50
    }
    if (!$watcherText -or !$watcherText.Contains($responseReadyToken)) { throw "Broker $Mode request did not reach its in-flight response barrier." }

    Stop-Service -Name $ServiceName -Force
    (Get-Service -Name $ServiceName).WaitForStatus('Stopped', [TimeSpan]::FromSeconds(15))
    $deadline = (Get-Date).AddSeconds(10)
    while ((Get-Date) -lt $deadline) {
      $watcherText = Get-Content -LiteralPath $watcherOut -Raw -ErrorAction SilentlyContinue
      if ($watcherText -and $watcherText.Contains($responseDoneToken)) { break }
      if ($watcher.HasExited) { throw "Broker $Mode watcher exited before cleanup completion: $(Get-Content -LiteralPath $watcherErr -Raw -ErrorAction SilentlyContinue)" }
      Start-Sleep -Milliseconds 50
    }
    if (!$watcherText -or !$watcherText.Contains($responseDoneToken)) { throw "Broker $Mode in-flight request did not complete its cancellation path." }
    $watcher.WaitForExit(5000) | Out-Null
    if (!$watcher.HasExited) { throw "Broker $Mode event watcher did not exit after observing cleanup completion." }
    if ($Mode -in @('search_filename','search_content','workspace_list','read_tail','get_file_info','list_directory','read_multiple_files','create_snapshot')) { Write-Output $watcherText.Trim() }
    $node.WaitForExit(10000) | Out-Null
    if (!$node.HasExited) { throw "Broker $Mode client did not settle after SCM stop." }

    $serviceInfo = Get-CimInstance Win32_Service -Filter "Name='$ServiceName'"
    if ($serviceInfo.State -ne 'Stopped' -or [int]$serviceInfo.ProcessId -ne 0 -or [int]$serviceInfo.ExitCode -ne 0 -or [int]$serviceInfo.ServiceSpecificExitCode -ne 0) { throw "Broker $Mode service shutdown did not close all owned resources cleanly: state=$($serviceInfo.State), pid=$($serviceInfo.ProcessId), win32Exit=$($serviceInfo.ExitCode), serviceExit=$($serviceInfo.ServiceSpecificExitCode)." }
    $remaining = @(Get-ChildItem -LiteralPath $ConfigDirectory -Directory -Filter 'read-snapshots-*' -Force)
    if ($remaining.Count -ne 0) { throw "Broker $Mode shutdown left $($remaining.Count) private snapshot directories." }

    Start-Service -Name $ServiceName
    (Get-Service -Name $ServiceName).WaitForStatus('Running', [TimeSpan]::FromSeconds(15))
    $fresh = @(Get-ChildItem -LiteralPath $ConfigDirectory -Directory -Filter 'read-snapshots-*' -Force)
    if ($fresh.Count -ne 1) { throw "Broker $Mode restart should create exactly one fresh private snapshot directory; found $($fresh.Count)." }
        $nodeText = Get-Content -LiteralPath $nodeOut -Raw -ErrorAction SilentlyContinue
    if ([string]::IsNullOrWhiteSpace($nodeText)) {
      $nodeErrorText = Get-Content -LiteralPath $nodeErr -Raw -ErrorAction SilentlyContinue
      throw "Broker $Mode client exited without stdout; exitCode=$($node.ExitCode); stderr=$nodeErrorText"
    }
    if (!$nodeText.Contains('BROKER_SERVICE_STOP_' + $Mode.ToUpperInvariant() + '_ACCEPTANCE_PASS')) {
      $nodeErrorText = Get-Content -LiteralPath $nodeErr -Raw -ErrorAction SilentlyContinue
      throw "Broker $Mode client did not emit its acceptance marker; exitCode=$($node.ExitCode); stdout=$nodeText; stderr=$nodeErrorText"
    }
    Write-Output $nodeText.Trim()
    Write-Output ("PASS Broker SCM stop cancels in-flight $Mode request, settles client, releases private snapshot directory, and restarts cleanly")
  }
  finally {
    if ($node -and !$node.HasExited) { Stop-Process -Id $node.Id -Force -ErrorAction SilentlyContinue }
    if ($watcher -and !$watcher.HasExited) { Stop-Process -Id $watcher.Id -Force -ErrorAction SilentlyContinue }
    foreach ($path in @($watcherOut,$watcherErr,$nodeOut,$nodeErr)) { Remove-Item -LiteralPath $path -Force -ErrorAction SilentlyContinue }
  }
}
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
  & .\broker-v2.exe --client-policy-parser-test
  if ($LASTEXITCODE -ne 0) { throw "client.policy parser tests failed: $LASTEXITCODE" }
  & .\broker-v2.exe --peer-auth-test
  if ($LASTEXITCODE -ne 0) { throw "peer authentication and token-query failure tests failed: $LASTEXITCODE" }
  & .\broker-v2.exe --io-cancel-test
  if ($LASTEXITCODE -ne 0) { throw "Broker overlapped timeout/stop cancellation acceptance failed: $LASTEXITCODE" }
  & .\broker-v2.exe --request-context-deferred-cleanup-test
  if ($LASTEXITCODE -ne 0) { throw "Broker request-context deferred cleanup acceptance failed: $LASTEXITCODE" }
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
  $snapshotDisconnectDir = Join-Path $fixtureRoot 'disconnect-snapshot'
  New-Item -ItemType Directory -Path $snapshotDisconnectDir | Out-Null
  [IO.File]::WriteAllText((Join-Path $snapshotDisconnectDir 'payload.txt'), 'snapshot-response-disconnect-fixture', (New-Object Text.UTF8Encoding($false)))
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
  [IO.File]::WriteAllText((Join-Path $configDir 'mutation-diagnostic.txt'), '')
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
  & $exe --client-snapshot-drop-create-response-test
  if ($LASTEXITCODE -ne 0) { throw "snapshot CREATE response-disconnect cleanup acceptance failed: $LASTEXITCODE" }
  $repoRoot = (Resolve-Path (Join-Path $work '..\..')).Path
  $nativeClientBuild = Join-Path $repoRoot 'packages\raya-local-mcp\native\broker-client\build.cmd'
  & $nativeClientBuild
  if ($LASTEXITCODE -ne 0) { throw "Node Broker client native build failed: $LASTEXITCODE" }
  $realMutationDisconnectAcceptance = Join-Path $work 'node-broker-real-service-mutation-disconnect-acceptance.mjs'
  & node $realMutationDisconnectAcceptance
  if ($LASTEXITCODE -ne 0) { throw "Real Broker service mutation disconnect acceptance failed: $LASTEXITCODE" }
  $cancellationAcceptance = Join-Path $work 'node-broker-client-cancellation-acceptance.mjs'
  & node $cancellationAcceptance
  if ($LASTEXITCODE -ne 0) { throw "Node-to-Broker MCP cancellation acceptance failed: $LASTEXITCODE" }
  $mutationCancellationAcceptance = Join-Path $work 'node-broker-mutation-cancellation-acceptance.mjs'
  & node $mutationCancellationAcceptance
  if ($LASTEXITCODE -ne 0) { throw "Node-to-Broker mutation cancellation acceptance failed: $LASTEXITCODE" }
  $httpDisconnectAcceptance = Join-Path $work 'node-http-broker-disconnect-acceptance.mjs'
  & node $httpDisconnectAcceptance
  if ($LASTEXITCODE -ne 0) { throw "Node-to-Broker HTTP disconnect acceptance failed: $LASTEXITCODE" }
  $nodeAcceptance = Join-Path $work 'node-broker-client-acceptance.mjs'
  & node $nodeAcceptance
  if ($LASTEXITCODE -ne 0) { throw "Node-to-Broker client acceptance failed: $LASTEXITCODE" }
  $httpAcceptance = Join-Path $work 'node-http-broker-snapshot-acceptance.mjs'
  & node $httpAcceptance
  if ($LASTEXITCODE -ne 0) { throw "HTTP Node-to-Broker snapshot acceptance failed: $LASTEXITCODE" }
  $serviceStopAcceptance = Join-Path $work 'node-broker-service-stop-acceptance.mjs'
  Invoke-BrokerServiceStopAcceptance -Mode file_write -ServiceName $svc -Executable $exe -NodeScript $serviceStopAcceptance -ConfigDirectory $configDir
  Invoke-BrokerServiceStopAcceptance -Mode file_write_chunk -ServiceName $svc -Executable $exe -NodeScript $serviceStopAcceptance -ConfigDirectory $configDir
  Invoke-BrokerServiceStopAcceptance -Mode search_filename -ServiceName $svc -Executable $exe -NodeScript $serviceStopAcceptance -ConfigDirectory $configDir
  Invoke-BrokerServiceStopAcceptance -Mode search_content -ServiceName $svc -Executable $exe -NodeScript $serviceStopAcceptance -ConfigDirectory $configDir
  Invoke-BrokerServiceStopAcceptance -Mode workspace_list -ServiceName $svc -Executable $exe -NodeScript $serviceStopAcceptance -ConfigDirectory $configDir
  Invoke-BrokerServiceStopAcceptance -Mode create_directory -ServiceName $svc -Executable $exe -NodeScript $serviceStopAcceptance -ConfigDirectory $configDir
  Invoke-BrokerServiceStopAcceptance -Mode move_file -ServiceName $svc -Executable $exe -NodeScript $serviceStopAcceptance -ConfigDirectory $configDir
  Invoke-BrokerServiceStopAcceptance -Mode snapshot -ServiceName $svc -Executable $exe -NodeScript $serviceStopAcceptance -ConfigDirectory $configDir

  Invoke-BrokerServiceStopAcceptance -Mode read_tail -ServiceName $svc -Executable $exe -NodeScript $serviceStopAcceptance -ConfigDirectory $configDir
  Invoke-BrokerServiceStopAcceptance -Mode get_file_info -ServiceName $svc -Executable $exe -NodeScript $serviceStopAcceptance -ConfigDirectory $configDir
  Invoke-BrokerServiceStopAcceptance -Mode list_directory -ServiceName $svc -Executable $exe -NodeScript $serviceStopAcceptance -ConfigDirectory $configDir
  Invoke-BrokerServiceStopAcceptance -Mode read_multiple_files -ServiceName $svc -Executable $exe -NodeScript $serviceStopAcceptance -ConfigDirectory $configDir
  Invoke-BrokerServiceStopAcceptance -Mode create_snapshot -ServiceName $svc -Executable $exe -NodeScript $serviceStopAcceptance -ConfigDirectory $configDir
  & $exe --client-snapshot-hold-test
  if ($LASTEXITCODE -ne 0) { throw "Failed to leave the first authenticated snapshot active for forced-termination acceptance: $LASTEXITCODE" }
  & $exe --client-snapshot-hold-test
  if ($LASTEXITCODE -ne 0) { throw "The failed CREATE response left an orphaned per-client snapshot slot: $LASTEXITCODE" }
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
