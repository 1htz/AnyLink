# STM32F103 双线下载器归档

仅用于空板首烧或修复已有 HID.5 分区的 ANILINK V2。目标芯片标识须为 0x03560671。工具会覆盖目标前 5,632 字节中有差异的页。直接从地址 0 启动的完整应用会被破坏，请勿使用本工具。先备份目标程序和设置。

## 使用

1. 下载仓库并按 [HID.5 构建说明](../hid5/)生成 ../hid5/build/boot.bin。页面只接受哈希匹配的 5,616 字节版本。
2. 将 [专用 HEX](site/ANILINK-F103-HID5.hex) 刷到 STM32F103 下载器。开发板和接线要求见归档页。HEX 仅供下载器使用，切勿写入 ANILINK。
3. 在本目录运行 `python -m http.server 8090 --bind 127.0.0.1 --directory site`，使用桌面 Chrome 或 Edge 打开 http://127.0.0.1:8090/ 。
4. 两板断电，断开电池、负载和其他外设。PB6 接 PC18，PB7 接 PC19，GND 互连。两板独立供电，3.3 V 信号，电源脚不互接。选择 boot.bin 后识别并校验目标。完成后断电拆线。

本归档不依赖线上固件接口。它只写 HID.5 引导，未附带应用、预编译目标引导或服务端文件。

## 从源码构建下载器

安装 Arm GNU Toolchain 和 Python。将 tinyusb-0.19.0、cmsis-device-f1-4.3.5、CMSIS_6-6.1.0 三个源目录放入 deps，或用 F103_DEPS 指定其父目录。先构建上述引导，再运行 `python build.py`。输出在 build 内，随附的 HEX 由同版本源码重新构建。

模型测试在本目录执行，需 C 编译器、Node、playwright-core 与 Edge。

```text
zig cc -O1 -UNDEBUG -Isrc -Ibuild tests/host.c src/probe.c -o build/host.exe
zig cc -O1 -UNDEBUG -Isrc -Ibuild tests/bridge.c src/probe.c -o build/bridge.exe
build/host.exe
node tests/web.cjs
```

测试使用模拟目标。引导共 22 页。只有应用起始地址为 0x1600 的固件与之兼容，其他布局请勿只覆盖引导。参阅[第三方声明](site/NOTICE.txt)。
