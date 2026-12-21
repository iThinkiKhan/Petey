param([ValidateSet('rev3','rev1')][string]$Profile='rev3',[string]$IdfPath=$env:IDF_PATH,[switch]$ConfigureOnly,[switch]$ResetConfig,[switch]$C6Update)
$ErrorActionPreference='Stop'
$projectRoot=Split-Path -Parent $PSScriptRoot
$packagesRoot=Join-Path $env:USERPROFILE '.platformio\packages'
if(-not $IdfPath){$IdfPath=Join-Path $packagesRoot 'framework-espidf'}
$python=Join-Path $projectRoot '.venv\Scripts\python.exe'
if(-not (Test-Path -LiteralPath $python)){throw 'Run tools/setup.ps1 first.'}
if(-not (Test-Path -LiteralPath "$IdfPath\tools\idf.py")){throw 'Pass -IdfPath with ESP-IDF 6.0.1 installed.'}
$idfVersion=(Get-Content -LiteralPath "$IdfPath\version.txt" -Raw).Trim()
if($idfVersion -ne '6.0.1'){throw "This port is pinned to ESP-IDF 6.0.1; found $idfVersion."}
$priorPath=$env:PATH;$priorIdf=$env:IDF_PATH;$priorPython=$env:IDF_PYTHON_ENV_PATH;$priorTools=$env:IDF_TOOLS_PATH
$priorVersion=$env:ESP_IDF_VERSION
$priorRom=$env:ESP_ROM_ELF_DIR
$priorUtf8=$env:PYTHONUTF8
try {
    $env:PYTHONUTF8='1'
    $env:IDF_PATH=$IdfPath;$env:IDF_PYTHON_ENV_PATH=Join-Path $projectRoot '.venv'
    # Match IDF's export script: Kconfig dependencies select by major.minor.
    $env:ESP_IDF_VERSION=($idfVersion -split '\.')[0..1] -join '.'
    $env:ESP_ROM_ELF_DIR=Join-Path $packagesRoot 'tool-esp-rom-elfs'
    $env:IDF_TOOLS_PATH=Join-Path $projectRoot '.idf-tools'
    New-Item -ItemType Directory -Path $env:IDF_TOOLS_PATH -Force | Out-Null
    $constraints=Join-Path $env:IDF_TOOLS_PATH 'espidf.constraints.v6.0.txt'
    if(-not (Test-Path -LiteralPath $constraints)){Invoke-WebRequest 'https://dl.espressif.com/dl/esp-idf/espidf.constraints.v6.0.txt' -OutFile $constraints}
    $toolDirs=@("$packagesRoot\tool-cmake\bin","$packagesRoot\tool-ninja","$packagesRoot\toolchain-riscv32-esp\bin",(Split-Path -Parent $python))
    $env:PATH=($toolDirs -join ';')+';'+$priorPath
    $buildDir=Join-Path $projectRoot "build-$Profile"
    $compileRoot=$projectRoot
    if($C6Update) {
        if($Profile -ne 'rev3') {throw 'C6 updater is for the verified P4 rev3 board.'}
        $buildDir=Join-Path $projectRoot 'build-c6-updater'
        $compileRoot=Join-Path $projectRoot 'tools/c6_updater'
    }
    $config=Join-Path $buildDir 'sdkconfig'
    if($ResetConfig -and (Test-Path -LiteralPath $config)){
        Copy-Item -LiteralPath $config -Destination ($config+'.previous-'+(Get-Date -Format 'yyyyMMddHHmmss'))
        Remove-Item -LiteralPath $config
    }
    $defaults=Join-Path $projectRoot 'sdkconfig.defaults'
    if($C6Update) {$defaults=Join-Path $compileRoot 'sdkconfig.defaults'}
    if($Profile -eq 'rev1'){$defaults+=';'+(Join-Path $projectRoot 'sdkconfig.rev1.defaults')}
    # Compile only. Chip revision and hardware must be identified before flashing.
    $action=if($ConfigureOnly){'reconfigure'}else{'build'}
    $radioImage=if($C6Update){Join-Path $projectRoot 'build-c6/network_adapter.bin'}else{''}
    if($C6Update -and -not (Test-Path -LiteralPath $radioImage)){throw 'Run tools/build_c6.ps1 first.'}
    & $python "$IdfPath\tools\idf.py" -C $compileRoot -B $buildDir "-DSDKCONFIG=$config" "-DSDKCONFIG_DEFAULTS=$defaults" "-DPETEY_C6_IMAGE=$radioImage" $action
    if($LASTEXITCODE -ne 0){throw "ESP-IDF build failed ($LASTEXITCODE)."}
} finally {$env:PATH=$priorPath;$env:IDF_PATH=$priorIdf;$env:IDF_PYTHON_ENV_PATH=$priorPython;$env:IDF_TOOLS_PATH=$priorTools;$env:ESP_IDF_VERSION=$priorVersion;$env:ESP_ROM_ELF_DIR=$priorRom;$env:PYTHONUTF8=$priorUtf8}
