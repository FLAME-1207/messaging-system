[CmdletBinding()]
param(
    [string]$QtPrefix = "D:\Qt\6.8.3\msvc2022_64",
    [string]$VcpkgRoot = "D:\vcpkg-current",
    [string]$VcpkgInstalledDir = "D:\vcpkg-current\installed\im-qt-client",
    [string]$BuildDir = "D:\im-qt-build\qt-stability-delivery",
    [int]$BuildJobs = 2
)

Set-StrictMode -Version Latest
$ErrorActionPreference = "Stop"

function Assert-FileExists {
    param(
        [Parameter(Mandatory = $true)]
        [string]$Path,
        [Parameter(Mandatory = $true)]
        [string]$Description
    )

    if (-not (Test-Path -LiteralPath $Path -PathType Leaf)) {
        throw "[Qt client failed] Missing ${Description}: $Path"
    }
}

$repoRoot = [System.IO.Path]::GetFullPath((Join-Path $PSScriptRoot "..\.."))
$qtSourceDir = Join-Path $repoRoot "client\qt"
$vswhere = Join-Path ${env:ProgramFiles(x86)} "Microsoft Visual Studio\Installer\vswhere.exe"

Assert-FileExists -Path $vswhere -Description "vswhere"
Assert-FileExists -Path (Join-Path $QtPrefix "lib\cmake\Qt6\Qt6Config.cmake") -Description "Qt6 CMake config"
Assert-FileExists -Path (Join-Path $QtPrefix "bin\Qt6Test.dll") -Description "Qt Test runtime"
Assert-FileExists -Path (Join-Path $QtPrefix "bin\Qt6WebSockets.dll") -Description "Qt WebSockets runtime"
Assert-FileExists -Path (Join-Path $QtPrefix "lib\cmake\Qt6WebSockets\Qt6WebSocketsConfig.cmake") -Description "Qt WebSockets CMake config"
Assert-FileExists -Path (Join-Path $QtPrefix "bin\Qt6Multimedia.dll") -Description "Qt Multimedia runtime"
Assert-FileExists -Path (Join-Path $QtPrefix "lib\cmake\Qt6Multimedia\Qt6MultimediaConfig.cmake") -Description "Qt Multimedia CMake config"
Assert-FileExists -Path (Join-Path $VcpkgRoot "scripts\buildsystems\vcpkg.cmake") -Description "vcpkg CMake toolchain"
Assert-FileExists -Path (Join-Path $VcpkgInstalledDir "x64-windows\tools\protobuf\protoc.exe") -Description "protoc"

$vsInstall = (& $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath).Trim()
if ([string]::IsNullOrWhiteSpace($vsInstall)) {
    throw "[Qt client failed] Visual Studio 2022 C++ x64 toolchain was not found."
}

$cmake = Join-Path $vsInstall "Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
$ctest = Join-Path $vsInstall "Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\ctest.exe"
Assert-FileExists -Path $cmake -Description "Visual Studio CMake"
Assert-FileExists -Path $ctest -Description "Visual Studio CTest"

$configureArgs = @(
    "--fresh",
    "-S", $qtSourceDir,
    "-B", $BuildDir,
    "-G", "Visual Studio 17 2022",
    "-A", "x64",
    "-DCMAKE_PREFIX_PATH=$QtPrefix",
    "-DCMAKE_TOOLCHAIN_FILE=$(Join-Path $VcpkgRoot 'scripts\buildsystems\vcpkg.cmake')",
    "-DVCPKG_INSTALLED_DIR=$VcpkgInstalledDir",
    "-DVCPKG_MANIFEST_INSTALL=OFF",
    "-DBUILD_TESTING=ON"
)

& $cmake @configureArgs
if ($LASTEXITCODE -ne 0) {
    throw "[Qt client failed] CMake configure failed with exit code $LASTEXITCODE."
}

& $cmake --build $BuildDir --config Release --parallel $BuildJobs
if ($LASTEXITCODE -ne 0) {
    throw "[Qt client failed] Build failed with exit code $LASTEXITCODE."
}

$env:Path = "$(Join-Path $QtPrefix 'bin');$(Join-Path $VcpkgInstalledDir 'x64-windows\bin');$env:Path"
& $ctest --test-dir $BuildDir -C Release --output-on-failure
if ($LASTEXITCODE -ne 0) {
    throw "[Qt client failed] CTest failed with exit code $LASTEXITCODE."
}

$generatedSources = @(Get-ChildItem -LiteralPath $BuildDir -Filter "*.qpb.cpp" -File)
if ($generatedSources.Count -ne 9) {
    throw "[Qt client failed] Expected 9 generated protocol sources, actual count: $($generatedSources.Count)"
}

$testExecutables = @(Get-ChildItem -LiteralPath (Join-Path $BuildDir "Release") -Filter "im_qt_*_test.exe" -File)
if ($testExecutables.Count -ne 34) {
    throw "[Qt client failed] Expected 34 test programs, actual count: $($testExecutables.Count)"
}

$clientExecutable = Join-Path $BuildDir "Release\im_qt_client.exe"
Assert-FileExists -Path $clientExecutable -Description "Qt client executable"

Write-Host "[Qt-15 passed] Clean configure, full build, 34 test programs, 9 protocols and client executable verified."
