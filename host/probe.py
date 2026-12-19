"""ANILINK HID transport, target access and row-preserving flash programming."""
import contextlib
import hashlib
import struct
import time
from pathlib import Path

VID, PID = 0x1A86, 0xFE0C
WIRES = {"sdi": 2, "swio": 1}
MENUS = {0:"DAP",1:"TTL",2:"POWER",3:"SCAN",4:"IIC",5:"DSHOT",7:"SETTINGS",8:"WCH",10:"SERVO",11:"RGB"}
MODES = {0:"safe",1:"uart",2:"dap",3:"dshot",4:"loopback",5:"iic",7:"iic-monitor",8:"dshot-rx",9:"wch",11:"servo",12:"rgb"}
FLASH = 0x08000000
RAM = 0x20000000
LIMIT = 63488
def word(data, start=0):
    return int.from_bytes(data[start:start+4], "little")

def devices():
    import hid
    return [dict(serial=i["serial_number"], product=i["product_string"]) for i in hid.enumerate(VID,PID)]

class Probe:
    def __init__(self, serial=None):
        import hid
        matches = [i for i in hid.enumerate(VID,PID) if not serial or i["serial_number"]==serial]
        if len(matches)!=1:
            raise RuntimeError(f"匹配到 {len(matches)} 台 ANILINK，请只连接一台或指定唯一的 --serial")
        self.serial = matches[0]["serial_number"]
        self.dev = hid.device()
        self.dev.open_path(matches[0]["path"])
        self.lost = False

    def close(self):
        self.dev.close()

    def send(self,*data):
        if self.lost:
            raise RuntimeError("HID 已断开，请重新连接")
        packet = bytes([0,128,*data])
        if len(packet)>65:
            raise ValueError("报文超长")
        try:
            if self.dev.write(packet.ljust(65,b"\0"))<64:
                raise IOError("HID 写入不完整")
            ans = bytes(self.dev.read(64,3200))
            if len(ans)!=64 or ans[0]!=128:
                raise IOError("HID 超时或报文错误，请检查接线并重新连接")
        except Exception:
            self.lost=True
            raise
        if ans[1]:
            raise RuntimeError(f"设备返回错误 {ans[1]}，命令 0x{data[0]:02X}。检查固件、引脚、供电和调试口占用")
        return ans

    def status(self):
        s = self.send(0)
        caps = self.send(0x35)
        panel = self.send(0x30)
        mask = word(caps,4)
        return dict(serial=self.serial, mode=MODES.get(s[3],s[3]), uptime_ms=word(s,12),
                    features=hex(mask), wch=bool(mask&256), output=bool(panel[8]),
                    menus=[MENUS.get(i,i) for i in caps[16:16+caps[3]]],
                    page=MENUS.get(panel[4],panel[4]), uart_baud=word(panel,16),
                    uart_tx=word(s,20),uart_rx=word(s,24),uart_dropped=word(s,28),
                    pd_mv=int.from_bytes(panel[26:28],"little"),pd_ma=int.from_bytes(panel[28:30],"little"))

class Image:
    def __init__(self,path):
        path=Path(path)
        if path.stat().st_size>1024*1024:
            raise ValueError("文件过大")
        raw=path.read_bytes()
        self.sha256=hashlib.sha256(raw).hexdigest()
        self.data={}
        kind=path.suffix.lower()
        if kind==".hex":
            base=0
            eof=False
            for i,s in enumerate(raw.decode("ascii").splitlines(),1):
                s=s.strip()
                if not s:
                    continue
                if eof or not s.startswith(":") or len(s)>521:
                    raise ValueError(f"HEX 第 {i} 行无效")
                b=bytes.fromhex(s[1:])
                if len(b)<5 or len(b)!=b[0]+5 or sum(b)%256:
                    raise ValueError(f"HEX 第 {i} 行长度或校验错误")
                addr=int.from_bytes(b[1:3],"big")
                op=b[3]
                payload=b[4:-1]
                if op==0:
                    for j,value in enumerate(payload):
                        a=base+addr+j
                        if a>=FLASH:
                            a-=FLASH
                        if a>=LIMIT or a in self.data:
                            raise ValueError("HEX 地址超出应用区或重复")
                        self.data[a]=value
                elif op==1 and not addr and not payload:
                    eof=True
                elif op in (2,4) and not addr and len(payload)==2:
                    base=int.from_bytes(payload,"big")<<(4 if op==2 else 16)
                elif op in (3,5) and not addr and len(payload)==4:
                    continue
                else:
                    raise ValueError("不支持的 HEX 记录")
            if not eof:
                raise ValueError("HEX 缺少结束记录")
        elif kind==".bin" and len(raw)<=LIMIT and not raw.startswith(b"\x7fELF"):
            self.data=dict(enumerate(raw))
        else:
            raise ValueError("仅支持 Intel HEX 或从偏移 0 开始的 BIN，最大 62 KiB")
        if not self.data:
            raise ValueError("空镜像")

    def info(self):
        return dict(bytes=len(self.data), first=hex(min(self.data)), last=hex(max(self.data)), sha256=self.sha256)

