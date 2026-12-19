import unittest,tempfile,sys,json
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/"host"))
from probe import Image,Target
from anilink import parse,execute
from ide import configure

class ProbeModel:
    lost=False
    def __init__(self,chip=0x03560671,wire=2,row=256):
        self.chip,self.wire,self.row=chip,wire,row
        self.data=bytearray([34])*63488
        self.log=[]
        self.corrupt=False
    def status(self):
        return dict(wch=True,mode="safe",output=False)
    def send(self,*p):
        self.log.append(p[:2])
        r=bytearray(64)
        if p[0]==1:return r
        op=p[1]
        if op==1:
            assert p[3]==self.wire
            r[4:8]=self.chip.to_bytes(4,"little")
        elif op==0:
            r[6]=1;r[8:12]=self.chip.to_bytes(4,"little")
            r[24:26]=self.row.to_bytes(2,"little")
            r[28:32]=(len(self.data)).to_bytes(4,"little")
            r[33]=self.wire
        elif op==6:
            a=int.from_bytes(bytes(p[2:6]),"little")
            r[3]=p[6];r[4:4+p[6]]=self.data[a:a+p[6]]
        elif op==2:
            self.offset=int.from_bytes(bytes(p[2:6]),"little")
            self.staged=bytearray()
        elif op==3:
            assert p[2]==len(self.staged) and p[3]==len(p[4:])==32
            self.staged.extend(p[4:])
        elif op==4:
            assert len(self.staged)==self.row
            if self.corrupt:self.staged[1]^=1
            self.data[self.offset:self.offset+self.row]=self.staged
        return r

class Tests(unittest.TestCase):
    def setUp(self):
        tmp=tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root=Path(tmp.name)
    def image(self,content,ext=".hex"):
        f=self.root/("app"+ext)
        f.write_bytes(content)
        return Image(f)
    def test_images(self):
        i=self.image(b":020000040800F2\n:0400010001020304F1\n:00000001FF")
        self.assertEqual(i.data,{1:1,2:2,3:3,4:4})
        for s in (b":00000001FF",b":0400010001020304F0",b":0100000001FE",b":0100000001FE\n:0100000002FD\n:00000001FF"):
            with self.assertRaises(ValueError):self.image(s)
        for contents,ext in ((b"\x7fELF",".bin"),(b"A",".elf"),(b"0"*63489,".bin")):
            with self.assertRaises(ValueError):self.image(contents,ext)
    def test_flash(self):
        i=self.image(b":0400010001020304F1\n:00000001FF")
        for chip,wire,row in [(0x03560671,"sdi",256),(0x00300500,"swio",64),(0x00530620,"swio",256)]:
            p=ProbeModel(chip,2 if wire=="sdi" else 1,row)
            t=Target(p,wire)
            t.connect();t.check(chip)
            self.assertEqual(t.program(i)["written"],1)
            self.assertEqual(p.data[:6],b'"\1\2\3\4"')
            self.assertEqual(p.log[-1],(80,5))
            t=Target(p,wire);t.connect()
            self.assertEqual(t.program(i)["written"],0)
    def test_guard(self):
        p=ProbeModel();t=Target(p,"sdi");t.connect()
        with self.assertRaises(ValueError):t.check(42)
        self.assertNotIn((80,4),p.log)
        t.keepalive();self.assertEqual(p.log[-2:],[(80,9),(80,0)])
        p.corrupt=True
        with self.assertRaises(IOError):t.program(self.image(b"abc",".bin"))
        t.close()
        self.assertNotIn((80,5),p.log)
        self.assertEqual(p.log[-1],(1,0))
    def test_cli(self):
        for args in ["flash abc.bin","identify --wire sdi","gdb --wire sdi --confirm","setup . --wire sdi"]:
            with self.assertRaises(ValueError):parse(args.split())
        self.assertIn("flash",execute(parse(["schema"]))["requires_confirmation"])
    def test_eide(self):
        f=self.root/".eide"/"eide.yml";f.parent.mkdir()
        cfg={"type":"RISC-V","targets":{"Run":{"uploader":"abc"},"Keep":{"uploader":"other"}}}
        old=json.dumps(cfg);f.write_text(old)
        def setup(apply):
            return configure(self.root,"sdi",0x03560671,"TEST",eide="Run",apply=apply)
        self.assertFalse(setup(False)["applied"])
        self.assertEqual(f.read_text(),old)
        result=setup(True)
        self.assertEqual(Path(result["backup"]).read_text(),old)
        self.assertEqual(json.loads(f.read_text())["targets"]["Keep"]["uploader"],"other")
        self.assertTrue(Path(result["workspace"]).exists())
        with self.assertRaises(ValueError):setup(True)

if __name__=="__main__":unittest.main()
