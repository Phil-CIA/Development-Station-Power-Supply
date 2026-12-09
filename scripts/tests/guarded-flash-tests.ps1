$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
$source = Get-Content -LiteralPath (Join-Path $root "guarded-flash.ps1") -Raw

# Substitute only external I/O and process exits; the guard decisions remain the real script.
function Replace-Once([string]$Text, [string]$Old, [string]$New) {
  if (($Text.Split(@($Old), [StringSplitOptions]::None).Count - 1) -ne 1) {
    throw "Test harness expected exactly one occurrence of: $Old"
  }
  return $Text.Replace($Old, $New)
}

$source = Replace-Once $source '$script:IdentityConfigPath = Join-Path $PSScriptRoot "flash-targets.json"' `
  '$script:IdentityConfigPath = $global:guardTest.configPath'
$source = Replace-Once $source '  exit $Code' '  throw "PRECHECK:$Code $Message"'
$source = Replace-Once $source '& $pioExe $pioCommand.ToArray()' '$global:guardTest.uploadArgs = @($pioCommand.ToArray())'
$source = Replace-Once $source 'exit $LASTEXITCODE' ''
$source = Replace-Once $source '$cfg = Get-TargetConfig -Name $Target' @'
function Get-PnpDevice {
  [CmdletBinding()]
  param([string]$Class, [switch]$PresentOnly)
  $global:guardTest.presentOnly = $PresentOnly.IsPresent
  foreach ($device in $global:guardTest.devices) {
    if (!$PresentOnly -or $device.Present) { $device }
  }
}
function Test-Path {
  param([string]$Path)
  if ($Path -eq $script:EsptoolExe -or $Path -eq "C:/Users/user/.platformio/penv/Scripts/platformio.exe") {
    return $true
  }
  return Microsoft.PowerShell.Management\Test-Path -Path $Path
}
function Start-Sleep { param([int]$Seconds) }
function Invoke-Esptool {
  param([string]$Port, [string]$CommandName)
  [void]$global:guardTest.probes.Add("$CommandName $Port")
  if ($CommandName -eq "read-mac") {
    return [pscustomobject]@{ ExitCode = 0; Text = "MAC: $($global:guardTest.mac)" }
  }
  if ($global:guardTest.chips.ContainsKey($Port)) {
    return [pscustomobject]@{ ExitCode = 0; Text = $global:guardTest.chips[$Port] }
  }
  return [pscustomobject]@{ ExitCode = 1; Text = "not an ESP" }
}
$cfg = Get-TargetConfig -Name $Target
'@
$guard = [scriptblock]::Create($source)

function Assert-True([bool]$Condition, [string]$Message) {
  if (!$Condition) { throw "FAIL: $Message" }
}

function Run-Case {
  param(
    [string]$Name, [string[]]$Present, [string[]]$Phantom, [hashtable]$Chips,
    [string]$Mac = "80:B5:4E:E2:E4:08", [string]$Port,
    [string]$ExpectedFailure = "", [string]$ExpectedUpload = ""
  )
  $devices = @(
    foreach ($p in $Present) { [pscustomobject]@{ FriendlyName = "Device ($p)"; Present = $true } }
    foreach ($p in $Phantom) { [pscustomobject]@{ FriendlyName = "Device ($p)"; Present = $false } }
  )
  $global:guardTest = @{
    configPath = Join-Path $root "flash-targets.json"
    devices = $devices
    chips = $Chips
    mac = $Mac
    probes = [System.Collections.ArrayList]::new()
    uploadArgs = $null
    presentOnly = $false
  }
  $argsForGuard = @{ Target = "crowpanel"; Action = "upload" }
  if ($PSBoundParameters.ContainsKey("Port")) { $argsForGuard.Port = $Port }
  $failure = ""
  try { & $guard @argsForGuard } catch { $failure = $_.Exception.Message }

  if ($ExpectedFailure) {
    Assert-True ($failure -like "*$ExpectedFailure*") "$Name expected '$ExpectedFailure', got '$failure'"
    Assert-True ($null -eq $global:guardTest.uploadArgs) "$Name must not upload"
  } else {
    Assert-True (!$failure) "$Name unexpected error: $failure"
    $args = $global:guardTest.uploadArgs
    Assert-True ($args[-2] -eq "--upload-port" -and $args[-1] -eq $ExpectedUpload) "$Name upload port"
    Assert-True ($global:guardTest.probes.Contains("read-mac $ExpectedUpload")) "$Name MAC port"
    Assert-True (@($global:guardTest.probes | Where-Object { $_ -eq "chip-id $ExpectedUpload" }).Count -ge 2) "$Name chip checks"
  }
  if ($ExpectedFailure -ne "does not match") {
    Assert-True $global:guardTest.presentOnly "$Name must enumerate present devices only"
  }
  Assert-True (!$global:guardTest.probes.Contains("chip-id COM99")) "$Name must not probe phantom COM99"
  Write-Host "PASS $Name"
}

Run-Case "selected COM6 and phantom ignored" @("COM6", "COM4") @("COM99") @{ COM6 = "ESP32-S3"; COM99 = "ESP32-S3" } -Port "com6" -ExpectedUpload "COM6"
Run-Case "default COM12" @("COM12") @() @{ COM12 = "ESP32-S3" } -ExpectedUpload "COM12"
Run-Case "selected port absent" @("COM12") @("COM99") @{ COM12 = "ESP32-S3" } -Port "COM6" -ExpectedFailure "detected ports"
Run-Case "wrong family" @("COM6") @() @{ COM6 = "ESP32-C6" } -Port "COM6" -ExpectedFailure "was not detected"
Run-Case "matching family on another port" @("COM6", "COM12") @() @{ COM12 = "ESP32-S3" } -Port "COM6" -ExpectedFailure "only detected"
Run-Case "ambiguous chips" @("COM6", "COM12") @() @{ COM6 = "ESP32-S3"; COM12 = "ESP32-S3" } -Port "COM6" -ExpectedFailure "Ambiguous target"
Run-Case "MAC mismatch" @("COM6") @() @{ COM6 = "ESP32-S3" } -Port "COM6" -Mac "00:11:22:33:44:55" -ExpectedFailure "MAC mismatch"
Run-Case "missing MAC" @("COM6") @() @{ COM6 = "ESP32-S3" } -Port "COM6" -Mac "" -ExpectedFailure "Could not read immutable MAC"
Run-Case "invalid port" @() @() @{} -Port "COM0" -ExpectedFailure "does not match"

Remove-Variable guardTest -Scope Global
Write-Host "All guarded-flash offline tests passed."
