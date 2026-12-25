# Configures and builds Ashen Veil with the CMake/Ninja bundled in Visual Studio.
# Usage: .\build.ps1 [-Target AshenVeil|worldgen|assetgen|all] [-Config Release|Debug] [-Dist] [-Installer]
param([string]$Target = 'all', [string]$Config = 'Release', [switch]$Dist, [switch]$Installer)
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
if ($Dist -or $Installer) {
    & $cmake --install $build --prefix "$root\dist" | Select-Object -Last 1
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
}
if ($Installer) {
    if ($Target -ne 'AshenVeil') { throw 'Use -Target AshenVeil when building the installer.' }
    $iscc = Get-Command 'ISCC.exe' -ErrorAction SilentlyContinue
    $isccPath = if ($iscc) { $iscc.Source } else { $null }
    if (-not $isccPath) {
        $isccCandidates = @(
            "${env:ProgramFiles(x86)}\Inno Setup 6\ISCC.exe",
            "$env:ProgramFiles\Inno Setup 6\ISCC.exe",
            "$env:LOCALAPPDATA\Programs\Inno Setup 6\ISCC.exe"
        )
        $isccPath = $isccCandidates | Where-Object { Test-Path -LiteralPath $_ } | Select-Object -First 1
    }
    if (-not (Test-Path $isccPath)) { throw 'Inno Setup 6 is required. Install it, then rerun with -Installer.' }
    & $isccPath "$root\installer\AshenVeil.iss"
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
}
