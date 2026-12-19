"""Small offline Windows front end. HID operations always run off the UI thread."""
import queue
import threading
import tkinter as tk
from tkinter import ttk, filedialog as fd, messagebox as box
from pathlib import Path
from probe import Image, devices, target
from ide import configure, get_gdb, settings

INK="#142b38"
TEAL="#007367"
MUTED="#526b75"
PAPER="#f3f7f8"
FONT="Microsoft YaHei UI"

class Window:
    def __init__(self,root):
        self.root=root
        root.title("ANILINK   ·   沁恒开发工具    /    测试版")
        root.configure(bg=PAPER)
        root.resizable(True,False)
        self.events=queue.Queue()
        self.busy=False
        self.info=None
        self.image=None
        self.wire=tk.StringVar(value="sdi")
        self.serial=tk.StringVar()
        self.msg=tk.StringVar(value="请选择探针和接线方式。")
        style=ttk.Style(root)
        style.theme_use("clam")
        style.configure("TCombobox",padding=5)
        style.configure("TProgressbar",background=TEAL,troughcolor="#dae5e7",borderwidth=0)
        header=tk.Frame(root,bg=INK,padx=22,pady=16)
        header.pack(fill="x")
        tk.Label(header,text="ANILINK   /   沁恒开发工具",bg=INK,fg="white",font=(FONT,16,"bold")).pack(side="left")
        tk.Label(header,text="USB HID    •    本地运行",bg=INK,fg="#8ee3d7",font=(FONT,10)).pack(side="right")
        def row():
            f=tk.Frame(root,bg=PAPER)
            f.pack(fill="x",padx=24,pady=6)
            return f
        def label(where,text,fg=INK):
            return tk.Label(where,text=text,fg=fg,bg=PAPER,font=(FONT,10),anchor="w",justify="left")
        def btn(frame,text,cmd,primary=False):
            b=tk.Button(frame,text=text,command=cmd,font=(FONT,10,"bold"),bg=TEAL if primary else "#dfeaed",
                        fg="white" if primary else INK,relief="flat",padx=14,pady=6,bd=0,cursor="hand2")
            b.pack(side="left",padx=(0,9))
            return b
        a=row()
        label(a,"01   连接目标").pack(side="left",pady=(10,0))
        a=row()
        self.combo=ttk.Combobox(a,state="readonly",textvariable=self.serial,font=(FONT,10),width=19)
        self.combo.pack(side="left",padx=(0,10))
        self.combo.bind("<<ComboboxSelected>>",self.invalidate)
        self.refresh_btn=btn(a,"刷新",self.refresh)
        self.radios=[]
        for k,s in [("sdi","双线 SDI"),("swio","单线 SWIO")]:
            b=tk.Radiobutton(a,text=s,value=k,variable=self.wire,command=self.invalidate,
                             font=(FONT,10),fg=INK,bg=PAPER,selectcolor="white")
            b.pack(side="left",padx=3)
            self.radios.append(b)
        self.ident=btn(a,"识别芯片",self.identify)
        self.wiring=label(row(),"",MUTED)
        self.wiring.pack(fill="x")
        self.target=label(row(),"尚未识别",TEAL)
        self.target.pack(fill="x")
        ttk.Separator(row()).pack(fill="x")
        label(row(),"02   选择目标程序").pack(side="left")
        a=row()
        self.choose=btn(a,"选择 HEX / BIN",self.pick)
        self.file=label(a,"未选择文件",MUTED)
        self.file.pack(side="left")
        self.bar=ttk.Progressbar(row(),length=590,maximum=100)
        self.bar.pack(fill="x")
        tk.Label(row(),textvariable=self.msg,font=(FONT,10),fg=INK,bg=PAPER,anchor="nw",
                 justify="left",wraplength=575,height=3).pack(fill="x")
        a=row()
        self.write=btn(a,"下载并校验",self.flash,True)
        self.step=btn(a,"执行一条指令",self.once)
        self.setup=btn(a,"配置 VS Code / EIDE",self.install)
        label(row(),"断电接线，目标独立供电。识别和调试会暂停目标，请先断开电机等负载。",MUTED).pack(pady=(1,12))
        root.protocol("WM_DELETE_WINDOW",self.exit)
        self.refresh()
        self.pump()

    def exit(self):
        if self.busy:box.showinfo("正在操作","请等待本次操作结束，保持供电。")
        else:self.root.destroy()

    def invalidate(self,*_):
        self.info=None
        self.target.config(text="尚未识别")
        self.wiring.config(text=("PC18 → SWDIO     PC19 → SWCLK" if self.wire.get()=="sdi" else "PC18 → SWIO     PC19 悬空")+"     GND → GND     3.3 V 信号")
        self.msg.set("确认接线后点击「识别芯片」。" if self.serial.get() else "请连接一台 ANILINK，切换到嵌入式开发版，再刷新。")
        self.controls()

    def refresh(self):
        try:ids=[x["serial"] for x in devices()]
        except Exception as exc:
            box.showerror("读取失败",str(exc))
            ids=[]
        self.combo["values"]=ids
        self.serial.set(ids[0] if len(ids)==1 else "")
        self.invalidate()
        if len(ids)>1:self.msg.set("检测到多台设备，请在下拉框中选择探针。序列号相同时请只插一台。")

    def controls(self):
        self.combo.config(state="disabled" if self.busy else "readonly")
        for b in [*self.radios,self.refresh_btn,self.choose,self.ident,self.write,self.step,self.setup]:
            enable=not self.busy
            if b==self.ident:enable=enable and bool(self.serial.get())
            if b in (self.step,self.setup,self.write):enable=enable and bool(self.info)
            if b==self.write:enable=enable and self.image is not None
            b.config(state="normal" if enable else "disabled")

    def start(self,kind):
        wire,serial=self.wire.get(),self.serial.get()
        expected=None if kind=="identify" else int(self.info["chip_id"],0)
        image=self.image
        self.busy=True
        self.controls()
        self.bar["value"]=0
        self.msg.set("正在连接，操作结束前请保持供电。")
        def work():
            try:
                with target(serial,wire,expected) as t:
                    info=t.info
                    if kind=="flash":
                        report=t.program(image,lambda n,total:self.events.put(("progress",n*100/total)))
                        text=f"校验通过，写入 {report['written']} / {report['rows']} 页，目标已复位运行。"
                    elif kind=="step":
                        text=f"PC   0x{t.reg(32):08X} → 0x{t.step():08X}，已恢复运行。"
                    else:text="已恢复运行。选择目标应用，或配置开发环境。"
                self.events.put(("done",(info,text)))
            except Exception as exc:self.events.put(("error",str(exc)))
        threading.Thread(target=work).start()

    def pump(self):
        while not self.events.empty():
            k,v=self.events.get()
            if k=="progress":self.bar["value"]=v
            else:
                self.busy=False
                if k=="error":
                    self.invalidate()
                    self.msg.set(v)
                else:
                    self.info,text=v
                    self.target.config(text=f"{self.info['family']}   ·   {self.info['chip_id']}   ·   {self.info['flash_bytes']//1024} KiB")
                    self.msg.set(text)
                self.controls()
        self.root.after(80,self.pump)

    def identify(self):
        if box.askokcancel("确认接线",self.wiring["text"]+"\n已独立供电、共地，目标可短暂停机？"):self.start("identify")

    def once(self):
        if box.askokcancel("指令单步","暂停目标，执行一条机器指令后继续运行？"):self.start("step")

    def pick(self):
        path=fd.askopenfilename(filetypes=[("程序文件","*.hex *.bin")])
        if not path:return
        self.image=None
        self.file.config(text="未选择文件")
        try:
            self.image=Image(path)
            self.file.config(text=f"{Path(path).name[:30]}   ·   {len(self.image.data):,} B")
            self.msg.set("已载入   "+self.image.sha256[:16]+"…     偏移 "+self.image.info()["first"]+" – "+self.image.info()["last"])
        except Exception as exc:self.msg.set(str(exc))
        self.controls()

    def flash(self):
        if box.askokcancel("写入目标芯片",f"{self.serial.get()}  →  {self.target['text']}\n{self.file['text']}\nSHA-256  {self.image.sha256[:16]}…\n将覆盖目标对应地址并复位。确认保留区、引导和文件无误？",icon="warning"):
            self.start("flash")

    def install(self):
        folder=fd.askdirectory(title="选择目标工程根目录")
        if not folder:return
        try:
            path=Path(folder)/".eide"/"eide.yml"
            eide=None
            if path.exists() and box.askyesno("EIDE","将 EIDE 下载按钮改为使用 ANILINK？\n会备份 eide.yml，并使用当前探针、芯片 ID 与接线。"):
                names=list(settings(path)[0]["targets"])
                if len(names)==1:eide=names[0]
                else:
                    from tkinter.simpledialog import askstring
                    eide=askstring("构建目标","输入要配置的名称："+", ".join(names))
                    if not eide:return
            elf=fd.askopenfilename(title="选择匹配的 ELF，取消则只配置下载",initialdir=folder,filetypes=[("RV32 ELF","*.elf *.axf")])
            gdb=None
            if elf:
                gdb=get_gdb() or fd.askopenfilename(title="选择 RISC-V GDB",filetypes=[("GDB","*gdb.exe")])
                if not gdb:return
            if not box.askokcancel("生成工作区",f"写入 {folder}/ANILINK.code-workspace\nEIDE 目标：{eide or '不改'}\n调试：{elf or '未选择'}\n本操作不写芯片。"):return
            r=configure(folder,self.wire.get(),int(self.info["chip_id"],0),self.serial.get(),elf or None,gdb,eide=eide,apply=True)
            self.msg.set("用 VS Code 打开 "+r["workspace"]+("，按 F5 连接已烧录程序。" if elf else "，运行下载任务。"))
        except Exception as exc:box.showerror("未完成配置",str(exc))

def run():
    root=tk.Tk()
    Window(root)
    root.mainloop()