class Target:
    def __init__(self,probe,wire):
        self.probe=probe
        self.wire=wire
        self.paused=False
        self.active=False
        self.dirty=False

    def cmd(self,op,*data):
        return self.probe.send(0x50,op,*data)

    def connect(self):
        p=self.probe
        status=p.status()
        if not status["wch"]:
            raise RuntimeError("此固件未启用 WCH，请先安装嵌入式开发版")
        if status["mode"]!="safe" or status["output"]:
            raise RuntimeError("请退出工作模式、关闭电源输出并断开其他调试软件")
        p.send(1,9)
        self.active=True
        time.sleep(.3)
        w=WIRES[self.wire]
        r=self.cmd(1,1,w)
        self.paused=True
        cap=self.cmd(0)
        chip=word(r,4)
        self.chip=chip
        self.size=word(cap,28)
        self.row=int.from_bytes(cap[24:26],"little")
        series=(chip>>16)&0xfff0
        families={0x350:("CH32X035",20480),0x20:("CH32V002",4096),0x30:("CH32V003",2048),
                  0x40:("CH32V004",6144),0x50:("CH32V005",6144),0x60:("CH32V006",8192),0x70:("CH32V007",8192)}
        if not cap[6] or word(cap,8)!=chip or cap[33]!=w or series not in families or self.row not in (64,256) or not 0<self.size<=LIMIT or self.size%self.row:
            raise RuntimeError("芯片识别信息不一致，已停止")
        self.name,self.ram=families[series]
        self.info=dict(chip_id=f"0x{chip:08X}",family=self.name,wire=self.wire,flash_bytes=self.size,row_bytes=self.row)
        return self.info

    def check(self,expected):
        if self.chip!=expected:
            raise ValueError(f"芯片不符，实际为 0x{self.chip:08X}，已取消")

    def keepalive(self):
        # The firmware's status-only opcode 0 does not refresh its 5 s lease.
        self.debug(0)
        st=self.cmd(0)
        if not st[6] or word(st,8)!=self.chip:
            raise RuntimeError("调试会话中断，请重新连接")

    def debug(self,action,*payload):
        return self.cmd(9,action,*payload)

    def halt(self):
        if not self.paused:
            self.debug(1)
            self.paused=True

    def resume(self):
        if self.paused:
            self.debug(2)
            self.paused=False

    def step(self):
        return word(self.debug(3),4)

    def reg(self,n,value=None):
        if not 0<=n<=32:
            raise ValueError("未知寄存器")
        if n==0:
            return 0
        if self.name.startswith("CH32V00") and 16<=n<32:
            if value is not None and value:
                raise ValueError("RV32E 无此寄存器")
            return 0
        reg=struct.pack("<H",0x7b1 if n==32 else 0x1000+n)
        if value is None:
            return word(self.debug(6,*reg),4)
        self.debug(7,*reg,*struct.pack("<I",value))

    def read_flash(self,offset,count):
        if offset<0 or count<1 or offset+count>self.size or (offset|count)&3:
            raise ValueError("Flash 区间无效")
        out=bytearray()
        while len(out)<count:
            n=min(count-len(out),48)
            r=self.cmd(6,*struct.pack("<I",offset+len(out)),n)
            if r[3]!=n:
                raise IOError("Flash 回读长度异常")
            out.extend(r[4:4+n])
        return bytes(out)

    def memory(self,addr,n,data=None):
        if not self.paused or not 0<n<=4096 or addr<0 or (data is not None and len(data)!=n):
            raise ValueError("无效的存储器请求")
        if addr<self.size:
            addr+=FLASH
        a,b=addr&~3,(addr+n+3)&~3
        if FLASH<=a and b<=FLASH+self.size and data is None:
            return self.read_flash(a-FLASH,b-a)[addr-a:addr-a+n]
        if not RAM<=a<b<=RAM+self.ram:
            raise ValueError("仅支持应用 Flash 读取及 RAM 访问")
        if data is not None:
            block=bytearray(self.memory(a,b-a)) if a!=addr or b!=addr+n else bytearray(n)
            block[addr-a:addr-a+n]=data
        else:
            block=bytearray()
        for at in range(a,b,32):
            length=min(32,b-at)
            req=struct.pack("<IB",at,length)
            r=self.debug(4,*req) if data is None else self.debug(5,*req,*block[at-a:at-a+length])
            if r[3]!=length:
                raise IOError("RAM 应答长度异常")
            if data is None:
                block.extend(r[4:4+length])
        return bytes(block[addr-a:addr-a+n])

    def program(self,image,progress=lambda done,total:None):
        if max(image.data)>=self.size:
            raise ValueError("文件超过所连接芯片的 Flash 容量")
        pages=sorted({i//self.row*self.row for i in image.data})
        changed=0
        for i,start in enumerate(pages):
            before=self.read_flash(start,self.row)
            row=bytes(image.data.get(start+j,x) for j,x in enumerate(before))
            if row!=before:
                self.cmd(2,*struct.pack("<I",start))
                for pos in range(0,self.row,32):
                    self.cmd(3,pos,32,*row[pos:pos+32])
                self.dirty=True
                self.cmd(4)
                if self.read_flash(start,self.row)!=row:
                    raise IOError(f"回读失败，偏移 0x{start:X}，请重新烧录")
                changed+=1
            progress(i+1,len(pages))
        self.cmd(5)
        self.paused=self.active=False
        return dict(**self.info,**image.info(),verified=True,rows=len(pages),written=changed,reset=True)

    def close(self):
        if self.active:
            try:
                if self.paused and not self.dirty:
                    self.resume()
            finally:
                if not self.probe.lost:
                    self.probe.send(1,0)
                self.active=False

@contextlib.contextmanager
def target(serial,wire,expected=None):
    with contextlib.closing(Probe(serial)) as p:
        t=Target(p,wire)
        try:
            t.connect()
            if expected is not None:
                t.check(expected)
            yield t
        except Exception as exc:
            if t.dirty:
                raise RuntimeError("写入未完整确认，请勿运行目标，检查供电后重新完整烧录。"+str(exc)) from exc
            raise
        finally:
            try:
                t.close()
            except Exception as exc:
                raise RuntimeError("会话未正常释放，目标可能仍暂停。检查连接和目标程序后再复位。"+str(exc)) from exc
