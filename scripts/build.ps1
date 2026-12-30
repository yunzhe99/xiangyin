#requires -Version 5.1
# Run from a Qt 6 MinGW environment. The normal check never calls a model.
[CmdletBinding()]
param([switch]$Check, [ValidateRange(1, 32)][int]$Jobs = 4)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$qmake = (Get-Command qmake.exe -CommandType Application).Source
$make = (Get-Command mingw32-make.exe -CommandType Application).Source
$qtBin = Split-Path -Parent $qmake
if ((& $qmake -query QT_VERSION) -notmatch '^6\.') { throw 'Qt 6 is required.' }
$target = if ($Check) { 'build-check' } else { 'build' }
$build = New-Item -ItemType Directory -Force -Path (Join-Path $root $target)
Push-Location -LiteralPath $build.FullName
try {
    $options = @('-spec', 'win32-g++', (Join-Path $root 'xiangyin.pro'))
    if ($Check) { $options += 'CONFIG+=smoke' }
    & $qmake @options
    if ($LASTEXITCODE -ne 0) { throw 'qmake failed' }
    & $make "-j$Jobs" -s
    if ($LASTEXITCODE -ne 0) { throw 'Compilation failed' }

    if ($Check) {
        $oldPlatform = $env:QT_QPA_PLATFORM
        try {
            $env:QT_QPA_PLATFORM = 'offscreen'
            $process = Start-Process -FilePath '.\release\XiangyinChecks.exe' -WindowStyle Hidden -PassThru
            if (!$process.WaitForExit(60000)) {
                $process.Kill()
                throw 'Check timed out'
            }
            if (Test-Path -LiteralPath 'checks.txt') { Get-Content -Encoding UTF8 -LiteralPath 'checks.txt' }
            if ($process.ExitCode -ne 0) { throw "Check failed with exit code $($process.ExitCode)" }
        } finally {
            $env:QT_QPA_PLATFORM = $oldPlatform
        }
    } else {
        $exe = Join-Path $build.FullName 'release\Xiangyin.exe'
        & (Join-Path $qtBin 'windeployqt.exe') --release --compiler-runtime --no-translations --no-opengl-sw $exe
        if ($LASTEXITCODE -ne 0) { throw 'Qt deployment failed' }
        Write-Output "Built $exe"
    }
} finally {
    Pop-Location
}
