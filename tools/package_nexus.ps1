param(
    [string]$Version = "1.3.0"
)
$ErrorActionPreference = "Stop"
$proj = Split-Path -Parent $PSScriptRoot
$distDir = Join-Path $proj "dist"
New-Item -ItemType Directory -Force $distDir | Out-Null

Add-Type -AssemblyName System.IO.Compression
Add-Type -AssemblyName System.IO.Compression.FileSystem

function Add-DirToZip($zip, [string]$srcDir, [string]$zipPrefix) {
    $files = Get-ChildItem $srcDir -Recurse -File | Where-Object {
        $_.Name -notlike "*.log" -and $_.Name -notlike "*_dump.json" -and $_.Name -notlike "selftest_*.json"
    }
    foreach ($f in $files) {
        $rel = $f.FullName.Substring($srcDir.Length).TrimStart('\', '/').Replace('\', '/')
        $entryName = if ($zipPrefix) { "$zipPrefix/$rel" } else { $rel }
        [System.IO.Compression.ZipFileExtensions]::CreateEntryFromFile(
            $zip, $f.FullName, $entryName, [System.IO.Compression.CompressionLevel]::Optimal
        ) | Out-Null
    }
}

# 1. Windows Release Package
$dllSrc = Join-Path $proj "build\libsentry.windows.release.x86_64.dll"
if (-not (Test-Path $dllSrc)) {
    throw "Missing compiled DLL at $dllSrc. Run tools\build_dll.ps1 first."
}
$winZip = Join-Path $distDir "DefiladeSE_v$Version.zip"
if (Test-Path $winZip) { Remove-Item $winZip -Force }
$z = [System.IO.Compression.ZipFile]::Open($winZip, [System.IO.Compression.ZipArchiveMode]::Create)
try {
    [System.IO.Compression.ZipFileExtensions]::CreateEntryFromFile($z, $dllSrc, "libsentry.windows.release.x86_64.dll", [System.IO.Compression.CompressionLevel]::Optimal) | Out-Null
    Add-DirToZip $z (Join-Path $proj "mods") "mods"
    Add-DirToZip $z (Join-Path $proj "docs") "docs"
    [System.IO.Compression.ZipFileExtensions]::CreateEntryFromFile($z, (Join-Path $proj "README.md"), "README.md", [System.IO.Compression.CompressionLevel]::Optimal) | Out-Null
    [System.IO.Compression.ZipFileExtensions]::CreateEntryFromFile($z, (Join-Path $proj "LICENSE"), "LICENSE", [System.IO.Compression.CompressionLevel]::Optimal) | Out-Null
} finally {
    $z.Dispose()
}
Write-Host "Packaged Windows release: $winZip ($((Get-Item $winZip).Length) bytes)"

# 2. macOS Universal Release Package (if built)
$dylibSrc = Join-Path $proj "build\libsentry.macos.release.dylib"
if (Test-Path $dylibSrc) {
    $macZip = Join-Path $distDir "DefiladeSE_v${Version}_macOS.zip"
    if (Test-Path $macZip) { Remove-Item $macZip -Force }
    $zm = [System.IO.Compression.ZipFile]::Open($macZip, [System.IO.Compression.ZipArchiveMode]::Create)
    try {
        [System.IO.Compression.ZipFileExtensions]::CreateEntryFromFile($zm, $dylibSrc, "libsentry.macos.release.dylib", [System.IO.Compression.CompressionLevel]::Optimal) | Out-Null
        Add-DirToZip $zm (Join-Path $proj "mods") "mods"
        Add-DirToZip $zm (Join-Path $proj "docs") "docs"
        [System.IO.Compression.ZipFileExtensions]::CreateEntryFromFile($zm, (Join-Path $proj "README_MACOS.md"), "README_MACOS.md", [System.IO.Compression.CompressionLevel]::Optimal) | Out-Null
        [System.IO.Compression.ZipFileExtensions]::CreateEntryFromFile($zm, (Join-Path $proj "LICENSE"), "LICENSE", [System.IO.Compression.CompressionLevel]::Optimal) | Out-Null
    } finally {
        $zm.Dispose()
    }
    Write-Host "Packaged macOS release: $macZip ($((Get-Item $macZip).Length) bytes)"
}
