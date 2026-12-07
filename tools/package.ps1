# Create an Arduino-installable library ZIP without the supplied reference or build artifacts.
param()
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.IO.Compression
$taskRoot = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..'))
$taskVersion = ((Get-Content (Join-Path $taskRoot 'library.properties') | Where-Object { $_ -like 'version=*' }) -split '=', 2)[1]
$taskDist = Join-Path $taskRoot 'dist'
New-Item -ItemType Directory -Force $taskDist | Out-Null
$taskZipPath = Join-Path $taskDist "ESP32-Slime-$taskVersion.zip"
$taskStream = [IO.File]::Open($taskZipPath, [IO.FileMode]::Create)
$taskZip = New-Object IO.Compression.ZipArchive($taskStream, [IO.Compression.ZipArchiveMode]::Create)
try {
    $taskFiles = @('src', 'examples', 'docs', 'tools') | ForEach-Object {
        Get-ChildItem -LiteralPath (Join-Path $taskRoot $_) -Recurse -File
    }
    $taskFiles += @('README.md', 'LICENSE', 'THIRD_PARTY.md', 'library.properties', 'keywords.txt', 'Simulate.cmd') | ForEach-Object {
        Get-Item -LiteralPath (Join-Path $taskRoot $_)
    }
    foreach ($taskFile in $taskFiles) {
        $taskRelative = $taskFile.FullName.Substring($taskRoot.Length + 1).Replace('\', '/')
        if ($taskRelative -like 'tools/simulator/build/*') { continue }
        $taskEntry = $taskZip.CreateEntry("ESP32-Slime/$taskRelative", [IO.Compression.CompressionLevel]::Optimal)
        $taskEntryStream = $taskEntry.Open()
        $taskInput = [IO.File]::OpenRead($taskFile.FullName)
        try { $taskInput.CopyTo($taskEntryStream) } finally { $taskInput.Dispose(); $taskEntryStream.Dispose() }
    }
} finally { $taskZip.Dispose(); $taskStream.Dispose() }
Write-Output $taskZipPath
