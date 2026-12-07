param(
    [switch]$ExportImages,
    [switch]$Check,
    [switch]$NoBuild
)
$ErrorActionPreference = 'Stop'
$root = [System.IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..\..'))
$build = Join-Path $PSScriptRoot 'build'
if (-not $NoBuild) {
    & cmake -S $PSScriptRoot -B $build
    if ($LASTEXITCODE -ne 0) { throw 'CMake configuration failed.' }
    & cmake --build $build --config Release
    if ($LASTEXITCODE -ne 0) { throw 'Simulator build failed.' }
}
$executable = Join-Path $build 'Release\slime_sim.exe'
if (-not (Test-Path -LiteralPath $executable)) {
    $executable = Join-Path $build 'slime_sim.exe'
}
if (-not (Test-Path -LiteralPath $executable)) { throw 'Build the simulator first.' }
if ($Check) {
    & ctest --test-dir $build -C Release --output-on-failure
    if ($LASTEXITCODE -ne 0) { throw 'Simulator checks failed.' }
}
if ($ExportImages) {
    $images = Join-Path $root 'docs\images'
    & $executable $images
    if ($LASTEXITCODE -ne 0) { throw 'Image export failed.' }
    if (Get-Command magick -ErrorAction SilentlyContinue) {
        Get-ChildItem -LiteralPath $images -Filter '*.png' | ForEach-Object {
            & magick $_.FullName -define png:compression-level=9 $_.FullName
            if ($LASTEXITCODE -ne 0) { throw 'PNG optimization failed.' }
        }
    }
} elseif (-not $Check) {
    & $executable --interactive
    if ($LASTEXITCODE -ne 0) { throw 'Interactive simulator failed.' }
}
