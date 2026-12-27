param([string]$QtDir = $env:Qt6_DIR)
$ErrorActionPreference = "Stop"
Set-Location "$PSScriptRoot/.."
$args = @("-S","client","-B","build","-A","x64","-DWG_SDK=$PWD/vendor/sdk","-DWG_TUNNEL_DLL=$PWD/vendor/tunnel.dll")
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
