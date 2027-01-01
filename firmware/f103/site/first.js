'use strict';
const $=s=>document.querySelector(s);
const ready=$('#ready'),connect=$('#connect'),flash=$('#flash'),stopBtn=$('#stop'),bar=$('progress');
const errors=['','操作顺序错误，请重新连接','未识别目标，请检查供电、共地、PB6 数据线与 PB7 时钟线',
 '目标芯片不匹配，仅支持 CH32X035G8U6（0x03560671）','目标启用了读保护，已拒绝写入',
 '此版 F103 下载器仅支持空片。请将本页新版 HEX 刷入 F103 后重试。',
 '双线通信失败，请检查接线及供电','引导页校验值不匹配，请刷新页面',
 'Flash 写入失败，请断电检查目标板','回读不一致，请停止使用并检查目标板',
 '释放目标失败，请将两板断电','目标已暂停，请先退出其他调试器'];
let dev,seq=0,pending,busy=false,verified=false,stop=false;
function status(text,state=''){
  $('#dot').className=state;
  $('#message').textContent=text;
}
function controls(){
  connect.disabled=busy||!ready.checked||!navigator.hid;
  flash.disabled=busy||!ready.checked||!verified||!dev?.opened;
  ready.disabled=busy;
  stopBtn.hidden=!busy||!dev?.opened;
}
function onReport(e){
  const v=e.data;
  if(!pending||e.device!==dev||e.reportId!==0||v.byteLength!==64)return;
  for(let i=0;i<8;i++)if(v.getUint8(i)!==pending.packet[i])return;
  pending.finish(null,v);
}
function request(op,page=0,part=0,data=[]){
  if(!dev?.opened||pending)return Promise.reject(Error('连接已失效，请重新识别'));
  const packet=new Uint8Array(64);
  packet.set([65,70,48,49,op,++seq&255,page,part]);packet.set(data,8);
  return new Promise((resolve,reject)=>{
    const timer=setTimeout(()=>finish(Error('等待超时，请检查接线并重新连接')),6000);
    function finish(err,v){
      if(pending?.packet!==packet)return;
      clearTimeout(timer);pending=null;
      if(err)return reject(err);
      const code=v.getUint8(8),releaseFailed=v.getUint8(10);
      if(code||releaseFailed){
        const error=Error((errors[code]||'未知错误')+(releaseFailed?'。请将两板断电':''));
        error.noTarget=code===2&&!releaseFailed;
        return reject(error);
      }
      resolve(v);
    }
    pending={finish,packet};
    dev.sendReport(0,packet).catch(finish);
  });
}
async function close(){
  verified=false;
  const old=dev;dev=null;
  old?.removeEventListener('inputreport',onReport);
  if(old?.opened)await old.close().catch(()=>{});
}
function checkStop(){
  if(stop)throw Error('已停止。请断电检查接线，重新识别后可继续写入引导');
}
// CHECK and BEGIN can lose the idle SDI link after a previous release.
// Only an explicit NO_TARGET with clean release is safe to retry.
async function identify(op){
  if(op!==2&&op!==3)throw Error('操作顺序错误');
  for(let attempt=1;attempt<=4;attempt++){
    checkStop();
    try{
      const reply=await request(op,op===3?1:0);
      if(reply.getUint32(12,true)!==0x03560671)throw Error(errors[3]);
      return;
    }catch(e){
      if(!e.noTarget||attempt===4)throw e;
      checkStop();
      status('正在重新识别目标 · '+(attempt+1)+' / 4');
      await new Promise(resolve=>setTimeout(resolve,12));
    }
  }
}
async function operation(fn){
  if(busy||!ready.checked)return;
  busy=true;stop=false;bar.value=0;controls();
  try{await fn();}
  catch(e){
    if(dev?.opened)await request(6).catch(()=>{});
    await close();
    $('#device').textContent='未完成';
    status(e.message,'fail');
  }finally{busy=false;controls();}
}
connect.onclick=()=>operation(async()=>{
  const chooser=navigator.hid.requestDevice({filters:[{vendorId:0xcafe,productId:0x4004,usagePage:0xff35,usage:1}]});
  await close();
  const [selected]=await chooser;
  if(!selected)throw Error('未选择开发板');
  if(selected.productName!=='ANILINK F103 FirstFlash')throw Error('请选择已刷入本页 HEX 的 F103');
  dev=selected;await dev.open();
  dev.addEventListener('inputreport',onReport);
  $('#device').textContent='F103 已连接';status('正在识别目标芯片…');controls();
  const info=await request(1);checkStop();
  if(info.getUint8(16)!==5)throw Error('请先将本页的新版 HEX 刷入 F103，再重新连接。');
  await identify(2);checkStop();
  verified=true;
  $('#device').textContent='CH32X035G8U6 · 0x03560671';
  status('已识别。写入时仅更新引导区中内容不同的页。','ok');
});
async function loadBoot(){
  const file=$('#boot').files[0];
  if(!file || file.size!==5616)throw Error('请先选择 5,616 字节的 boot.bin');
  const bin=new Uint8Array(await file.arrayBuffer());
  try{
    const hash=new Uint8Array(await crypto.subtle.digest('SHA-256',bin));
    if(bin.length!==5616||Array.from(hash,b=>b.toString(16).padStart(2,'0')).join('')!==
      'ac89fdce1b74b44150e637e46ab690ac2daae228499422255aedbb9fcecefb5e')throw Error('引导文件校验失败，未写入');
    const pages=new Uint8Array(5632).fill(255);pages.set(bin);return pages;
  }finally{bin.fill(0);}
}
flash.onclick=()=>operation(async()=>{
  if(!verified||!dev?.opened)throw Error('请重新识别目标');
  verified=false;
  status('正在核对引导文件…');
  const pages=await loadBoot();
  try{
    checkStop();
    await identify(3);
    for(let i=0;i<248;i+=8){
      checkStop();
      status('检查用户区 · '+(i/4)+' / 62 KB');
      await request(7,i);bar.value++;
    }
    for(let i=21;i>=0;i--){
      status('写入并回读校验 · '+(22-i)+' / 22 页');
      for(let j=0;j<5;j++){
        checkStop();
        const start=i*256+j*56;
        await request(4,i,j,pages.subarray(start,Math.min(start+56,(i+1)*256)));
      }
      bar.value++;
    }
    await request(5);
  }finally{pages.fill(0);}
  await close();
  $('#device').textContent='22 页校验通过';
  status('引导已就绪。两板断电并拆线，再单独连接 ANILINK 安装应用。','ok');
  ready.checked=false;
});
ready.onchange=()=>{if(!ready.checked)verified=false;controls();};
stopBtn.onclick=()=>{stop=true;status('等待当前操作结束…');};
if(navigator.hid)navigator.hid.addEventListener('disconnect',e=>{
  if(e.device!==dev)return;
  pending?.finish(Error('开发板连接中断，请断电检查'));
  void close();controls();$('#device').textContent='开发板已断开';
  status('请检查接线，重新识别目标。','fail');
});
else status('请通过 HTTPS 使用支持 WebHID 的桌面版 Chrome 或 Edge。','fail');
controls();
