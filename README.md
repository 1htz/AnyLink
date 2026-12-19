# AnyLink · ANILINK V2 引导程序

适用于搭载 **CH32X035G8U6** 的 ANILINK V2 复刻板。空白芯片先用下载器写入引导程序，再通过 USB 安装应用。已经能在工作台升级的板子可直接跳到第二步。

**[下载引导程序 BIN](https://github.com/1htz/AnyLink/releases/download/hid.2/ANILINK-V2-HID.2-boot.bin)**　·　**[打开 HertzBench 升级页](https://hertzbench.cn/every-linker/#ota)**　·　[校验文件](SHA256SUMS)

## 1. 首次烧录

1. 核对芯片和板型，断开电池、负载及外设。仅对空白板执行以下步骤。已使用的板子先备份原固件与校准数据，整片擦除会丢失设置。
2. 用 WCH-Link 连接目标板。在烧录工具中选择 CH32X035G8U6，加载 `ANILINK-V2-HID.2-boot.bin`，写入用户 Flash 起始位置。文件偏移为 `0x0000`，工程使用 WCH OpenOCD 地址 `0x00000000`。
3. 写入并校验，断开下载器，用 USB 数据线连接电脑。空白板此时进入恢复模式，尚无应用界面。

## 2. 安装应用固件

1. 用桌面版 Chrome 或 Edge 打开 [OTA 升级](https://hertzbench.cn/every-linker/#ota)，点击「连接设备」，选择 **ANILINK CMSIS-DAP**。首次显示「已连接恢复模式」属于正常现象。
2. 首次建议选「嵌入式开发」，点击「升级」。网页会自动下载匹配的固件并校验、写入。等待「升级完成，已重新连接」后再拔线。
3. 之后切换应用也从这里操作。若中途断开，重新连接恢复模式，从头升级。

> 「电源台」的充电异常保护仍待实板复测。首次验证请保持电池和负载断开。

## 兼容性与校验

本仓库仅提供引导程序二进制。应用由工作台分发。HID.2 只接受与内置清单匹配的应用，不能把本页的引导文件当作 OTA 应用上传。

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
