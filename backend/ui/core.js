(()=>{"use strict";
const $=id=>document.getElementById(id);
const el=(tag,cls="",value="")=>{const n=document.createElement(tag);if(cls)n.className=cls;if(value!=="")n.textContent=value;return n};
const clean=(v,max=250)=>typeof v==="string"?v.replace(/[\u0000-\u001f\u007f]/g," ").trim().slice(0,max):"";
const number=(v,min=0,max=86400,d=0)=>Number.isFinite(v)?Math.max(min,Math.min(max,v)):d;
const bool=v=>v===true;
const themeList=[["graphite","Графитовый контур"],["noir","Чёрно-белый кадр"],["minimal","Чистая линия · Серебро"],["cassette","Ленточная машина · Дымка"],["batman","Бэтмен"],["ocean","Глубина"],["ice","Ледяной гранит"],["frost","Лёд · Морозное стекло"],["cosmos","Космос"],["radar","Фосфорный радар"],["aurora","Полярная дуга · Мята"],["newyear","Новогодний эфир"],["stalker","Сталкер"],["violet","Чернильный свет"],["joker","Джокер"],["prism","Спектральная призма"],["cyberpunk","Киберпанк"],["quartz","Розовый кварц"],["miami","Неоновый Майами"],["samurai","Самурай"],["dusk","Персиковые сумерки"],["ember","Тлеющий уголь"],["copper","Медный эфир"],["solar","Солнечный сектор"],["paper","Молочная бумага"]];
const themePalette={"graphite":"neutral","noir":"neutral","minimal":"neutral","cassette":"neutral","batman":"neutral","ocean":"blue","ice":"blue","frost":"blue","cosmos":"blue","radar":"green","aurora":"green","newyear":"green","stalker":"green","violet":"purple","joker":"purple","prism":"purple","cyberpunk":"purple","quartz":"purple","miami":"red","samurai":"red","dusk":"warm","ember":"warm","copper":"warm","solar":"warm","paper":"warm"};
const themeSet=new Set(themeList.map(([id])=>id));
const defaults={theme:"graphite",artMode:"cover",sourceMode:"local",appFilter:"",sourcePriority:"stable",sourcePin:"",sourceFallback:false,reducedMotion:false,plateSize:100,platePadX:8,platePadY:5,plateWidthMode:"slim",compactMode:false,overlayPosition:"bottom-left",overlayX:50,overlayY:90,cornerRadius:16,glassMode:false,glassOpacity:70,showOverlay:true,autoHidePlate:false,plateVisibleSeconds:12,plateAnimation:"fade",plateDisplayMode:"always",trackChangeSeconds:10};
const appearanceDefaults=()=>Object.fromEntries(['theme','artMode','reducedMotion','plateSize','platePadX','platePadY','plateWidthMode','compactMode','overlayPosition','overlayX','overlayY','cornerRadius','glassMode','glassOpacity','autoHidePlate','plateVisibleSeconds','plateAnimation','plateDisplayMode','trackChangeSeconds'].map(k=>[k,k==='overlayPosition'?'bottom-center':defaults[k]]));
const settings=x=>({theme:themeSet.has(x?.theme)?x.theme:defaults.theme,artMode:x?.artMode==='vinyl'?'vinyl':'cover',sourceMode:'local',appFilter:clean(x?.appFilter,60),sourcePriority:['stable','windows','vlc','browser'].includes(x?.sourcePriority)?x.sourcePriority:'stable',sourcePin:typeof x?.sourcePin==='string'&&(x.sourcePin==='vlc:local'||/^gsm:[a-f0-9]{64}$/.test(x.sourcePin))?x.sourcePin:'',sourceFallback:bool(x?.sourceFallback),reducedMotion:bool(x?.reducedMotion),plateSize:Math.round(number(x?.plateSize,60,150,100)),platePadX:Math.round(number(x?.platePadX,0,24,8)),platePadY:Math.round(number(x?.platePadY,0,24,5)),plateWidthMode:['slim','classic'].includes(x?.plateWidthMode)?x.plateWidthMode:'slim',compactMode:bool(x?.compactMode),overlayPosition:['bottom-left','bottom-right','bottom-center','top-center','custom'].includes(x?.overlayPosition)?x.overlayPosition:defaults.overlayPosition,overlayX:Math.round(number(x?.overlayX,0,100,50)),overlayY:Math.round(number(x?.overlayY,0,100,90)),cornerRadius:Math.round(number(x?.cornerRadius,0,36,16)),glassMode:bool(x?.glassMode),glassOpacity:Math.round(number(x?.glassOpacity,25,100,70)),showOverlay:x?.showOverlay!==false,autoHidePlate:['timed','track-change'].includes(x?.plateDisplayMode)||(!['always','timed','track-change'].includes(x?.plateDisplayMode)&&bool(x?.autoHidePlate)),plateDisplayMode:['always','timed','track-change'].includes(x?.plateDisplayMode)?x.plateDisplayMode:bool(x?.autoHidePlate)?'timed':'always',trackChangeSeconds:[5,10,15].includes(x?.trackChangeSeconds)?x.trackChangeSeconds:10,plateVisibleSeconds:Math.round(number(x?.plateVisibleSeconds,3,120,12)),plateAnimation:["fade","scale","slide","reveal","side-slide"].includes(x?.plateAnimation)?x.plateAnimation:"fade"});
function friendlyApp(value){const x=clean(value,160).toLowerCase();if(!x)return "Приложение";
 const rules=[[/opera[ ._-]*gx/,"Opera GX"],[/opera/,"Opera"],[/spotify/,"Spotify"],[/(?:videolan|\bvlc\b)/,"VLC"],[/(?:chrome|chromium)/,"Google Chrome"],[/(?:microsoftedge|edge)/,"Microsoft Edge"],[/firefox/,"Mozilla Firefox"],[/brave/,"Brave"],[/yandex|яндекс/,"Яндекс"],[/aimp/,"AIMP"],[/foobar2000/,"foobar2000"],[/musicbee/,"MusicBee"],[/winamp/,"Winamp"],[/potplayer/,"PotPlayer"],[/mpc.hc|media player classic/,"MPC-HC"],[/itunes|apple music/,"Apple Music"],[/zunemusic|windows media player|медиаплеер windows/,"Медиаплеер Windows"],[/^vk(?:\b|[._-])|вконтакте/,"VK"]];for(const [re,name] of rules)if(re.test(x))return name;return "Приложение"}
const safeArtwork=value=>typeof value==='string'&&value.length<=1400000&&/^data:image\/(?:png|jpeg|webp);base64,[A-Za-z0-9+/=]+$/.test(value)?value:'';
const demo=new URLSearchParams(location.search).get('demo')==='1';
function readClock(c){if(!c||typeof c!=="object"||!Number.isSafeInteger(c.sample)||c.sample<1||![-1,0,1,2,3,5].includes(c.state))return null;return{sample:c.sample,ageMs:number(c.ageMs,0,60000,60000),rate:number(c.rate,.25,4,1),state:c.state,running:c.running===true,stale:c.stale===true,known:c.known===true}}
const CLOCK_LIMIT_MS=6500;
function positionAt(t,ageMs=0){if(!t)return 0;let p=number(t.position);const c=t.clock;if(t.playing&&c?.known&&c.running&&c.state===1)p+=number(ageMs,0,CLOCK_LIMIT_MS,0)/1000*c.rate;return t.duration>0?Math.min(p,t.duration):p}
function track(v){if(!v||typeof v!=='object'||!clean(v.title,250))return null;return{id:clean(v.id,120),provider:'local',title:clean(v.title,250),artist:clean(v.artist,120),app:friendlyApp(v.app),artworkUrl:safeArtwork(v.artworkUrl),position:number(v.position),duration:number(v.duration),clock:readClock(v.clock),playing:bool(v.playing),desiredPlaying:typeof v.desiredPlaying==='boolean'?v.desiredPlaying:bool(v.playing),demo:bool(v.demo)}}
function normalizedProfiles(raw){const items=Array.isArray(raw?.items)?raw.items.slice(0,24).filter(p=>p&&/^[a-f0-9]{8}(?:-[a-f0-9]{4}){3}-[a-f0-9]{12}$/.test(p.id||"")&&typeof p.name==="string"&&p.settings&&typeof p.settings==="object").map(p=>{const safe=settings(p.settings);return {id:p.id,name:clean(p.name,80),settings:Object.fromEntries(Object.keys(appearanceDefaults()).map(k=>[k,safe[k]]))}}):[];return {items,activeId:items.some(p=>p.id===raw?.activeId)?raw.activeId:null,dirty:raw?.dirty===true}}
function readTimedPlate(raw,set,t){
 const enabled=set.autoHidePlate,visible=set.showOverlay&&!!t&&(!enabled||raw?.enabled===true&&raw.visible===true);
 const reasons=["hidden","always","idle-card","no-track","waiting-playback","manual-show","timed","expired"];
 const reason=!set.showOverlay?"hidden":!enabled?t?"always":"idle-card":!t?"no-track":reasons.includes(raw?.reason)?raw.reason:visible?"timed":"waiting-playback";
 return {enabled,visible,reason,remainingMs:enabled&&Number.isFinite(raw?.remainingMs)?Math.max(0,Math.min(120000,raw.remainingMs)):null};
}
function readObsSource(value){return ["ready","missing","hidden","duplicate","other-port","unowned"].includes(value)?value:"unknown"}
function normalizedState(s){const conf=settings(s?.settings),localMedia=track(s?.localMedia),current=track(s?.current),visibleCurrent=Object.hasOwn(s||{},'visibleCurrent')?track(s.visibleCurrent):current||localMedia;return{localMedia,current,visibleCurrent,settings:conf,timedPlate:readTimedPlate(s?.timedPlate,conf,visibleCurrent),appearanceProfiles:normalizedProfiles(s?.appearanceProfiles),revision:number(s?.revision,0,Number.MAX_SAFE_INTEGER),demoActive:bool(s?.demoActive),obsSources:{plate:readObsSource(s?.obsSources?.plate)},localPort:{port:Number.isInteger(s?.localPort?.port)&&s.localPort.port>=1024&&s.localPort.port<=65535?s.localPort.port:null,native:s?.localPort?.native===true,note:clean(s?.localPort?.note,400)},mediaStatus:{status:['idle','ready','unavailable','service-unavailable','disabled','waiting','pinned-unavailable','pinned-ambiguous','pinned-paused','fallback'].includes(s?.mediaStatus?.status)?s.mediaStatus.status:'waiting',message:clean(s?.mediaStatus?.message,220),selectedKey:clean(s?.mediaStatus?.selectedKey,80),sources:Array.isArray(s?.mediaStatus?.sources)?s.mediaStatus.sources.slice(0,101).filter(x=>typeof x?.key==='string'&&(x.key==='vlc:local'||/^gsm:[a-f0-9]{64}$/.test(x.key))).map(x=>({key:x.key,label:clean(x.label,80),kind:['browser','windows','vlc'].includes(x.kind)?x.kind:'windows',count:Math.max(1,Math.min(100,Number(x.count)||1)),playing:bool(x.playing),paused:bool(x.paused)})):[]}}}
function formatTime(seconds){if(!Number.isFinite(seconds)||seconds<0)return "0:00";const v=Math.floor(seconds),h=Math.floor(v/3600),m=Math.floor((v%3600)/60),s=String(v%60).padStart(2,"0");return h?h+":"+String(m).padStart(2,"0")+":"+s:m+":"+s}
function setText(node,value){if(node&&node.textContent!==String(value))node.textContent=String(value)}
function setArtwork(host,value){
 const url=safeArtwork(value),old=host.querySelector("img");
 if(old&&old.getAttribute("src")===url)return;
 if(old)old.remove();
 if(!url)return;
 const img=el("img");img.alt="";img.loading="lazy";img.decoding="async";img.referrerPolicy="no-referrer";img.addEventListener("error",()=>img.remove(),{once:true});img.src=url;host.append(img);
}
function makeButton(label,action,classes="control compact"){const b=el("button",classes,label);b.type="button";if(action)b.addEventListener("click",action);return b}
class PlateLayout{constructor(mount,card,kind){this.mount=mount;this.card=card;this.kind=kind;this.set=null;this.ready=false;this.wanted=false;card.dataset.motionVisible='false';mount.classList.add('plate-managed',kind==='preview'?'plate-preview':'plate-output');const back=el('div','plate-back');back.setAttribute('aria-hidden','true');card.prepend(back);this.resize=()=>this.measure();if(kind==='preview'&&typeof ResizeObserver==='function'){this.observer=new ResizeObserver(this.resize);this.observer.observe(mount)}window.addEventListener('resize',this.resize)}
update(set){this.set=set;this.mount.dataset.position=set.overlayPosition;this.mount.dataset.slideSide=set.overlayPosition==='bottom-left'||(set.overlayPosition==='custom'&&set.overlayX<50)?'left':'right';this.card.dataset.glass=String(set.glassMode);this.card.dataset.compact=String(set.compactMode);this.card.dataset.outputHidden='false';this.card.dataset.animation=set.plateAnimation;this.wanted=set.showOverlay;this.measure();if((this.kind==='overlay'||this.mount.dataset.previewAnimating==='true')&&this.mount.classList.contains('plate-ready'))this.card.dataset.motionVisible=String(this.wanted)}
measure(){if(!this.set)return;const preview=this.kind==='preview',actualW=preview?this.mount.clientWidth:window.innerWidth,actualH=preview?this.mount.clientHeight:window.innerHeight;if(actualW<1||actualH<1)return;
const viewportChanged=this.actualW!==actualW||this.actualH!==actualH;this.actualW=actualW;this.actualH=actualH;if(viewportChanged&&this.ready){this.mount.classList.add('plate-resizing');if(this.refitFrame)cancelAnimationFrame(this.refitFrame);this.refitFrame=requestAnimationFrame(()=>{this.refitFrame=requestAnimationFrame(()=>{this.mount.classList.remove('plate-resizing');this.refitFrame=0})})}
  const w=preview?1920:actualW,small=w<=540,clamp=(n,a,b)=>Math.max(a,Math.min(b,n));
  const classic=this.set.plateWidthMode==="classic",width=small?Math.max(270,w-20):clamp(w*(classic ? .44 : .30),380,classic ? 920 : 600);
  const {art,pad,padX,padY,gap,kicker,title,artist,times,kickerLine,titleLine,artistLine,timesLine,rowGap,bar,barMargin,compactWidth:compactW,compactHeight:compactH,contentHeight:expandedH}=window.MO_PLATE_METRICS.compactPlateMetrics(w,width,this.set);
  const margin=preview?6:Math.min(small?10:16,actualW*.06,actualH*.06);
  const fit=Math.max(.001,Math.min((actualW-2*margin)/width,(actualH-2*margin)/expandedH));
  const requested=this.set.plateSize/100,scale=preview?Math.min(1,fit/1.5)*requested:Math.min(requested,fit);
  // Use the entire expanded card as a safe travel envelope. Compact animation
  // keeps precisely the same anchor, and the card never escapes the canvas.
  const halfW=width*scale/2,halfH=expandedH*scale/2;
  const customX=margin+halfW+Math.max(0,actualW-2*margin-2*halfW)*this.set.overlayX/100;
  const customY=margin+halfH+Math.max(0,actualH-2*margin-2*halfH)*this.set.overlayY/100;
  const pos=this.set.overlayPosition;
  const anchorX=preview?(actualW-width*scale)/2:pos==="custom"?customX-halfW:pos==="bottom-left"?margin:pos==="bottom-right"?actualW-margin-width*scale:(actualW-width*scale)/2;
  const anchorY=preview?actualH/2:pos==="custom"?customY:pos==="top-center"?margin+halfH:actualH-margin-halfH;
  const values={"--plate-full-w":width+"px","--plate-full-h":expandedH+"px","--plate-compact-w":compactW+"px","--plate-compact-h":compactH+"px","--plate-art":art+"px","--plate-pad":pad+"px","--plate-pad-x":padX+"px","--plate-pad-y":padY+"px","--plate-anchor-x":anchorX+"px","--plate-anchor-y":anchorY+"px","--plate-gap":gap+"px","--plate-copy-w":Math.max(1,width-compactW-gap)+"px","--plate-kicker":kicker+"px","--plate-kicker-line":String(kickerLine),"--plate-title":title+"px","--plate-title-line":String(titleLine),"--plate-artist":artist+"px","--plate-artist-line":String(artistLine),"--plate-times":times+"px","--plate-times-line":String(timesLine),"--plate-row-gap":rowGap+"px","--plate-bar":bar+"px","--plate-bar-margin":barMargin+"px","--plate-render-scale":String(scale),"--plate-margin":margin+"px","--plate-custom-x":customX+"px","--plate-custom-y":customY+"px","--plate-corner-radius":this.set.cornerRadius+"px","--plate-glass-alpha":String(this.set.glassOpacity/100)};
  for(const [key,value] of Object.entries(values))if(this.mount.style.getPropertyValue(key)!==value)this.mount.style.setProperty(key,value);
  this.mount.dataset.effectiveScale=String(scale);
  if(!this.ready){this.ready=true;requestAnimationFrame(()=>requestAnimationFrame(()=>{this.mount.classList.add("plate-ready");if(this.kind==="overlay")requestAnimationFrame(()=>this.card.dataset.motionVisible=String(this.wanted))}))}
 }
}
// Original, procedural holiday art: a hand-routed, gently bowed string with
// little glass lamps and metal sockets. The square cover has its own routing.
const garlandPalette=[
 ["#ebbb79","#ab6839","#fff0ca","rgba(234,177,106,.34)"],
 ["#a2c6a0","#577959","#eef7d8","rgba(123,181,125,.31)"],
 ["#d98772","#9c4939","#ffe3bd","rgba(220,121,88,.30)"],
 ["#e9c88d","#b38044","#fff3d4","rgba(244,192,116,.33)"]
];
function garlandLayer(compact){
 const ns="http://www.w3.org/2000/svg",layer=el("div","festive-garland"+(compact?" garland-square":" garland-wide"));layer.setAttribute("aria-hidden","true");
 const wire=document.createElementNS(ns,"svg");wire.setAttribute("viewBox","0 0 100 100");wire.setAttribute("preserveAspectRatio","none");wire.classList.add("festive-wire");
 let segments=[],pins=[];const q=(a,b,c,n=0,angle=0)=>segments.push({a,b,c,n,angle});
 const run=(points,bow,n,angle)=>{for(let i=1;i<points.length;i++){const a=points[i-1],c=points[i];q(a,[(a[0]+c[0])/2+bow[0],(a[1]+c[1])/2+bow[1]],c,n,angle)}pins.push(...points)};
 if(compact){
  run([[14,8],[50,7.4],[86,8]],[0,2.4],2,180);q([86,8],[92,8],[92,14]);
  run([[92,14],[92.6,50],[92,86]],[-2.2,0],2,-90);q([92,86],[92,92],[86,92]);
  run([[86,92],[50,92.6],[14,92]],[0,-2.4],2,0);q([14,92],[8,92],[8,86]);
  run([[8,86],[7.4,50],[8,14]],[2.2,0],2,90);q([8,14],[8,8],[14,8]);
 }else{
  run([[3,5.4],[18.6,4.1],[34.3,4.5],[50,3.9],[65.7,4.3],[81.4,4.0],[97,5.4]],[0,3.6],2,0);
  q([97,5.4],[98.1,5.4],[97.8,15]);run([[97.8,15],[97.75,49],[97.8,85]],[-.10,0],2,-90);q([97.8,85],[98.1,94.6],[97,94.6]);
  run([[97,94.6],[81.4,96],[65.7,95.7],[50,96.1],[34.3,95.5],[18.6,95.9],[3,94.6]],[0,-3.3],2,180);
  q([3,94.6],[1.9,94.6],[2.2,85]);run([[2.2,85],[2.25,49],[2.2,15]],[.10,0],2,90);q([2.2,15],[1.9,5.4],[3,5.4]);
 }
 const fmt=p=>p.map(x=>x.toFixed(2)).join(",");const d="M"+fmt(segments[0].a)+segments.map(s=>" Q"+fmt(s.b)+" "+fmt(s.c)).join("");
 for(const cls of ["cable-shadow","cable-core","cable-highlight"]){const path=document.createElementNS(ns,"path");path.setAttribute("d",d);path.setAttribute("class",cls);path.setAttribute("vector-effect","non-scaling-stroke");wire.append(path)}layer.append(wire);
 const pinKeys=new Set();for(const [x,y] of pins){const key=x+","+y;if(pinKeys.has(key))continue;pinKeys.add(key);const pin=el("i","festive-pin");pin.style.left=x+"%";pin.style.top=y+"%";layer.append(pin)}
 let i=0;for(const seg of segments){for(let j=0;j<seg.n;j++){const t=seg.n===2?(j===0?.31:.72):(j+1)/(seg.n+1),u=1-t;
  const x=u*u*seg.a[0]+2*u*t*seg.b[0]+t*t*seg.c[0],y=u*u*seg.a[1]+2*u*t*seg.b[1]+t*t*seg.c[1];
  const [light,deep,glass,halo]=garlandPalette[[0,1,3,2,0,3,1,0,2,3][i%10]],lamp=el("span","festive-lamp"),socket=el("i","festive-socket"),bulb=el("i","festive-bulb");
  lamp.style.left=x.toFixed(3)+"%";lamp.style.top=y.toFixed(3)+"%";lamp.style.setProperty("--lamp-angle",(seg.angle+[-9,6,-5,9,0,-6,5][i%7])+"deg");lamp.style.setProperty("--lamp-mul",String([1,.9,1.08,.96,1.04][i%5]));
  lamp.style.setProperty("--light",light);lamp.style.setProperty("--light-deep",deep);lamp.style.setProperty("--light-glass",glass);lamp.style.setProperty("--light-glow",halo);
  lamp.append(socket,bulb);layer.append(lamp);i++;
 }}return layer;
}
function newYearDecoration(){
 const box=el("div","festive-decor");box.setAttribute("aria-hidden","true");const wide=el("div","festive-wide"),compact=el("div","festive-compact");box.append(wide,compact);
 for(const [right,width,height,opacity] of [[3,13,71,.34],[14,11,52,.24],[23,14,78,.30],[34,10,46,.20],[0,9,38,.22]]){const t=el("i","festive-tree");t.style.right=right+"%";t.style.width=width+"%";t.style.height=height+"%";t.style.opacity=String(opacity);wide.append(t)}
 for(let i=0;i<17;i++){const flake=el("i","festive-flake");flake.style.left=(5+(i*29+17)%91)+"%";flake.style.top=(10+(i*37+9)%77)+"%";flake.style.width=flake.style.height=(1.4+(i%3)*.65)+"px";flake.style.animationDuration=(10+(i%6)*2.1)+"s";flake.style.animationDelay=(-i*.85)+"s";wide.append(flake)}
 wide.append(garlandLayer(false));compact.append(garlandLayer(true));return box;
}
class TrackCard{
 constructor(mount,{plateKind=""}={}){
  this.node=el("article","now-card");this.node.dataset.theme="graphite";this.node.dataset.art="cover";this.node.dataset.playing="false";
  this.stage=el("div","cover-stage");this.stage.setAttribute("aria-hidden","true");this.face=el("div","cover-face");this.record=el("div","record");this.stage.append(this.face,this.record);
  this.copy=el("div","now-copy");this.kicker=el("div","now-kicker");this.source=el("strong","","ЭФИР");this.state=el("span","now-state");this.equalizer=el("span","equalizer");for(let i=0;i<3;i++)this.equalizer.append(el("i"));this.stateLabel=el("span","","Ожидание");this.state.append(this.equalizer,this.stateLabel);this.kicker.append(this.source,this.state);
  this.title=el("h3","now-title","Сейчас нет трека");this.artist=el("span","now-artist","Запустите медиаплеер");this.progress=el("div","now-progress");this.progress.setAttribute("role","progressbar");this.progress.setAttribute("aria-label","Положение воспроизведения");this.progress.setAttribute("aria-valuemin","0");this.progress.setAttribute("aria-valuemax","100");this.fill=el("span");this.progress.append(this.fill);
  this.times=el("div","now-times");this.left=el("span","","0:00");this.right=el("span","","—");this.times.append(this.left,this.right);
  this.copy.append(this.kicker,this.title,this.artist,this.progress,this.times);this.node.append(this.stage,this.copy);mount.replaceChildren(this.node);
  this.lastArt="";this.layout=plateKind?new PlateLayout(mount,this.node,plateKind):null;
 }
 paintProgress(){const model=this.progressModel,t=model?.t;if(this.progressTimer&&!this.node.isConnected){clearInterval(this.progressTimer);this.progressTimer=null;return}const position=model?.disconnected?number(t?.position):positionAt(t,Math.max(0,performance.now()-(model?.anchor??performance.now())));const p=t?.duration?Math.max(0,Math.min(100,position/t.duration*100)):0;this.fill.style.width=p+"%";this.progress.setAttribute("aria-valuenow",String(Math.round(p)));this.progress.setAttribute("aria-valuetext",t?formatTime(position)+(t.duration?" из "+formatTime(t.duration):""):"Нет воспроизведения");setText(this.left,formatTime(position));setText(this.right,t?.duration?formatTime(t.duration):"-");}
 updateProgress(t,disconnected=false){const prev=this.progressModel,c=t?.clock,now=performance.now();let anchor=now-(c?.ageMs||0);if(t&&c&&prev?.t?.id===t.id&&prev?.t?.clock?.sample===c.sample)anchor=Math.min(anchor,prev.anchor);this.progressModel={t,anchor,disconnected};this.paintProgress();const ticking=!disconnected&&!!t&&t.playing&&c?.known&&c.running&&c.state===1;if(ticking&&!this.progressTimer)this.progressTimer=setInterval(()=>this.paintProgress(),125);else if(!ticking&&this.progressTimer){clearInterval(this.progressTimer);this.progressTimer=null;}}
 update(raw,s,options={}){
  const t=track(raw),set=settings(s),empty=!t,playing=!!t&&t.playing&&!options.disconnected;
  this.node.dataset.theme=set.theme;if(set.theme==="newyear"&&!this.festive){this.festive=newYearDecoration();this.node.prepend(this.festive)}this.node.dataset.art=set.artMode;this.node.dataset.playing=String(playing);this.node.dataset.reduced=String(set.reducedMotion);this.node.dataset.empty=String(empty);
  if(set.artMode==="vinyl"&&this.face.parentNode!==this.record)this.record.append(this.face);
  if(set.artMode==="cover"&&this.face.parentNode!==this.stage)this.stage.insertBefore(this.face,this.record);
  const art=safeArtwork(t?.artworkUrl);
  if(art!==this.lastArt){this.lastArt=art;setArtwork(this.face,art)}
  setText(this.source,t?friendlyApp(t.app).toUpperCase():"МЕДИА");this.source.title=t?friendlyApp(t.app):"";
  const status=options.disconnected?"Нет связи":playing?(t?.clock?.stale?"Синхронизация":"В эфире"):t?.clock?.state===3?"Буферизация":t?"Пауза":"Ожидание";
  setText(this.stateLabel,status);this.stateLabel.title=status;setText(this.title,t?.title||(options.disconnected?"Нет сигнала":"Медиа не найдено"));
  setText(this.artist,t?.artist||(t?t.app:"Запустите медиаплеер"));
  this.artist.hidden=!this.artist.textContent;
  this.updateProgress(t,!!options.disconnected);
  if(this.layout){this.copy.setAttribute("aria-hidden",String(set.compactMode));if(set.compactMode)this.node.setAttribute("aria-label",(set.artMode==="vinyl"?"Пластинка: ":"Обложка: ")+this.title.textContent);else this.node.removeAttribute("aria-label");this.layout.update(set,options)}
 }
}
const demoTrack={id:'demo-now',provider:'local',app:'Приложение',title:'Сигнал световой студии',artist:'Беззвучный тест плашки',playing:true,position:72,duration:210,demo:true};
class DemoClient{constructor(){this.set={...defaults,theme:'aurora',artMode:'vinyl'};this.start=performance.now();this.active=true;this.revision=1}async request(p,body){if(p==='/api/settings'){this.set=settings({...this.set,...body});this.revision++;return {ok:true}}if(p==='/api/settings/appearance/reset'){this.set=settings({...this.set,...appearanceDefaults()});this.revision++;return{ok:true}}if(p==='/api/demo/start'){this.active=true;this.start=performance.now();return{ok:true}}if(p==='/api/demo/stop'){this.active=false;return{ok:true}}if(p==='/api/state'||p==='/api/overlay'){const t=this.active?{...demoTrack,position:Math.min(210,72+(performance.now()-this.start)/1000)}:null;return{settings:this.set,current:t,localMedia:t,visibleCurrent:t,timedPlate:{enabled:this.set.autoHidePlate,visible:!!t&&this.set.showOverlay,reason:'timed',remainingMs:15000},revision:this.revision,demoActive:this.active,mediaStatus:{status:'ready',message:'Локальный беззвучный макет',sources:[]},obsSources:{plate:'unknown'}}}if(p==='/api/vlc')return{enabled:false,port:8080,status:'waiting'};if(p==='/api/diagnostics')return{};throw Error('Недоступно в предпросмотре')}}
class LiveClient{
 constructor(){this.csrf="";this.sessionPromise=null}
 async session(){
  if(this.csrf)return;
  if(!this.sessionPromise){this.sessionPromise=this.fetchJSON("/api/session").then(d=>{if(typeof d?.csrf!=="string"||d.csrf.length<16)throw new Error("Не удалось открыть локальную сессию");this.csrf=d.csrf}).finally(()=>this.sessionPromise=null)}
  await this.sessionPromise;
 }
 async fetchJSON(path,body){
  if(typeof path!=="string"||!path.startsWith("/api/"))throw new Error("Недопустимый локальный адрес");
  const ctrl=new AbortController(),timer=setTimeout(()=>ctrl.abort(),10000);
  try{
   const response=await fetch(path,{method:body===undefined?"GET":"POST",credentials:"same-origin",cache:"no-store",headers:body===undefined?{Accept:"application/json"}:{Accept:"application/json","Content-Type":"application/json","X-Overlay-CSRF":this.csrf},body:body===undefined?undefined:JSON.stringify(body),signal:ctrl.signal});
   let value;try{value=await response.json()}catch{throw new Error("Сервер вернул неизвестный ответ")}
   if(!response.ok){const e=new Error(clean(value?.error,300)||"Запрос не выполнен");e.status=response.status;throw e}
   return value;
  }catch(e){if(e.name==="AbortError")throw new Error("Сервер не ответил вовремя");throw e}finally{clearTimeout(timer)}
 }
 async request(path,body){
  if(body!==undefined){await this.session();try{return await this.fetchJSON(path,body)}catch(e){if(e.status===403&&e.message==="CSRF"){this.csrf="";await this.session();return await this.fetchJSON(path,body)}throw e}}
  return this.fetchJSON(path);
 }
}
window.MO=Object.freeze({$,el,clean,number,bool,themeList,themePalette,defaults,settings,track,normalizedState,readTimedPlate,friendlyApp,formatTime,positionAt,readClock,setText,setArtwork,makeButton,TrackCard,demo,demoTrack,client:demo?new DemoClient():new LiveClient()});})();
