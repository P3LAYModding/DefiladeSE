$ErrorActionPreference = "Stop"
$proj = Split-Path -Parent $PSScriptRoot
$buildDir = Join-Path $proj "build"
New-Item -ItemType Directory -Force $buildDir | Out-Null

$csrc = Join-Path $proj "src\defiladese_proxy_macos.c"
$arm = Join-Path $buildDir "libsentry.macos.release.arm64.dylib"
$x64 = Join-Path $buildDir "libsentry.macos.release.x86_64.dylib"
$uni = Join-Path $buildDir "libsentry.macos.release.dylib"

& zig cc -target aarch64-macos.11.0 -O2 -dynamiclib -std=c11 -fvisibility=hidden `
    "-Wl,-install_name,@rpath/libsentry.macos.release.dylib" $csrc -o $arm
if ($LASTEXITCODE -ne 0) { throw "arm64 compile failed ($LASTEXITCODE)" }

& zig cc -target x86_64-macos.10.15 -O2 -dynamiclib -std=c11 -fvisibility=hidden `
    "-Wl,-install_name,@rpath/libsentry.macos.release.dylib" $csrc -o $x64
if ($LASTEXITCODE -ne 0) { throw "x86_64 compile failed ($LASTEXITCODE)" }

$armB = [IO.File]::ReadAllBytes($arm)
$x64B = [IO.File]::ReadAllBytes($x64)
function WriteBE32($ms, [uint64]$v) {
    $ms.WriteByte([byte](($v -shr 24) -band 0xFF))
    $ms.WriteByte([byte](($v -shr 16) -band 0xFF))
    $ms.WriteByte([byte](($v -shr 8) -band 0xFF))
    $ms.WriteByte([byte]($v -band 0xFF))
}
function AlignUp([uint64]$v, [uint64]$a) { return [uint64](($v + $a - 1) - (($v + $a - 1) % $a)) }

$x64Cpu = [uint64][BitConverter]::ToUInt32($x64B, 4)
$x64Sub = [uint64][BitConverter]::ToUInt32($x64B, 8)
$armCpu = [uint64][BitConverter]::ToUInt32($armB, 4)
$armSub = [uint64][BitConverter]::ToUInt32($armB, 8)

$alignPow = [uint64]14
$alignBytes = [uint64]16384
$off1 = $alignBytes
$off2 = AlignUp ($off1 + [uint64]$x64B.Length) $alignBytes

$ms = New-Object IO.MemoryStream
$ms.Write([byte[]]@(0xCA, 0xFE, 0xBA, 0xBE), 0, 4)
WriteBE32 $ms 2
WriteBE32 $ms $x64Cpu; WriteBE32 $ms $x64Sub; WriteBE32 $ms $off1; WriteBE32 $ms ([uint64]$x64B.Length); WriteBE32 $ms $alignPow
WriteBE32 $ms $armCpu; WriteBE32 $ms $armSub; WriteBE32 $ms $off2; WriteBE32 $ms ([uint64]$armB.Length); WriteBE32 $ms $alignPow
while ($ms.Position -lt $off1) { $ms.WriteByte(0) }
$ms.Write($x64B, 0, $x64B.Length)
while ($ms.Position -lt $off2) { $ms.WriteByte(0) }
$ms.Write($armB, 0, $armB.Length)
[IO.File]::WriteAllBytes($uni, $ms.ToArray())
$ms.Dispose()

Write-Host "Built macOS Universal dylib: $uni ($((Get-Item $uni).Length) bytes)"
