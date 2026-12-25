# ANILINK V2 电源台应用源码

> **仅限研究和学习。** 作者仅提供实现思路，不提供保证、技术支持或故障处理。使用风险和后果由使用者自行承担，作者在适用法律允许的最大范围内不承担责任。[完整声明](NOTICE.md)

**请勿用于实际电池充电或产品交付。** 本目录保留充电逻辑，供阅读状态机和复现模拟测试。拆分后的代码尚未完成实板验收、真实电池充电和异常保护验证。请保持电池与负载断开。

这是从 ANILINK V2 的 CH32X035G8U6 工程中单独提取的电源台应用。可从 [源码导读](src/) 查看 PD/PPS 协商、输出控制、采样、校准、充电保护和界面的调用关系。

**[开发与测试数据](evidence/)** · [开发时间线](evidence/development.csv) · [31 组台架记录](evidence/runs.csv) · [电流曲线](evidence/charts/current-loop.svg) · [故障修正前后对照](evidence/regression.csv)

历史数据对应多版样板和固件。请按测试时间、板号和固件哈希区分，勿作为本版实板验收结果。

## 选择配置

| 构建参数 | 菜单顺序 | 功能掩码 | Flash | RAM |
| --- | --- | --- | ---: | ---: |
| `power`（默认） | 协议扫描、电源、设置 | `0xC60` | 54,404 B | 14,836 B |
| `trial-3s` | 设置、电源 | `0x420` | 51,752 B | 10,440 B |

两种配置均包含电压电流测量、校准和充电控制。`power` 还包括台架诊断，`trial-3s` 将充电配置限定为 3S，并启用额外的采样自检。源码中的电流、电压和时间阈值仅为实验参数，不代表硬件额定值。上表为下述工具链的链接结果，RAM 含 2 KiB 预留栈。

## 本地构建

在 Windows 上准备 Python 3.11 和支持 WCH 快速中断的 xPack GNU RISC-V Embedded GCC 8.2.0。将 `WCH_GCC_ROOT` 指向包含 `bin/riscv-none-embed-gcc.exe` 的目录，或将工具链的 bin 目录加入 PATH。Python 仅使用标准库。WCH 外设源码、位图字体和图标已随目录提供，详见[依赖说明](vendor/)。

在仓库根目录执行以下 PowerShell 命令，按本机路径修改工具链位置。

```powershell
cd firmware/power
$env:WCH_GCC_ROOT = 'C:\Tools\wch-riscv-gcc'
python build.py
python build.py --profile trial-3s --device-index 2
```

`--device-index` 支持 1 和 2，默认 1。它选择 USB 序列号。输出位于 `build/<配置>-<编号>/`，包含 ELF、MAP、HEX、BIN 和记录长度、SHA-256 的 `manifest.json`。构建脚本不连接设备，也不会写入硬件。

## 镜像边界

[链接脚本](Link.ld) 将应用放在 `0x1A00`，容量 55,552 字节。应用结束地址上限为 `0xF300`（不含），设置与校准区为 `0xF400–0xF7FF`。RAM 起始 4 字节留作引导通信。

本目录只生成应用，不包含引导、出厂镜像、签名材料或设备校准数据。**不要将应用 BIN 写到地址 0。** 旧版 HID.2 引导只接受其内置清单中的应用。默认 power 配置的自编译应用可配合 [HID.3 引导与元数据工具](../hid3/#电源台源码研究)做离线研究。这里的源码与线上发布固件没有逐字节一致性承诺。

## 离线测试

另需主机 C 编译器。已使用 Zig 0.14.1 的 `zig cc` 验证。将 `HOST_CC` 指向本机可执行文件。

```powershell
$env:HOST_CC = 'C:\Tools\zig\zig.exe'
python test.py
```

两种配置和两个 USB 编号均已交叉编译。15 项[主机模拟测试](tests/)通过，覆盖 PD 协商、掉电恢复、测量、校准、充电保护和逐行渲染。模拟结果仅用于代码研究，不能代替硬件测试。
