$ErrorActionPreference = 'Stop'
$projectRoot = Split-Path $PSScriptRoot -Parent
$bundle = Join-Path $projectRoot 'build/VST3/Release/Liar.vst3'
if (-not (Test-Path -LiteralPath $bundle)) { throw "Build the Release bundle first: $bundle" }
Compress-Archive -LiteralPath $bundle -DestinationPath (Join-Path $projectRoot 'Liar.vst3.zip') -Force
