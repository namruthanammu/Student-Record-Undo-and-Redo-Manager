param(
    [switch]$TestsOnly
)

$ErrorActionPreference = "Stop"
Set-Location $PSScriptRoot

# Locate gcc in PATH or common WinGet / MinGW install locations
$gccCmd = Get-Command gcc -ErrorAction SilentlyContinue
if (-not $gccCmd) {
    $candidates = @(
        "$env:LOCALAPPDATA\Microsoft\WinGet\Links\gcc.exe",
        "$env:LOCALAPPDATA\Programs\winlibs\mingw64\bin\gcc.exe"
    )
    $pkgHits = Get-ChildItem -Path "$env:LOCALAPPDATA\Microsoft\WinGet\Packages" -Filter "gcc.exe" -Recurse -ErrorAction SilentlyContinue | Select-Object -First 1 -ExpandProperty FullName
    if ($pkgHits) { $candidates += $pkgHits }

    foreach ($c in $candidates) {
        if (Test-Path $c) {
            $binDir = Split-Path $c -Parent
            $env:PATH = "$binDir;$env:PATH"
            $gccCmd = Get-Command gcc -ErrorAction SilentlyContinue
            if ($gccCmd) { break }
        }
    }
}

if (-not $gccCmd) {
    Write-Error "No C compiler (gcc) found. Install WinLibs GCC and try again."
}

Write-Host "Using compiler:" (& gcc --version | Select-Object -First 1)

New-Item -ItemType Directory -Force -Path "build" | Out-Null

$coreSources = @(
    "src/list.c",
    "src/stack.c",
    "src/storage.c",
    "src/records.c"
)

if (-not $TestsOnly) {
    Write-Host "Compiling Mongoose..."
    & gcc -O2 -Wall -Ithird_party/mongoose -c third_party/mongoose/mongoose.c -o build/mongoose.o
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

    Write-Host "Building rewind.exe (C11 strict)..."
    & gcc -std=c11 -Wall -Wextra -Werror -Wpedantic -O2 `
        -Iinclude -Ithird_party/mongoose `
        src/main.c src/server.c @coreSources build/mongoose.o `
        -o rewind.exe -lws2_32
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
    Write-Host "Built rewind.exe successfully."
}

Write-Host "Building test_records.exe (C11 strict)..."
& gcc -std=c11 -Wall -Wextra -Werror -Wpedantic -O2 `
    -Iinclude `
    tests/test_records.c @coreSources `
    -o test_records.exe
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
Write-Host "Built test_records.exe successfully."
