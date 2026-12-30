param([ValidateSet('All','Debug','Release')][string]$Configuration = 'All')
$ErrorActionPreference = 'Stop'
if (-not $env:VST3_SDK_ROOT) { throw 'Set VST3_SDK_ROOT to your local Steinberg VST3 SDK checkout.' }
cmake -S "$PSScriptRoot/vst3" -B "$PSScriptRoot/build" "-DVST3_SDK_ROOT=$env:VST3_SDK_ROOT"
if ($LASTEXITCODE) { throw 'CMake configuration failed.' }
$configurations = if ($Configuration -eq 'All') { @('Debug','Release') } else { @($Configuration) }
foreach ($config in $configurations) {
    cmake --build "$PSScriptRoot/build" --config $config --parallel 8
    if ($LASTEXITCODE) { throw "$config build failed." }
    ctest --test-dir "$PSScriptRoot/build" -C $config --output-on-failure
    if ($LASTEXITCODE) { throw "$config tests failed." }
}
