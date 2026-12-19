'use strict';
(() => {
 const $=id=>document.getElementById(id), h=WchHost, wire=()=>Number($('wire').value);
 let device,info,image,busy=false;
 function message(text,error=false){
   $('msg').textContent=text;
   $('msg').classList.toggle('error',error);
 }
 function progress(value){
   $('progress').value=value;
   $('percent').textContent=Math.floor(value)+'%';
 }
 function update(){
   $('connection').textContent=device?.opened?'已连接':'未连接';
   $('connection').classList.toggle('online',!!device?.opened);
   const ready=info&&device?.opened&&$('ok').checked&&!busy;
   $('connect').disabled=busy||!navigator.hid||!$('ok').checked;
   $('connect').textContent=info?'重新识别':'连接并识别芯片';
   $('close').hidden=!device?.opened;
   $('chip').textContent=info?h.hex(info.id)+' · '+(info.size/1024)+' KiB':'等待识别';
   $('step').disabled=!ready;
   $('flash').disabled=!ready||!image||image.last>=info.size;
   for(const id of ['ok','wire','file','close'])$(id).disabled=busy;
 }
 async function release(){
   const d=device;
   info=device=null;
   $('ok').checked=false;
   if(d?.opened)await d.close().catch(()=>{});
   update();
 }
 async function select(file){
   if(busy||!file)return;
   busy=true;image=null;update();
   progress(0);
   try{
     if(file.size>1048576)throw Error('文件过大');
     const raw=new Uint8Array(await file.arrayBuffer());
     const parsed=h.parse(file.name,raw);
     const sum=await crypto.subtle.digest('SHA-256',raw);
     parsed.hash=Array.from(new Uint8Array(sum),n=>n.toString(16).padStart(2,'0')).join('');
     image=parsed;
     $('filename').textContent=file.name;
     $('meta').textContent=image.mem.size+' B · SHA-256 '+image.hash.slice(0,16)+'…';
     const bad=info&&image.last>=info.size;
     message(bad?'镜像超过目标容量':'已解析文件，偏移 '+h.hex(image.first)+' – '+h.hex(image.last),bad);
   }catch(e){
     $('filename').textContent='重新选择程序文件';$('meta').textContent='Intel HEX / BIN';
     message(e.message,true);
   }finally{busy=false;update();}
 }
 async function act(op){
   if(busy||!$('ok').checked)return;
   if(op==='flash'&&(!image||!info||!confirm('写入 '+h.hex(info.id)+' · '+$('filename').textContent+'\nSHA-256 '+image.hash+'\n将覆盖文件对应的目标地址，完成后复位。请确认引导区和用户数据不在范围内。')))return;
   busy=true;update();
   progress(0);
   message('正在连接，操作结束前请保持供电并停留在此页面。');
   try{
     if(!device?.opened){
       const [d]=await navigator.hid.requestDevice({filters:[{vendorId:0x1a86,productId:0xfe0c}]});
       if(!d)throw Error('未选择 ANILINK');
       device=d;
       await device.open();
     }
     const send=h.transport(device);
     const result=await h.session(send,wire(),op,op==='identify'?null:info.id,image,(i,n)=>{
       progress(i*100/n);
       message('校验进度  '+i+' / '+n+' 页，请勿断电。');
     });
     if(op==='identify'){
       info=result;
       const bad=image&&image.last>=info.size;
       message(bad?'已识别，但文件超过目标容量。':'已识别并恢复运行。可选择程序或执行单条指令。',bad);
     }else if(op==='step')message('PC  '+h.hex(result.pc)+' → '+h.hex(result.next)+'，已继续运行。');
     else message('已校验 '+result.total+' 页，其中写入 '+result.written+' 页。目标已复位运行。');
   }catch(e){
     await release();
     message(e.message+(op==='flash'?' 如已开始写入，请勿运行未完整校验的程序。':' 请核对接线与目标运行状态。'),true);
   }finally{busy=false;update();}
 }
 $('wire').onchange=()=>{
   progress(0);
   $('clock').hidden=wire()===1;
   $('data').textContent=wire()===1?'SWIO':'SWDIO';
   $('power').textContent=(wire()===1?'PC19 悬空。':'')+'断电接线，使用 3.3 V 信号。目标板独立供电，勿接 VCC。';
   info=null;$('ok').checked=false;update();
 };
 $('ok').onchange=update;
 $('file').onchange=e=>select(e.target.files[0]);
 $('drop').ondragover=e=>e.preventDefault();
 $('drop').ondrop=e=>{e.preventDefault();select(e.dataTransfer.files[0]);};
 $('close').onclick=async()=>{await release();message('已断开。');};
 $('connect').onclick=()=>act('identify');
 $('flash').onclick=()=>act('flash');
 $('step').onclick=()=>act('step');
 window.addEventListener('beforeunload',e=>{if(busy){e.preventDefault();e.returnValue='';}});
 navigator.hid?.addEventListener('disconnect',e=>{if(e.device===device){release();message('设备已断开，请检查目标后重新连接。',true);}});
 if(!navigator.hid)message('当前浏览器未提供 WebHID。请使用桌面版 Chrome 或 Edge 打开 HTTPS 页面，或使用免安装版。',true);
 update();
})();
