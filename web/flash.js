/* ANILINK HID only. No network access, vendor probe drivers or device firmware. */
'use strict';
const WchHost = (() => {
  const word=(b,i)=>new DataView(b.buffer,b.byteOffset).getUint32(i,true);
  const le=n=>[n&255,(n>>>8)&255,(n>>>16)&255,(n>>>24)&255];
  const hex=n=>'0x'+n.toString(16).toUpperCase().padStart(8,'0');
  const wait=ms=>new Promise(ok=>setTimeout(ok,ms));
  function parse(name,raw){
    const mem=new Map();
    if(raw.length>1048576)throw Error('文件过大');
    if(/\.bin$/i.test(name)&&raw.length<=63488&&wordSafe(raw)!==0x464c457f){
      raw.forEach((b,i)=>mem.set(i,b));
    }else if(/\.hex$/i.test(name)){
      let base=0,eof=false;
      for(let s of new TextDecoder('utf-8',{fatal:true}).decode(raw).split(/\r?\n/)){
        s=s.trim();if(!s)continue;
        if(eof||s.length>521||!/^:([0-9a-f]{2}){5,}$/i.test(s))throw Error('HEX 格式错误');
        const b=s.slice(1).match(/../g).map(p=>parseInt(p,16));
        if(b[0]+5!==b.length||b.reduce((x,y)=>x+y,0)%256)throw Error('HEX 长度或校验错误');
        const addr=b[1]*256+b[2],op=b[3];
        if(op===0){
          for(let i=0;i<b[0];i++){
            let a=addr+base+i;
            if(a>=0x8000000)a-=0x8000000;
            if(a>=63488||mem.has(a))throw Error('地址超出应用区或重复');
            mem.set(a,b[i+4]);
          }
        }else if(op===1&&!b[0]&&!addr)eof=true;
        else if([2,4].includes(op)&&b[0]===2&&!addr)base=(256*b[4]+b[5])*(op===2?16:65536);
        else if(!([3,5].includes(op)&&!addr&&b[0]===4))throw Error('HEX 记录类型或长度无效');
      }
      if(!eof)throw Error('HEX 缺少结束记录');
    }else throw Error('请选择 Intel HEX 或从 0 开始的 BIN，最大 62 KiB');
    if(!mem.size)throw Error('没有可写数据');
    const addresses=[...mem.keys()].sort((a,b)=>a-b);
    return {mem,first:addresses[0],last:addresses.at(-1)};
  }
  function wordSafe(b){return b.length>=4?word(b,0):0;}
  function transport(device){
    let broken=false;
    return async (...bytes)=>{
      if(broken||!device.opened)throw Error('请重新连接 ANILINK');
      const packet=new Uint8Array(64);packet.set([128,...bytes]);
      let listener,timer;
      const answer=new Promise((resolve,reject)=>{
        listener=event=>{
          const d=event.data;
          if(event.reportId!==0||d.byteLength!==64||d.getUint8(0)!==128)return reject(Error('HID 应答格式错误'));
          resolve(new Uint8Array(d.buffer,d.byteOffset,64).slice());
        };
        device.addEventListener('inputreport',listener);
        timer=setTimeout(()=>reject(Error('USB 超时，检查设备和接线后重新连接')),3200);
      });
      let r;
      try{
        const sent=device.sendReport(0,packet);
        r=await Promise.race([answer, sent.then(()=>answer)]);
      }catch(e){broken=true;throw e;}
      finally{clearTimeout(timer);device.removeEventListener('inputreport',listener);}
      if(r[1])throw Error('设备错误 '+r[1]+'，请检查目标、接线和工作模式');
      return r;
    };
  }
  async function session(send,wire,action,expected,image,progress=()=>{},entered=false){
    if(![1,2].includes(wire)||!['identify','flash','step'].includes(action))throw Error('请选择接口和操作');
    if(action!=='identify'&&!expected)throw Error('请先识别目标');
    const status=await send(0),caps=await send(0x35),panel=await send(0x30);
    if(!(word(caps,4)&256))throw Error('请先安装嵌入式开发版固件');
    if(status[3] !== (entered?9:0)||panel[8])throw Error('请先退出其他工作模式并关闭输出');
    const cmd=(...args)=>send(0x50,...args);
    if(!entered)await send(1,9);
    let active=true,paused=false,dirty=false;
    try{
      await wait(300);
      const id=word(await cmd(1,1,wire),4);
      paused=true;
      const info=await cmd(0);
      const size=word(info,28),row=info[24]+256*info[25];
      if(!id||!info[6]||word(info,8)!==id||info[33]!==wire||![64,256].includes(row)||!size||size>63488||size%row)throw Error('目标信息异常');
      if(expected&&expected!==id)throw Error('芯片已改变，请重新识别');
      if(action==='identify')return {id,size,row};
      if(action==='step'){
        const pc=word(await cmd(9,0),8);
        return {pc,next:word(await cmd(9,3),4)};
      }
      if(!image?.mem?.size||image.last>=size)throw Error('镜像超出目标 Flash');
      const pages=[...new Set([...image.mem.keys()].map(a=>a-a%row))].sort((a,b)=>a-b);
      async function read(offset){
        const data=new Uint8Array(row);
        for(let i=0;i<row;i+=48){
          const n=Math.min(row-i,48),r=await cmd(6,...le(offset+i),n);
          if(r[3]!==n)throw Error('回读长度异常');
          data.set(r.subarray(4,4+n),i);
        }
        return data;
      }
      let written=0,done=0;
      for(const offset of pages){
        const before=await read(offset);
        const data=before.map((v,i)=>image.mem.get(offset+i)??v);
        if(data.some((v,i)=>v!==before[i])){
          await cmd(2,...le(offset));
          for(let i=0;i<row;i+=32)await cmd(3,i,32,...data.slice(i,i+32));
          dirty=true;
          await cmd(4);
          const check=await read(offset);
          if(check.some((v,i)=>v!==data[i]))throw Error('回读不一致，偏移 '+hex(offset));
          written++;
        }
        progress(++done,pages.length);
      }
      await cmd(5);
      active=false;
      return {written,total:pages.length};
    }catch(e){
      if(dirty)throw Error('写入未完整确认，请勿运行目标，排查后重新烧录。'+e.message);
      throw e;
    }finally{
      if(active){
        try{if(paused&&!dirty)await cmd(9,2);}
        finally{await send(1,0);}
      }
    }
  }
  return {parse,session,transport,hex};
})();
if(typeof module!=='undefined')module.exports=WchHost;
