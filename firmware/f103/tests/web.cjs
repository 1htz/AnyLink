const {chromium}=require('playwright-core');
const fs=require('node:fs'),http=require('node:http'),assert=require('node:assert/strict'),path=require('node:path');
const {spawn}=require('node:child_process');
const root=path.resolve('site');
const server=http.createServer((req,res)=>{
  const name=path.resolve(root,'.'+req.url.split('?')[0]+(req.url.endsWith('/')?'index.html':''));
  if(!name.startsWith(root+path.sep)||!fs.existsSync(name))return res.writeHead(404).end();
  res.setHeader('Content-Type',({'.css':'text/css','.js':'text/javascript','.html':'text/html; charset=utf-8'})[path.extname(name)]||'application/octet-stream');
  res.end(fs.readFileSync(name));
});
(async()=>{
  await new Promise(r=>server.listen(0,'127.0.0.1',r));
  const b=await chromium.launch({channel:'msedge',headless:true});
  const bridge=spawn('build/bridge.exe');
  bridge.stderr.pipe(process.stderr);
  let count=0;
  const injected=[];
  const operations=[];
  try{
    const p=await b.newPage({viewport:{width:1366,height:900}});
    p.setDefaultTimeout(5000);
    p.on('pageerror',e=>{throw e});
    await p.exposeFunction('send',bytes=>new Promise(resolve=>{
      count++;
      operations.push(bytes[4]);
      if(injected.length&&injected[0].op===bytes[4]){
        const fault=injected.shift(),reply=bytes.slice();
        reply[8]=fault.code;reply[10]=fault.release||0;
        resolve(reply);return;
      }
      bridge.stdout.once('data',buf=>resolve(Array.from(buf)));
      bridge.stdin.write(Buffer.from(bytes));
    }));
    await p.addInitScript(()=>{
      const d=new EventTarget();d.productName='ANILINK F103 FirstFlash';
      d.open=async()=>{d.opened=true};d.close=async()=>{d.opened=false};
      d.sendReport=async(id,data)=>{
        const bytes=await window.send(Array.from(data));
        const e=new Event('inputreport');
        e.device=d;e.data=new DataView(new Uint8Array(bytes).buffer);e.reportId=id;d.dispatchEvent(e);
      };
      const hid=new EventTarget();hid.requestDevice=async({filters:[f]})=>f.usagePage===0xff35?[d]:[];
      Object.defineProperty(navigator,'hid',{value:hid});
    });
    await p.goto('http://127.0.0.1:'+server.address().port+'/');
    await p.screenshot({path:'build/entry.png'});

    await p.waitForSelector('#ready');
    for(const width of [375,1366]){
      await p.setViewportSize({width,height:900});
      await p.screenshot({path:'build/page-'+width+'.png',fullPage:true});
      assert(await p.evaluate(()=>document.documentElement.scrollWidth<=innerWidth));
    }
    assert(await p.isDisabled('#flash'));
    await p.check('#ready');await p.click('#connect');
    await p.waitForSelector('#flash:enabled');
    const bin=fs.readFileSync('../hid5/build/boot.bin'),bad=Buffer.from(bin);
    bad[0]^=1;
    await p.setInputFiles('#boot',{name:'bad.bin',mimeType:'application/octet-stream',buffer:bad});
    await p.click('#flash');await p.getByText('引导文件校验失败，未写入').waitFor();
    assert.equal(count,3);
    await p.setInputFiles('#boot','../hid5/build/boot.bin');
    injected.push({op:2,code:2},{op:3,code:2},{op:3,code:2});
    await p.click('#connect');await p.click('#flash');
    await p.waitForSelector('#flash:disabled');await p.waitForSelector('#ready:enabled',{timeout:15000});console.log(count,await p.locator('.status').innerText());assert.equal(await p.locator('#device').innerText(),'22 页校验通过');
    const target=fs.readFileSync('build/web-target.bin');
    assert.deepEqual(target.subarray(0,5632),fs.readFileSync('build/pages.bin'));
    assert(target.subarray(5632).every(v=>v===0x5a));
    assert.equal(count,151);
    assert.equal(injected.length,0);
    assert.equal(operations.filter(x=>x===4).length,110);
    for(const [code,release,tries] of [[2,0,4],[2,1,1],[3,0,1],[4,0,1],[11,0,1]]){
      injected.push(...Array.from({length:tries},()=>({op:2,code,release})));
      operations.length=0;
      await p.check('#ready');await p.click('#connect');
      await p.waitForSelector('#ready:enabled');
      assert.deepEqual(operations,[1,...Array(tries).fill(2),6]);
      assert(await p.isDisabled('#flash'));
    }
    operations.length=0;
    injected.push({op:1,code:0});
    await p.check('#ready');await p.click('#connect');
    await p.waitForSelector('#ready:enabled');
    assert((await p.locator('#message').innerText()).includes('新版 HEX'));
    assert.deepEqual(operations,[1,6]);
    assert(await p.isDisabled('#flash'));
    console.log('PASS: incompatible probe rejected before target access');
    console.log('PASS: bounded CHECK and BEGIN retry, no retry on release failure, wrong ID, protected or busy');
    console.log('PASS: Edge to native C with mock WebHID, '+count+' reports incl. damaged file rejection, nonblank target matches boot, tail unchanged');
  }finally{bridge.stdin.end();await b.close();server.close();}
})().catch(e=>{console.error(e);process.exit(1)});
