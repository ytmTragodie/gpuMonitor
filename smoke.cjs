const {spawn}=require('node:child_process'),fs=require('node:fs'),assert=require('node:assert/strict'),path=require('node:path');
const root=fs.mkdtempSync(path.join(process.cwd(),'smoke-'));
async function test(demo){
 const app=spawn('./gpumonitor.exe',demo?['--demo']:[],{env:{...process.env,LOCALAPPDATA:root,GPU_PASSWORD:''},windowsHide:true});
 app.stderr.pipe(process.stderr);
 try{
 const link=await new Promise((resolve,reject)=>{
   app.once('exit',()=>reject(Error('startup failed')));
   app.stdout.once('data',d=>resolve(new URL(String(d).trim())));
 });
 const url=link.origin,headers={Authorization:'Bearer '+link.hash.slice(1)};
 assert.equal((await fetch(url+'/api')).status,403);
 const api=async()=>await (await fetch(url+'/api?history',{headers})).json();
 const d=await api();assert.equal(d.cards.length,demo?4:1);
 console.log(d.cards.map(c=>c.state),d.history.length);
 assert.equal((await fetch(url+'/alert',{headers,method:'POST',body:JSON.stringify({armed:false,seconds:60,mib:0,quantity:1})})).status,200);
 assert.equal((await api()).seconds,60);
 for(const h of [1,24,168]){
  const trend=await (await fetch(url+'/trend?h='+h,{headers})).json();
  assert.ok(trend.points.length>0);
 }
 const rule={load:19,memory:3000,strict:false,interval:15};
 for(let i=0;i<2;i++)assert.equal((await fetch(url+'/rules',{headers,method:'POST',body:JSON.stringify(rule)})).status,200);
 assert.deepEqual((await api()).rules,rule);
 const chrome=spawn('C:\\Program Files\\Google\\Chrome\\Application\\chrome.exe',['--headless','--disable-gpu','--no-first-run','--disable-background-networking','--user-data-dir='+root+'/profile'+demo,'--virtual-time-budget=4000','--dump-dom',link.href],{windowsHide:true});
 chrome.stderr.on('data',d=>console.log(String(d).slice(0,160)));let output='';chrome.stdout.on('data',d=>output+=d);
 const timer=setTimeout(()=>chrome.kill(),18000);
 await new Promise(r=>chrome.once('close',r));clearTimeout(timer);
 console.log(output.length,output.match(/id=.error.>[^<]*/)?.[0]);assert.equal((output.split('<script>')[0].match(/<article>/g)||[]).length,demo?4:1,'Rendered cards');
 assert.ok(output.split('<script>')[0].includes('分钟均值'));
 console.log('Browser OK');
 }finally{app.kill()}
}
test(false).then(()=>test(true)).catch(e=>{console.error(e);process.exitCode=1})

