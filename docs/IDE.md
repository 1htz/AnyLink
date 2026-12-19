# 从编译、下载到 F5

先完成[目标接线](START.md)。用 VS Code 安装 EIDE 和 Microsoft C/C++ 扩展，工程选 RISC-V 工具链，打开调试符号（例如 -g），编译出来自同一构建的 HEX 和 ELF。GDB 需支持 RV32 和 MI。使用工具链提供的 riscv-none-embed-gdb.exe、riscv-none-elf-gdb.exe 或等效版本。

## 一次配置

1. 将免安装包解压到固定位置。先保存并关闭正在修改的 EIDE 工程。打开 ANILINK.exe，识别目标后点「配置 VS Code / EIDE」。
2. 选择工程根目录。若存在 .eide/eide.yml，可以选择将一个 RISC-V 构建目标的上传器切到 Custom。工具先备份为 .eide/eide.yml.before-anilink。YAML 会重新序列化，注释和排版可能改变。不同意修改即可保留原烧录器。
3. 选择调试用 ELF 和 RISC-V GDB。取消 ELF 选择会只生成下载任务。生成的 ANILINK.code-workspace 不会覆盖已有同名文件，也不会改全局设置。移动工具、更换探针或更换目标后，核对路径、序号与 ID。
4. 在 VS Code 中打开这个工作区。使用 EIDE Build，再点下载。若保留原上传器，请用「终端 → 运行任务 → ANILINK · 下载 HEX / BIN」，输入程序路径。配置会记住探针、接线方式和芯片 ID，点击下载会直接写入对应目标。不要把工程输出路径设为外来脚本或不可信文件。
5. 待校验通过并复位后，关闭占用 USB 的工具。按 F5 选择「ANILINK · 连接已烧录的程序」。启动本地 GDB 服务并连接现有程序。F5 不会自动重烧，也不会自动从 main 开始。需要新程序时先重新构建和下载。
6. 在当前 PC 附近设置断点，用 F10 / F11 查看执行变化，在变量窗读取局部或全局变量。优先使用低优化测试工程。停止调试时正常断开，避免直接终止服务。断开后核实目标已继续运行。

现有固件不开放硬件触发寄存器。服务用硬件单步逐条比对 PC，不改写 Flash。设断点后长循环、跳出函数或从启动代码跑到 main 可能非常慢，并改变中断和外设时序。去掉所有断点再继续可全速运行。暂停可用 Ctrl+C。暂不支持观察点、带实时要求的任务、GDB load 和 IDE 全片擦除。服务只监听 127.0.0.1，单客户端，等待 90 秒无连接即退出。只在可信的本机环境使用，切勿转发端口。

## 手工配置与排查

按 [EIDE 自定义烧录器文档](https://em-ide.com/zh-cn/docs/modules/flasher/) 选择 Custom，Program File 填 `${ExecutableName}.hex`。Flash Command 示例见下方，按实际路径和识别值修改，擦除命令留空。

```text
"C:\ANILINK\ANILINK.exe" flash --wire sdi --expect-chip 0x03560671 --confirm "${programFile}"
```

如果 F5 未能连接，先在第一个终端运行以下命令。

```powershell
.\ANILINK.exe gdb --wire sdi --expect-chip 0x03560671 --confirm
```

第二个终端用 RISC-V GDB 打开 ELF，然后逐行执行。结束用 detach。若手工可用而 F5 失败，核对 Microsoft C/C++ 版本、MI 日志、ELF、GDB 和端口。只有一只探针时可以省略 --serial。

```text
target remote 127.0.0.1:3333
info registers
x/4i $pc
stepi
info locals
detach
quit
```

恢复时先关闭 VS Code，核对配置差异，将备份恢复到原位置，只移除本工具生成的工作区。测试范围见 [验证记录](TESTS.md)。
