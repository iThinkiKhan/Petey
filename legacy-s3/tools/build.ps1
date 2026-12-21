param([switch]$Upload, [string]$Port, [switch]$Ota, [string]$Address, [string]$Source, [switch]$Event)
$ErrorActionPreference = 'Stop'
$peteyRoot = Split-Path -Parent $PSScriptRoot
$peteyCommand = Get-Command platformio -ErrorAction SilentlyContinue
$peteyPio = if ($peteyCommand) { $peteyCommand.Source } else { $null }
if (-not $peteyPio) { $peteyPio = Join-Path $env:USERPROFILE '.platformio/penv/Scripts/platformio.exe' }
if (-not (Test-Path $peteyPio)) { throw 'Install PlatformIO Core first.' }
if ($Upload -and $Ota) { throw 'Choose one upload path: -Upload over USB, or -Ota over Wi-Fi.' }
if ($Event -and $Ota) { throw 'The event image has no OTA listener. Use -Event -Upload -Port COMn.' }
# Recent Espressif archives exceed Windows MAX_PATH under a long user profile.
# Per-process override; existing projects and global PlatformIO settings stay intact.
$peteyOriginalCore = $env:PLATFORMIO_CORE_DIR
$peteyOriginalPythonEncoding = $env:PYTHONIOENCODING
$peteyOriginalOtaHost = $env:PETEY_OTA_HOST
$peteyOriginalOtaPassword = $env:PETEY_OTA_PASSWORD
$peteyEnvironment = if ($Event) { 'petey-event' } else { 'petey' }
$peteyArgs = @('run', '-d', $peteyRoot, '-e', $peteyEnvironment)
if ($Upload) {
    if (-not $Port) { throw 'Choose the 3.5B serial port with -Port COMn.' }
    $peteyArgs += @('-t', 'upload', '--upload-port', $Port)
}
if ($Ota) {
    # Single source of truth for the update password: the ignored header that
    # the running firmware was built from. Nothing is written to platformio.ini
    # and nothing is echoed here, so the password stays out of shell history.
    $peteySecrets = Join-Path $peteyRoot 'include/Secrets.h'
    if (-not (Test-Path $peteySecrets)) { throw 'include/Secrets.h is missing; copy Secrets.example.h and set PETEY_OTA_PASSWORD.' }
    $peteyText = Get-Content $peteySecrets -Raw
    $peteyPassword = [regex]::Match($peteyText, '(?m)^\s*#define\s+PETEY_OTA_PASSWORD\s+"([^"]*)"').Groups[1].Value
    if (-not $peteyPassword) { throw 'Set PETEY_OTA_PASSWORD in include/Secrets.h before uploading over Wi-Fi.' }
    $peteyHostname = [regex]::Match($peteyText, '(?m)^\s*#define\s+PETEY_OTA_HOSTNAME\s+"([^"]*)"').Groups[1].Value
    if (-not $peteyHostname) { $peteyHostname = 'petey' }
    # An address beats mDNS when the network does not carry it. Either is fine.
    $peteyTarget = if ($Address) { $Address } else { "$peteyHostname.local" }

    # Petey takes its return address from whichever interface the invitation
    # leaves by. On a machine with two interfaces this can silently be the wrong
    # one, and the board then dials somewhere that never answers - which looks
    # exactly like a firewall and is not. Refuse to guess instead.
    $peteyResolved = $peteyTarget
    if ($peteyTarget -notmatch '^\d+\.\d+\.\d+\.\d+$') {
        $peteyResolved = (Resolve-DnsName -Name $peteyTarget -Type A -ErrorAction SilentlyContinue | Select-Object -First 1).IPAddress
    }
    $peteySource = $Source
    if (-not $peteySource -and $peteyResolved) {
        $peteyPrefix = ($peteyResolved -split '\.')[0..2] -join '.'
        $peteyLocal = @(Get-NetIPAddress -AddressFamily IPv4 -ErrorAction SilentlyContinue |
            Where-Object { $_.IPAddress -like "$peteyPrefix.*" } | Select-Object -ExpandProperty IPAddress)
        if ($peteyLocal.Count -eq 1) { $peteySource = $peteyLocal[0] }
        elseif ($peteyLocal.Count -gt 1) {
            throw ("This machine has more than one address on Petey's network: " + ($peteyLocal -join ', ') +
                   ". Pick the one on Petey's own network with -Source, or the board will learn a return address that does not reach here.")
        }
    }

    $peteyImage = Join-Path $peteyRoot '.pio/build/petey/firmware.bin'
    if (-not (Test-Path $peteyImage)) { throw 'Build first: .\tools\build.ps1' }
    $peteyPush = Join-Path $PSScriptRoot 'push_ota.py'
    $peteyPython = Join-Path $env:USERPROFILE '.platformio/penv/Scripts/python.exe'
    if (-not (Test-Path $peteyPython)) { $peteyPython = 'python' }
    $peteyPushArgs = @($peteyPush, '--address', $peteyTarget, '--image', $peteyImage, '--password', $peteyPassword)
    if ($peteySource) {
        $peteyPushArgs += @('--source', $peteySource)
        Write-Output "Wi-Fi upload to $peteyTarget from $peteySource. Petey must be on the desk profile, awake, and above its battery floor."
    } else {
        Write-Output "Wi-Fi upload to $peteyTarget. Petey must be on the desk profile, awake, and above its battery floor."
    }
    try {
        if (-not $env:PLATFORMIO_CORE_DIR) { $env:PLATFORMIO_CORE_DIR = 'C:/pio/petey' }
        $env:PYTHONIOENCODING = 'utf-8'
        & $peteyPython @peteyPushArgs
        $peteyResult = $LASTEXITCODE
    } finally {
        $env:PLATFORMIO_CORE_DIR = $peteyOriginalCore
        $env:PYTHONIOENCODING = $peteyOriginalPythonEncoding
    }
    exit $peteyResult
}
try {
    if (-not $env:PLATFORMIO_CORE_DIR) {
        $peteyLocalCore = Join-Path $peteyRoot '.pio-core'
        $env:PLATFORMIO_CORE_DIR = if (Test-Path $peteyLocalCore) { $peteyLocalCore } else { 'C:/pio/petey' }
    }
    # esptool's Unicode progress bar crashes when the host inherits CP1252.
    $env:PYTHONIOENCODING = 'utf-8'
    & $peteyPio @peteyArgs
    $peteyResult = $LASTEXITCODE
} finally {
    $env:PLATFORMIO_CORE_DIR = $peteyOriginalCore
    $env:PYTHONIOENCODING = $peteyOriginalPythonEncoding
    $env:PETEY_OTA_HOST = $peteyOriginalOtaHost
    $env:PETEY_OTA_PASSWORD = $peteyOriginalOtaPassword
}
exit $peteyResult
