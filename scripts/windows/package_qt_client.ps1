[CmdletBinding()]
param(
    [string]$QtPrefix = "D:\Qt\6.8.3\msvc2022_64",
    [string]$BuildDir = "D:\im-qt-build\qt-stability-delivery-final",
    [string]$OutputRoot = "D:\im-qt-package",
    [string]$Version = "0.15"
)

Set-StrictMode -Version Latest
$ErrorActionPreference = "Stop"

function Assert-Leaf {
    param(
        [Parameter(Mandatory = $true)][string]$Path,
        [Parameter(Mandatory = $true)][string]$Description
    )
    if (-not (Test-Path -LiteralPath $Path -PathType Leaf)) {
        throw "[Qt package failed] Missing ${Description}: $Path"
    }
}

function Assert-Directory {
    param(
        [Parameter(Mandatory = $true)][string]$Path,
        [Parameter(Mandatory = $true)][string]$Description
    )
    if (-not (Test-Path -LiteralPath $Path -PathType Container)) {
        throw "[Qt package failed] Missing ${Description}: $Path"
    }
}

$clientExecutable = Join-Path $BuildDir "Release\im_qt_client.exe"
$deployTool = Join-Path $QtPrefix "bin\windeployqt.exe"
$vswhere = Join-Path ${env:ProgramFiles(x86)} "Microsoft Visual Studio\Installer\vswhere.exe"
Assert-Leaf -Path $clientExecutable -Description "Release client executable"
Assert-Leaf -Path $deployTool -Description "windeployqt"
Assert-Leaf -Path $vswhere -Description "vswhere"

$packageName = "im_qt_client-$Version-windows-x64"
$packageDirectory = Join-Path $OutputRoot $packageName
$archivePath = Join-Path $OutputRoot "$packageName.zip"
if ((Test-Path -LiteralPath $packageDirectory) -or
    (Test-Path -LiteralPath $archivePath)) {
    throw "[Qt package failed] Output already exists; move it away first: $packageName"
}

New-Item -ItemType Directory -Path $packageDirectory -Force | Out-Null
Copy-Item -LiteralPath $clientExecutable -Destination $packageDirectory

& $deployTool --release --compiler-runtime --dir $packageDirectory `
    (Join-Path $packageDirectory "im_qt_client.exe")
if ($LASTEXITCODE -ne 0) {
    throw "[Qt package failed] windeployqt exited with code $LASTEXITCODE"
}

$vsInstall = (& $vswhere -latest -products * `
    -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 `
    -property installationPath).Trim()
if ([string]::IsNullOrWhiteSpace($vsInstall)) {
    throw "[Qt package failed] Visual Studio C++ x64 toolchain was not found."
}
$redistRoot = Join-Path $vsInstall "VC\Redist\MSVC"
$redistDirectory = Get-ChildItem -LiteralPath $redistRoot -Directory |
    Sort-Object Name -Descending |
    ForEach-Object { Join-Path $_.FullName "x64\Microsoft.VC143.CRT" } |
    Where-Object { Test-Path -LiteralPath $_ -PathType Container } |
    Select-Object -First 1
if ([string]::IsNullOrWhiteSpace($redistDirectory)) {
    throw "[Qt package failed] MSVC x64 redistributable directory was not found."
}
Copy-Item -Path (Join-Path $redistDirectory "*.dll") `
    -Destination $packageDirectory -Force

$requiredFiles = @(
    "im_qt_client.exe",
    "Qt6Core.dll",
    "Qt6Gui.dll",
    "Qt6Widgets.dll",
    "Qt6Network.dll",
    "Qt6WebSockets.dll",
    "Qt6Multimedia.dll",
    "platforms\qwindows.dll",
    "msvcp140.dll",
    "vcruntime140.dll",
    "vcruntime140_1.dll"
)
foreach ($relativePath in $requiredFiles) {
    Assert-Leaf -Path (Join-Path $packageDirectory $relativePath) `
        -Description $relativePath
}
Assert-Directory -Path (Join-Path $packageDirectory "multimedia") `
    -Description "Qt Multimedia plugin directory"

$previousPath = $env:Path
try {
    $env:Path = "$packageDirectory;$env:Path"
    Push-Location $packageDirectory
    try {
        & ".\im_qt_client.exe" --self-check
        if ($LASTEXITCODE -ne 0) {
            throw "[Qt package failed] Portable self-check exited with code $LASTEXITCODE"
        }
    } finally {
        Pop-Location
    }
} finally {
    $env:Path = $previousPath
}

$manifestPath = Join-Path $packageDirectory "SHA256SUMS.txt"
$rootWithSeparator = $packageDirectory.TrimEnd('\') + '\'
$manifestLines = Get-ChildItem -LiteralPath $packageDirectory -File -Recurse |
    Sort-Object FullName |
    ForEach-Object {
        $relative = $_.FullName.Substring(
            $rootWithSeparator.Length).Replace('\', '/')
        $hash = (Get-FileHash -LiteralPath $_.FullName -Algorithm SHA256).Hash.ToLowerInvariant()
        "$hash  $relative"
    }
[System.IO.File]::WriteAllLines(
    $manifestPath, $manifestLines, [System.Text.UTF8Encoding]::new($false))

Compress-Archive -LiteralPath $packageDirectory -DestinationPath $archivePath
Assert-Leaf -Path $archivePath -Description "portable zip archive"

$validationDirectory = Join-Path $OutputRoot (
    ".verify-" + [System.Guid]::NewGuid().ToString("N"))
$resolvedOutputRoot = [System.IO.Path]::GetFullPath($OutputRoot).TrimEnd('\') + '\'
$resolvedValidation = [System.IO.Path]::GetFullPath($validationDirectory)
if (-not $resolvedValidation.StartsWith(
        $resolvedOutputRoot, [System.StringComparison]::OrdinalIgnoreCase)) {
    throw "[Qt package failed] Validation directory escaped output root."
}
try {
    Expand-Archive -LiteralPath $archivePath -DestinationPath $validationDirectory
    $expandedPackage = Join-Path $validationDirectory $packageName
    $expandedExecutable = Join-Path $expandedPackage "im_qt_client.exe"
    Assert-Leaf -Path $expandedExecutable -Description "expanded portable executable"
    Push-Location $expandedPackage
    try {
        & $expandedExecutable --self-check
        if ($LASTEXITCODE -ne 0) {
            throw "[Qt package failed] Expanded self-check exited with code $LASTEXITCODE"
        }
    } finally {
        Pop-Location
    }
} finally {
    if (Test-Path -LiteralPath $validationDirectory) {
        Remove-Item -LiteralPath $validationDirectory -Recurse -Force
    }
}

Write-Host "[Qt-15 package passed] Directory: $packageDirectory"
Write-Host "[Qt-15 package passed] Archive: $archivePath"
Write-Host "[Qt-15 package passed] Manifest: $manifestPath"
