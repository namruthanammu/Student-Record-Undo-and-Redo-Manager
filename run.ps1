param(
    [int]$Port = 5050
)

$ErrorActionPreference = "Stop"
Set-Location $PSScriptRoot

if (-not (Test-Path ".\rewind.exe")) {
    Write-Host "rewind.exe not found. Building first..."
    & .\build.ps1
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
}

Write-Host "Starting Rewind at http://127.0.0.1:$Port (http://localhost:$Port)"
if ($Port -eq 5050) {
    & .\rewind.exe
} else {
    & .\rewind.exe $Port
}
