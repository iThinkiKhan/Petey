param([string]$IdfPath=$env:IDF_PATH)
$ErrorActionPreference='Stop'
$projectRoot=Split-Path -Parent $PSScriptRoot
if(-not $IdfPath){$IdfPath=Join-Path $env:USERPROFILE '.platformio\packages\framework-espidf'}
if(-not (Test-Path -LiteralPath "$IdfPath\tools\requirements\requirements.core.txt")){throw 'Install ESP-IDF 6.0.1, then pass -IdfPath.'}
if((Get-Content -LiteralPath "$IdfPath\version.txt" -Raw).Trim() -ne '6.0.1'){throw 'Use ESP-IDF 6.0.1 for this checkpoint.'}
$python=Join-Path $projectRoot '.venv\Scripts\python.exe'
if(-not (Test-Path -LiteralPath $python)){
    & python -m venv (Join-Path $projectRoot '.venv')
    if($LASTEXITCODE -ne 0){throw 'Could not create isolated Python environment.'}
}
& $python -m pip install -r "$IdfPath\tools\requirements\requirements.core.txt" -c https://dl.espressif.com/dl/esp-idf/espidf.constraints.v6.0.txt pillow==11.3.0
if($LASTEXITCODE -ne 0){throw 'Dependency installation failed.'}
Write-Output 'Project Python environment ready. Firmware build also requires the ESP-IDF RISC-V compiler, CMake and Ninja.'
