param(
 [string]$Output = "$PSScriptRoot/../vendor",
 [string]$WindowsCommit = "f0605c3e3dcc5ff801e19158fd6255378b99e17c",
 [string]$NtVersion = "1.1",
 [string]$NtSha256 = "dceb30a9bc4be48cce0f74160fc88a585a2c2627366e8f846fc6658f9038dace"
)
$ErrorActionPreference = "Stop"
$Output = [IO.Path]::GetFullPath($Output)
New-Item -ItemType Directory -Force $Output | Out-Null
$src = Join-Path $Output "wireguard-windows"
if (!(Test-Path $src)) {
 git clone https://git.zx2c4.com/wireguard-windows $src
 if ($LASTEXITCODE) { throw "Cannot clone upstream source" }
}
git -C $src checkout --detach $WindowsCommit
if ($LASTEXITCODE) { throw "Cannot checkout pinned upstream source" }
# The upstream full build also compiles the GUI and wg.exe. For the
# embeddable DLL only, prepare the exact Go and LLVM distributions from
# the pinned upstream build.bat, including their upstream SHA-256 values.
$deps = Join-Path $src ".deps"
New-Item -ItemType Directory -Force $deps | Out-Null
$rootBuild = Get-Content "$src/build.bat" -Raw
foreach ($package in @("go.zip","llvm-mingw-ucrt.zip")) {
 $pattern = '(?im)^\s*call :download ' + [regex]::Escape($package) + '\s+(\S+)\s+([a-f0-9]{64})'
 $match = [regex]::Match($rootBuild,$pattern)
 if (!$match.Success) { throw "Pinned upstream dependency definition missing: $package" }
 $archive = Join-Path $Output $package
 & curl.exe --fail --location --retry 5 --retry-delay 3 --retry-all-errors $match.Groups[1].Value --output $archive
 if ($LASTEXITCODE) { throw "Toolchain download failed: $package" }
 if ((Get-FileHash $archive -Algorithm SHA256).Hash -ne $match.Groups[2].Value) { throw "Toolchain digest mismatch: $package" }
 if ($package -eq "go.zip") {
  & tar.exe -xf $archive -C $deps
 } else {
  & tar.exe -xf $archive -C $deps --strip-components 1
 }
 if ($LASTEXITCODE) { throw "Toolchain extraction failed: $package" }
}
if (!(Test-Path "$deps/go/bin/go.exe") -or !(Test-Path "$deps/bin/x86_64-w64-mingw32-gcc.exe")) { throw "Unexpected toolchain layout" }
New-Item -ItemType File -Force "$deps/prepared" | Out-Null
# Keep upstream compilation and overlay flags; build only amd64.
$embedBuild = "$src/embeddable-dll-service/build.bat"
$embedText = Get-Content $embedBuild -Raw
$embedText = $embedText -replace '(?im)^\s*call :build_plat (x86|arm64)\s+[^\r\n]*\r?\n',''
Set-Content $embedBuild $embedText -Encoding ascii
$env:GOPROXY = "https://proxy.golang.org,direct"
$env:GOSUMDB = "sum.golang.org"
Push-Location "$src/embeddable-dll-service"
try {
 cmd /c build.bat
 if ($LASTEXITCODE) { throw "Upstream build failed" }
} finally { Pop-Location }
$zip = Join-Path $Output "wireguard-nt.zip"
Invoke-WebRequest "https://download.wireguard.com/wireguard-nt/wireguard-nt-$NtVersion.zip" -OutFile $zip
if ($NtSha256 -and ((Get-FileHash $zip -Algorithm SHA256).Hash -ne $NtSha256)) { throw "WireGuardNT SDK hash mismatch" }
Expand-Archive -Path $zip -DestinationPath "$Output/nt" -Force
$header = Get-ChildItem "$Output/nt" -File -Recurse -Filter wireguard.h | Select-Object -First 1
$dll = Get-ChildItem "$Output/nt" -File -Recurse -Filter wireguard.dll | Where-Object { $_.Directory.Name -eq "amd64" } | Select-Object -First 1
if (!$header -or !$dll) { throw "Unexpected SDK archive layout" }
$sig = Get-AuthenticodeSignature $dll.FullName
if ($sig.Status -ne "Valid") { throw "WireGuardNT signature failed validation" }
New-Item -ItemType Directory -Force "$Output/sdk/amd64" | Out-Null
Copy-Item $header.FullName "$Output/sdk/wireguard.h" -Force
Copy-Item $dll.FullName "$Output/sdk/amd64/wireguard.dll" -Force
Copy-Item "$src/embeddable-dll-service/amd64/tunnel.dll" "$Output/tunnel.dll" -Force
$winLicense = Get-ChildItem $src -File | Where-Object { $_.Name -match '^(LICENSE|COPYING)(\.txt)?$' } | Select-Object -First 1
if (!$winLicense) { throw "WireGuard Windows license missing" }
Copy-Item $winLicense.FullName "$Output/wireguard-windows-license.txt" -Force
$license = Get-ChildItem "$Output/nt" -File -Recurse | Where-Object { $_.Name -match '^(LICENSE|COPYING)(\.txt)?$' } | Select-Object -First 1
if (!$license) { throw "WireGuardNT license missing" }
Copy-Item $license.FullName "$Output/wireguard-nt-license.txt" -Force
