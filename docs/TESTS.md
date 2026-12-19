# 测试版范围和复现

| 路径 | 已验证 | 尚待实机确认 |
|---|---|---|
| Windows x64 免安装版 | EXE 枚举两块 ANILINK，读取功能和当前页面，识别出只有嵌入式版带 WCH。桌面窗体初始化，HEX 离线检查，工程副本创建和备份 | 通过分发包对外部开发板实烧、重连、异常断电后的恢复 |
| 烧录算法 | X035、V003、V005 设备模型。跳过相同页、保留 HEX 空洞、越界、型号不符、损坏回读 | 真实 Flash、电气时序、单线具体型号 |
| 网页 | Edge 无头浏览器，模拟 WebHID。320、375、800 和 1366 像素宽度，两种接线、HEX、BIN、单步、错误分支 | 真实浏览器 USB 授权与硬件下载 |
| 调试 | 真正的 RISC-V GCC 编译带 DWARF 的 ELF，GDB 8.3 连入模拟目标，源码位置、断点、单步、变量读写、断开均通过 | 真实目标上的 F5、调试性能、不同工具链兼容性 |
| 官方 WCH-LinkUtility | 本工具不依赖官方探针驱动 | 官方工具直连未通过，不作为交付能力 |

## 源码运行

在仓库根目录，使用 Python 3.11、带 Tk 的 Windows 环境。测试不需要连接目标板。

```powershell
python -m pip install -r host/requirements.txt
python host/anilink.py schema
python -m unittest discover -s tests
python tests/gdb_smoke.py riscv-none-embed-gdb.exe riscv-none-embed-gcc.exe
```

浏览器测试要求 Node.js、可用的 Edge 和 playwright-core 模块。可将 PLAYWRIGHT_CORE_PATH 环境变量设为其目录，再执行 `node tests/browser.cjs`。测试自动注入模拟设备，不会向实际 USB 写入。Windows 构建使用 PyInstaller 6.19.0。

持有工作台整站构建目录时，可运行 `node tests/workbench.cjs <构建目录>`。目录下应有 `site/every-linker/index.html`。测试模拟设备翻页、WCH 模式、串口与 DAP 切换、断开重连、设置与 OTA 分离、目标占用、识别、下载校验和单步。

```powershell
python -m pip install pyinstaller==6.19.0
python -m PyInstaller --onefile --console --hide-console hide-early --noupx --name ANILINK --paths host --hidden-import hid --hidden-import yaml host/anilink.py
```

真实验收建议先用脱离执行器的空白测试板。记录 MCU、封装、工具链、固件版本和接线，编译可观察的 LED 闪烁例程。分别用桌面、网页、EIDE 下载、回读和复位，核实行为。再按 F5 连接同一 ELF，在当前 PC 附近检查断点、变量和正常恢复。模拟通过不能代替此验收。
