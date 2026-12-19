"""Configure VS Code and optionally one EIDE target. No global settings are modified."""
import json
import os
import re
import shutil
import subprocess
import sys
from pathlib import Path

def entry():
    if getattr(sys,"frozen",False):return [sys.executable]
    return [sys.executable,str(Path(__file__).with_name("anilink.py").resolve())]

def get_gdb(explicit=None):
    if explicit:
        loc=Path(explicit).resolve()
        if not loc.is_file():raise ValueError("选择 RISC-V 工具链的 GDB 可执行文件")
        return str(loc)
    for name in ("riscv-none-elf-gdb","riscv-none-embed-gdb","riscv64-unknown-elf-gdb","riscv-wch-elf-gdb"):
        exe=shutil.which(name)
        if exe:return exe
    return None

def settings(path):
    import yaml
    raw=path.read_text(encoding="utf-8-sig")
    try:
        data=json.loads(raw)
        as_json=True
    except ValueError:
        data=yaml.safe_load(raw)
        as_json=False
    if not isinstance(data,dict) or not isinstance(data.get("targets"),dict) or str(data.get("type")).lower().replace("-","")!="riscv":
        raise ValueError("请选择 RISC-V EIDE 4 工程")
    return data,as_json

def configure(folder,wire,expected,serial=None,elf=None,gdb=None,port=3333,eide=None,apply=False):
    import yaml
    root=Path(folder).resolve(strict=True)
    if not root.is_dir() or not 1<=port<=65535:raise ValueError("检查工程目录和本地端口")
    command=entry()
    if serial and not re.fullmatch(r"[\w.-]+",serial):raise ValueError("不支持的序列号")
    if any(re.search(r'[%!&|^<>"]',a) for a in command):raise ValueError("请把工具移到不含命令行特殊符号的路径")
    common=["--wire",wire,"--expect-chip",hex(expected),"--confirm"]+(["--serial",serial] if serial else [])
    flash=command+["flash"]+common
    custom=subprocess.list2cmdline(flash)+' "${programFile}"'
    target_path=root/".eide"/"eide.yml"
    if eide:
        if target_path.is_symlink() or not target_path.resolve().is_relative_to(root):
            raise ValueError("EIDE 配置的实际位置不在工程目录")
        config,as_json=settings(target_path)
        opts=config["targets"]
        if eide=="auto" and len(opts)==1:eide=next(iter(opts))
        if eide not in opts:raise ValueError("请指定 EIDE 构建目标，可选 "+", ".join(opts))
        target=opts[eide]
        target["uploader"]="Custom"
        target.setdefault("uploadConfigMap",{})["Custom"]={"bin":"${ExecutableName}.hex","commandLine":custom,"eraseChipCommand":""}
        content=json.dumps(config,ensure_ascii=False,indent=2) if as_json else yaml.safe_dump(config,allow_unicode=True,sort_keys=False)
        backup=target_path.with_name("eide.yml.before-anilink")
        if apply and backup.exists():raise ValueError("已有 EIDE 备份，请先核对之前的改动，未覆盖")
    workspace=root/"ANILINK.code-workspace"
    debug=[]
    if elf:
        elf=(root/elf).resolve(strict=True)
        with elf.open("rb") as f:head=f.read(20)
        if head[:6]!=b"\x7fELF\x01\x01" or head[18:20]!=b"\xf3\x00":
            raise ValueError("调试需要带符号的 RV32 ELF 文件")
        exe=get_gdb(gdb)
        if not exe:raise ValueError("请指定工具链中的 RISC-V GDB 路径")
        debug.append(dict(name="ANILINK · 连接已烧录的程序",type="cppdbg",request="launch",
            program=str(elf),cwd=str(root),MIMode="gdb",miDebuggerPath=exe,
            miDebuggerServerAddress=f"127.0.0.1:{port}",launchCompleteCommand="None",
            stopAtConnect=True,externalConsole=False,debugServerPath=command[0],
            debugServerArgs=subprocess.list2cmdline(command[1:]+["gdb"]+common+["--port",str(port)]),
            serverStarted="ANILINK_READY",filterStdout=True,filterStderr=True,serverLaunchTimeout=20000,
            setupCommands=[{"text":"set remotetimeout 15"},{"text":"set pagination off"}]))
    doc={"folders":[{"path":"."}],"extensions":{"recommendations":["ms-vscode.cpptools","cl.eide"]},
         "tasks":{"version":"2.0.0","tasks":[dict(label="ANILINK · 下载 HEX / BIN",type="process",
                 command=flash[0],args=flash[1:]+["${input:image}"],problemMatcher=[])],
                 "inputs":[dict(id="image",type="promptString",description="要烧录的目标应用 HEX/BIN 路径")]},
         "launch":{"version":"0.2.0","configurations":debug}}
    if apply:
        with workspace.open("x",encoding="utf-8") as fp:
            json.dump(doc,fp,ensure_ascii=False,indent=2)
        if eide:
            try:
                with backup.open("xb") as fp:fp.write(target_path.read_bytes())
                tmp=target_path.with_name("eide.yml.anilink-new")
                with tmp.open("x",encoding="utf-8") as fp:fp.write(content+"\n")
                os.replace(tmp,target_path)
            except Exception:
                workspace.unlink()
                raise
    return dict(workspace=str(workspace),flash_command=custom,debug=bool(debug),applied=apply,
                eide_target=eide,backup=str(backup) if eide and apply else None)
