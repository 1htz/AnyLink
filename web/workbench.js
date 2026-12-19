'use strict';
// Loaded in the workbench. All transfers run inside its existing HID queue.
const AniWch = (() => {
  const host=WchHost;
  async function run(action,d,signal,nav,request,probe){
    if(!d.wiringConfirmed || ![1,2].includes(d.wire))throw Error('请确认接线和供电');
    const start=await nav(),entered=start[6]===9;
    if(start[3]!==8 || (start[6] && !entered))throw Error('请先在设备退出其他业务');
    if(entered && (await request(0x50,0))[6])throw Error('目标正被占用，请先结束调试');
    let touched=false,occupied=false;
    async function send(cmd,op,...rest){
      // The local buttons can change the menu even while polling is queued.
      if(cmd===1 || (cmd===0x50 && [1,4,5].includes(op))){
        const state=await nav();
        if(cmd===1 && op===0 && (!touched || occupied || state[3]!==8 || state[6]!==9))return;
        if(state[3]!==8 || state[6]!==((cmd===1 && op===9)?0:9))throw Error('设备已切换功能');
        if((cmd===1 && op===9) || (cmd===0x50 && op===1)){
          if(signal?.aborted)throw Error('操作已取消');
          if(cmd===0x50 && (await request(0x50,0))[6]){
            occupied=true;
            throw Error('目标已被另一调试会话占用');
          }
        }
        touched=true;
      }
      return request(cmd,op,...rest);
    }
    if(action==='probe'){
      if(d.wire!==2)throw Error('读取状态仅适用于双线 SDI');
      if(!entered){
        if((await request(0x30))[8])throw Error('请先关闭输出');
        await send(1,9);
      }
      try{return await probe();}
      finally{if(!entered)await send(1,0);}
    }
    const transfer=(...args)=>args.length===1?request(...args):send(...args);
    const result=await host.session(transfer,d.wire,action,d.id,d.image,d.progress,entered);
    if(entered && touched){
      const state=await nav();
      if(state[3]===8 && !state[6] && !state[7] && state[8]===8)await request(1,9);
    }
    return result;
  }

  function mount(root,service){
    root.innerHTML=[
      '<div class="desk wch"><aside class="side">',
      '<h3>目标接口</h3><select aria-label="目标接口" name="wire"><option value="2">双线 SDI · CH32X035</option><option value="1">单线 SWIO · CH32V005 等</option></select>',
      '<div class="pins"><div>PC18 <i></i> <b data-pin>SWDIO</b></div><div>PC19 <i></i> <b data-clock>SWCLK</b></div><div>GND <i></i> <b>GND</b></div></div>',
      '<p>断电接线，信号电平 3.3 V。目标板独立供电，VCC 不互连。识别时目标会短暂停核。</p>',
      '<label class="flag"><input type="checkbox" name="wiringConfirmed">已确认供电、共地和接线</label>',
      '<div class="barline"><button class="primary" data-identify>识别芯片</button><button data-probe>读取目标状态</button></div>',
      '</aside><section class="inner"><h3>目标芯片</h3><div class="chipline"><strong data-chip>等待识别</strong><button data-instruction>执行一条指令</button></div>',
      '<h3>目标程序</h3><div class="wch-file"><input type="file" accept=".hex,.bin" aria-label="选择目标程序"><span data-filename>选择或拖入 HEX / BIN</span><small data-fileinfo>文件仅在本机解析，BIN 从偏移 0 写入</small></div>',
      '<div class="barline"><button class="primary" data-flash>下载并校验</button><progress max="100" value="0" aria-label="校验进度"></progress><output>0%</output></div>',
      '<p role="status" data-message></p><div class="extras"><a href="downloads/ANILINK-Windows-x64.zip" download>Windows 免安装版 ↓</a>',
      '<a href="https://github.com/1htz/AnyLink/blob/main/docs/IDE.md" target="_blank" rel="noopener">VS Code / EIDE ↗</a>',
      '<a href="https://github.com/1htz/AnyLink/blob/main/docs/AI.md" target="_blank" rel="noopener">AI 与 CLI ↗</a></div>',
      '</section></div>'
    ].join('');
    const view=root.firstElementChild, q=sel=>view.querySelector(sel);
    const wire=q('select'),ok=q('input[type=checkbox]'),file=q('input[type=file]');
    const abort=new AbortController();
    const navigation=root.closest('#ani-sync').querySelectorAll('.mode-nav,[data-settings]');
    function lock(value){navigation.forEach(node=>node.inert=value);}
    const connected=!!service?.execute;
    let info=null,image=null,busy=false;
    function message(text,bad=false){
      q('[data-message]').textContent=text;
      q('[data-message]').classList.toggle('warning',bad);
    }
    function progress(n,total=1){
      const pct=Math.floor(n*100/total);
      q('progress').value=pct;q('output').textContent=pct+'%';
    }
    function update(){
      const ready=connected && ok.checked && !busy;
      ok.disabled=busy||!connected;
      wire.disabled=file.disabled=busy;
      q('[data-identify]').disabled=q('[data-probe]').disabled=!ready;
      q('[data-identify]').textContent=info?'重新识别':'识别芯片';
      q('[data-instruction]').disabled=!ready||!info;
      q('[data-flash]').disabled=!ready||!info||!image||image.last>=info.size;
      q('[data-chip]').textContent=info?host.hex(info.id)+' · '+info.size/1024+' KiB':'等待识别';
    }
    function prompt(){
      message(connected?'确认接线后识别芯片，或先选择目标程序。':'请返回设备页连接 ANILINK，切到 WCH-Link。');
    }
    function display(text){
      if(info && image && image.last>=info.size)message('文件超出芯片容量，请重新选择。',true);
      else message(text);
    }
    async function choose(f){
      if(!f||busy)return;
      busy=true;image=null;update();progress(0);
      try{
        if(f.size>1048576)throw Error('文件过大');
        const bytes=new Uint8Array(await f.arrayBuffer());
        const parsed=host.parse(f.name,bytes);
        const digest=await crypto.subtle.digest('SHA-256',bytes);
        const hash=Array.from(new Uint8Array(digest),v=>v.toString(16).padStart(2,'0')).join('');
        image={...parsed,hash,name:f.name};
        q('[data-filename]').textContent=f.name;
        q('[data-fileinfo]').textContent=parsed.mem.size+' B · '+host.hex(parsed.first)+' – '+host.hex(parsed.last)+' · SHA-256 '+hash.slice(0,16)+'…';
        display('已解析文件。下载前请核对目标型号和地址。');
      }catch(e){
        q('[data-filename]').textContent='重新选择 HEX / BIN';
        q('[data-fileinfo]').textContent='';message(e.message,true);
      }finally{busy=false;update();}
    }
    async function act(action){
      if(!connected||busy||!ok.checked)return;
      if(action==='flash'&&(!info||!image||image.last>=info.size||!confirm(
        '写入外部目标 '+host.hex(info.id)+'\n'+image.name+'\n'+host.hex(image.first)+' – '+host.hex(image.last)+
        '\nSHA-256 '+image.hash+'\n将覆盖文件对应地址并复位目标。请确认引导区和用户数据不在写入范围内。')))return;
      busy=true;lock(true);update();progress(0);
      message('正在访问目标，请保持供电，暂勿切换功能。');
      try{
        const result=await service.execute('WCH 烧录',action,{
          wire:Number(wire.value),wiringConfirmed:true,id:action==='identify'?null:info?.id,image,
          progress:(i,n)=>{progress(i,n);message('校验进度 '+i+' / '+n+' 页，请勿断电。');}
        },{signal:abort.signal});
        if(action==='identify'){info=result;display('已识别并恢复运行。');}
        if(action==='probe')message('DMSTATUS '+host.hex(result.status)+' · '+(result.halted?'暂停':'运行'));
        if(action==='step')message('PC '+host.hex(result.pc)+' → '+host.hex(result.next)+'，已继续运行。');
        if(action==='flash')message('已校验 '+result.total+' 页，写入 '+result.written+' 页。目标已复位运行。');
      }catch(e){
        info=null;ok.checked=false;message(e.message,true);
      }finally{busy=false;if(!abort.signal.aborted)lock(false);update();}
    }
    wire.onchange=()=>{
      const single=wire.value==='1';
      q('[data-pin]').textContent=single?'SWIO':'SWDIO';
      q('[data-clock]').textContent=single?'悬空':'SWCLK';
      q('[data-probe]').hidden=single;
      info=null;ok.checked=false;progress(0);prompt();update();
    };
    ok.onchange=update;
    file.onchange=()=>{choose(file.files[0]);file.value='';};
    q('.wch-file').ondragover=e=>e.preventDefault();
    q('.wch-file').ondrop=e=>{e.preventDefault();choose(e.dataTransfer.files[0]);};
    for(const [selector,op] of [['identify','identify'],['instruction','step'],['probe','probe'],['flash','flash']]){
      q('[data-'+selector+']').onclick=()=>act(op);
    }
    const unload=e=>{if(busy){e.preventDefault();e.returnValue='';}};
    window.addEventListener('beforeunload',unload);
    prompt();update();
    return ()=>{abort.abort();lock(false);window.removeEventListener('beforeunload',unload);};
  }
  return {mount,run};
})();
