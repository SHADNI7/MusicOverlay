'use strict';const fs=require('node:fs'),path=require('node:path'),http=require('node:http'),crypto=require('node:crypto'),os=require('node:os');const {createState,error}=require('./core.cjs');const {startMedia}=require('./media.cjs');const {createVlcLocal}=require('./connectors/vlc-local.js');
function send(res,code,body){if(res.writableEnded)return;res.writeHead(code,{'Content-Type':'application/json; charset=utf-8'});res.end(JSON.stringify(body))}
async function json(req,limit=16384){if(!/^application\/json(?:\s*;|$)/i.test(req.headers['content-type']||''))throw error('Требуется JSON',415);let chunks=[],size=0;for await(let c of req){size+=c.length;if(size>limit)throw error('Слишком длинный запрос',413);chunks.push(c)}let d;try{d=JSON.parse(Buffer.concat(chunks).toString('utf8')||'{}')}catch{throw error('Некорректный JSON')};if(!d||typeof d!=='object'||Array.isArray(d))throw error('Требуется объект JSON');return d}
const VERSION='4.2.16',PRODUCT='MusicOverlay';const MIN_PORT=17831,MAX_PORT=17931;
function parsePort(value){if(value===undefined||value===null||value==='')return MIN_PORT;if(typeof value!=='string'||!/^\d{5}$/.test(value))throw error('Порт MusicOverlay: целое число 17831–17931.');const n=Number(value);if(!Number.isInteger(n)||n<MIN_PORT||n>MAX_PORT)throw error('Порт MusicOverlay: целое число 17831–17931.');return n}
function acquireStateLock(dataDir){const dir=path.resolve(dataDir||path.join(process.env.LOCALAPPDATA||os.homedir(),'MusicOverlay4'));fs.mkdirSync(dir,{recursive:true,mode:0o700});const file=path.join(dir,'.music-overlay-run.lock'),record=JSON.stringify({pid:process.pid,token:crypto.randomBytes(24).toString('hex')});let fd;for(let attempt=0;attempt<2;attempt++){try{fd=fs.openSync(file,'wx',0o600);break}catch(e){if(e.code!=='EEXIST'||attempt!==0)throw error('Данные MusicOverlay уже используются или недоступны.');let st,old,desc;try{st=fs.lstatSync(file);if(!st.isFile()||st.isSymbolicLink()||st.size>256)throw Error();old=fs.readFileSync(file,'utf8');desc=JSON.parse(old);if(!Number.isSafeInteger(desc.pid)||desc.pid<=0||typeof desc.token!=='string'||!/^[a-f0-9]{48}$/.test(desc.token))throw Error()}catch{throw error('Не удалось безопасно проверить блокировку данных MusicOverlay.')}let dead=false;try{process.kill(desc.pid,0)}catch(e){dead=e.code==='ESRCH'}if(!dead)throw error('Данные MusicOverlay уже используются другим процессом.');if(fs.readFileSync(file,'utf8')!==old)throw error('Данные MusicOverlay уже используются.');fs.unlinkSync(file)}}if(fd===undefined)throw error('Данные MusicOverlay недоступны.');try{fs.writeFileSync(fd,record);fs.fsyncSync(fd)}finally{fs.closeSync(fd)}return ()=>{try{const st=fs.lstatSync(file);if(st.isFile()&&!st.isSymbolicLink()&&fs.readFileSync(file,'utf8')===record)fs.unlinkSync(file)}catch{}}}

