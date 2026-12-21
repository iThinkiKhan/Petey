param([string]$Port='COM17',[ValidateSet('rev3','rev1')][string]$Profile='rev3',[int]$Seconds=40,[string]$Log='boot.log')
# Flash the last build to Petey and print his own log lines from the first
# seconds after reset. Run tools/build.ps1 first. Confirm the board revision
# matches the profile before flashing (Jim's board is v3.2: rev3).
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
$python=Join-Path $root '.venv\Scripts\python.exe'
Push-Location (Join-Path $root "build-$Profile")
try {
    & $python -m esptool --chip esp32p4 -p $Port -b 460800 --before default-reset --after hard-reset write-flash '@flash_args' | Out-File (Join-Path $root 'flash.log')
    if($LASTEXITCODE -ne 0){throw "Flash failed ($LASTEXITCODE). See flash.log."}
} finally {Pop-Location}
'Flashed and verified. Reading the serial log...'
& $python (Join-Path $root 'tools\serial_log.py') $Port $Seconds (Join-Path $root $Log) | Out-Null
Select-String -Path (Join-Path $root $Log) -Pattern 'petey:|Guru Meditation|abort\(\)|panic|Backtrace|assert failed|^E \(' | ForEach-Object {$_.Line}
