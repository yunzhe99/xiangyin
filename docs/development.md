# 开发与测试

按 [README](../README.md) 准备 Windows x64 的 Qt 6 MinGW 环境。以下命令从仓库根目录运行。

## 改动从哪里开始

| 目录或文件 | 用途 |
| --- | --- |
| [src/dialect](../src/dialect) | `phrasetable.cpp` 校验词表，`engine.cpp` 做本地匹配，`prompt.h` 组织给模型的资料和例子 |
| [data](../data) | 公开词表、资料摘要和来源。修改后要重新构建 |
| [src/app](../src/app) | 快捷键替换与还原、本地模型进程、Codex 调用 |
| [src/ui](../src/ui) | 窗口预览、结果切换、个人词库 |
| [src/core](../src/core) 和 [src/platform](../src/platform) | 快捷键序列、Win32 热键、选区和窗口操作 |
| [examples](../examples) | 独立盲选页和桌面演示用的已存输出，随 [data.qrc](../data.qrc) 嵌入 |
| [tests](../tests) | 独立检查程序，仅在 qmake 的 `CONFIG+=smoke` 目标中编译 |

### 不用模型的检查

```powershell
.\scripts\build.ps1 -Check
```

脚本在 `build-check` 下构建并以 Qt 离屏模式运行 `release\XiangyinChecks.exe`。不注册全局快捷键，不需要登录或模型。检查包括逐条词表及标点、重复和残缺行、提示词是否包含全部词条、内置示例、长度上限和临时个人词库的增删、搜索、重载。退出码为 0 表示通过，报告见 `build-check\checks.txt`。

普通构建用 `.\scripts\build.ps1`，产物在 `build\release`。两个脚本入口都支持 `-Jobs 2` 调整编译并发数。代码格式见 [根目录的 clang-format 配置](../.clang-format)。

默认检查也使用内存中的假凭据和模拟 HTTP 响应，验证首次设置、跳过、清除、鉴权头、请求内容、取消和异常处理。不会读写 Windows 凭据，也不代表真实服务商已通过测试。

### Windows 便携包

正式构建完成后，运行 `.\scripts\package-windows.ps1 -LicenseDir .\licenses -OutDir .\dist`。请准备与构建工具链一致的许可文件。相同版本的 Qt 和 MinGW 可使用已发布便携包中的 `licenses` 目录，完整清单见[打包脚本](../scripts/package-windows.ps1)。脚本核对可执行文件版本，按清单复制运行库、公开资料和说明，输出 ZIP 和 SHA-256 校验值。发布前要在没有开发环境路径的干净目录中验证解压、首次提示及离线转换。

### 按需运行的检查

以下参数只供测试程序使用。可在 Qt 环境中进入 `build-check`，用 PowerShell 的 `Start-Process -FilePath .\release\XiangyinChecks.exe -ArgumentList 'desktop' -Wait -PassThru` 等待进程退出，检查返回对象的 `ExitCode`。请先阅读对应的影响。

| 参数 | 影响和检查范围 |
| --- | --- |
| `desktop`、`desktop native` | 在临时 Qt 或 Win32 编辑框中模拟键鼠操作，涉及前台焦点、全局热键和剪贴板。先退出常驻的乡音并暂停其他操作。报告在 `hotkeys.txt` |
| `desktop preview` | 在临时编辑框检查预览快捷键是否取到选区，和上面一样会占用前台与剪贴板 |
| `model local.jsonl`、`live-panel` | 实际加载本机千问，分别测六句虚构输入、面板取消和结果切换 |
| `cmp local output.jsonl 0 1` | 从第 0 题开始对 1 道盲选题运行千问。最后两项为从 0 开始的下标和数量，共 10 题 |
| `cmp codex cloud.jsonl 0 1` | **联网并消耗订阅额度**，将所选虚构题目和公开资料发送给 Codex |
| `cloud-panel panel.jsonl` | **联网并消耗订阅额度**，通过面板实际调用两个模型 |

使用本机模型时，测试程序在自己的可执行文件旁找 `runtime`，即 `build-check\release\runtime`。JSONL 输出应使用新的文件名，保留在本机。默认检查不会执行上述可选步骤。

盲选页使用两批生成的千问结果和同一组题目的 Codex 结果。模型参考了相同的公开词表、摘要和三组示范，调用协议与模型自带指令有所不同。部分题目与参考资料相近，试读不能证明某个模型更懂泰州话，也不能单独衡量资料带来的提升。
