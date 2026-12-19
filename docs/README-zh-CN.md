# NeuralNote 2.2.1 简体中文版

本分支提供 NeuralNote v2.2.1 的 Windows x64 独立桌面中文版，可以与官方版并存。默认使用简体中文，内置中文字体，支持中英文切换和模型目录迁移。音频转录、播放与 MIDI 导出沿用上游实现。 [官方 v2.2.1](https://github.com/DamRsn/NeuralNote/releases/tag/v2.2.1) · [English README](../README.md)

## 安装、运行和回滚

运行构建生成的 `NeuralNote-2.2.1-zh-CN-Windows-x64-Setup.exe`，从开始菜单打开 **NeuralNote zh-CN**。安装器默认安装到当前用户目录，无需管理员权限。使用便携版时，解压后直接启动 `NeuralNote zh-CN.exe`。

主界面右上角的齿轮菜单 → **界面语言** 可选简体中文或英语，重启程序后生效。Windows 原生文件对话框随系统显示语言。音频设备名、驱动名和部分底层诊断信息保留原文。

要移除中文版，在 Windows 的「已安装的应用」中卸载 **NeuralNote zh-CN**，或删除便携版的解压目录。卸载会保留设置、模型、录音和已导出的文件。

## 转录音频

1. 点击顶部的模型按钮，选择或下载一个转录模型。
2. 导入或拖入音频。可在左侧指定要转录的乐器，也可使用自动识别。
3. 点击 **开始转录**。可在齿轮菜单的 **计算设备** 中选择自动、Vulkan GPU 或 CPU。
4. 播放并试听结果。完成后点击 **导出 MIDI**，或通过 **拖出 MIDI** 把结果拖到数字音频工作站。

## 模型和个人数据

- 中文版的默认模型目录是 `%APPDATA%\NeuralNote zh-CN\models`。程序按文件名和大小识别兼容 GGUF，优先使用中文版目录，也可以读取同一 Windows 用户的原版缓存 `%APPDATA%\NeuralNote\models`。原版缓存中的文件由原版管理。
- 点击顶部的模型按钮，再选 **更改模型文件夹…**，选好目录后点击 **迁移模型**。程序会复制并校验已下载模型和可续传文件，切换成功后清理旧文件。取消或遇到内容不同的同名文件时，继续使用原目录。**打开模型文件夹** 会打开当前目录的实际位置。
- 可把校验通过的兼容模型直接放入当前模型目录。安装包和便携包均不包含模型。 [模型文件名、大小和 SHA-256](../Lib/Model/ModelManifest.h)
- 设置、录音和日志保存在 `%APPDATA%\NeuralNote zh-CN`。更改模型文件夹只迁移模型和可续传文件。
- 用其他目录隔离测试时，可在启动进程前设置绝对路径环境变量 `NEURALNOTE_ZHCN_DATA_DIR`。这会重定向中文版自身的配置、模型下载路径、录音及日志。

## 从源码重建

基线是官方标签 `v2.2.1`，提交 `c24e34beba602a9628951b9400b33f41577e462a`。固定依赖为 JUCE `91ad83ae34a81e0833b1a2b0866f54846370ae53`、MuScriptor `6edb16425d1d6b4c2a13f062659777066a2424c9`、ggml `b01bbb837ebb3a211e133566324fa7631ee723de`。保持分支基于此标签，子模块按父仓库提交检出。

```powershell
git clone --branch zh-CN --recurse-submodules https://github.com/Nightended/NeuralNote.git
cd NeuralNote
pwsh -File .\Tools\build_zhcn_windows.ps1 -VulkanSdk 'C:\VulkanSDK\1.4.363.0'
pwsh -File .\Tools\package_zhcn_windows.ps1
```

构建脚本检查 Git、CMake 3.24+、Ninja、MSVC x64 库、LLVM、Windows SDK 和 Vulkan。可通过参数指定已有工具的路径。官方 Windows 流程使用 LLVM 22.1.8 和 Vulkan SDK 1.4.363.0。构建只生成独立版，启用 Vulkan、多级 x86 CPU 回退和 ASIO。CMake 在音色库缺失时按上游脚本生成 `NeuralNote_GM.sf3`。这是 MIDI 合成播放的音色库。

打包脚本将产物放到 `build-zhcn/release`，可选用 Inno Setup 生成安装程序。用 `-InnoCompiler` 指定 `ISCC.exe`，用 `-ChineseMessages` 提供 Inno Setup 的简体中文消息文件。构建目录默认为 `build-zhcn/standalone`。 [构建脚本](../Tools/build_zhcn_windows.ps1) · [打包脚本](../Tools/package_zhcn_windows.ps1)

## 验证范围

已在 Windows 11 x64 上验证程序启动、安装与卸载、中英文界面渲染、模型迁移、同名冲突保护和取消。迁移后的 Small 模型在 NVIDIA GeForce RTX 3050 Ti Laptop GPU 的 Vulkan 后端完成了 15 秒 WAV 转录，生成 439 个音符，导出的 MIDI 已成功读回。

## 更新译文

简体中文词条位于 `NeuralNote/Assets/Locales/zh-CN.txt`。用 JUCE `TRANS` 标记 UI 字符串，保留 `{count}` 等占位符。修改了中文词条后，用 Python 的 fontTools 更新随程序嵌入的字体子集，再重新构建。字体源自 Noto Sans SC，来源版本和校验值记录在生成脚本中。字体授权文件与便携包一并提供。

```powershell
python Tools/subset_zhcn_font.py build-zhcn/font-source
```
