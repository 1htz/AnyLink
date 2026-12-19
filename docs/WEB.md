# HertzBench 工作台功能索引

入口为 [ANILINK 工作台](https://hertzbench.cn/every-linker/)。使用桌面 Chrome 或 Edge，选择设备并核对当前固件。换功能前停止输出、关闭串口。不同固件安装的页面不同，未安装的功能不会因为切换网页而增加。以下是页面操作说明，具体外设兼容性需分别验证。

| 页面 | 使用方式 | 交给 AI 时可以这样说 |
|---|---|---|
| [设备](https://hertzbench.cn/every-linker/#device) | 连接、查看固件和菜单，确认与屏幕同步 | 只读检查探针、当前模式和固件菜单 |
| [串口](https://hertzbench.cn/every-linker/#usb-ttl) | 选择波特率和串口，按文本或 HEX 收发，设置行尾、常用命令、定时与日志导出 | 根据这份导出日志分析丢包，不发送新数据 |
| [IIC](https://hertzbench.cn/every-linker/#usb-iic) | 填 7 位地址和速率，选择读取、写入、写后读或被动监听 | 核对数据手册与地址，先给我只读事务草稿 |
| [DSHOT](https://hertzbench.cn/every-linker/#usb-dshot) | 选择接收或发送和协议速率，操作后停止。先拆桨并断开危险负载 | 只分析接收记录，不启动发送 |
| [舵机](https://hertzbench.cn/every-linker/#usb-servo) | 设置 PWM 频率、脉宽和行程，确认机械限位后再启动，结束停止输出 | 检查频率与脉宽是否符合舵机规格，不启动输出 |
| [RGB](https://hertzbench.cn/every-linker/#usb-rgb) | 设置灯珠数、颜色、步骤与帧时长，应用或熄灭 | 按给定灯珠数整理颜色和帧时长 |
| DAP | 在设备上选择 DAP，配合支持 CMSIS-DAP 的 IDE 调试 ARM 芯片 | 检查工程所选芯片和调试接口 |
| WCH-Link | 在设备切到「WCH 烧录」，点击预览下方的「进入 WCH-Link」，查看接线、识别芯片、下载校验或单步 | 先检查文件和设备，等我授权后再接管目标 |
| [设置](https://hertzbench.cn/every-linker/#settings) | 切屏动画、ANILINK 自身的固件升级（OTA） | 只列出可选项，不保存更改 |
| [功能定制](https://hertzbench.cn/every-linker/#custom) 和 [OTA](https://hertzbench.cn/every-linker/#ota) | 核对当前应用和升级兼容性，仅用于 ANILINK 自己 | 对照固件清单判断是否包含 WCH，不执行升级 |

## 在工作台切换 WCH-Link

连接 ANILINK，使用设备按键或工作台的左右箭头切到「WCH 烧录」。主页面只同步设备预览，点击「进入 WCH-Link」才打开工具。设备连接时已在 WCH 模式也一样。旧固件若提示仅支持网页切换，请用工作台箭头。

已经打开工具时，切到串口会跟随显示串口助手，切回 WCH 会显示 WCH-Link。切到 DAP 时，窗口回到 DAP 设备屏幕。

切换功能不会自动识别或写入目标。按[接线与下载说明](START.md)操作。下载期间请勿切换设备功能或断电。手动返回设备页后，可以点「进入 WCH-Link」重新打开。打开设置和升级时，设备翻页不会打断当前操作。

## 选择合适的接口

- [桌面端和 CLI](AI.md)支持列出设备、读取探针信息、预览已安装页面、检查程序、识别及下载目标程序、指令单步、GDB 和工程配置。屏幕预览只改变显示。
- 串口、IIC、DSHOT、舵机、彩灯、固件升级等实际操作仍使用工作台。CLI 没有开放这些输出或自动升级。CMSIS-DAP 面向 ARM 工程，沁恒 RISC-V 按 [独立说明](START.md) 接线。
- 新版工作台需要网站部署后生效。如果仍然只看到双线目标状态，请使用 Windows 免安装版。包内的 web/index.html 仅作离线备用，需要单独连接设备。浏览器缺少 WebHID 时请运行 ANILINK.exe。
