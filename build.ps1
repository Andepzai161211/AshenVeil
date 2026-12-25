# Configures and builds Ashen Veil with the CMake/Ninja bundled in Visual Studio.
# Usage: .\build.ps1 [-Target AshenVeil|worldgen|assetgen|all] [-Config Release|Debug] [-Dist]
param([string]$Target = 'all', [string]$Config = 'Release', [switch]$Dist)
$ErrorActionPreference = 'Stop'
$root = $PSScriptRoot
$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
$vs = & $vswhere -latest -products * -property installationPath
if (-not $vs) { throw 'Visual Studio with the C++ workload is required.' }
$cmakeDir = "$vs\Common7\IDE\CommonExtensions\Microsoft\CMake"
$cmake = "$cmakeDir\CMake\bin\cmake.exe"
$build = if ($Config -eq 'Release') { "$root\build" } else { "$root\build-$($Config.ToLower())" }

# Import the MSVC environment once per shell.
if (-not $env:VSCMD_VER) {
    cmd /c "`"$vs\VC\Auxiliary\Build\vcvars64.bat`" >nul && set" | ForEach-Object {
        if ($_ -match '^([^=]+)=(.*)$') { Set-Item -Path "env:$($matches[1])" -Value $matches[2] }
    }
}
$env:PATH = "$cmakeDir\Ninja;$env:PATH"
if (-not (Test-Path "$build\build.ninja")) {
    & $cmake -S $root -B $build -G Ninja "-DCMAKE_BUILD_TYPE=$Config" -DCMAKE_CXX_COMPILER=cl | Select-Object -Last 4
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
}
$jobs = [Math]::Max(2, [int]$env:NUMBER_OF_PROCESSORS - 2)
& $cmake --build $build --target $Target -j $jobs -- -k 0
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
if ($Dist) { & $cmake --install $build --prefix "$root\dist" | Select-Object -Last 1 }
