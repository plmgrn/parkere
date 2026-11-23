$ErrorActionPreference = "Stop"

$Root = Split-Path -Parent $PSScriptRoot
$VcpkgDir = Join-Path $Root "third_party\vcpkg"

Write-Host "==> Checking vcpkg..."

if (-not (Test-Path (Join-Path $VcpkgDir "vcpkg.exe"))) {
    Write-Host "==> vcpkg not found. Cloning..."

    $ThirdParty = Join-Path $Root "third_party"

    if (-not (Test-Path $ThirdParty)) {
        New-Item -ItemType Directory -Path $ThirdParty | Out-Null
    }

    git clone https://github.com/microsoft/vcpkg.git $VcpkgDir

    Write-Host "==> Bootstrapping vcpkg..."
    & "$VcpkgDir\bootstrap-vcpkg.bat" -disableMetrics
}
else {
    Write-Host "==> vcpkg already installed."
}

Write-Host "==> vcpkg ready."