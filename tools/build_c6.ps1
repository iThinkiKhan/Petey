param([string]$IdfPath=(Join-Path $env:USERPROFILE '.platformio\packages\framework-espidf'))
# Build the C6 coprocessor from the SAME pinned ESP-Hosted release as the P4.
# Does not flash. Work in .deps so component-manager files stay untouched.
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
$packages=Join-Path $env:USERPROFILE '.platformio\packages'
$source=Join-Path $root '.deps\c6-hosted'
if(-not (Test-Path -LiteralPath $source)) {
    Copy-Item -LiteralPath (Join-Path $root 'managed_components\espressif__esp_hosted') -Destination $source -Recurse
}
# Legacy register_component splits paths containing spaces on Windows. The
# modern equivalent preserves the source/include lists without changing C6 code.
$component=Join-Path $source 'slave/main/CMakeLists.txt'
$cmake=[IO.File]::ReadAllText($component).Replace('register_component()','idf_component_register(SRCS ${COMPONENT_SRCS} INCLUDE_DIRS ${COMPONENT_ADD_INCLUDEDIRS})')
[IO.File]::WriteAllText($component,$cmake)
$defaults=Join-Path $source 'slave\petey.defaults'
@'
CONFIG_IDF_TARGET="esp32c6"
CONFIG_ESPTOOLPY_FLASHMODE_DIO=y
CONFIG_ESPTOOLPY_FLASHSIZE_4MB=y
CONFIG_ESP_SDIO_HOST_INTERFACE=y
CONFIG_ESP_SDIO_STREAMING_MODE=n
'@ | Set-Content -LiteralPath $defaults -Encoding ascii
$saved=@{}
foreach($key in @('PATH','IDF_PATH','IDF_PYTHON_ENV_PATH','IDF_TOOLS_PATH','ESP_IDF_VERSION','ESP_ROM_ELF_DIR')) {$saved[$key]=[Environment]::GetEnvironmentVariable($key,'Process')}
try {
    $env:IDF_PATH=$IdfPath;$env:IDF_PYTHON_ENV_PATH=Join-Path $root '.venv'
    $env:IDF_TOOLS_PATH=Join-Path $root '.idf-tools';$env:ESP_IDF_VERSION='6.0'
    $env:ESP_ROM_ELF_DIR=Join-Path $packages 'tool-esp-rom-elfs'
    $env:PATH="$packages\tool-cmake\bin;$packages\tool-ninja;$packages\toolchain-riscv32-esp\bin;$env:IDF_PYTHON_ENV_PATH\Scripts;"+$saved['PATH']
    $project=Join-Path $source 'slave';$build=Join-Path $root 'build-c6'
    $allDefaults="$project/sdkconfig.defaults;$project/sdkconfig.defaults.esp32c6;$defaults"
    & "$root/.venv/Scripts/python.exe" "$IdfPath/tools/idf.py" -C $project -B $build "-DSDKCONFIG=$build/sdkconfig" "-DSDKCONFIG_DEFAULTS=$allDefaults" '-DIDF_TARGET=esp32c6' build
    if($LASTEXITCODE -ne 0) {throw 'C6 build failed.'}
} finally {foreach($key in $saved.Keys) {[Environment]::SetEnvironmentVariable($key,$saved[$key],'Process')}}
