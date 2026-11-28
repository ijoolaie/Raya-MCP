$ErrorActionPreference = 'Stop'
$principal = New-Object Security.Principal.WindowsPrincipal([Security.Principal.WindowsIdentity]::GetCurrent())
if (!$principal.IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)) {
  throw 'Run this disposable acceptance script from an elevated PowerShell session.'
}
$work = Split-Path -Parent $MyInvocation.MyCommand.Path
Push-Location $work
try {
  & .\build.cmd
  if ($LASTEXITCODE -ne 0) { throw "Integrated Broker build failed: $LASTEXITCODE" }
  & .\setup.ps1
  if ($LASTEXITCODE -ne 0) { throw "Integrated Broker setup/acceptance failed: $LASTEXITCODE" }
  Write-Output 'BROKER_V2_INTEGRATED_READ_ACCEPTANCE_COMPLETED'
}
finally {
  & .\cleanup.ps1
  if ($LASTEXITCODE -ne 0) { throw "Integrated Broker cleanup failed: $LASTEXITCODE" }
  Pop-Location
}
