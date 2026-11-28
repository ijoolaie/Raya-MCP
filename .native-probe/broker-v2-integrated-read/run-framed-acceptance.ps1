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
  Start-Service -Name $svc
  (Get-Service -Name $svc).WaitForStatus('Running', [TimeSpan]::FromSeconds(20))
  $info = Get-CimInstance Win32_Service -Filter "Name='$svc'"
  if ($info.StartName -ne ('NT SERVICE\' + $svc) -or $info.State -ne 'Running') { throw "service identity/state mismatch: $($info.StartName) / $($info.State)" }
  & $exe --client-test
  if ($LASTEXITCODE -ne 0) { throw "binary framed protocol acceptance failed: $LASTEXITCODE" }
  $repoRoot = (Resolve-Path (Join-Path $work '..\..')).Path
  $nativeClientBuild = Join-Path $repoRoot 'packages\raya-local-mcp\native\broker-client\build.cmd'
  & $nativeClientBuild
  if ($LASTEXITCODE -ne 0) { throw "Node Broker client native build failed: $LASTEXITCODE" }
  $nodeAcceptance = Join-Path $work 'node-broker-client-acceptance.mjs'
  & node $nodeAcceptance
  if ($LASTEXITCODE -ne 0) { throw "Node-to-Broker client acceptance failed: $LASTEXITCODE" }
  Write-Output 'BROKER_V2_BINARY_FRAMED_PROTOCOL_ACCEPTANCE_PASS'
}
catch {
  $failure = $_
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
