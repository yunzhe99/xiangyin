#requires -Version 5.1
# 可选本机千问。下载约 2.53 GB，建议预留 3 GB。不会覆盖现有 runtime。
# 在源码目录运行 .\scripts\setup-local-model.ps1 -AppDir .\build\release
[CmdletBinding()]
param([Parameter(Mandatory = $true)][string]$AppDir)

$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'
$app = Get-Item -LiteralPath $AppDir
if ($app -isnot [System.IO.DirectoryInfo]) { throw 'AppDir 必须是 Xiangyin.exe 所在的目录。' }
$target = Join-Path $app.FullName 'runtime'
if (Test-Path -LiteralPath $target) { throw "已存在 $target，请先检查并另行备份。未下载或覆盖文件。" }

function Receive-XiangyinAsset {
    param([string]$Url, [string]$Path, [long]$Size, [string]$Sha256)
    Write-Host "正在下载并校验 $([System.IO.Path]::GetFileName($Path))"
    Invoke-WebRequest -Uri $Url -OutFile $Path -UseBasicParsing
    if ((Get-Item -LiteralPath $Path).Length -ne $Size -or
        (Get-FileHash -LiteralPath $Path -Algorithm SHA256).Hash -ne $Sha256) {
        throw "文件大小或 SHA-256 不符，已停止安装。$Path"
    }
}

$stage = Join-Path $app.FullName ('.xiangyin-setup-' + [guid]::NewGuid().ToString('N'))
$zip = Join-Path $stage 'llama.zip'
$model = 'Qwen3-4B-Instruct-2507-Q4_K_M.gguf'
Add-Type -AssemblyName System.IO.Compression.FileSystem
New-Item -ItemType Directory -Path $stage | Out-Null
try {
    Receive-XiangyinAsset 'https://github.com/ggml-org/llama.cpp/releases/download/b13801/llama-b13801-bin-win-vulkan-x64.zip' $zip 31226274 '302b14a070213d5d51ffa39feb1ca55e1036f3a86ca02278d364af42b5b481a1'
    $files = @(
        'ggml-base.dll', 'ggml-vulkan.dll', 'ggml.dll', 'libomp.dll', 'LICENSE-LLVM-OpenMP',
        'llama-common.dll', 'llama-server-impl.dll', 'llama-server.exe', 'llama.dll', 'mtmd.dll'
    )
    foreach ($cpu in 'alderlake','cannonlake','cascadelake','cooperlake','haswell','icelake',
                      'ivybridge','piledriver','sandybridge','sapphirerapids','skylakex','sse42','x64','zen4') {
        $files += "ggml-cpu-$cpu.dll"
    }
    $archive = [System.IO.Compression.ZipFile]::OpenRead($zip)
    try {
        foreach ($name in $files) {
            $entry = $archive.GetEntry($name)
            if (-not $entry) { throw "压缩包缺少 $name" }
            [System.IO.Compression.ZipFileExtensions]::ExtractToFile($entry, (Join-Path $stage $name))
        }
    } finally { $archive.Dispose() }
    Remove-Item -LiteralPath $zip
    Receive-XiangyinAsset "https://huggingface.co/unsloth/Qwen3-4B-Instruct-2507-GGUF/resolve/a06e946bb6b655725eafa393f4a9745d460374c9/$model" (Join-Path $stage $model) 2497281120L '3605803b982cb64aead44f6c1b2ae36e3acdb41d8e46c8a94c6533bc4c67e597'

    # 在同一父目录内改名。下载期间若其他程序创建了 runtime，Move 会失败。
    $ready = Get-Item -LiteralPath $stage
    if ($ready.Parent.FullName -ne $app.FullName -or $ready.LinkType -or
        [System.IO.Path]::GetDirectoryName($target) -ne $app.FullName) { throw '安装目录已改变。' }
    [System.IO.Directory]::Move($ready.FullName, $target)
    Write-Host "已安装到 $target。打开乡音，点击「本机千问 4B」。"
} catch {
    Write-Warning "未完成安装。临时文件保留在 $stage，检查后可自行清理。"
    throw
}
