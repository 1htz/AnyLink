# ANILINK V2 · HID.3 引导程序

适用于 CH32X035G8U6。这里公开的是运行在 ANILINK 上的 R7 引导源码。若只想安装官方应用，请使用 [STM32F103 首烧页](https://hertzbench.cn/anilink/boot/f103/)和 [HertzBench 在线升级](https://hertzbench.cn/every-linker/#custom)。已有 HID.3 的设备可以直接升级应用。

**F103 首烧页的 HEX 用于 STM32F103 下载器。此目录编译出的 boot.hex 只能用于 CH32X035 目标板。** 两者不能互刷。官方升级页不接受用户上传文件。这里不发布预编译 HID.3 镜像、官方应用包或服务端密钥。

## 从源码构建

请保留仓库中 `firmware/power` 的目录结构。构建会复用其中的 USB 传输、描述符、系统时钟、头文件和 [WCH 外设库](../power/vendor/README.md)，不链接电源控制或充电逻辑。启动文件的调整只作用于构建目录中的副本。

参考环境为 Windows、Python 3.11 和支持 WCH 快速中断的 xPack GNU RISC-V Embedded GCC 8.2.0。Python 只用标准库。在仓库根目录执行以下命令。工具链已在 PATH 中时可省略第一行。

```powershell
$env:WCH_GCC_ROOT = 'C:\Tools\wch-riscv-gcc'
python firmware/hid3/build.py --check
```

输出位于 `firmware/hid3/build/`，包含 `boot.elf`、`boot.map`、`boot.hex`、`boot.bin`。脚本只进行本地编译和检查，不访问 USB，也不会写入设备。

| 参考项 | R7 首烧引导 |
| --- | --- |
| BIN 长度 | 6,300 字节 |
| BIN SHA-256 | `494165cfac0c896b95db31c6d04aa669551fd85b259e376407b735b87cb49ad8` |
| USB 标识 | `1A86:FE0C`，`ELPIOC0001` |

`--check` 会在结果与参考摘要不一致时返回失败。修改源码后可去掉该选项查看新摘要。不同工具链的结果可能有差异。校验一致只说明编译出的字节一致，不代替硬件验证。

## 启动与分区

下表为从用户 Flash 起始位置算起的偏移。工程使用从 0 开始的链接地址，固件内部通过 `FLASH_BASE` 访问同一片 Flash。使用带地址的 HEX 时不要再叠加偏移。

| 范围（含首尾） | 用途 |
| --- | --- |
| `0x0000–0x19FF` | 引导区，6,656 字节 |
| `0x1A00–0xF2FF` | 应用区，最大 55,552 字节 |
| `0xF300–0xF3FF` | 一页应用元数据 |
| `0xF400–0xF7FF` | 设置和校准保留区，升级流程不写入 |

[boot.c](boot.c) 在复位时检查双键和 RAM 首字的恢复请求。按住两个按键上电可以留在恢复模式。应用主动请求恢复时，在 `0x20000000` 写入 `0x48494442` 后复位。引导和应用的可分配 RAM 都从 `0x20000004` 开始。

正常启动会按元数据中的长度计算应用 SHA-256。校验通过后跳转至 `0x1A00`。另保留[出厂默认应用的公开摘要](approved.h)，用于兼容缺少元数据的默认应用。两项都不匹配时进入恢复模式。HID.3 可以校验自编译应用，SHA-256 只检查内容完整性，不能认证发布者或保证应用安全。

## 电源台源码研究

[电源台](../power/)默认的 `power` 配置使用 HID.3 布局。保留的 `trial-3s` 配置报告 HID.2，不在本例范围内。研究前请阅读[电源台声明](../power/NOTICE.md)。**仅做离线研究，保持电池和负载断开，禁止用于实际充电。**

在同一工具链环境中，从仓库根目录执行以下命令。

```powershell
python firmware/power/build.py --profile power
python firmware/hid3/power_meta.py
```

- `firmware/power/build/power-1/power.hex` 只包含应用，起始偏移为 `0x1A00`。
- [power_meta.py](power_meta.py) 读取同一次构建的 `power.bin` 和 `manifest.json`，核对配置、USB 标识、偏移、长度和摘要，生成 `firmware/hid3/build/power-meta.hex`。它只覆盖 `0xF300–0xF3FF`，不含应用或引导代码。
- 元数据按小端依次存储 32 位标记 `0x414E494D`、32 位实际应用长度和 32 字节 SHA-256，余下字节填 `0xFF`。摘要只覆盖实际应用长度。每次修改应用后都需重新生成配套元数据。

原始应用 BIN 缺少引导和元数据，不能从偏移 0 写入。F103 网页仅写引导区，不会为自编译应用补齐元数据。HID.2 有独立的应用清单，不能使用本页的 HID.3 元数据。以上步骤只生成本地文件，未做整套电源台实板验收。

## 使用范围

原创部分按[仓库许可](../../LICENSE)供个人非商业学习和研究。WCH 代码保留原版权和使用限制，仅用于沁恒生产的微控制器。