function start({port=17831,dataDir=path.join(process.env.LOCALAPPDATA||os.homedir(),'MusicOverlay4'),root=__dirname,testing=false,nativeInstance=null}={}){if(!Number.isInteger(port)||port<(testing?1024:MIN_PORT)||port>(testing?65535:MAX_PORT))throw error('Недопустимый локальный порт MusicOverlay.');
 const nativeToken=typeof nativeInstance==='string'&&/^[a-f0-9]{64}$/.test(nativeInstance)?nativeInstance:null,nativeSeen=new Set(),baseURL='http://127.0.0.1:'+port,csrf=crypto.randomBytes(32).toString('hex');const core=createState(dataDir),vlc=createVlcLocal({dataDir}),stopMedia=testing?()=>{}:startMedia(core,root,vlc),ticker=setInterval(core.tick,1000);let stopRequested=false,nativeStatus=null,nativeStatusAt=0,portDialogUntil=0,portDialogLast=0,portNote='';
 const nativeOwner=req=>{const h=req.headers['x-musicoverlay-native-instance'];return !!nativeToken&&typeof h==='string'&&/^[a-f0-9]{64}$/.test(h)&&crypto.timingSafeEqual(Buffer.from(h),Buffer.from(nativeToken))};
 const plateStatus=()=>nativeStatus&&Date.now()-nativeStatusAt<=7000?nativeStatus:'unknown';const mediaStatus=()=>stopMedia.status?.()||{status:'waiting',message:'',gsmStatus:'waiting',sources:[],selectedKey:'',sampleAgeMs:null};
 const validStatus=v=>['ready','hidden','missing','duplicate','other-port','unowned','unknown'].includes(v)?v:'unknown';
 const server=http.createServer({maxHeaderSize:16000,requestTimeout:12000,headersTimeout:8000,keepAliveTimeout:5000},async(req,res)=>{res.setHeader('Cache-Control','no-store');res.setHeader('X-Content-Type-Options','nosniff');res.setHeader('Referrer-Policy','no-referrer');res.setHeader('Cross-Origin-Resource-Policy','same-origin');res.setHeader('X-Frame-Options','SAMEORIGIN');res.setHeader('Permissions-Policy','camera=(), microphone=(), geolocation=()');try{
 if(req.headers.host!=='127.0.0.1:'+port||req.socket.remoteAddress!=='127.0.0.1'||req.headers.origin&&req.headers.origin!==baseURL||req.headers['sec-fetch-site']==='cross-site')return send(res,403,{error:'Только локальный доступ'});const url=new URL(req.url,baseURL),p=url.pathname;if(url.origin!==baseURL)return send(res,403,{error:'Неверный URL'});
 if(req.method==='GET'){
  if(p==='/api/native/controls'){if(!nativeOwner(req))return send(res,403,{error:'Native owner required'});return send(res,200,{csrf,version:VERSION})}
  if(p==='/api/session')return send(res,200,{csrf});
  if(p==='/api/state'){if(nativeToken&&req.headers['sec-fetch-site']==='same-origin'&&/Chrome\//.test(req.headers['user-agent']||'')&&!nativeSeen.has(p)){nativeSeen.add(p);console.log('MO_NATIVE_HTTP '+p)}return send(res,200,{...core.state(),obsSources:{plate:plateStatus()},mediaStatus:mediaStatus(),localPort:{port,native:!!nativeToken,note:portNote}})}
  if(p==='/api/overlay')return send(res,200,core.overlay());if(p==='/api/vlc')return send(res,200,vlc.status());
  if(p==='/api/diagnostics')return send(res,200,{version:VERSION,mediaStatus:mediaStatus(),plate:plateStatus(),vlc:vlc.status(),localPort:{port,native:!!nativeToken,note:portNote}});
  if(p==='/health')return send(res,200,{ok:true,product:PRODUCT,version:VERSION,port,nativeOwner:nativeOwner(req),...(nativeOwner(req)?{busy:false}:{})});
  if(p==='/'){res.writeHead(302,{Location:'/dock'});return res.end()}
  const name=({'/dock':'dock.html','/overlay':'overlay.html'})[p]||(/^\/ui\/[a-zA-Z0-9_.-]+$/.test(p)?p.slice(4):'');if(['dock.html','dock.js','core.js','overlay.html','overlay.js','ui.css','themes.css','plate-metrics.js'].includes(name)){const f=path.join(root,'ui',name),type={'.html':'text/html; charset=utf-8','.css':'text/css; charset=utf-8','.js':'text/javascript; charset=utf-8'}[path.extname(name)];if(fs.existsSync(f)&&fs.lstatSync(f).isFile()){res.setHeader('Content-Security-Policy',"default-src 'self'; script-src 'self'; style-src 'self' 'unsafe-inline'; img-src 'self' data:; font-src 'self'; connect-src 'self'; frame-src 'none'; object-src 'none'; base-uri 'none'; form-action 'self'; frame-ancestors 'self'");if(nativeToken&&['/dock','/overlay'].includes(p)&&!nativeSeen.has(p)){nativeSeen.add(p);console.log('MO_NATIVE_HTTP '+p)}res.writeHead(200,{'Content-Type':type});return fs.createReadStream(f).pipe(res)}}
 }else if(req.method==='POST'){
  const token=req.headers['x-overlay-csrf'];if(req.headers.origin!==baseURL||typeof token!=='string'||!/^[a-f0-9]{64}$/.test(token)||!crypto.timingSafeEqual(Buffer.from(token),Buffer.from(csrf)))return send(res,403,{error:'CSRF'});const body=await json(req);
  if(p==='/api/settings')return send(res,200,core.updateSettings(body));if(p==='/api/settings/appearance/reset')return send(res,200,core.resetAppearance());if(p==='/api/settings/appearance/profiles')return send(res,200,core.profileCommand(body));
  if(p==='/api/demo/start')return send(res,200,core.startDemo());if(p==='/api/demo/stop')return send(res,200,core.stopDemo());
  if(p==='/api/vlc'){try{if(body.port===port)throw error('Порт VLC должен отличаться от MusicOverlay.');return send(res,200,vlc.configure(body))}catch(e){throw error(e.message,400)}}
  if(p==='/api/port/dialog'){if(!nativeToken||Date.now()-nativeStatusAt>7000)return send(res,409,{error:'Откройте настройки внутри OBS'});if(Object.keys(body).length)return send(res,400,{error:'Invalid dialog request'});const now=Date.now();if(now-portDialogLast<1800)return send(res,429,{error:'Подождите немного'});portDialogLast=now;portDialogUntil=now+4000;return send(res,200,{ok:true})}
  if(p==='/api/native/diagnostics'){if(!nativeOwner(req))return send(res,403,{error:'Native owner required'});nativeStatus=validStatus(body.programPlate);nativeStatusAt=Date.now();if(typeof body.portNote==='string')portNote=body.portNote.replace(/[\x00-\x1f\x7f]/g,' ').slice(0,400);const openPortDialog=portDialogUntil>nativeStatusAt;portDialogUntil=0;return send(res,200,{ok:true,liveLayoutPending:false,openPortDialog})}
  if(p==='/api/native/hotkey'){if(!nativeOwner(req))return send(res,403,{error:'Native owner required'});if(body.action!=='toggle-plate')return send(res,400,{error:'Неизвестная команда'});core.togglePlate();return send(res,200,{ok:true})}
  if(p==='/api/shutdown'){if(nativeToken&&!nativeOwner(req))return send(res,403,{error:'Native owner required'});send(res,200,{ok:true});if(!stopRequested){stopRequested=true;setTimeout(close,120)}return}
 }else return send(res,405,{error:'Метод не поддерживается'});
 // Unknown browser-source URLs (including retired sources) render nothing, not an intrusive JSON error on the user's stream. No legacy endpoint or media code remains.
 if(req.method==='GET'&&!p.startsWith('/api/')){res.writeHead(404,{'Content-Type':'text/html; charset=utf-8','Content-Security-Policy':"default-src 'none'; frame-ancestors 'self'"});return res.end('<!doctype html><meta charset=utf-8><title></title>')} 
 return send(res,404,{error:'Не найдено'});
 }catch(e){return send(res,e.status||500,{error:e.status?e.message:'Внутренняя ошибка'})}});
 let closed=false;function close(){if(closed)return;closed=true;stopMedia();vlc.close();clearInterval(ticker);server.close();server.closeAllConnections()};server.listen(port,'127.0.0.1');server.on('error',()=>close());return {server,close,core,csrf,baseURL}}
if(require.main===module){
 let dir=process.env.MUSICOVERLAY_DATA;
 let port;try{port=parsePort(process.env.MUSICOVERLAY_PORT)}catch(e){console.error(e.message);process.exitCode=1;}
 const requested=process.env.MUSICOVERLAY_NATIVE_INSTANCE;
 const nativeInstance=typeof requested==='string'&&/^[a-f0-9]{64}$/.test(requested)?requested:null;
 if(!port){/* Invalid requested port; fail closed before creating any state. */}
 else if(requested&&!nativeInstance){console.error('Некорректный запуск OBS-плагина.');process.exitCode=1}
 else{
  let unlock;try{unlock=acquireStateLock(dir)}catch(e){console.error(e.message);process.exitCode=1;}
  if(unlock){process.once('exit',unlock);
  // The token is passed only in the owned child process environment + stdout pipe.
  // Never expose it in the public health endpoint, UI or any log.
  const started=start({...(dir?{dataDir:dir}:{}),nativeInstance,port});
  let stopping=false;
  function stop(){if(stopping)return;stopping=true;if(nativeInstance)process.stdin.pause();started.close()}
  if(nativeInstance){
   // OBS closes its own write end during a normal unload. EOF also provides a
   // safe watchdog if OBS terminates unexpectedly; the native job is a backup.
   process.stdin.once('end',stop);process.stdin.once('error',stop);
   started.server.once('close',()=>process.stdin.pause());process.stdin.resume();
  }
  started.server.on('listening',()=>console.log(nativeInstance?'MO_NATIVE_READY '+nativeInstance:'MusicOverlay '+VERSION+': '+started.baseURL+'/dock'));
  started.server.on('error',e=>{console.error(e.code==='EADDRINUSE'&&nativeInstance?'MO_NATIVE_PORT_BUSY':e.code==='EADDRINUSE'?'Порт '+port+' уже занят.':'Не удалось запустить локальный сервер.');process.exitCode=1;if(nativeInstance)process.stdin.pause()});
  process.on('SIGINT',stop);process.on('SIGTERM',stop);
  }
 }
}
module.exports={start,json,parsePort};
