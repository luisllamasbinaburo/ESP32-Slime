# Create an Arduino-installable library ZIP without the supplied reference or build artifacts.
param()
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.IO.Compression
$root = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..'))
$version = ((Get-Content (Join-Path $root 'library.properties') | Where-Object { $_ -like 'version=*' }) -split '=', 2)[1]
$dist = Join-Path $root 'dist'
New-Item -ItemType Directory -Force $dist | Out-Null
$zipPath = Join-Path $dist "ESP32-Slime-$version.zip"
$stream = [IO.File]::Open($zipPath, [IO.FileMode]::Create)
$zip = New-Object IO.Compression.ZipArchive($stream, [IO.Compression.ZipArchiveMode]::Create)
try {
    $files = @('src', 'examples', 'docs', 'tools') | ForEach-Object {
        Get-ChildItem -LiteralPath (Join-Path $root $_) -Recurse -File
    }
    $files += @('README.md', 'LICENSE', 'THIRD_PARTY.md', 'library.properties', 'keywords.txt', 'Simulate.cmd') | ForEach-Object {
        Get-Item -LiteralPath (Join-Path $root $_)
    }
    foreach ($file in $files) {
        $relative = $file.FullName.Substring($root.Length + 1).Replace('\', '/')
        if ($relative -like 'tools/simulator/build/*') { continue }
        $entry = $zip.CreateEntry("ESP32-Slime/$relative", [IO.Compression.CompressionLevel]::Optimal)
        $entryStream = $entry.Open()
        $source = [IO.File]::OpenRead($file.FullName)
        try { $source.CopyTo($entryStream) } finally { $source.Dispose(); $entryStream.Dispose() }
    }
} finally { $zip.Dispose(); $stream.Dispose() }
Write-Output $zipPath
