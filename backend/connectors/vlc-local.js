'use strict';
const fs=require('node:fs'),path=require('node:path'),http=require('node:http'),cp=require('node:child_process');
const vault=require('./secure-vault.js');
const DEFAULT_PORT=8080,MAX=512*1024;
const labels={disabled:'VLC не подключён.', 'not-configured':'Укажите пароль локального интерфейса VLC.',waiting:'Ожидание VLC.',ready:'VLC передаёт сведения о текущем медиа.',idle:'VLC подключён, медиа не активно.',unreachable:'Локальный интерфейс VLC не отвечает.','auth-required':'VLC отклонил пароль.','bad-response':'Не удалось прочитать ответ VLC.','unsafe-listener':'Требуется официальный VLC с интерфейсом только на 127.0.0.1.','storage-error':'Не удалось открыть защищённое хранилище VLC.'};
const obj=v=>v&&typeof v==='object'&&!Array.isArray(v);
const clean=(v,n)=>typeof v==='string'?v.replace(/[\x00-\x1f\x7f]/g,' ').trim().slice(0,n):'';
const num=v=>typeof v==='number'&&Number.isFinite(v)?Math.max(0,Math.min(v,31536000)):0;
function normalize(v){
 if(!obj(v)||!['playing','paused','stopped'].includes(v.state))throw Error('bad-response');
 if(v.state==='stopped')return null;
 const meta=v?.information?.category?.meta;
 if(!obj(meta))return null;
 let title=clean(meta.title,250);
 if(!title)return null; // No filename/URI/path or artwork fallback, especially network streams.
 if(/^(?:[a-z][a-z0-9+.-]*:|\\\\|\/)/i.test(title))return null;
 let artist=clean(meta.artist,120);
 if(/^(?:[a-z][a-z0-9+.-]*:|\\\\|\/)/i.test(artist))artist='';
 const duration=num(v.length),position=duration?Math.min(num(v.time),duration):num(v.time);
 return {provider:'local',title,artist,app:'VLC',playing:v.state==='playing',position,duration,artworkUrl:'',...(Number.isSafeInteger(v.currentplid)&&v.currentplid>=0?{stableTrackId:String(v.currentplid)}:{})};
}
function validPort(p){return Number.isSafeInteger(p)&&p>=1024&&p<=65535&&p!==17831}
function verifyListener(port){
 // Do not send Basic credentials to arbitrary local HTTP servers or LAN-bound VLC.
 // port is numeric and validated; fixed script, read-only socket/process identity.
 if(process.platform!=='win32'||!validPort(port))return Promise.resolve('unsafe-listener');
 const exe=path.join(process.env.SystemRoot||'C:\\Windows','System32','WindowsPowerShell','v1.0','powershell.exe');
 const command = "$ErrorActionPreference='Stop'; $p="+port+"; try {$l=@(Get-NetTCPConnection -LocalPort $p -State Listen -ErrorAction SilentlyContinue); if(!$l.Count){'unreachable';exit}; if(@($l | Where-Object {$_.LocalAddress -ne '127.0.0.1'}).Count -or @($l.OwningProcess | Select-Object -Unique).Count -ne 1){'unsafe-listener';exit}; $proc=Get-Process -Id $l[0].OwningProcess -ErrorAction Stop; if($proc.ProcessName -ne 'vlc' -or !($proc.Path -like '*\\vlc.exe')){'unsafe-listener';exit}; Import-Module -Name (Join-Path $PSHOME 'Modules/Microsoft.PowerShell.Security/Microsoft.PowerShell.Security.psd1') -ErrorAction Stop; $sig=Get-AuthenticodeSignature -LiteralPath $proc.Path; if($sig.Status -ne 'Valid' -or $sig.SignerCertificate.Subject -notmatch '(^|,\\s*)O=VideoLAN(,|$)'){'unsafe-listener';exit}; 'ok'}catch{'unsafe-listener'}";
 return new Promise(resolve=>cp.execFile(exe,['-NoLogo','-NoProfile','-NonInteractive','-Command',command],{windowsHide:true,encoding:'utf8',timeout:4500,maxBuffer:16384},(err,out)=>{const s=String(out||'').trim();resolve(!err&&['ok','unreachable','unsafe-listener'].includes(s)?s:'unsafe-listener')}));
}
function readStatus(port,password){
 return new Promise((resolve,reject)=>{
  let done=false,request,timer;
  const complete=(err,value)=>{if(done)return;done=true;clearTimeout(timer);err?reject(Error(err)):resolve(value)};
  request=http.request({hostname:'127.0.0.1',port,path:'/requests/status.json',method:'GET',agent:false,headers:{Authorization:'Basic '+Buffer.from(':'+password,'utf8').toString('base64'),Accept:'application/json','Cache-Control':'no-store',Connection:'close'}},res=>{
   if(res.statusCode===401||res.statusCode===403){res.destroy();return complete('auth-required')}
   if(res.statusCode!==200){res.destroy();return complete('bad-response')} // no redirects
   let size=0;const chunks=[]; if(Number(res.headers['content-length'])>MAX){res.destroy();return complete('bad-response')}
   res.on('data',c=>{size+=c.length;if(size>MAX){res.destroy();complete('bad-response')}else chunks.push(c)});
   res.on('end',()=>{try{complete(null,JSON.parse(Buffer.concat(chunks).toString('utf8')))}catch{complete('bad-response')}});
   res.on('error',()=>complete('bad-response'));
  });
  timer=setTimeout(()=>{request.destroy();complete('unreachable')},1800);
  request.on('error',()=>complete('unreachable'));request.end();
 });
}
function createVlcLocal({dataDir},{store=vault,listener=verifyListener,request=readStatus,now=Date.now}={}){
 const file=path.join(dataDir,'vlc-local.dpapi');let cfg={enabled:false,port:DEFAULT_PORT,password:''},code='disabled',generation=0,closed=false,inflight=null,last=0,cached=null;
 const setCode=c=>{code=Object.hasOwn(labels,c)?c:'bad-response'};
 try{const x=store.openFile(file);if(x){if(!obj(x)||typeof x.enabled!=='boolean'||!validPort(x.port)||typeof x.password!=='string'||x.password.length>256)throw Error();cfg=x;setCode(!cfg.enabled?'disabled':cfg.password?'waiting':'not-configured')}}catch{setCode('storage-error')}
 function status(){return {enabled:cfg.enabled,port:cfg.port,passwordConfigured:!!cfg.password,status:code,message:labels[code],sampleAgeMs:cached&&last?Math.max(0,Math.min(60000,now()-last)):null}}
 function configure(b){
  if(closed||!obj(b)||typeof b.enabled!=='boolean'||!validPort(b.port)||Object.keys(b).some(k=>!['enabled','port','password'].includes(k)))throw Error('Некорректные настройки VLC.');
  if(b.password!==undefined&&(typeof b.password!=='string'||b.password.length>256||/[\x00-\x1f\x7f]/.test(b.password)))throw Error('Некорректный пароль VLC.');
  let password=b.password|| (b.port===cfg.port?cfg.password:'');
  if(b.enabled&&(!password||password.length<12))throw Error('Укажите уникальный пароль VLC не короче 12 символов.');
  const next={enabled:b.enabled,port:b.port,password}; // disable retains existing secret; never exposed
  try{store.sealFile(file,next)}catch{setCode('storage-error');throw Error('Не удалось сохранить настройки VLC в защищённом хранилище Windows.')}
  cfg=next;generation++;cached=null;last=0;setCode(!cfg.enabled?'disabled':cfg.password?'waiting':'not-configured');return status();
 }
 async function poll(){
  if(closed||!cfg.enabled||!cfg.password)return null;
  if(inflight)return inflight;
  if(last&&now()-last<2500)return cached;
  const epoch=generation,port=cfg.port,password=cfg.password;
  inflight=(async()=>{let result=null,c='unreachable'; try{
   const proof=await listener(port);
   if(closed||generation!==epoch)return null;
   if(proof!=='ok')c=proof;
   else {result=normalize(await request(port,password));c=result?'ready':'idle'}
  }catch(e){c=['auth-required','bad-response','unreachable'].includes(e?.message)?e.message:'bad-response'}
  if(closed||generation!==epoch)return null;
  cached=result;last=now();setCode(c);return result;
  })().finally(()=>{inflight=null});
  return inflight;
 }
 function close(){closed=true;generation++;cached=null;cfg.password=''}
 return {status,configure,poll,close};
}
module.exports={createVlcLocal,normalize,verifyListener,readStatus};
