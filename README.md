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
| [PC 上位机](host/)、[Web 工具](web/) 和 [HID.3 引导](firmware/hid3/)的原创源码 | 个人可为非商业学习和研究在本地复制、修改、编译和测试。未经另行授权，不得用于商业产品、生产测试、收费服务或对外再分发。 |
| [电源台](firmware/power/) 的原创部分 | 仅限研究和学习。请勿用于实际电池充电、生产或商业交付。详见[使用声明](firmware/power/NOTICE.md)。 |
| 其他文件、预编译下载包、旧版引导文件及硬件设计 | 不另行授予商用或再分发权。官方工具和成品用户已有的正常使用权不变。 |
| 第三方代码、字体和依赖 | 沿用各自许可。参见[依赖说明](firmware/power/vendor/README.md)、文件内的版权声明和 Windows 压缩包中的 `licenses/`。 |

**许可变更。** 仓库已于 [d165341](https://github.com/1htz/AnyLink/commit/d165341fb0e80903f84eb5664978be2d5fb1b488) 停止按 MIT 发布原创源码。历史提交 `40e1c4e` 中仅 `host/` 和 `web/` 的原创源码曾按 MIT 发布。已依该许可取得的权利不受本次变更影响。详见[当前许可声明](LICENSE)。

## 外部目标板烧录

用 ANILINK 给**外部沁恒 RISC-V 目标板**下载程序，直接从这里开始。已能进工作台的 ANILINK 不需要重刷引导。

**[下载 Windows x64 免安装版](https://github.com/1htz/AnyLink/raw/refs/heads/main/downloads/ANILINK-Windows-x64.zip)**　·　[使用说明](docs/START.md)　·　[VS Code 与 EIDE](docs/IDE.md)　·　[网页功能索引](docs/WEB.md)　·　[AI 提示词与 CLI](docs/AI.md)　·　[下载校验](downloads/SHA256SUMS)

1. 安装带「WCH 烧录」的嵌入式开发版固件。断电接线，给目标板独立供电并共地。
2. 用 USB 数据线连接 ANILINK，解压后打开 `ANILINK.exe`，选接口、确认接线、识别芯片。
3. 选择你给目标板编译的 HEX 或 BIN，点击「下载并校验」。要调试源码，点「配置 VS Code / EIDE」。

也可以使用新版 [ANILINK 工作台](https://hertzbench.cn/every-linker/)。连接设备后切到「WCH 烧录」，在设备预览下方点击「进入 WCH-Link」。确认接线后即可识别外部目标、下载校验或单步。给 ANILINK 本身升级请进「设置」。如果线上仍只显示目标状态，请先用免安装版。

**测试版**。使用 ANILINK 的 HID 协议，支持本地 GDB 服务。断点采用逐指令比对。尚未完成本版本的端到端真机下载、VS Code F5 或沁恒官方工具验收。请先用可复原的测试板。[测试范围与复现](docs/TESTS.md)

## ANILINK V2 引导与应用

**[HID.3 引导源码与编译说明](firmware/hid3/)** · [F103 首烧](https://hertzbench.cn/anilink/boot/f103/) · [在线升级应用](https://hertzbench.cn/every-linker/#custom)

1. 已有 HID.3 的 ANILINK V2 可直接连接桌面版 Chrome 或 Edge，进入「固件与主题」选择应用并在线升级。一次只连接一块设备。
2. 采用 CH32X035G8U6 的复刻板可用 STM32F103 首次写入或重写 HID.3 引导。先备份需要保留的内容，断开电池、负载和外设，按首烧页说明接线。**网页下载的 HEX 只刷入 STM32F103 下载器。** 写入引导并校验后，断电拆线，单独连接 ANILINK 安装应用。
3. 研究电源台请参阅[应用源码](firmware/power/)及 [HID.3 元数据说明](firmware/hid3/#电源台源码研究)。官方网页不提供电源台或本地文件刷写。电源台仅供离线研究，禁止用于实际充电。

### 旧版 HID.2

仓库根目录的历史引导文件（6,564 字节）及其[校验值](SHA256SUMS)属于 HID.2。它只接受内置清单中的应用。当前官网升级页只支持 HID.3，请勿按旧版教程给新板安装 HID.2。HID.3 引导以源码提供，构建和校验方法见[独立说明](firmware/hid3/)。

本程序包含 [WCH CH32X035](https://github.com/openwch/ch32x035) 的启动和外设代码。Copyright (c) 2021 Nanjing Qinheng Microelectronics Co., Ltd. 仅用于南京沁恒微电子制造的微控制器。
