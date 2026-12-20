# SmartTaskbar

让 Windows 11 透明任务栏上的时间和系统图标保持清晰。打开白色窗口时，浅色背景上的字会变黑。切回深色壁纸时，字会变白。各个图标按所在位置的亮度独立调整，无需切换系统主题。

**[下载 SmartTaskbar.exe](https://github.com/Chenirop/SmartTaskbar/releases/latest/download/SmartTaskbar.exe)** · [版本记录与校验值](https://github.com/Chenirop/SmartTaskbar/releases)

## 安装与启动

1. 确认电脑使用 Windows 11 22H2 或更新版本、x64 处理器和原生任务栏。实机测试环境为 Windows 11 25H2（26200）双屏。
2. 从上方链接下载单文件便携版，保存到固定位置。无需安装 Windhawk 或 TranslucentTB。若已有其他任务栏美化工具在运行，请先退出。
3. 双击 `SmartTaskbar.exe`。默认开启透明和自动变色。想保留原来的任务栏背景时，关闭面板里的“透明任务栏”即可。

> 程序通过 Windows XAML 诊断接口在资源管理器中加载组件。部分系统版本、第三方任务栏或管理策略可能不兼容。测试中曾遇到重新连接时资源管理器短暂重启。若反复出现，请退出程序，并在 [Issues](https://github.com/Chenirop/SmartTaskbar/issues) 中提供 Windows 版本和复现步骤。

## 使用与卸载

- 在面板中可以暂停全部效果，也可以只关闭透明。时钟、日期、展开箭头、键盘、输入法、无线网络、音量和可识别的 Windows 更新图标按各自的背景切换黑白，彩色状态标记保留原样。其他应用的图标不统一染色。
- 点右上角关闭按钮会收起到系统托盘。再次打开程序，或单击托盘图标即可显示设置。面板的“退出程序”和右键托盘菜单的“退出 SmartTaskbar”都会停止取样并恢复原有外观。
- 默认不注册服务、不开机启动。首次运行会校验并将随程序携带的 x64 任务栏组件缓存到 `%LOCALAPPDATA%\SmartTaskbar\3`，只使用 Windows 的原生 XAML 接口和系统自带的 .NET Framework。运行时无需网络或符号文件。
- 任务栏展开时按约 180 毫秒的间隔在工作线程上测量局部亮度，不保存屏幕图像。单个图标或一行文字覆盖亮暗交界时取中位亮度。高对比度模式下暂停。
- Windows 可能在资源管理器进程内保留已停用组件的文件映射。彻底移除时先退出，删除 EXE 即可。如需清理缓存，可在下次登录后删除上述 SmartTaskbar 3 缓存文件夹。

## 源代码和许可

托盘菜单的“导出源码与许可”会保存本项目的可构建源码。也可使用 `SmartTaskbar.exe --export-source`。本项目以 GPL-3.0-only 发布，见 COPYING。部分代码源自 StillDialing 的 [Adaptive Tray Contrast 0.3.16](https://github.com/ramensoftware/windhawk-mods/blob/main/mods/adaptive-tray-contrast.wh.cpp)，已改为独立 XAML 诊断组件和异步局部采样，增加了可恢复的透明及状态图标处理。LLVM 运行库许可见 LLVM-LICENSE.txt。

## 源码构建

图标采用铅笔勾线风格，由 SmartTaskbar 的首字母 S 和一条带三个按钮的任务栏组成。构建时加上 `-RefreshIcon` 可从 `Monogram.cs` 重新生成多尺寸 `app.ico` 和深浅背景预览。

在 Windows x64 上使用 PowerShell 7、.NET SDK 8 或更新版、.NET Framework 4.8、包含 C++/WinRT 头文件和静态 libc++ 运行库的 LLVM-MinGW 工具链（构建时使用 Clang 20）。在本目录运行以下命令，将路径换为实际的编译器路径。

```powershell
./build.ps1 -Compiler 'C:\llvm-mingw\bin\clang++.exe'
```

只需分发 `out\SmartTaskbar.exe`。程序内嵌编译后的组件和源码归档。命令行参数包括 `--quiet`（直接进入托盘）和 `--exit`（退出本会话中的 SmartTaskbar 独立版）。

本地测试可用 `status.ps1` 检查控件计数。`out\Check.exe` 为专用测试程序，先退出 SmartTaskbar 再用。它会短暂启用、暂停并还原任务栏。`out\ClockTest.exe` 是按开发机的主屏布局校准的显示测试，仅适用于该布局，默认等待任务栏自然展开。使用 `--hover` 会在指针空闲时尝试悬停底边并在测试后还原未移动的指针。

注：该程序由GPT-6.3 Astra生成
