# Builds the Donjon 3D GDExtension for Windows.
# Usage:
#   .\build.ps1              # debug build (template_debug)
#   .\build.ps1 -Target template_release   # release build
param(
    [string]$Target = "template_debug"
)

$ErrorActionPreference = "Stop"
Set-Location $PSScriptRoot

if (-not (Get-Command scons -ErrorAction SilentlyContinue)) {
    Write-Error "scons not found. Install it with: pip install scons"
    exit 1
}

Write-Host "Building Donjon 3D extension (platform=windows, target=$Target)..." -ForegroundColor Cyan
scons platform=windows target=$Target api_version=4.6

if ($LASTEXITCODE -ne 0) {
    Write-Error "Build failed."
    exit $LASTEXITCODE
}

Write-Host "`nBuild complete. DLLs are in demo/bin/" -ForegroundColor Green
