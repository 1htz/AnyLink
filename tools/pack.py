"""Build the redistributable and integrate WCH-Link into a workbench site copy."""
import argparse
import hashlib
import json
import sys
import zipfile
import importlib.metadata as meta
from pathlib import Path

ROOT=Path(__file__).resolve().parents[1]
def sha(b):return hashlib.sha256(b).hexdigest()
def archive(outfile,files):
    with zipfile.ZipFile(outfile,"w",compression=zipfile.ZIP_DEFLATED,compresslevel=6) as z:
        for name,data in files.items():
            if name.startswith(("/",".")) or ".." in Path(name).parts:raise ValueError(name)
            z.writestr(name,data)
    with zipfile.ZipFile(outfile) as z:assert z.testzip() is None
def licenses():
    files={"Python.txt":Path(sys.base_prefix)/"LICENSE.txt","Tk.txt":Path(sys.base_prefix)/"tcl/tk8.6/license.terms"}
    for dist,name in [("hidapi","LICENSE-bsd.txt"),("pyinstaller","COPYING.txt"),("PyYAML","LICENSE")]:
        f=next(p for p in meta.files(dist) if p.name==name and "licenses" in p.parts)
        files[dist+".txt"]=f.locate()
    return {"licenses/"+k:p.read_bytes() for k,p in files.items()}

def package(exe,schema):
    downloads=ROOT/"downloads"
    downloads.mkdir(exist_ok=True)
    body=json.loads(schema.read_text(encoding="utf8"))
    assert body["ok"] and body["command"]=="schema"
    (downloads/"schema.json").write_text(json.dumps(body,ensure_ascii=False,indent=2)+"\n",encoding="utf8")
    src={str(p.relative_to(ROOT)).replace("\\","/"):p.read_bytes() for name in ("docs","web") for p in (ROOT/name).glob("*") if p.is_file()}
    for name in ("workbench.js","workbench.css"):
        src.pop("web/"+name)
    src["web/index.html"]=src["web/index.html"].replace(b"../downloads/ANILINK-Windows-x64.zip",b"../ANILINK.exe").replace("Windows 免安装版".encode(),"本地桌面工具".encode())
    src["web/llms.txt"]=src["web/llms.txt"].replace(b"../downloads/schema.json",b"../schema.json").replace(b"../downloads/ANILINK-Windows-x64.zip",b"../ANILINK.exe").replace(b"../downloads/SHA256SUMS",b"../SHA256SUMS")
    src["ANILINK.exe"]=exe.read_bytes()
    src["schema.json"]=(downloads/"schema.json").read_bytes()
    src["docs/AI.md"]=src["docs/AI.md"].replace(b"../downloads/schema.json",b"../schema.json")
    src["SHA256SUMS"]=(sha(src["ANILINK.exe"])+"  ANILINK.exe\n").encode()
    src["先读我.txt"]=("ANILINK  Windows x64  beta\n\n解压到固定目录后双击 ANILINK.exe。接线和下载说明见下文。"
                     "\nIDE 配置见 docs/IDE.md，AI 命令见 docs/AI.md，网页功能见 docs/WEB.md。\n"
                     "网页版请在工作台切到 WCH-Link。离线备用工具为 web/index.html。\n\n"+src["docs/START.md"].decode()).encode("utf-8-sig")
    archive(downloads/"ANILINK-Windows-x64.zip",{**src,**licenses()})
    (downloads/"SHA256SUMS").write_text("".join(sha((downloads/n).read_bytes())+"  "+n+"\n"
          for n in ["ANILINK-Windows-x64.zip","schema.json"]),encoding="ascii")

