param(
  [Parameter(Mandatory=$true)]
  [ValidateSet("Status","Read","Replace")]
  [string]$Mode
)
$ErrorActionPreference = "Stop"
Import-Module Microsoft.PowerShell.Security -ErrorAction Stop
$store = Join-Path $env:LOCALAPPDATA "RayaMCP"
$keyFile = Join-Path $store "control-plane-key.dpapi"
function Get-KeySecure {
  if (-not (Test-Path -LiteralPath $keyFile -PathType Leaf)) { throw "api_key_missing" }
  $encrypted = [IO.File]::ReadAllText($keyFile)
  if ([string]::IsNullOrWhiteSpace($encrypted)) { throw "api_key_empty" }
  ConvertTo-SecureString $encrypted
}
function Convert-SecureToPlain([Security.SecureString]$Secure) {
  $ptr = [Runtime.InteropServices.Marshal]::SecureStringToBSTR($Secure)
  try { [Runtime.InteropServices.Marshal]::PtrToStringBSTR($ptr) }
  finally { [Runtime.InteropServices.Marshal]::ZeroFreeBSTR($ptr) }
}
switch ($Mode) {
  "Status" {
    if (-not (Test-Path -LiteralPath $keyFile -PathType Leaf)) {
      [pscustomobject]@{ exists=$false; decryptable=$false; length=0 } | ConvertTo-Json -Compress
      exit 0
    }
    try {
      $secure = Get-KeySecure
      $plain = Convert-SecureToPlain $secure
      [pscustomobject]@{ exists=$true; decryptable=$true; length=$plain.Length } | ConvertTo-Json -Compress
      $plain = $null; $secure = $null
    } catch {
      [pscustomobject]@{ exists=$true; decryptable=$false; length=0; error="dpapi_decrypt_failed" } | ConvertTo-Json -Compress
      exit 0
    }
  }
  "Read" {
    $secure = Get-KeySecure
    $plain = Convert-SecureToPlain $secure
    if ($plain.Length -lt 16 -or $plain.Length -gt 4096) { throw "api_key_length_invalid" }
    [Console]::Out.Write($plain)
    $plain = $null; $secure = $null
  }
  "Replace" {
    $plain = [Console]::In.ReadToEnd()
    if ($null -eq $plain) { throw "api_key_missing" }
    $plain = $plain.Trim()
    if ($plain.Length -lt 16 -or $plain.Length -gt 4096 -or $plain -match "[\r\n\0]") { throw "api_key_length_invalid" }
    New-Item -ItemType Directory -Force -Path $store | Out-Null
    $secure = ConvertTo-SecureString -String $plain -AsPlainText -Force
    $encrypted = ConvertFrom-SecureString -SecureString $secure
    $temp = Join-Path $store ("control-plane-key.dpapi.tmp-" + [Guid]::NewGuid().ToString("N"))
    $backup = $null
    try {
      [IO.File]::WriteAllText($temp, $encrypted, [Text.Encoding]::Unicode)
      $checkSecure = ConvertTo-SecureString ([IO.File]::ReadAllText($temp))
      $checkPlain = Convert-SecureToPlain $checkSecure
      if (-not [string]::Equals($plain, $checkPlain, [StringComparison]::Ordinal)) { throw "dpapi_roundtrip_failed" }
      if (Test-Path -LiteralPath $keyFile -PathType Leaf) {
        $backup = $keyFile + ".backup-" + (Get-Date -Format "yyyyMMdd-HHmmss-fff")
        [IO.File]::Copy($keyFile, $backup, $false)
      }
      if (Test-Path -LiteralPath $keyFile -PathType Leaf) {
        [IO.File]::Replace($temp, $keyFile, ($temp + ".old"), $true)
        if (Test-Path -LiteralPath ($temp + ".old")) { Remove-Item -LiteralPath ($temp + ".old") -Force }
      } else {
        [IO.File]::Move($temp, $keyFile)
      }
      $finalSecure = Get-KeySecure
      $finalPlain = Convert-SecureToPlain $finalSecure
      if (-not [string]::Equals($plain, $finalPlain, [StringComparison]::Ordinal)) { throw "dpapi_final_verify_failed" }
      [pscustomobject]@{ saved=$true; length=$plain.Length; backupCreated=($null -ne $backup); backupName=$(if($backup){[IO.Path]::GetFileName($backup)}else{$null}) } | ConvertTo-Json -Compress
    } catch {
      if ($backup -and (Test-Path -LiteralPath $backup)) { [IO.File]::Copy($backup, $keyFile, $true) }
      throw
    } finally {
      if (Test-Path -LiteralPath $temp) { Remove-Item -LiteralPath $temp -Force }
      if (Test-Path -LiteralPath ($temp + ".old")) { Remove-Item -LiteralPath ($temp + ".old") -Force }
      $plain = $null; $secure = $null; $encrypted = $null; $checkPlain = $null; $finalPlain = $null
    }
  }
}
