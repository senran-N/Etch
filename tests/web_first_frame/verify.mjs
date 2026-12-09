/* Usage: node verify.mjs /path/to/first_frame-build /path/to/chrome [report.json]
   Node 22+ built-ins only. Chrome is headless, with a new profile and loopback server. */
import fs from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import http from 'node:http';
import {spawn} from 'node:child_process';
import {setTimeout as delay} from 'node:timers/promises';
import {fileURLToPath} from 'node:url';
const [build, chromePath, report] = process.argv.slice(2);
if (!build || !chromePath) throw Error('Expected build directory and Chrome executable');
const here = path.dirname(fileURLToPath(import.meta.url)), profile = await fs.mkdtemp(path.join(os.tmpdir(), 'etch-frame-'));
const assets = new Map([
  ['/', ['text/html', path.join(here,'index.html')]],
  ['/first_frame.js', ['text/javascript', path.join(build,'first_frame.js')]],
  ['/first_frame.wasm', ['application/wasm', path.join(build,'first_frame.wasm')]]
]);
let wasmRequests = 0;
const server = http.createServer(async (req,res) => {
  const entry = assets.get(req.url); if (!entry) return res.writeHead(req.url==='/favicon.ico'?204:404).end();
  try { const body=await fs.readFile(entry[1]); if(req.url.endsWith('.wasm')) ++wasmRequests; res.writeHead(200,{'Content-Type':entry[0]}).end(body); }
  catch { res.writeHead(500).end(); }
});
await new Promise(ok => server.listen(0, '127.0.0.1', ok));
let proc, ws, output={status:'FAIL'};
try {
  proc=spawn(chromePath,['--headless=new','--no-first-run','--no-default-browser-check','--disable-background-networking','--disable-component-update','--remote-debugging-port=0','--user-data-dir='+profile,'about:blank'],{stdio:'ignore',windowsHide:true});
  let spawnError; proc.on('error',e=>spawnError=e);
  let port; for(let i=0;!port&&i<150;i++){if(spawnError)throw spawnError;try {port=(await fs.readFile(path.join(profile,'DevToolsActivePort'),'utf8')).split('\n')[0].trim();} catch {await delay(100);}}
  if(!port) throw Error('Chrome did not create a debugging port');
  const tabs=await (await fetch('http://127.0.0.1:'+port+'/json/list')).json();
  ws=new WebSocket(tabs.find(x=>x.type==='page').webSocketDebuggerUrl);
  await new Promise((ok,no)=>{ws.onopen=ok;ws.onerror=no;});
  let id=0;const pending=new Map();
  ws.onmessage=e=>{const m=JSON.parse(e.data);if(pending.has(m.id)){pending.get(m.id)(m);pending.delete(m.id);}};
  const rpc=(method,params={})=>new Promise((ok,no)=>{const n=++id;const timer=setTimeout(()=>no(Error(method+' timed out')),10000);pending.set(n,m=>{clearTimeout(timer);m.error?no(Error(m.error.message)):ok(m.result);});ws.send(JSON.stringify({id:n,method,params}));});
  const evalPage=async expression=>{const r=await rpc('Runtime.evaluate',{expression,returnByValue:true,awaitPromise:true});if(r.exceptionDetails)throw Error(r.exceptionDetails.exception?.description||r.exceptionDetails.text);return r.result.value;};
  const browser=(await rpc('Browser.getVersion')).product;
  await rpc('Emulation.setDeviceMetricsOverride',{width:400,height:260,deviceScaleFactor:1,mobile:false});
  await rpc('Page.navigate',{url:'http://127.0.0.1:'+server.address().port+'/'});
  let receipt;
  for(let i=0;i<200;i++){receipt=await evalPage('globalThis.etchReceipt');if(receipt?.errors.length||receipt?.done)break;await delay(100);}
  if(!receipt?.done||receipt.errors.length||!await evalPage('!!globalThis.etchFrameSubmitted'))throw Error('No validated draw: '+JSON.stringify(receipt));
  await evalPage('new Promise(ok=>requestAnimationFrame(()=>requestAnimationFrame(ok)))');
  const clip=await evalPage('(()=>{const r=document.querySelector("canvas").getBoundingClientRect();return{x:r.x,y:r.y,width:r.width,height:r.height,scale:1}})()');
  if(clip.width!==200||clip.height!==120)throw Error('Unexpected canvas size: '+JSON.stringify(clip));
  const png=(await rpc('Page.captureScreenshot',{format:'png',fromSurface:true,clip})).data;
  // Decode the actual compositor screenshot, not a second painting of our scene.
  const compare=async data=>{const im=new Image();im.src='data:image/png;base64,'+data;await im.decode();if(im.width!==200||im.height!==120)throw Error('Unexpected capture size');const ctx=new OffscreenCanvas(200,120).getContext('2d');ctx.drawImage(im,0,0);const rgba=ctx.getImageData(0,0,200,120).data;let wrong=0;for(let y=0;y<120;y++)for(let x=0;x<200;x++){const i=(y*200+x)*4,t=x<48&&y<24;if(rgba[i]!== (t?196:12)||rgba[i+1]!== (t?39:12)||rgba[i+2]!== (t?59:12)||rgba[i+3]!==255)++wrong;}return wrong;};
  const wrongPixels=await evalPage('('+compare.toString()+')('+JSON.stringify(png)+')');
  receipt=await evalPage('globalThis.etchReceipt');
  output={status:'FAIL',browser,receipt,wasmRequests,wrongPixels,pixels:24000};
  if(wrongPixels||receipt.errors.length||wasmRequests!==1)throw Error('Frame pixels, GPU validation or transfer count failed');
  output.status='PASS';
} catch(e) {output.error=String(e);process.exitCode=1;}
finally {
  if(ws?.readyState===1){ws.send(JSON.stringify({id:999999,method:'Browser.close'}));ws.close();}
  if(proc && proc.exitCode===null) {await Promise.race([new Promise(ok=>proc.once('exit',ok)),delay(1000)]);if(proc.exitCode===null)proc.kill();}
  server.closeAllConnections();server.close();
  if (path.dirname(path.resolve(profile)) === path.resolve(os.tmpdir()) && path.basename(profile).startsWith('etch-frame-'))
    await fs.rm(profile,{recursive:true,force:true,maxRetries:5,retryDelay:200}).catch(()=>{});
  console.log(JSON.stringify(output,null,2));if(report)await fs.writeFile(report,JSON.stringify(output,null,2)+'\n');
}
