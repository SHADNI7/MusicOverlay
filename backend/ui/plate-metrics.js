(()=>{'use strict';
const clamp=(v,a,b)=>Math.max(a,Math.min(b,v));
const finite=(v,min,max,d)=>Number.isFinite(v)?clamp(v,min,max):d;
function compactPlateMetrics(W,width,set={}){
 const small=W<=540,art=small?66:clamp(W*.092,70,140);
 const padX=finite(set.platePadX,0,24,8),padY=finite(set.platePadY,0,24,5),gap=small?8:clamp(W*.0072,10,16);
 const kicker=small?10:clamp(W*.01,10,16),title=small?17:clamp(W*.021,18,33),artist=small?12:clamp(W*.0125,13,19),times=small?10:clamp(W*.01,11,15);
 const kickerLine=1.45,titleLine=1.48,artistLine=1.5,timesLine=1.45,rowGap=3,bar=small?3:4,barMargin=3;
 const copyH=Math.ceil(Math.max(12,kicker*kickerLine)+title*titleLine*2+artist*artistLine+times*timesLine+bar+barMargin+rowGap*4+4);
 const compactWidth=art+2*padX+2,compactHeight=art+2*padY+2,contentHeight=Math.max(art,copyH)+2*padY+2;
 return{art,pad:padX,padX,padY,gap,kicker,title,artist,times,kickerLine,titleLine,artistLine,timesLine,rowGap,bar,barMargin,compactWidth,compactHeight,contentHeight,copyWidth:Math.max(1,width-compactWidth-gap)};
}
window.MO_PLATE_METRICS=Object.freeze({compactPlateMetrics});})();
