// Headless smoke test with a WebHID device model. Does not access physical USB.
const assert=require('node:assert/strict');
const {chromium}=require(process.env.PLAYWRIGHT_CORE_PATH || 'playwright-core');
const path=require('node:path');
const {pathToFileURL}=require('node:url');
const url=process.argv[2]||pathToFileURL(path.resolve(__dirname,'../web/index.html')).href;
const mock=require('./hid-model.cjs');
(async()=>{
 const browser=await chromium.launch({channel:'msedge',headless:true});
 try{
   const p=await browser.newPage();
   p.setDefaultTimeout(5000);
   const errors=[];
   p.on('pageerror',e=>errors.push(e.message));
   p.on('dialog',d=>d.accept());
   await p.addInitScript(mock);
   await p.goto(url);
   const wait=t=>p.waitForFunction(t=>document.getElementById('msg').textContent.includes(t),t);
   for(const width of [320,375,800,1366]){
     await p.setViewportSize({width,height:900});
     assert(await p.evaluate(()=>document.documentElement.scrollWidth<=innerWidth));
     if(process.env.SHOTS && [375,1366].includes(width))await p.screenshot({path:path.join(process.env.SHOTS,width+'.png'),fullPage:true});
   }
   assert(await p.isDisabled('#connect'));
   await p.check('#ok');await p.click('#connect');await wait('已识别');
   await p.click('#step');await wait('08000004');
   const load=(name,text)=>p.setInputFiles('#file',{name,mimeType:'application/octet-stream',buffer:Buffer.from(text)});
   await load('bad.hex',':0400010001020304F0\n:00000001FF');await wait('校验错误');assert(await p.isDisabled('#flash'));
   await load('A.hex',':0400010001020304F1\n:00000001FF');await wait('已解析');
   await p.click('#flash');await wait('写入 1 页');
   assert.deepEqual(await p.evaluate(()=>[...fake.mem.slice(0,6)]),[42,1,2,3,4,42]);
   await p.click('#flash');await wait('写入 0 页');
   await p.evaluate(()=>fake.changed=true);
   await p.click('#flash');await wait('芯片已改变');
   assert(await p.isDisabled('#flash'));
   await p.selectOption('#wire','1');assert(await p.isHidden('#clock'));
   await p.check('#ok');await p.click('#connect');await wait('已识别');
   await load('other.bin','different');await wait('已解析');
   await p.evaluate(()=>fake.corrupt=true);
   await p.click('#flash');await wait('回读不一致');
   assert(await p.isDisabled('#flash'));
   assert.deepEqual(errors,[]);
   console.log("PASS WebHID model, both wire selectors, entry guards, step, HEX, BIN, readback, skip, ID mismatch, corruption and 4 widths");
 }finally{await browser.close();}
})().catch(e=>{console.error(e);process.exitCode=1;});
