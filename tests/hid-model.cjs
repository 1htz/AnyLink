module.exports=function mock(){
  class Fake extends EventTarget{
    constructor(){
      super();this.mem=new Uint8Array(63488).fill(42);this.log=[];this.opened=false;
      this.page=0;this.mode=0;this.choosers=0;
    }
    async open(){this.opened=true;}
    async close(){this.opened=false;}
    async sendReport(_,b){
      const r=new Uint8Array(64),v=new DataView(r.buffer),u=new DataView(b.buffer);
      const n=b[1],op=b[2];r[0]=128;this.log.push([n,op]);
      if(n===53){r[2]=1;r[3]=3;r[5]=1;r[11]=2;r.set([0,1,8],16);}
      if(n===0)r[3]=this.mode;
      if(n===1){
        this.mode=op;
        if(op===9)this.page=8;
        if(!op)this.attached=false;
      }
      if(n===48){r[2]=2;r[4]=this.page;r[5]=this.mode;r[8]=this.power||0;}
      if(n===60){
        if(op===1)this.page=b[3];
        r[2]=1;r[3]=r[8]=this.page;r[6]=this.mode;r[16]=1;
      }
      if(n===61){
        r[2]=1;r[3]=this.page;
        const lines={
          0:['DAP','ARM 调试','CMSIS-DAP','接口','SWD','目标','未连接'],
          1:['TTL','串口助手','USB-TTL','波特率','115200','串口','未打开'],
          8:['WCH 烧录','沁恒调试','WCH-Link','接口','双线 SDI','目标',this.attached?'已连接':'未连接']
        }[this.page];
        r[6]=2;
        const msg=new TextEncoder().encode(lines[op]||'');
        r[7]=msg.length;r.set(msg,12);
      }
      if(n===80){
        const id=this.changed?0x03560631:0x03560671;
        if(op===5){this.mode=0;this.attached=false;}
        if(op===10)v.setUint32(4,0xc82,true);
        if(op===1){this.attached=true;this.wire=b[4];v.setUint32(4,id,true);}
        if(op===0){
          v.setUint32(8,id,true);r[6]=Number(!!this.attached);r[33]=this.wire;r[25]=1;v.setUint32(28,this.mem.length,true);
        }
        if(op===2){this.offset=u.getUint32(3,true);this.buf=new Uint8Array(256);}
        if(op===3)this.buf.set(b.slice(5,5+b[4]),b[3]);
        if(op===4){
          this.mem.set(this.buf,this.offset);
          if(this.corrupt)this.mem[this.offset]^=1;
        }
        if(op===6){
          const a=u.getUint32(3,true);
          r[3]=b[7];r.set(this.mem.slice(a,a+b[7]),4);
        }
        if(op===9&&b[3]===0)v.setUint32(8,0x8000000,true);
        if(op===9&&b[3]===3)v.setUint32(4,0x8000004,true);
      }
      const e=new Event('inputreport');e.reportId=0;e.data=v;
      this.dispatchEvent(e);
    }
  }
  window.fake=new Fake();
  Object.defineProperty(navigator,'hid',{configurable:true,value:{requestDevice:async()=>{fake.choosers++;return [fake];},addEventListener:(n,fn)=>{if(n==='disconnect')fake.unplug=()=>fn({device:fake});}}});
};
