'use strict';
const path=require('node:path');
const cp=require('node:child_process');
const {str}=require('./core.cjs');const {createLocalClock}=require('./local-clock.cjs');
function allowsVlc(filter){return ['', 'all', 'vlc'].includes(String(filter||'').toLowerCase())||/^(videolan|vlc\.exe)$/i.test(filter||'')}
function selectMedia(gsm,vlc){return gsm?.playing?gsm:vlc?.playing?vlc:gsm||vlc||null}
function friendlyApp(value){
 const raw=typeof value==='string'?value.slice(0,512).toLowerCase():'';
 // IDs are used only for selection/filtering. Never display opaque package IDs,
 // paths, version suffixes, GUIDs or arbitrary application-supplied strings.
 const known=[
 [/opera[ ._-]*gx|operagx/,'Opera GX'],[/opera/,'Opera'],[/yandex|яндекс/,'Яндекс'],[/msedge|microsoft[ ._-]*edge|edgehtml/,'Microsoft Edge'],[/firefox|mozilla/,'Firefox'],
 [/google[ ._-]*chrome|chrome|chromium/,'Chrome'],[/vivaldi/,'Vivaldi'],[/brave/,'Brave'],[/waterfox/,'Waterfox'],[/tor[ ._-]*browser/,'Tor Browser'],[/browser|браузер/,'Браузер'],
 [/videolan|(?:^|[\\/ ._-])vlc(?:[\\. !_-]|$)/,'VLC'],[/spotify/,'Spotify'],[/applemusic|apple[ ._-]*music/,'Apple Music'],[/itunes/,'iTunes'],
 [/foobar2000|foobar/,'foobar2000'],[/aimp/,'AIMP'],[/musicbee/,'MusicBee'],[/winamp/,'Winamp'],[/potplayer/,'PotPlayer'],[/mpc-hc|mpc-be|mediaplayerclassic/,'Media Player Classic'],
 [/zunemusic|windowsmediaplayer|microsoft[ ._-]*media[ ._-]*player/,'Медиаплеер Windows'],[/zunevideo|moviesandtv/,'Кино и ТВ'],[/tidal/,'TIDAL'],[/deezer/,'Deezer'],[/soundcloud/,'SoundCloud'],[/telegram/,'Telegram'],[/discord/,'Discord'],[/vk[ ._-]*music|vkmusic/,'VK Музыка']
 ];
 for(const [pattern,label] of known)if(pattern.test(raw))return label;
 return 'Приложение';
}
function normalize(v){
 if(!v||typeof v!=='object')return null;
 const title=str(v.title,250);if(!title||/^(?:[a-z][a-z0-9+.-]*:\/\/|file:|[a-z]:[\\/]|\\\\|\/)/i.test(title))return null;
 const artist=str(v.artist,120);
 const art=/^data:image\/(png|jpeg|webp);base64,[A-Za-z0-9+/=]+$/.test(v.artworkUrl||'')&&v.artworkUrl.length<1400000?v.artworkUrl:'';
 const num=x=>Number.isFinite(Number(x))?Math.max(0,Math.min(86400*365,Number(x))):0;
 const result={provider:'local',title,artist:/^(?:[a-z][a-z0-9+.-]*:\/\/|file:|[a-z]:[\\/]|\\\\|\/)/i.test(artist)?'':artist,app:friendlyApp(v.app),playing:v.playing===true,position:num(v.position),duration:num(v.duration),artworkUrl:art};Object.defineProperty(result,'appId',{value:str(v.app,512),enumerable:false});Object.defineProperty(result,'sourceKey',{value:validKey(v.sourceKey)?v.sourceKey:'',enumerable:false});Object.defineProperty(result,'stableTrackId',{value:typeof v.stableTrackId==='string'&&/^[A-Za-z0-9_-]{1,100}$/.test(v.stableTrackId)?v.stableTrackId:'',enumerable:false});return result;
}
const VLC_KEY='vlc:local';
function validKey(v){return typeof v==='string'&&(v===VLC_KEY||/^gsm:[a-f0-9]{64}$/.test(v))}
function mediaPreferences(s={}){return {filter:str(s.appFilter,60),pin:validKey(s.sourcePin)?s.sourcePin:'',priority:['stable','windows','vlc','browser'].includes(s.sourcePriority)?s.sourcePriority:'stable',fallback:s.sourceFallback===true,mode:s.sourceMode||'auto'}}
function inventoryDTO(rows){return (Array.isArray(rows)?rows:[]).slice(0,100).filter(x=>validKey(x?.key)&&x.key!==VLC_KEY).map(x=>({key:x.key,label:friendlyApp(x.app),kind:x.browser===true?'browser':'windows',count:Math.max(1,Math.min(100,Math.trunc(Number(x.count)||1))),playing:x.playing===true,paused:x.paused===true}));}
function chooseSource(gsm,vlc,pref,previous='',pinState='none'){
 const pinned=pref.pin===VLC_KEY?vlc:pref.pin?(gsm?.sourceKey===pref.pin&&pinState==='available'?gsm:null):null;
 if(pref.pin&&pinned)return {track:pinned,status:pinned.playing?'ready':'pinned-paused'};
 if(pref.pin&&!pref.fallback)return {track:null,status:pinState==='ambiguous'?'pinned-ambiguous':'pinned-unavailable'};
 let track=null;
 if(pref.priority==='vlc')track=vlc?.playing?vlc:gsm?.playing?gsm:vlc||gsm||null;
 else if(pref.priority==='stable'&&previous===VLC_KEY&&vlc?.playing)track=vlc;
 else track=selectMedia(gsm,vlc);
 return {track,status:pref.pin?(track?'fallback':pinState==='ambiguous'?'pinned-ambiguous':'pinned-unavailable'):track?.playing?'ready':'idle'};
}
function startMedia(state,root,vlc,{pollWindowsOverride=null,interval=2500,manual=false,clockOptions={}}={}){
 const timelineClock=createLocalClock(clockOptions);
 let busy=false,closed=false,child=null,gsmStatus='waiting',lastStatus='waiting',sources=[],chosen='',previous='',lastPrefs='',sampleAt=null;
 const messages={waiting:'Проверяем медиасессии Windows.',ready:'Приложение передаёт сведения о воспроизведении.',idle:'Активное воспроизведение не найдено.',unavailable:'Медиасессии Windows сейчас недоступны. VLC требует отдельного локального подключения.',disabled:'Отслеживание приложений отключено в режиме очереди.','pinned-unavailable':'Закреплённый источник сейчас недоступен. Другой трек не показывается.','pinned-ambiguous':'У закреплённого приложения несколько медиасессий. Нельзя надёжно выбрать одну; другой трек не показывается.','pinned-paused':'Закреплённый источник на паузе. Другие приложения не перехватят плашку.','fallback':'Закреплённый источник недоступен; временно используется разрешённый резервный.'};
 function status(){const pref=mediaPreferences(state.settings());const stalePrefs=lastPrefs!==JSON.stringify(pref);const code=pref.mode==='queue'?'disabled':stalePrefs?'waiting':lastStatus;return {status:code,message:messages[code]||messages.waiting,gsmStatus:pref.mode==='queue'?'disabled':gsmStatus,sources:pref.mode==='queue'?[]:sources,selectedKey:pref.mode==='queue'||stalePrefs?'':chosen,sampleAgeMs:pref.mode==='queue'||stalePrefs||sampleAt===null?null:Math.max(0,Math.min(60000,Date.now()-sampleAt))}}
 function pollWindows(pref){
  if(pollWindowsOverride)return pollWindowsOverride(pref,previous);
  if(process.platform!=='win32')return Promise.resolve({available:false,selected:null,inventory:[],pinState:'unavailable'});
  const ps=path.join(process.env.SystemRoot||'C:\\Windows','System32','WindowsPowerShell','v1.0','powershell.exe');
  const args=['-NoLogo','-NoProfile','-NonInteractive','-File',path.join(root,'media.ps1'),'-Priority',pref.priority];if(pref.filter)args.push('-Filter',pref.filter);if(previous)args.push('-Preferred',previous);
  if(pref.pin.startsWith('gsm:'))args.push('-Pin',pref.pin);if(pref.fallback)args.push('-AllowFallback');if(pref.pin===VLC_KEY&&!pref.fallback)args.push('-InventoryOnly');
  return new Promise(resolve=>{child=cp.execFile(ps,args,{timeout:8000,maxBuffer:1900000,windowsHide:true,encoding:'utf8'},(err,out)=>{child=null;if(err)return resolve({available:false,selected:null,inventory:[],pinState:'unavailable'});try{const raw=JSON.parse(out.trim());resolve(raw||{available:true,inventory:[],selected:null,pinState:'none'})}catch{resolve({available:false,selected:null,inventory:[],pinState:'unavailable'})}})});
 }
 async function tick(){
  const pref=mediaPreferences(state.settings());if(closed||busy)return;if(pref.mode==='queue'){sources=[];chosen='';previous='';lastStatus='disabled';sampleAt=null;timelineClock.reset();return;}
  busy=true;const signature=JSON.stringify(pref);if(signature!==lastPrefs){previous='';sampleAt=null;timelineClock.reset();lastPrefs=signature}const stillCurrent=()=>!closed&&JSON.stringify(mediaPreferences(state.settings()))===signature;
  try{
   const raw=await pollWindows(pref);if(!stillCurrent())return;
   const gsm=normalize(raw?.selected);const gsmAt=gsm?Date.now():null;gsmStatus=raw?.available===false?'unavailable':gsm?'ready':'idle';
   let vc=null;const canVlc=pref.pin===VLC_KEY||((!pref.pin||pref.fallback)&&allowsVlc(pref.filter)&&(!gsm?.playing||pref.priority==='vlc'||(pref.priority==='stable'&&previous===VLC_KEY)||(pref.pin&&raw?.pinState!=='available')));
   if(canVlc){const v=await vlc?.poll();if(v)vc=normalize({...v,sourceKey:VLC_KEY})}
   if(!stillCurrent())return;
   sources=inventoryDTO(raw?.inventory);if(vlc?.status?.().enabled===true)sources.push({key:VLC_KEY,label:'VLC (локальное подключение)',kind:'vlc',count:1,playing:vc?.playing===true,paused:!!vc&&!vc.playing});
   const chosenSource=chooseSource(gsm,vc,pref,previous,raw?.pinState||'unavailable');const selected=chosenSource.track;
   chosen=selected?.sourceKey||'';previous=chosen||previous;const vlcAge=vlc?.status?.().sampleAgeMs;sampleAt=selected?(chosen===VLC_KEY?(Number.isFinite(vlcAge)?Date.now()-Math.max(0,Math.min(60000,vlcAge)):null):gsmAt):null;if(selected&&selected===gsm)timelineClock.observe(selected,raw.selected);else timelineClock.reset();state.setMedia(selected);lastStatus=chosenSource.status==='idle'&&gsmStatus==='unavailable'&&!vc?'unavailable':chosenSource.status;
  }catch{if(stillCurrent()){lastStatus=pref.pin?'pinned-unavailable':'unavailable';chosen='';sampleAt=null;timelineClock.reset();state.setMedia(null)}}finally{busy=false}
 }
 const timer=manual?null:setInterval(tick,interval);if(!manual)tick();const stop=()=>{closed=true;if(timer)clearInterval(timer);child?.kill()};stop.status=status;stop.tick=tick;return stop;
}
module.exports={startMedia,normalize,friendlyApp,selectMedia,allowsVlc,validKey,mediaPreferences,inventoryDTO,chooseSource};