def website(base,out):
    if out.exists():raise FileExistsError(out)
    files={p.relative_to(base).as_posix():p.read_bytes() for p in base.rglob("*") if p.is_file()}
    initial=files.copy()
    folder="every-linker/"
    for name in ("flash.js","workbench.js","workbench.css"):
        files[folder+name]=(ROOT/"web"/name).read_bytes()
    for name in ("schema.json","SHA256SUMS","ANILINK-Windows-x64.zip"):
        files[folder+"downloads/"+name]=(ROOT/"downloads"/name).read_bytes()
    files["llms.txt"]=(ROOT/"web/llms.txt").read_bytes().replace(b"../downloads/",b"/every-linker/downloads/")

    def edit(name,old,new):
        path=folder+name
        s=files[path].decode()
        if s.count(old)!=1:raise ValueError(f"Unexpected site layout: {path} {old[:50]}")
        files[path]=s.replace(old,new).encode()

    def replace_block(name,start,end,new):
        s=files[folder+name].decode()
        if s.count(start)!=1:raise ValueError("Unexpected block in "+name)
        a=s.index(start)
        edit(name,s[a:s.index(end,a)],new)

    # Share the existing workbench, theme, HID queue and firmware menu ID 8.
    edit("index.html",'<script defer src="usb-tools.js">',
         '<link rel="stylesheet" href="workbench.css?v=wch3">'
         '<script defer src="flash.js?v=wch3"></script><script defer src="workbench.js?v=wch3"></script>'
         '<script defer src="usb-tools.js?v=wch3">')
    edit("index.html","device.js?v=20261120-hid1","device.js?v=wch3")
    edit("index.html","panel.js?v=20261120-profiles","panel.js?v=wch3")
    edit("index.html",'<button data-return>', '<div class="mode-nav"><button data-step="-1" aria-label="上一功能">‹</button>'
         '<button data-step="1" aria-label="下一功能">›</button><button data-return>')
    edit("index.html","返回设备页</button></header>","返回设备页</button></div></header>")
    edit("panel.js","'WCH 调试'","'WCH-Link'")
    # Keep recovery links (#ota) intact. Only settings offers the local OTA button.
    edit("index.html",'<button data-ota>OTA 升级</button>',"")
    edit("panel.js",",['[data-ota]','ota']","")
    edit("panel.js","find('[data-ota]').disabled=false;","")
    edit("panel.js","const checkbox=body.querySelector('[data-motion]');","""const ota=document.createElement('button');
        ota.dataset.ota='';ota.textContent='ANILINK 固件升级（OTA）';
        ota.onclick=()=>switchView('ota');body.append(ota);
        const checkbox=body.querySelector('[data-motion]');""")
    edit("panel.js","if (kind) {\r\n      find('[data-title]')",
         """root.querySelectorAll('.mode-nav [data-step]').forEach(b=>b.hidden=!names[kind]);
    if (kind) {
      find('[data-title]')""")
    edit("panel.js","if(names[currentTool] &&", """if(!currentTool && next?.page==='WCH 烧录' &&
       (prior?.page!==next.page || prior.id!==next.id || (next.wchActive && !prior.wchActive))) {
      switchView(next.page);
    } else if(names[currentTool] &&""")
    edit("usb-tools.js","双线 SDI 目标状态","沁恒目标芯片烧录与调试")
    signature="function mount(container, kind, service, caps = {}) {"
    edit("usb-tools.js",signature,signature+"\n    if(kind==='WCH 烧录')return AniWch.mount(container,service);")
    replace_block("usb-tools.js","      'WCH 烧录': () =>","      RGB: () =>","")
    for anchor in ("      if(kind==='WCH 烧录')return","      if(kind==='WCH 烧录')button"):
        replace_block("usb-tools.js",anchor,"\n","")
    edit("device.js","page: menu[state[3]],","page: menu[state[3]], wchActive: state[6]===9 && !state[7],")
    replace_block("device.js","        if (op !== 'probe'", "      } else if (kind === 'TTL')", """
        if (s.cdc || s.lease) throw Error('请先停止其他业务并关闭串口');
        return AniWch.run(op,d,signal,()=>navigation(s),(...args)=>request(s,...args),
          ()=>readWchStatus(s,signal));
""")
    changed={n for n,b in initial.items() if files[n]!=b}
    assert changed=={folder+n for n in ("index.html","panel.js","device.js","usb-tools.js")}
    assert not any(n.startswith(folder+"wch/") for n in files)
    assert max(map(len,files.values()))<25000000
    out.mkdir(parents=True)
    for name,b in files.items():
        p=out/"site"/name
        p.parent.mkdir(exist_ok=True,parents=True)
        p.write_bytes(b)
    archive(out/"HertzBench-ANILINK-WCH.zip",files)
    print("Site files:",len(files),"New:",len(files)-len(initial),"Original firmware unchanged")
    print("Site sha256:",sha((out/"HertzBench-ANILINK-WCH.zip").read_bytes()))

if __name__=="__main__":
    p=argparse.ArgumentParser()
    p.add_argument("--exe",type=Path)
    p.add_argument("--schema",type=Path)
    p.add_argument("--base",type=Path)
    p.add_argument("--out",type=Path)
    a=p.parse_args()
    if a.exe:package(a.exe,a.schema)
    if a.base:website(a.base,a.out)
