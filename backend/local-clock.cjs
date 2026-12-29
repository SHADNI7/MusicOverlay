'use strict';
// GSMTC Position is the position *at LastUpdatedTime*, not at the poll time.
// The timestamp may remain unchanged throughout Chromium playback.
// https://learn.microsoft.com/en-us/uwp/api/windows.media.control.globalsystemmediatransportcontrolssessiontimelineproperties
const {performance}=require('node:perf_hooks');
const LOCAL_CLOCK_LIMIT_MS=6500;
const finite=x=>typeof x==='number'&&Number.isFinite(x);
const clamp=(x,low,high)=>Math.min(high,Math.max(low,x));
const position=(x,d)=>finite(x)?Math.max(0,d>0?Math.min(d,x):x):0;
function estimate(observation,now,limit=LOCAL_CLOCK_LIMIT_MS){
 if(!observation)return 0;
 return position(observation.base+(observation.running?clamp(now-observation.at,0,limit)/1000*observation.rate:0),observation.duration);
}
function createLocalClock({mono=()=>performance.now(),wall=()=>Date.now()}={}){
 let previous=null,serial=0;
 function reset(){previous=null}
 function observe(track,raw){
  // Existing local-VLC/legacy samples without GSMTC timing stay unchanged.
  if(!track||!raw||!Object.hasOwn(raw,'timelineUpdatedAtMs')){reset();return track}
  const now=mono(),wallNow=wall(),captured=raw.timelineSampledAtMs,stamp=raw.timelineUpdatedAtMs;
  const processing=finite(captured)&&finite(wallNow)&&wallNow>=captured&&wallNow-captured<=8000?wallNow-captured:0;
  const at=now-processing,duration=track.duration,p=position(track.position,duration),playing=track.playing===true;
  const key=JSON.stringify([track.sourceKey||track.appId||track.app,track.title,track.artist,duration]);
  const old=previous?.key===key?previous:null,rawRate=raw.timelineRate,rate=finite(rawRate)&&rawRate>=.25&&rawRate<=4?rawRate:0;
  const status=raw.timelineState, validState=status===(playing?'Playing':'Paused');
  const rawTimeOk=finite(captured)&&finite(stamp)&&stamp>=946684800000&&captured>=946684800000&&stamp<=captured+1000;
  const rawAge=rawTimeOk?Math.max(0,captured-stamp):0;
  const sameCursor=!!old&&rawTimeOk&&old.stamp===stamp&&Math.abs(old.raw-p)<=.01;
  // Timestamp age can be the whole track. A fresh read of Playing is confirmation;
  // an ancient or impossible timestamp on initial acquisition is not.
  const projected=p+(playing&&rate?rawAge/1000*rate:0);
  const plausible=duration>0&&rawTimeOk&&rawAge<=Math.max(10000,duration*1000/(rate||1)+5000)&&projected<=duration+5;
  let known=validState&&rawTimeOk&&duration>0&&(!playing||rate>0)&&plausible;
  let base=p;
  if(sameCursor&&old.known&&validState&&(!playing||rate>0)){
   // Advance using the monotonic clock, even across a system clock correction.
   // Preserve the last confirmed cursor on pause/resume/rate transitions when
   // the app supplies no new timeline; do not integrate a paused interval.
   base=estimate(old,at);known=true;
   // If a valid new poll follows a long timeout, re-anchor from the provider
   // only when the wall/monotonic age agrees and status/rate did not change.
   const elapsed=Math.max(0,at-old.at);
   if(elapsed>LOCAL_CLOCK_LIMIT_MS&&playing&&old.running&&rate===old.rate&&plausible&&Math.abs((captured-old.captured)-elapsed)<1500)base=position(projected,duration);
  }else if(known&&playing)base=position(projected,duration);
  else if(old&&Math.abs(old.raw-p)<=.01)base=estimate(old,at);
  const out={sample:++serial,key,stamp,raw:p,captured,base:position(base,duration),at,rate:rate||1,duration,
   running:known&&playing&&base<duration,known,playing};
  previous=out;track.position=out.base;
  Object.defineProperty(track,'localClock',{value:out,enumerable:false});
  return track;
 }
 return {observe,reset};
}
function localClockView(track,mono=performance.now()){
 const c=track?.localClock;if(!c)return null;
 const age=Math.max(0,Math.min(60000,mono-c.at));
 const stale=track.playing===true&&(!c.known||age>LOCAL_CLOCK_LIMIT_MS);
 return {sample:c.sample,ageMs:age,rate:c.rate,state:track.playing?1:2,running:track.playing===true&&c.running&&!stale,stale,known:c.known};
}
function localDisplayPosition(track,clock){
 if(!track?.localClock||!clock)return track?.position||0;
 return clock.stale?estimate(track.localClock,track.localClock.at+clock.ageMs):track.position;
}
module.exports={LOCAL_CLOCK_LIMIT_MS,createLocalClock,localClockView,localDisplayPosition,estimate};
