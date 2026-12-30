#requires -Version 5.1
# Run scripts/build.ps1 first. -LicenseDir holds the license files for the
# deployed Qt 6.8.3 / MinGW 13.1 toolchain. -OutDir should be a new directory.
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$LicenseDir,
    [Parameter(Mandatory = $true)][string]$OutDir
)
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.IO.Compression
Add-Type -AssemblyName System.IO.Compression.FileSystem

$root = Split-Path -Parent $PSScriptRoot
$bin = Join-Path $root 'build\release'
$licenses = (Get-Item -LiteralPath $LicenseDir).FullName
$dest = [IO.Directory]::CreateDirectory($ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($OutDir)).FullName
$zip = Join-Path $dest 'Xiangyin-Windows-x64.zip'
$sums = Join-Path $dest 'SHA256SUMS.txt'
if ((Test-Path -LiteralPath $zip) -or (Test-Path -LiteralPath $sums)) {
    throw 'Output already exists. Choose a fresh -OutDir.'
}
$project = [IO.File]::ReadAllText((Join-Path $root 'xiangyin.pro'))
$version = [regex]::Match($project, '(?m)^VERSION\s*=\s*(\d+\.\d+\.\d+)\s*$').Groups[1].Value
$exe = Get-Item -LiteralPath (Join-Path $bin 'Xiangyin.exe')
if (!$version -or $exe.VersionInfo.FileVersion -ne "$version.0") {
    throw 'Build version does not match xiangyin.pro. Rebuild the Windows application.'
}

# Never enumerate deployment directories. They may contain personal phrases,
# credentials, debug files or a multi-gigabyte model.
$files = [ordered]@{}
foreach ($name in @(
    'Xiangyin.exe', 'Qt6Core.dll', 'Qt6Gui.dll', 'Qt6Network.dll', 'Qt6Widgets.dll',
    'libgcc_s_seh-1.dll', 'libstdc++-6.dll', 'libwinpthread-1.dll',
    'platforms/qwindows.dll', 'tls/qschannelbackend.dll'
)) { $files[$name] = Join-Path $bin $name }

foreach ($name in @(
    'LGPL-3.0.txt', 'qtbase-6.8.3.spdx', 'gcc/COPYING', 'gcc/COPYING.LIB',
    'gcc/COPYING.RUNTIME', 'gcc/COPYING3', 'gcc/COPYING3.LIB', 'mingw-w64/COPYING',
    'mingw-w64/COPYING.MinGW-w64-runtime.txt', 'mingw-w64/COPYING.MinGW-w64.txt',
    'mingw-w64/ddk-readme.txt', 'mingw-w64/direct-x-COPYING.lib',
    'mingw-w64/direct-x-readme.txt', 'mingw-w64/DISCLAIMER', 'mingw-w64/DISCLAIMER.PD',
    'winpthreads/COPYING'
)) { $files["licenses/$name"] = Join-Path $licenses $name }

foreach ($name in @(
    'LICENSE', 'NOTICE.txt', 'examples/blind-test.html', 'scripts/setup-local-model.ps1',
    'data/SOURCES.md', 'data/guide.txt', 'data/phrases.tsv', 'CONTRIBUTING.md', 'README.md'
)) { $files[$name] = Join-Path $root $name }

foreach ($path in $files.Values) {
    $item = Get-Item -LiteralPath $path
    if ($item.PSIsContainer -or !$item.Length -or ($item.Attributes -band [IO.FileAttributes]::ReparsePoint)) {
        throw "Expected a nonempty regular file at $path"
    }
}
$intro = [IO.File]::ReadAllText((Join-Path $root 'docs/windows.txt'))
$notice = @"
Xiangyin $version for Windows x64
This binary distribution supplements the source notices in NOTICE.txt.
Xiangyin is licensed under GPL version 3 or later. See LICENSE.
Corresponding source, build scripts and upstream attribution
https://github.com/yunzhe99/xiangyin/archive/refs/tags/v$version.zip
https://github.com/yunzhe99/xiangyin/releases/tag/v$version

Qt 6.8.3, Copyright (C) The Qt Company Ltd. and other contributors.
Qt Core, Gui, Network, Widgets and the Windows platform and Schannel
plugins are dynamically linked under LGPL version 3. Compatible modified
libraries may replace the included DLLs. See licenses/LGPL-3.0.txt,
LICENSE and the component inventory in licenses/qtbase-6.8.3.spdx.
The corresponding Qt Base sources are available at
https://download.qt.io/archive/qt/6.8/6.8.3/submodules/qtbase-everywhere-src-6.8.3.tar.xz

MinGW-w64 and GCC 13.1.0 runtime libraries
libgcc_s_seh-1.dll, libstdc++-6.dll and libwinpthread-1.dll
See licenses/gcc (including the GCC Runtime Library Exception),
licenses/mingw-w64 and licenses/winpthreads.

Optional model weights, llama.cpp and Codex are not bundled.
"@

function Add-XiangyinText {
    param([string]$Name, [string]$Text, [bool]$Bom = $false)
    $entry = $archive.CreateEntry("Xiangyin/$Name")
    $writer = [IO.StreamWriter]::new($entry.Open(), [Text.UTF8Encoding]::new($Bom))
    try { $writer.Write(($Text -replace '\r?\n', [Environment]::NewLine)) }
    finally { $writer.Dispose() }
}
$archive = [IO.Compression.ZipFile]::Open($zip, [IO.Compression.ZipArchiveMode]::Create, [Text.Encoding]::UTF8)
try {
    foreach ($pair in $files.GetEnumerator()) {
        [void][IO.Compression.ZipFileExtensions]::CreateEntryFromFile(
            $archive, $pair.Value, "Xiangyin/$($pair.Key)", [IO.Compression.CompressionLevel]::Optimal)
    }
    Add-XiangyinText '先读我.txt' $intro $true
    Add-XiangyinText 'qt.conf' "[Paths]`nPrefix=.`nPlugins=.`n"
    Add-XiangyinText 'BINARY-NOTICE.txt' $notice
} finally { $archive.Dispose() }
$hash = (Get-FileHash -LiteralPath $zip -Algorithm SHA256).Hash.ToLowerInvariant()
[IO.File]::WriteAllText($sums, "$hash  Xiangyin-Windows-x64.zip" + [Environment]::NewLine, [Text.Encoding]::ASCII)
Write-Output "Built $zip"
Write-Output "SHA-256  $hash"
