[CmdletBinding()]
param(
    [string]$QtPrefix = "D:\Qt\6.8.3\msvc2022_64",
    [string]$VcpkgRoot = "D:\vcpkg-current",
    [string]$VcpkgInstalledDir = "D:\vcpkg-current\installed\im-qt-client",
    [string]$BuildDir = "D:\im-qt-build\qt-proto",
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
        throw "[Qt-0 failed] Missing ${Description}: $Path"
    }
}

$repoRoot = [System.IO.Path]::GetFullPath((Join-Path $PSScriptRoot "..\.."))
$qtSourceDir = Join-Path $repoRoot "client\qt"
$vswhere = Join-Path ${env:ProgramFiles(x86)} "Microsoft Visual Studio\Installer\vswhere.exe"

Assert-FileExists -Path $vswhere -Description "vswhere"
Assert-FileExists -Path (Join-Path $QtPrefix "bin\qmake.exe") -Description "Qt qmake"
Assert-FileExists -Path (Join-Path $QtPrefix "bin\qtprotobufgen.exe") -Description "Qt Protobuf generator"
Assert-FileExists -Path (Join-Path $QtPrefix "lib\cmake\Qt6\Qt6Config.cmake") -Description "Qt6 CMake config"
Assert-FileExists -Path (Join-Path $QtPrefix "lib\cmake\Qt6Protobuf\Qt6ProtobufConfig.cmake") -Description "Qt6Protobuf CMake config"
Assert-FileExists -Path (Join-Path $VcpkgRoot "vcpkg.exe") -Description "vcpkg"
Assert-FileExists -Path (Join-Path $VcpkgRoot "scripts\buildsystems\vcpkg.cmake") -Description "vcpkg CMake toolchain"
Assert-FileExists -Path (Join-Path $VcpkgInstalledDir "x64-windows\tools\protobuf\protoc.exe") -Description "protoc"

$vsInstall = (& $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath).Trim()
if ([string]::IsNullOrWhiteSpace($vsInstall)) {
    throw "[Qt-0 failed] Visual Studio 2022 C++ x64 toolchain was not found."
}

$cmake = Join-Path $vsInstall "Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
Assert-FileExists -Path $cmake -Description "Visual Studio CMake"

$qtVersion = (& (Join-Path $QtPrefix "bin\qmake.exe") -query QT_VERSION).Trim()
if ($qtVersion -notlike "6.8.*") {
    throw "[Qt-0 failed] Expected Qt 6.8.x, actual version: $qtVersion"
}

$protoc = Join-Path $VcpkgInstalledDir "x64-windows\tools\protobuf\protoc.exe"
$protocVersion = (& $protoc --version).Trim()
$cmakeVersion = (& $cmake --version | Select-Object -First 1).Trim()

Write-Host "[Qt-0] Qt: $qtVersion"
Write-Host "[Qt-0] Protobuf: $protocVersion"
Write-Host "[Qt-0] $cmakeVersion"
Write-Host "[Qt-0] Visual Studio: $vsInstall"
Write-Host "[Qt-0] Build directory: $BuildDir"

$configureArgs = @(
    "-S", $qtSourceDir,
    "-B", $BuildDir,
    "-G", "Visual Studio 17 2022",
    "-A", "x64",
    "-DCMAKE_PREFIX_PATH=$QtPrefix",
    "-DCMAKE_TOOLCHAIN_FILE=$(Join-Path $VcpkgRoot 'scripts\buildsystems\vcpkg.cmake')",
    "-DVCPKG_INSTALLED_DIR=$VcpkgInstalledDir",
    "-DVCPKG_MANIFEST_INSTALL=OFF"
)

& $cmake @configureArgs
if ($LASTEXITCODE -ne 0) {
    throw "[Qt-0 failed] CMake configure failed with exit code $LASTEXITCODE."
}

& $cmake --build $BuildDir --config Release --parallel $BuildJobs
if ($LASTEXITCODE -ne 0) {
    throw "[Qt-0 failed] Qt protocol build failed with exit code $LASTEXITCODE."
}

$generatedSources = @(Get-ChildItem -LiteralPath $BuildDir -Filter "*.qpb.cpp" -File)
if ($generatedSources.Count -ne 9) {
    throw "[Qt-0 failed] Expected 9 generated .qpb.cpp files, actual count: $($generatedSources.Count)"
}

$protocolLibrary = Join-Path $BuildDir "Release\im_qt_proto.lib"
Assert-FileExists -Path $protocolLibrary -Description "Qt protocol static library"

Write-Host "[Qt-0 passed] Generated 9 protocol sources and linked $protocolLibrary"
