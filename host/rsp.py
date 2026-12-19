"""Single-client, loopback-only RV32 GDB Remote Serial Protocol server."""
import select
import socket
import struct
import time

def xml():
    names=[f"x{i}" for i in range(32)]+["pc"]
    regs="".join(f'<reg name="{n}" bitsize="32" regnum="{i}" type="{("code_ptr" if i==32 else "int")}"/>' for i,n in enumerate(names))
    return ('<?xml version="1.0"?><!DOCTYPE target SYSTEM "gdb-target.dtd">'
            '<target><architecture>riscv:rv32</architecture><feature name="org.gnu.gdb.riscv.cpu">'
            +regs+'</feature></target>')

def encode(value):
    return struct.pack("<I",value).hex()

def frame(payload):
    body=payload.encode("ascii")
    return b"$"+body+b"#"+f"{sum(body)&255:02x}".encode()

class Server:
    def __init__(self,t,conn):
        self.t=t
        self.conn=conn
        self.bp=set()
        self.ack=True
        self.last=b""
        self.last_poll=time.monotonic()

    def ready(self,timeout):
        if time.monotonic()-self.last_poll>=1:
            self.t.keepalive()
            self.last_poll=time.monotonic()
        return bool(select.select([self.conn],[],[],timeout)[0])

    def byte(self):
        while not self.ready(.25):
            pass
        data=self.conn.recv(1)
        if not data:
            raise EOFError
        return data

    def get(self):
        while True:
            ch=self.byte()
            if ch==b"\x03":
                return ch
            if ch==b"-" and self.ack:
                self.conn.sendall(self.last)
            if ch!=b"$":
                continue
            data=bytearray()
            while True:
                ch=self.byte()
                if ch==b"#":
                    break
                if len(data)>=16384:
                    raise IOError("GDB 报文过大")
                data.extend(ch)
            check=self.byte()+self.byte()
            if f"{sum(data)&255:02x}".encode()!=check.lower():
                if self.ack:
                    self.conn.sendall(b"-")
                continue
            if self.ack:
                self.conn.sendall(b"+")
            return bytes(data)

    def run_until(self,single):
        if single:
            self.t.step()
            return "S05"
        # Firmware exposes no trigger CSRs. Compare PC after each hardware
        # step while breakpoints exist. Never patch an instruction in flash.
        if not self.bp:
            self.t.resume()
        while True:
            if self.ready(0 if self.bp else .12):
                ch=self.conn.recv(1,socket.MSG_PEEK)
                if not ch:
                    raise EOFError
                if ch==b"+":
                    self.conn.recv(1)
                    continue
                self.t.halt()
                if ch==b"\x03":
                    self.conn.recv(1)
                return "S02"
            if self.bp:
                pc=self.t.step()
                if pc in self.bp or (pc<63488 and pc+0x08000000 in self.bp) or (0x08000000<=pc<0x0800f800 and pc-0x08000000 in self.bp):
                    return "S05"
            if not self.bp and word_status(self.t)&0x300:
                self.t.halt()
                return "S05"

    def handle(self,p):
        t=self.t
        if p.startswith("qSupported"):
            return "PacketSize=2000;qXfer:features:read+;QStartNoAckMode+;vContSupported+"
        if p=="QStartNoAckMode":
            self.ack=False
            return "OK"
        if p.startswith("qXfer:features:read:target.xml:"):
            off,size=(int(x,16) for x in p.rsplit(":",1)[1].split(","))
            doc=xml()
            return ("l" if off+size>=len(doc) else "m")+doc[off:off+size]
        if p=="?": return "S05"
        if p=="\x03":
            t.halt()
            return "S02"
        if p.startswith("qAttached"): return "1"
        if p=="qC": return "QC1"
        if p=="qfThreadInfo": return "m1"
        if p=="qsThreadInfo": return "l"
        if p.startswith("qThreadExtraInfo,"): return "RV32".encode().hex()
        if p.startswith(("H","T","qSymbol:","QThreadEvents:")): return "OK"
        if p=="qOffsets": return "Text=0;Data=0;Bss=0"
        if p=="g": return "".join(encode(t.reg(i)) for i in range(33))
        if p.startswith("p"):
            n=int(p[1:],16)
            return encode(t.reg(n)) if n<33 else ""
        if p.startswith("P"):
            n,v=p[1:].split("=")
            t.reg(int(n,16),struct.unpack("<I",bytes.fromhex(v))[0])
            return "OK"
        if p.startswith("m"):
            a,n=(int(v,16) for v in p[1:].split(","))
            return t.memory(a,n).hex()
        if p.startswith("M"):
            loc,hexdata=p[1:].split(":")
            a,n=(int(v,16) for v in loc.split(","))
            t.memory(a,n,bytes.fromhex(hexdata))
            return "OK"
        if p.startswith(("Z0,","z0,","Z1,","z1,")):
            _,a,_=p.split(",")
            (self.bp.add if p[0]=="Z" else self.bp.discard)(int(a,16))
            return "OK"
        if p=="vCont?":return "vCont;c;s"
        if p.startswith("vCont;"):
            act=p.split(";")[1].split(":")[0]
            return self.run_until(act=="s") if act in ("s","c") else ""
        if p.startswith(("s","c")):
            if p[1:]:
                t.reg(32,int(p[1:],16))
            return self.run_until(p[0]=="s")
        if p in ("D","k") or p.startswith(("D;","vKill;")):
            t.resume()
            return "OK"
        return ""

    def serve(self):
        try:
            while True:
                packet=self.get()
                try:
                    ans="" if packet.startswith(b"X") else self.handle(packet.decode("ascii"))
                except (ValueError,IndexError,struct.error):
                    ans="E01"
                self.last=frame(ans)
                self.conn.sendall(self.last)
                if packet in (b"D",b"k") or packet.startswith((b"D;",b"vKill;")):
                    return
        except (EOFError,ConnectionError):
            return

def word_status(t):
    return int.from_bytes(t.debug(0)[4:8],"little")

def listen(make_target,port,announce,timeout=90):
    if not 1<=port<=65535:raise ValueError("端口号无效")
    with socket.socket() as listener:
        listener.bind(("127.0.0.1",port))
        listener.listen(1)
        listener.settimeout(timeout)
        announce(port)
        conn,_=listener.accept()
        with conn:
            conn.setsockopt(socket.IPPROTO_TCP,socket.TCP_NODELAY,1)
            conn.settimeout(5)
            # Merely opening a listening port must not pause the user's MCU.
            if not select.select([conn],[],[],8)[0] or conn.recv(1,socket.MSG_PEEK) not in (b"+",b"$"):
                return
            with make_target() as t:
                Server(t,conn).serve()
