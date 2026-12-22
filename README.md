# AnyLink · ANILINK V2 开发工具

> **当前版本处于测试阶段，不适合商用、量产或安全关键场景。** 本仓库公开原创源码供个人非商业学习和研究，本次发布不授予商业使用权。请先阅读[风险说明](#风险说明)和[授权范围](#授权范围)。
>
> **请勿使用[电源台源码](firmware/power/)给电池充电。** 充电保护尚未完成实板验证。请保持电池与负载断开，仅做离线模拟。[使用声明](firmware/power/NOTICE.md) · [历史测试记录](firmware/power/evidence/)

## 风险说明

- **烧录与调试**可能暂停目标芯片、改写 Flash 或丢失原有程序和校准数据。请先备份，在可恢复的测试板上操作。断电接线，断开电机和负载。写入中断或校验失败时，请勿运行目标程序。
- **验证范围有限。** 模拟测试无法验证实物的供电、时序或异常断电恢复能力。请查看[已测项目与待验证项目](docs/TESTS.md)，不要将测试结果当作生产验收依据。
- **电源台**保留了实验性充电逻辑。异常保护失效可能导致电池过热、起火、设备损坏或人身伤害。历史台架记录不代表当前源码已经通过安全验证。

本项目未对第三方改版、复刻板或集成产品作安全认证或商业背书。源码按现状提供，不保证适用于特定用途。本说明不排除或限制依法应承担的责任。

## 授权范围

| 内容 | 本次发布的授权 |
| --- | --- |
| [PC 上位机](host/) 和 [Web 工具](web/) 的原创源码 | 个人可为非商业学习和研究在本地复制、修改、编译和测试。未经另行授权，不得用于商业产品、生产测试、收费服务或对外再分发。 |
| [电源台](firmware/power/) 的原创部分 | 仅限研究和学习。请勿用于实际电池充电、生产或商业交付。详见[使用声明](firmware/power/NOTICE.md)。 |
| 其他文件、预编译下载包、引导程序及硬件设计 | 不另行授予商用或再分发权。官方工具和成品用户已有的正常使用权不变。 |
| 第三方代码、字体和依赖 | 沿用各自许可。参见[依赖说明](firmware/power/vendor/README.md)、文件内的版权声明和 Windows 压缩包中的 `licenses/`。 |

**许可变更。** 自本次提交起，仓库停止按 MIT 发布原创源码。历史提交 `40e1c4e` 中仅 `host/` 和 `web/` 的原创源码曾按 MIT 发布。已依该许可取得的权利不受本次变更影响。详见[当前许可声明](LICENSE)。

## 外部目标板烧录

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

> 当前官方升级清单不提供电源台。请勿将历史电源台固件用于实际充电。

## 兼容性与校验

本仓库提供 PC 工具、工作台 WCH-Link 模块、旧版 HID.2 引导文件和仅限研究与学习的[电源台应用源码](firmware/power/)。ANILINK 自身的应用由工作台分发。HID.2 只接受与内置清单匹配的应用，不能把本页的引导文件当作 OTA 应用上传。

| 项目 | 值 |
| --- | --- |
| 引导文件大小 | 6,564 字节 |
| USB 识别信息 | `1A86:FE0C` · `ELPIOC0001` |
| 应用起始偏移 | `0x1A00` |
| 设置与校准保留区 | `0xF400–0xF7FF` |
| [线上清单](https://hertzbench.cn/every-linker/hid/catalog.json) | 当前常规预设为嵌入式开发和航模调校，具体以在线清单为准 |

多个复刻板使用同一 USB 序列号，升级时请只连接一块。可用 PowerShell 执行以下命令，将结果与 [SHA256SUMS](SHA256SUMS) 比对。

```powershell
Get-FileHash .\ANILINK-V2-HID.2-boot.bin -Algorithm SHA256
```

引导文件与已验证的 V2 出厂镜像引导段逐字节一致。尚未在空白复刻板上完整测试首次烧录与升级。

本程序包含 [WCH CH32X035](https://github.com/openwch/ch32x035) 的启动和外设代码。Copyright (c) 2021 Nanjing Qinheng Microelectronics Co., Ltd. 仅用于南京沁恒微电子制造的微控制器。
