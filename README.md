# 乡音 · Xiangyin

**用普通话打字，用家乡话表达。**

> 你吃过饭了吗？ → 你个曾吃饭啊？<br>
> 你去哪儿？ → 你上哪块去？<br>
> 天哪，又下雨了！ → 么得命哦，又落雨捏！

有些话，电话里说了几十年，到了聊天框里却不知道怎么写。乡音想把这些话慢慢记下来。第一站是**江苏泰州**，从海陵一带的日常口语开始。

乡音是一个 Windows 桌面工具。继续用你习惯的输入法打普通话，选中文字，按 **Alt + T** 就能用离线词表原地改写。想试一句词表里没见过的话，还可以让本机千问或云端模型给出建议，挑好了再复制。

**[下载 Windows 64 位便携版](https://github.com/yunzhe99/xiangyin/releases/latest/download/Xiangyin-Windows-x64.zip)** · [版本说明和校验值](https://github.com/yunzhe99/xiangyin/releases/latest) · [看看这 80 条怎么写](data/phrases.tsv) · [补一句你家的说法](https://github.com/yunzhe99/xiangyin/issues/new?template=dialect.yml)

解压整个 ZIP 到可写的文件夹，双击 **Xiangyin.exe**。不用安装开发工具。第一次打开可以填自己的大模型 API，也可以点「先用离线词表」，随时从右上角「API 设置」回来。

## 先听听自己的语感

在桌面端点「盲选试读」。其他系统也可以[下载源码和盲选题](https://github.com/yunzhe99/xiangyin/archive/refs/heads/main.zip)，解压后用浏览器打开 [`examples/blind-test.html`](examples/blind-test.html)。**不用编译、装模型或登录。**

十句虚构的日常对话，每句有两种写法，左右顺序随机。先选更像家里人会说的那句，再揭晓哪句来自千问、哪句来自 GPT。选票只留在当前页面。这是之前保存的模型输出，用来试读，不能在网页里翻译新句子。

<img src="docs/xiangyin.png" width="690" alt="乡音 Windows 窗口，展示请人帮忙找充电器的普通话原文和泰州话实测样例">

## 在 Windows 上运行

首次启动就能试词表。在记事本打出「你吃过饭了吗？」，选中整句，按 **Alt + T**。想还原，60 秒内在原输入框完整选中转换结果，再按一次同样的快捷键。

| 想做什么 | 操作 | 文字去哪里 |
| --- | --- | --- |
| 边打边看，或直接替换 | 在乡音中输入，或在别处选中后按 **Alt + T** | 本机词表和句式规则，没匹配到的部分保留原文 |
| 试新句子 | 装好本机千问后，在乡音按 **Ctrl + Enter**，或在别处选中后按 **Alt + Q** | 本机生成，只预览，手动复制 |
| 用自己的大模型 | 配好接口后点「我的 API」 | 向你指定的服务商发送完整原文和公开参考资料，可能按量计费 |
| 用 Codex 订阅 | 点击「Codex 订阅」 | 通过 Codex 发送完整原文和公开参考资料，消耗订阅额度 |
| 留下自己的写法 | 点「我家这么说」修改并保存，在「我的词库」中管理 | 明文保存在程序旁的 `我的说法.json`，下次优先匹配 |

快捷键被占用时，程序会尝试加上 **Ctrl**，实际组合以窗口底部为准。每次最多 1,200 个 UTF-16 单位，多数汉字计 1。快捷键会借助剪贴板读取选区，系统剪贴板历史或同步工具也可能读到内容。请先明确选中文字，转换时保持原窗口焦点。富文本格式和剪贴板内容未必能完整恢复，遇到不兼容的编辑器可改用窗口预览。

### 可选的整句改写

**自己的 API** 适用于兼容 OpenAI Chat Completions 的服务。点「API 设置」，用 DeepSeek、千问（北京）或 OpenAI 快速填写，也可以手动填其他服务的完整 HTTPS 地址（以 `/chat/completions` 结尾）、模型名和 API Key。请按开户区域和模型权限核对地址与名称，密钥只填原值。服务商的 API 可能单独计费。

保存时不会联网。设置保存在当前用户的 Windows 凭据管理器中，可在「API 设置」里清除。程序目录的 `xiangyin.ini` 只记录是否看过首次提示。**只有点击「我的 API」才会把输入及方言资料发给你设置的平台**。程序不会读取环境变量中的密钥，也不会在 API、Codex 和本机模型之间自动切换。两种云端方式均不附加个人词库。请先用虚构短句试用。

<img src="docs/welcome.png" width="500" alt="首次启动时可选择服务商、填写模型和密钥，或跳过设置先用离线词表">

**本机千问**适合常用。下列脚本从 GitHub 和 Hugging Face 下载约 2.53 GB 的 llama.cpp 和 Qwen3-4B-Instruct-2507 量化模型，校验大小及 SHA-256 后放入程序旁的 `runtime`。请预留至少 3 GB 磁盘空间。已有同名目录时脚本会停止。

```powershell
# 便携版在 Xiangyin.exe 所在目录执行。源码构建的用户把最后的点改成 .\build\release
.\scripts\setup-local-model.ps1 -AppDir .
```

安装后可断网使用。本机模型通过回环地址运行，会参考与原文匹配的少量个人写法。可以在托盘菜单中卸载模型、释放显存。

**云端对照**需要安装 Windows 版 Codex 桌面客户端，用 ChatGPT 登录，且账号可以使用该模型。程序通过客户端附带的 CLI 发起请求，不自动切换到 API 密钥计费。不会附上个人词库文件或本地模型结果。**输入框里已有的任何私人内容都会随原文发送**，敏感文字请留在本机。全局快捷键不会触发云端转换。

想复现截图，退出已有实例后在程序目录运行 `.\Xiangyin.exe --demo`。它只展示保存的样例。切换已有结果不会再次请求模型。

## 从源码构建

普通使用可直接[下载便携版](https://github.com/yunzhe99/xiangyin/releases/latest)。参与开发时，用 **Qt 6.8.3、MinGW 13.1 64 位**和 PowerShell 5.1 或更新版本。在 Qt MinGW 命令行环境里启动 PowerShell，进入源码根目录。

```powershell
Get-Command qmake.exe, mingw32-make.exe, g++.exe, windeployqt.exe
.\scripts\build.ps1
.\build\release\Xiangyin.exe
```

## 哪些话有出处？

[公开词表](data/phrases.tsv)现有 80 条，其中 **8 条**有句子、词组或句型出处，**72 条**是参考资料拟写的，尚待逐句核实。可在[来源说明](data/SOURCES.md)中查《泰州市志》页码、海陵调查例号和其他地方用例。两个模型都在生成时参考这张表、[六节资料摘要](data/guide.txt)和三组示范，没有为乡音专门微调。发送前请核对人名、数字、否定和语气。

比如「早点回家」，如果说话人已经在家里等着，会说「早点家来」还是「早点家去」？同一个地方，不同人家的答案也可能不同。

欢迎[补一句或纠正一句](https://github.com/yunzhe99/xiangyin/issues/new?template=dialect.yml)。说说大概在哪里听到、谁在对谁说就好。字拿不准，可以用同音字暂记。Issue 是公开的，请自己编个例子，别贴真实聊天。想直接改词表或代码，见[贡献指南](CONTRIBUTING.md)和[开发与测试](docs/development.md)。

## 开源许可

乡音基于 [YoukaiCat/QTranslate](https://github.com/YoukaiCat/QTranslate/tree/bede97642f590a82e8cc652a869a674ca403deb2) 的 Windows 热键、选区和窗口处理代码开发，按 [GPL-3.0-or-later](LICENSE) 发布。上游改动和可选依赖见 [NOTICE.txt](NOTICE.txt)。仓库不包含模型权重、Codex 客户端或第三方书刊原件。
