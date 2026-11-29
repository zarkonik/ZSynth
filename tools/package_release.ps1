param(
  [string]$PresetsDir = ""
)

$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
$build = Join-Path $root "plugin\builds\vs17\x64\Release"
$vst3 = Join-Path $build "VST3\ZSynth.vst3"
$standalone = Join-Path $build "Standalone Plugin\ZSynth.exe"

$constants = Get-Content (Join-Path $root "src\common\synth_constants.h") -Raw
if ($constants -notmatch 'kZSynthVersion\s*=\s*"([^"]+)"') { throw "kZSynthVersion not found" }
$version = $Matches[1]

foreach ($file in @($vst3, $standalone)) {
  if (-not (Test-Path $file)) { throw "Missing build output: $file" }
}

$name = "ZSynth_v${version}_Win64"
$dist = Join-Path $root "dist"
$stage = Join-Path $dist $name
$zip = Join-Path $dist "$name.zip"

if (Test-Path $stage) { Remove-Item $stage -Recurse -Force }
if (Test-Path $zip) { Remove-Item $zip -Force }
New-Item -ItemType Directory -Force $stage | Out-Null

Copy-Item $vst3 $stage
Copy-Item $standalone $stage
Copy-Item (Join-Path $root "LICENSE") (Join-Path $stage "LICENSE.txt")
(Get-Content (Join-Path $root "release\INSTALL.txt") -Raw).Replace("{VERSION}", $version) |
  Set-Content (Join-Path $stage "INSTALL.txt") -Encoding utf8

if ($PresetsDir) {
  if (-not (Test-Path $PresetsDir)) { throw "Presets folder not found: $PresetsDir" }
  $target = Join-Path $stage "Documents\ZSynth\Factory\Presets"
  New-Item -ItemType Directory -Force $target | Out-Null
  Copy-Item (Join-Path $PresetsDir "*") $target -Recurse
}

Compress-Archive -Path (Join-Path $stage "*") -DestinationPath $zip
"Created $zip"
Get-ChildItem $stage -Recurse -File | ForEach-Object { "  " + $_.FullName.Substring($stage.Length + 1) }
