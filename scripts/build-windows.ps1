param([string]$QtDir = $env:Qt6_DIR,[string]$VcpkgRoot = $env:VCPKG_INSTALLATION_ROOT)
$ErrorActionPreference = "Stop"
Set-Location "$PSScriptRoot/.."
if (!$VcpkgRoot) { throw "Set VCPKG_INSTALLATION_ROOT (or pass -VcpkgRoot)" }
& "$VcpkgRoot/vcpkg.exe" install libsodium:x64-windows-static-md
if ($LASTEXITCODE) { throw "vcpkg failed" }
$args = @("-S","client","-B","build","-A","x64","-DCMAKE_TOOLCHAIN_FILE=$VcpkgRoot/scripts/buildsystems/vcpkg.cmake","-DVCPKG_TARGET_TRIPLET=x64-windows-static-md","-DWG_SDK=$PWD/vendor/sdk","-DWG_TUNNEL_DLL=$PWD/vendor/tunnel.dll")
if ($QtDir) {
 if (Test-Path "$QtDir/lib/cmake/Qt6/Qt6Config.cmake") { $QtDir = "$QtDir/lib/cmake/Qt6" }
 $args += "-DQt6_DIR=$QtDir"
}
cmake @args
if ($LASTEXITCODE) { throw "CMake configure failed" }
cmake --build build --config Release
if ($LASTEXITCODE) { throw "Compile failed" }
ctest --test-dir build -C Release --output-on-failure
if ($LASTEXITCODE) { throw "Tests failed" }
cmake --install build --config Release --prefix "$PWD/dist"
if ($LASTEXITCODE) { throw "Install failed" }
windeployqt --release --no-translations "$PWD/dist/NebulaVPN.exe"
if ($LASTEXITCODE) { throw "Qt deployment failed" }
Copy-Item vendor/*-license.txt dist
# Preserve vcpkg third-party license for the statically linked library.
Copy-Item "$VcpkgRoot/installed/x64-windows-static-md/share/libsodium/copyright" "dist/libsodium-license.txt"
