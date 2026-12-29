(()=>{"use strict";const M=window.MO,card=new M.TrackCard(M.$("overlay-root"),{showRequester:false,plateKind:"overlay"});let lastSettings=M.defaults,disposed=false,hideTimer=null,pollTimer=null,lastTrack=null,presentedTrack=null,run=0;M.$("overlay-demo").hidden=!M.demo;
function render(show,disconnected=false){const visible=!!show&&!!M.track(lastTrack);if(visible)presentedTrack=lastTrack;card.update(presentedTrack||lastTrack,{...lastSettings,showOverlay:visible},{disconnected:visible?disconnected:false});}
async function loop(generation){
 if(disposed||generation!==run)return;
 try{
  const data=await M.client.request("/api/overlay");if(disposed||generation!==run)return;
  lastSettings=M.settings(data?.settings);lastTrack=data?.current||null;clearTimeout(hideTimer);hideTimer=null;
  const timed=M.readTimedPlate(data?.timedPlate,lastSettings,M.track(lastTrack));render(timed.visible);
  if(timed.visible&&timed.enabled&&timed.remainingMs!==null)hideTimer=setTimeout(()=>{if(!disposed&&generation===run)render(false)},timed.remainingMs);
 }catch{if(disposed||generation!==run)return;clearTimeout(hideTimer);lastTrack=null;render(lastSettings.autoHidePlate?false:lastSettings.showOverlay,true)}
 if(!disposed&&generation===run)pollTimer=setTimeout(()=>loop(generation),900);
}
window.addEventListener("pagehide",()=>{disposed=true;run++;clearTimeout(hideTimer);clearTimeout(pollTimer)});
window.addEventListener("pageshow",e=>{if(e.persisted&&disposed){disposed=false;loop(++run)}});
loop(++run);
})();
