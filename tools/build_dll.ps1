$ErrorActionPreference = "Stop"
$proj = Split-Path -Parent $PSScriptRoot
$buildDir = Join-Path $proj "build"
New-Item -ItemType Directory -Force $buildDir | Out-Null

$obj = Join-Path $buildDir "defiladese_proxy.o"
$dll = Join-Path $buildDir "libsentry.windows.release.x86_64.dll"

# Two-step compile + nostdlib link -> pure KERNEL32.dll-only, zero-CRT, UTF-16, baseline x86-64 DLL
& zig cc -target x86_64-windows-gnu -mcpu=x86_64 -O2 -c -std=c11 `
    -fno-builtin -mno-stack-arg-probe `
    (Join-Path $proj "src\defiladese_proxy.c") -o $obj
if ($LASTEXITCODE -ne 0) { throw "Compile failed ($LASTEXITCODE)" }

& zig cc -target x86_64-windows-gnu -mcpu=x86_64 -shared -nostdlib `
    "-Wl,--entry,DllMain" "-Wl,--subsystem,windows" `
    $obj (Join-Path $proj "src\libsentry.def") -lkernel32 -o $dll
if ($LASTEXITCODE -ne 0) { throw "Link failed ($LASTEXITCODE)" }

Write-Host "Built pure KERNEL32.dll-only DLL: $dll ($((Get-Item $dll).Length) bytes)"
