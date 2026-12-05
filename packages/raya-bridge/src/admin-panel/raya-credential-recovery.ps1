param(
  [ValidateSet("Status", "Diagnose", "Replace")]
  [string]$Action = "Status"
)
$ErrorActionPreference = "Stop"
$helper = Join-Path $PSScriptRoot "credential-store.ps1"
$windowsRoot = if ($env:SystemRoot) { $env:SystemRoot } elseif ($env:WINDIR) { $env:WINDIR } else { "C:/Windows" }
$windowsPowerShell = Join-Path $windowsRoot "System32/WindowsPowerShell/v1.0/powershell.exe"
$powershell = if (Test-Path -LiteralPath $windowsPowerShell -PathType Leaf) { $windowsPowerShell } else { Join-Path $PSHOME "powershell.exe" }
if (-not (Test-Path -LiteralPath $helper -PathType Leaf)) { throw "Credential store helper is missing." }

if ($Action -eq "Status") {
  & $powershell -NoProfile -NonInteractive -ExecutionPolicy Bypass -File $helper -Mode Status
  if ($LASTEXITCODE -ne 0) { throw "Credential status check failed." }
  exit 0
}

if ($Action -eq "Diagnose") {
  $credentialOutput = & $powershell -NoProfile -NonInteractive -ExecutionPolicy Bypass -File $helper -Mode Status
  if ($LASTEXITCODE -ne 0) { throw "Credential status check failed." }
  $credential = $credentialOutput | ConvertFrom-Json
  $apiValidation = [pscustomobject]@{ reachable=$null; authenticated=$null; error="key_unavailable" }
  $key = $null
  $handler = $null; $client = $null; $request = $null; $response = $null
  if ($credential.exists -eq $true -and $credential.decryptable -eq $true -and $credential.length -ge 16) {
    try {
      $keyOutput = & $powershell -NoProfile -NonInteractive -ExecutionPolicy Bypass -File $helper -Mode Read
      if ($LASTEXITCODE -ne 0) { throw "credential_read_failed" }
      $key = ($keyOutput -join "").Trim()
      Add-Type -AssemblyName System.Net.Http
      $handler = [System.Net.Http.HttpClientHandler]::new()
      $handler.AllowAutoRedirect = $false
      $client = [System.Net.Http.HttpClient]::new($handler)
      $client.Timeout = [TimeSpan]::FromSeconds(6)
      $request = [System.Net.Http.HttpRequestMessage]::new([System.Net.Http.HttpMethod]::Get, "https://api.openai.com/v1/models")
      $request.Headers.Authorization = [System.Net.Http.Headers.AuthenticationHeaderValue]::new("Bearer", $key)
      $response = $client.SendAsync($request).GetAwaiter().GetResult()
      $code = [int]$response.StatusCode
      if ($code -eq 401 -or $code -eq 403) { $apiValidation = [pscustomobject]@{ reachable=$true; authenticated=$false; status=$code; error="api_key_rejected" } }
      elseif ($response.IsSuccessStatusCode -or $code -eq 429) { $apiValidation = [pscustomobject]@{ reachable=$true; authenticated=$true; status=$code; error=$null } }
      else { $apiValidation = [pscustomobject]@{ reachable=$true; authenticated=$null; status=$code; error="api_response_error" } }
    } catch {
      $apiValidation = [pscustomobject]@{ reachable=$false; authenticated=$null; error="api_unreachable_or_credential_read_failed" }
    } finally {
      $key = $null
      Remove-Variable keyOutput -ErrorAction SilentlyContinue
      if ($response) { $response.Dispose() }
      if ($request) { $request.Dispose() }
      if ($client) { $client.Dispose() }
      if ($handler) { $handler.Dispose() }
    }
  } elseif ($credential.exists -eq $false) {
    $apiValidation = [pscustomobject]@{ reachable=$null; authenticated=$null; error="api_key_missing" }
  } else {
    $apiValidation = [pscustomobject]@{ reachable=$null; authenticated=$null; error="dpapi_decrypt_failed" }
  }
  [pscustomobject]@{ checkedAt=(Get-Date).ToUniversalTime().ToString("o"); credential=$credential; apiAuthentication=$apiValidation } | ConvertTo-Json -Compress
  exit 0
}

$secure = Read-Host "Enter the replacement Runtime API Key" -AsSecureString
if ($secure.Length -lt 16 -or $secure.Length -gt 4096) {
  $secure.Dispose()
  throw "API key length must be between 16 and 4096 characters."
}
$pointer = [IntPtr]::Zero
$plain = $null
$process = $null
try {
  $pointer = [Runtime.InteropServices.Marshal]::SecureStringToBSTR($secure)
  $plain = [Runtime.InteropServices.Marshal]::PtrToStringBSTR($pointer)
  $quotedHelper = '"' + $helper.Replace('"', '\"') + '"'
  $start = New-Object System.Diagnostics.ProcessStartInfo
  $start.FileName = $powershell
  $start.Arguments = '-NoProfile -NonInteractive -ExecutionPolicy Bypass -File ' + $quotedHelper + ' -Mode Replace'
  $start.UseShellExecute = $false
  $start.CreateNoWindow = $true
  $start.RedirectStandardInput = $true
  $start.RedirectStandardOutput = $true
  $start.RedirectStandardError = $true
  $process = [System.Diagnostics.Process]::Start($start)
  $process.StandardInput.Write($plain)
  $process.StandardInput.Close()
  $stdoutTask = $process.StandardOutput.ReadToEndAsync()
  $stderrTask = $process.StandardError.ReadToEndAsync()
  if (-not $process.WaitForExit(15000)) {
    try { $process.Kill() } catch {}
    throw "Credential replacement timed out."
  }
  $stdout = $stdoutTask.GetAwaiter().GetResult()
  $stderr = $stderrTask.GetAwaiter().GetResult()
  if ($process.ExitCode -ne 0) {
    if ($stderr -match "api_key_length_invalid|dpapi_roundtrip_failed|dpapi_final_verify_failed|api_key_missing") { throw $Matches[0] }
    throw "Credential replacement failed. The existing credential was preserved when rollback was available."
  }
  Write-Output $stdout.Trim()
}
finally {
  if ($pointer -ne [IntPtr]::Zero) { [Runtime.InteropServices.Marshal]::ZeroFreeBSTR($pointer) }
  if ($secure) { $secure.Dispose() }
  $plain = $null
  if ($process) { $process.Dispose() }
}
