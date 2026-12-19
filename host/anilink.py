"""ANILINK host. Double click for the desktop, use subcommands for JSON."""
import argparse
import contextlib
import json
import sys
from pathlib import Path
from probe import Probe, devices, Image, target, WIRES, MENUS

VERSION="0.1.0-beta.1"
HELP={
 "schema":"输出接口、风险与 JSON 约定",
 "list":"列出 USB HID 探针，无目标操作",
 "status":"查看探针功能、模式、串口统计和 PD 协商值",
 "screen":"查看屏幕和已安装菜单。--show 仅切换预览，live 返回实时页面",
 "inspect":"离线解析 HEX / BIN，返回 SHA-256 和地址范围",
 "identify":"短暂停核识别并恢复运行",
 "flash":"核对型号并逐页写入、回读、复位",
 "step":"执行一次机器指令，读 PC 后继续运行",
 "gdb":"在 127.0.0.1 启动单会话调试服务",
 "setup":"预览 VS Code 配置，--apply 创建工作区，可选 --eide 更新一个 EIDE 目标",
 "gui":"打开桌面工具"
}

def emit(**data):
    print(json.dumps(data,ensure_ascii=False,separators=(",",":")),flush=True)

class Parser(argparse.ArgumentParser):
    def error(self,message):raise ValueError(message)

def parse(argv):
    p=Parser(prog="ANILINK",description="USB HID · 沁恒 RISC-V 工具，默认输出 JSON")
    p.add_argument("--version",action="version",version=VERSION)
    sub=p.add_subparsers(dest="op",required=True)
    for name,text in HELP.items():
        c=sub.add_parser(name,help=text,description=text)
        if name in ("inspect","flash"):c.add_argument("image",type=Path)
        if name not in ("schema","list","inspect","gui"):c.add_argument("--serial")
        if name in ("identify","flash","gdb","step","setup"):
            c.add_argument("--wire",choices=WIRES,required=True)
            if name!="identify":c.add_argument("--expect-chip",type=lambda s:int(s,0),required=True)
            if name!="setup":c.add_argument("--confirm",required=True,action="store_true",help="已确认接线、目标可暂停及此次操作")
        if name=="screen":c.add_argument("--show",choices=list(MENUS.values())+["live"])
        if name=="flash":c.add_argument("--sha256",help="校验期望的镜像摘要")
        if name in ("gdb","setup"):c.add_argument("--port",type=int,default=3333)
        if name=="setup":
            c.add_argument("project")
            c.add_argument("--elf")
            c.add_argument("--gdb",help="RISC-V GDB 可执行文件路径")
            c.add_argument("--eide",metavar="TARGET",help="EIDE 构建目标名称，单目标可用 auto")
            c.add_argument("--apply",action="store_true")
    if argv is None:return sub
    args=p.parse_args(argv)
    if getattr(args,"expect_chip",1) not in range(1,2**32):raise ValueError("无效芯片 ID")
    return args

def execute(a):
    if a.op=="schema":
        fields={name:[{"name":k,"required":v.required,"choices":list(v.choices) if v.choices else None,"default":v.default}
                for k,v in table.items()] for name,table in command_fields().items()}
        return dict(version=VERSION,commands=HELP,parameters=fields,requires_confirmation=["identify","flash","step","gdb"],
                    project_write="setup --apply",preview="screen --show",offline=["inspect","schema"],events=["ANILINK_READY"],
                    exits={"0":"success","2":"argument or validation","1":"device, file or transport","130":"interrupted"})
    if a.op=="list":return devices()
    if a.op=="inspect":return Image(a.image).info()
    if a.op in ("status","screen"):
        with contextlib.closing(Probe(a.serial)) as d:
            s=d.status()
            if a.op=="status":return s
            if a.show and a.show!="live":
                if a.show not in s["menus"]:raise ValueError("未安装此页面")
                r=d.send(0x3c,1,next(i for i,n in MENUS.items() if n==a.show))
            else:r=d.send(0x3c,2 if a.show else 0)
            return dict(**s,display=MENUS.get(r[3],r[3]),preview=bool(r[7]))
    if a.op=="setup":
        from ide import configure
        return configure(a.project,a.wire,a.expect_chip,a.serial,a.elf,a.gdb,a.port,a.eide,a.apply)
    if a.op=="gdb":
        from rsp import listen
        listen(lambda:target(a.serial,a.wire,a.expect_chip),a.port,
               lambda port:emit(ok=True,event="ANILINK_READY",host="127.0.0.1",port=port))
        return dict(closed=True)
    if a.op=="flash":
        image=Image(a.image)
        if a.sha256 and a.sha256.lower()!=image.sha256:raise ValueError("镜像摘要不匹配")
    with target(a.serial,a.wire,getattr(a,"expect_chip",None)) as t:
        if a.op=="identify":return t.info
        if a.op=="flash":return t.program(image)
        if a.op=="step":
            before=t.reg(32)
            return dict(**t.info,pc_before=hex(before),pc_after=hex(t.step()))
    raise ValueError("未知操作")

def command_fields():
    p=parse(None)
    return {name:{next(iter(act.option_strings),act.dest):act for act in child._actions if act.dest!="help"}
            for name,child in p.choices.items()}

def main():
    for out in [sys.stdout,sys.stderr]:
        if hasattr(out,"reconfigure"):out.reconfigure(encoding="utf-8")
    try:
        a=parse(sys.argv[1:] or ["gui"])
        if a.op=="gui":
            from desktop import run
            run()
        else:emit(ok=True,command=a.op,result=execute(a))
        return 0
    except KeyboardInterrupt:
        emit(ok=False,error="操作中断，请检查目标状态")
        return 130
    except Exception as exc:
        emit(ok=False,error=str(exc),type=type(exc).__name__)
        return 2 if isinstance(exc,ValueError) else 1

if __name__=="__main__":sys.exit(main())
