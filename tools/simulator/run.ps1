param(
    [switch]$ExportImages,
    [switch]$Check,
    [switch]$NoBuild
)
$ErrorActionPreference = 'Stop'
$taskRoot = [System.IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..\..'))
$taskBuild = Join-Path $PSScriptRoot 'build'
if (-not $NoBuild) {
    & cmake -S $PSScriptRoot -B $taskBuild
    if ($LASTEXITCODE -ne 0) { throw 'CMake configuration failed.' }
    & cmake --build $taskBuild --config Release
    if ($LASTEXITCODE -ne 0) { throw 'Simulator build failed.' }
}
$taskExecutable = Join-Path $taskBuild 'Release\slime_sim.exe'
if (-not (Test-Path -LiteralPath $taskExecutable)) {
    $taskExecutable = Join-Path $taskBuild 'slime_sim.exe'
}
if (-not (Test-Path -LiteralPath $taskExecutable)) { throw 'Build the simulator first.' }
if ($Check) {
    & ctest --test-dir $taskBuild -C Release --output-on-failure
    if ($LASTEXITCODE -ne 0) { throw 'Simulator checks failed.' }
}
if ($ExportImages) {
    $taskImages = Join-Path $taskRoot 'docs\images'
    & $taskExecutable $taskImages
    if ($LASTEXITCODE -ne 0) { throw 'Image export failed.' }
    if (Get-Command magick -ErrorAction SilentlyContinue) {
        Get-ChildItem -LiteralPath $taskImages -Filter '*.png' | ForEach-Object {
            & magick $_.FullName -define png:compression-level=9 $_.FullName
            if ($LASTEXITCODE -ne 0) { throw 'PNG optimization failed.' }
        }
    }
} elseif (-not $Check) {
    & $taskExecutable --interactive
    if ($LASTEXITCODE -ne 0) { throw 'Interactive simulator failed.' }
}
