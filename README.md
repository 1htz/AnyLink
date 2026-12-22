# AnyLink · ANILINK V2 开发工具

**[PC 上位机](host/) 和 [Web 工具](web/) 的原创源码采用 [MIT 许可证](LICENSE)。** 可以商用、修改和再发布。分发副本或实质性部分时，请保留版权及许可声明。[其他文件的授权范围](#许可范围)

> **[电源台源码](firmware/power/) · [开发记录、测试表格与曲线](firmware/power/evidence/) · 仅限研究和学习**
>
> 作者仅提供实现思路，不提供任何保证、技术支持或故障处理。使用风险及后果由使用者自行承担，作者在适用法律允许的最大范围内不承担责任。请勿用于实际电池充电。[完整声明](firmware/power/NOTICE.md)

用 ANILINK 给**外部沁恒 RISC-V 目标板**下载程序，直接从这里开始。已能进工作台的 ANILINK 不需要重刷引导。

**[下载 Windows x64 免安装版](https://github.com/1htz/AnyLink/raw/refs/heads/main/downloads/ANILINK-Windows-x64.zip)**　·　[使用说明](docs/START.md)　·　[VS Code 与 EIDE](docs/IDE.md)　·　[网页功能索引](docs/WEB.md)　·　[AI 提示词与 CLI](docs/AI.md)　·　[下载校验](downloads/SHA256SUMS)

1. 安装带「WCH 烧录」的嵌入式开发版固件。断电接线，给目标板独立供电并共地。
2. 用 USB 数据线连接 ANILINK，解压后打开 `ANILINK.exe`，选接口、确认接线、识别芯片。
3. 选择你给目标板编译的 HEX 或 BIN，点击「下载并校验」。要调试源码，点「配置 VS Code / EIDE」。

也可以使用新版 [ANILINK 工作台](https://hertzbench.cn/every-linker/)。连接设备后切到「WCH 烧录」，在设备预览下方点击「进入 WCH-Link」。确认接线后即可识别外部目标、下载校验或单步。给 ANILINK 本身升级请进「设置」。如果线上仍只显示目标状态，请先用免安装版。

**测试版**。使用 ANILINK 的 HID 协议，支持本地 GDB 服务。断点采用逐指令比对。尚未完成本版本的端到端真机下载、VS Code F5 或沁恒官方工具验收。请先用可复原的测试板。[测试范围与复现](docs/TESTS.md)

## 复刻板首次安装引导程序

适用于搭载 **CH32X035G8U6** 的 ANILINK V2 复刻板。空白芯片先用下载器写入引导程序，再通过 USB 安装应用。已经能在工作台升级的板子可直接跳到第二步。

**[下载引导程序 BIN](https://github.com/1htz/AnyLink/releases/download/hid.2/ANILINK-V2-HID.2-boot.bin)**　·　**[打开 HertzBench 升级页](https://hertzbench.cn/every-linker/#ota)**　·　[校验文件](SHA256SUMS)

### 1. 首次烧录

1. 核对芯片和板型，断开电池、负载及外设。仅对空白板执行以下步骤。已使用的板子先备份原固件与校准数据，整片擦除会丢失设置。
2. 用 WCH-Link 连接目标板。在烧录工具中选择 CH32X035G8U6，加载 `ANILINK-V2-HID.2-boot.bin`，写入用户 Flash 起始位置。文件偏移为 `0x0000`，工程使用 WCH OpenOCD 地址 `0x00000000`。
3. 写入并校验，断开下载器，用 USB 数据线连接电脑。空白板此时进入恢复模式，尚无应用界面。

### 2. 安装应用固件

1. 用桌面版 Chrome 或 Edge 打开 [OTA 升级](https://hertzbench.cn/every-linker/#ota)，点击「连接设备」，选择 **ANILINK CMSIS-DAP**。首次显示「已连接恢复模式」属于正常现象。
2. 首次建议选「嵌入式开发」，点击「升级」。网页会自动下载匹配的固件并校验、写入。等待「升级完成，已重新连接」后再拔线。
3. 之后切换应用也从这里操作。若中途断开，重新连接恢复模式，从头升级。

> 「电源台」仅限研究和学习，充电异常保护仍待实板复测。请保持电池和负载断开，使用风险及后果由使用者自行承担。

## 兼容性与校验

本仓库提供 PC 工具、工作台 WCH-Link 模块、旧版 HID.2 引导文件和仅限研究与学习的[电源台应用源码](firmware/power/)。ANILINK 自身的应用由工作台分发。HID.2 只接受与内置清单匹配的应用，不能把本页的引导文件当作 OTA 应用上传。

| 项目 | 值 |
| --- | --- |
| 引导文件大小 | 6,564 字节 |
| USB 识别信息 | `1A86:FE0C` · `ELPIOC0001` |
| 应用起始偏移 | `0x1A00` |
| 设置与校准保留区 | `0xF400–0xF7FF` |
| 已核对的[线上清单](https://hertzbench.cn/every-linker/hid/catalog.json) | `2026.11.20-HID.2` 的嵌入式开发、航模调校、电源台（编号 1） |

多个复刻板使用同一 USB 序列号，升级时请只连接一块。可用 PowerShell 执行以下命令，将结果与 [SHA256SUMS](SHA256SUMS) 比对。

```powershell
Get-FileHash .\ANILINK-V2-HID.2-boot.bin -Algorithm SHA256
```

引导文件与已验证的 V2 出厂镜像引导段逐字节一致。已比对三套在线应用的长度与 SHA-256，尚未在空白复刻板上完整测试首次烧录与升级。

本程序包含 [WCH CH32X035](https://github.com/openwch/ch32x035) 的启动和外设代码。Copyright (c) 2021 Nanjing Qinheng Microelectronics Co., Ltd. 仅用于南京沁恒微电子制造的微控制器。

## 许可范围

| 内容 | 适用条款 |
| --- | --- |
| `host/` 和 `web/` 中的原创源码 | [MIT](LICENSE)，包括桌面端、命令行和浏览器端代码。 |
| [电源台](firmware/power/) | 原创部分仅限研究和学习。请勿用于实际电池充电、生产或商业交付。详见[使用声明](firmware/power/NOTICE.md)。 |
| 第三方代码、字体和依赖 | 沿用各自许可。参见[电源台依赖说明](firmware/power/vendor/README.md)、文件内的版权声明和 Windows 压缩包中的 `licenses/`。 |

根目录的 MIT 许可仅覆盖上述两个目录的原创源码。其他固件、引导程序、预编译下载包整体、硬件设计及其余文件均不在此次授权范围内。
