"""Build the redistributable and optionally add the WCH page to a complete site copy."""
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
    src["web/index.html"]=src["web/index.html"].replace(b"../downloads/ANILINK-Windows-x64.zip",b"../ANILINK.exe").replace("Windows 免安装版".encode(),"本地桌面工具".encode())
    src["web/llms.txt"]=src["web/llms.txt"].replace(b"../downloads/schema.json",b"../schema.json").replace(b"../downloads/ANILINK-Windows-x64.zip",b"../ANILINK.exe").replace(b"../downloads/SHA256SUMS",b"../SHA256SUMS")
    src["ANILINK.exe"]=exe.read_bytes()
    src["schema.json"]=(downloads/"schema.json").read_bytes()
    src["docs/AI.md"]=src["docs/AI.md"].replace(b"../downloads/schema.json",b"../schema.json")
    src["SHA256SUMS"]=(sha(src["ANILINK.exe"])+"  ANILINK.exe\n").encode()
    src["先读我.txt"]=("ANILINK  Windows x64  beta\n\n解压到固定目录后双击 ANILINK.exe。接线和下载说明见下文。"
                     "\nIDE 配置见 docs/IDE.md，AI 命令见 docs/AI.md，网页功能见 docs/WEB.md。\n"
                     "浏览器烧录入口为 web/index.html，优先在 HTTPS 工作台使用。\n\n"+src["docs/START.md"].decode()).encode("utf-8-sig")
    archive(downloads/"ANILINK-Windows-x64.zip",{**src,**licenses()})
    (downloads/"SHA256SUMS").write_text("".join(sha((downloads/n).read_bytes())+"  "+n+"\n"
          for n in ["ANILINK-Windows-x64.zip","schema.json"]),encoding="ascii")

def website(base,out):
    if out.exists():raise FileExistsError(out)
    files={p.relative_to(base).as_posix():p.read_bytes() for p in base.rglob("*") if p.is_file()}
    initial=files.copy()
    folder="every-linker/"
    for name,sub in [("web","wch"),("downloads","downloads")]:
        for p in (ROOT/name).glob("*"):
            if p.is_file():files[folder+sub+"/"+p.name]=p.read_bytes()
    def edit(path,old,new):
        s=files[path].decode()
        if s.count(old)!=1:raise ValueError("Unexpected site layout: "+path)
        files[path]=s.replace(old,new).encode()
    edit(folder+"wch/index.html",'href="https://hertzbench.cn/every-linker/"','href="../index.html"')
    edit(folder+"wch/index.html",'href="https://hertzbench.cn/every-linker/#wch-debug"','href="../index.html#wch-debug"')
    edit(folder+"usb-tools.js","actions(btn('probe','读取目标状态',true))",
         """actions(btn('probe','读取目标状态',true))+'<p><a href="wch/index.html" style="color:inherit;font-weight:700;text-decoration:underline">打开沁恒烧录工具 ↗</a></p><p>添加 HEX / BIN、回读校验和单步。切换前请停止当前业务。</p>'""")
    edit(folder+"index.html",'src="usb-tools.js"','src="usb-tools.js?v=wch1"')
    edit(folder+"index.html",'<a data-site="community"', '<a class="wch-entry" href="wch/index.html">沁恒烧录</a><a data-site="community"')
    edit(folder+"index.html","</style></head>",'@media(max-width:560px){#ani-sync .foot{gap:5px;font-size:12px}#ani-sync .foot>span{display:none}}@media(max-width:375px){#ani-sync .foot{padding-inline:5px;font-size:11px}}</style></head>')
    files["llms.txt"]=files[folder+"wch/llms.txt"].replace(b"../downloads/",b"/every-linker/downloads/")
    assert all(files[n]==b for n,b in initial.items() if n not in (folder+"index.html",folder+"usb-tools.js"))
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
