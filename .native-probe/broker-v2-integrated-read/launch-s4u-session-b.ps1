param(
  [Parameter(Mandatory=$true)][string]$NodeExe,
  [Parameter(Mandatory=$true)][string]$ScriptPath,
  [Parameter(Mandatory=$true)][string]$HandoffPath,
  [Parameter(Mandatory=$true)][string]$TaskName
)

$ErrorActionPreference = 'Stop'
if ($TaskName -notmatch '^RayaBrokerSessionIsolation-[0-9a-fA-F-]{36}$') { throw 'Task name must use the dedicated RayaBrokerSessionIsolation test prefix and a UUID.' }
if (Get-ScheduledTask -TaskName $TaskName -ErrorAction SilentlyContinue) { throw 'Refusing to replace an existing scheduled task.' }
$registered = $false
if (!(Test-Path -LiteralPath $NodeExe)) { throw 'Node executable not found.' }
if (!(Test-Path -LiteralPath $ScriptPath)) { throw 'Two-session acceptance script not found.' }
if (!(Test-Path -LiteralPath $HandoffPath)) { throw 'Session A handoff file not found.' }

$account = [Security.Principal.WindowsIdentity]::GetCurrent().Name
$workingDirectory = Split-Path -Parent $ScriptPath
$q = [char]34
$arguments = $q + $ScriptPath + $q + ' --mode B ' + $q + $HandoffPath + $q
$action = New-ScheduledTaskAction -Execute $NodeExe -Argument $arguments -WorkingDirectory $workingDirectory
$principal = New-ScheduledTaskPrincipal -UserId $account -LogonType S4U -RunLevel Limited
$settings = New-ScheduledTaskSettingsSet -ExecutionTimeLimit (New-TimeSpan -Minutes 3)

try {
  Register-ScheduledTask -TaskName $TaskName -Action $action -Principal $principal -Settings $settings -ErrorAction Stop | Out-Null
  $registered = $true
  Start-ScheduledTask -TaskName $TaskName
  Write-Output ('S4U_TASK_STARTED account=' + $account + ' task=' + $TaskName)
} catch {
  if ($registered) { Unregister-ScheduledTask -TaskName $TaskName -Confirm:$false -ErrorAction SilentlyContinue }
  throw
}
