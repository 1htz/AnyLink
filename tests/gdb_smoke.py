"""Run a real RISC-V GDB against a deterministic, offline target model."""
import os,sys,socket,threading,subprocess,tempfile,contextlib
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/"host"))
from rsp import listen
from probe import Target

class Model:
    def __init__(self):
        self.regs=[0]*33
        self.regs[32]=0x8000000
        self.regs[2]=0x20001000
        self.ram=bytearray(6144)
        self.ram[0]=42
        self.running=True
        self.lost=False
    def status(self):return dict(mode="safe",wch=True,output=False)
    def send(self,*p):
        r=bytearray(64)
        if p[0]==1:return r
        assert p[0]==80
        if p[1]==1:
            self.running=False
            r[4:8]=(0x03560671).to_bytes(4,"little")
        elif p[1]==0:
            r[6]=1;r[33]=2;r[25]=1
            r[8:12]=(0x03560671).to_bytes(4,"little")
            r[28:32]=(63488).to_bytes(4,"little")
        elif p[1]==6:
            a=int.from_bytes(bytes(p[2:6]),"little")+0x8000000
            n=p[6];assert n<=48 and n%4==0
            r[3]=n;r[4:4+n]=self.memory(a,n)
        else:
            assert p[1]==9
            op=p[2]
            if op==0:r[4:8]=(0xc00 if self.running else 0x300).to_bytes(4,"little")
            elif op in (1,2):self.running=op==2
            elif op==3:
                assert not self.running
                self.regs[32]+=4;r[4:8]=self.regs[32].to_bytes(4,"little")
            elif op in (6,7):
                reg=p[3]+256*p[4]
                n=32 if reg==0x7b1 else reg-0x1000
                assert 0<=n<=32 and not self.running
                if op==7:self.regs[n]=int.from_bytes(bytes(p[5:9]),"little")
                r[4:8]=self.regs[n].to_bytes(4,"little")
            else:
                assert op in (4,5)
                a=int.from_bytes(bytes(p[3:7]),"little")
                n=p[7];assert a%4==0 and n%4==0 and n<=32
                r[3]=n;r[4:4+n]=self.memory(a,n,bytes(p[8:]) if op==5 else None)
        return r
    def memory(self,a,n,data=None):
        if 0x8000000<=a<0x8010000:return (b"\x13\0\0\0"*1024)[:n]
        if a<0x20000000 or a+n>0x20001800:raise ValueError()
        a-=0x20000000
        if data is not None:self.ram[a:a+n]=data
        return bytes(self.ram[a:a+n])

def run(gdb,gcc):
    with tempfile.TemporaryDirectory() as tmp:
        root=Path(tmp)
        src=root/"main.c"
        src.write_text("volatile int counter=42;\nint main(void){\n counter++;\n return counter;\n}\n")
        subprocess.run([gcc,"-march=rv32imac","-mabi=ilp32","-g","-O0","-nostdlib","-msmall-data-limit=0","-Wl,-Ttext=0x8000000,-Tdata=0x20000000,-e,main",src,"-o",root/"main.elf"],check=True)
        with socket.socket() as s:
            s.bind(("127.0.0.1",0))
            port=s.getsockname()[1]
        model=Model()
        ready=threading.Event()
        @contextlib.contextmanager
        def attach():
            t=Target(model,"sdi")
            try:
                t.connect()
                yield t
            finally:t.close()
        server=threading.Thread(target=listen,args=(attach,port,lambda _:ready.set()),daemon=True)
        server.start()
        assert ready.wait(5)
        cmd=[gdb,"-nx","-batch","main.elf"]
        for item in ["set pagination off",f"target remote 127.0.0.1:{port}","info line main","p counter","break *0x8000008","continue","p/x $pc","stepi","p/x $pc","set variable counter = 123","p counter","detach"]:
            cmd+=["-ex",item]
        out=subprocess.run(cmd,cwd=tmp,capture_output=True,text=True,timeout=20)
        print(out.stdout,out.stderr)
        server.join(2)
        assert out.returncode==0 and not server.is_alive() and model.running
        assert model.regs[32]==0x800000c and model.ram[0]==123
        assert all(s in out.stdout for s in ["= 42","= 123","0x8000008","0x800000c","main.c","Breakpoint 1,"])
        print("PASS actual GDB + ELF/DWARF + model")
if __name__=="__main__":run(*sys.argv[1:])
