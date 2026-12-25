// Filters tab of the File Share page. Loaded the first time the tab is opened.
// Regenerate include/zvp_share_looks.h with tools/gen_share_js.py after editing.
(function(){
'use strict';
const ZH=document.documentElement.lang.indexOf('zh')===0,T=(zh,en)=>ZH?zh:en;
const W=140,H=70,BATCH=8;
const CATS=[T('收藏','Favourites'),'Sony','Fuji','Ricoh','Lumix','Hasselblad / Leica',T('电影','Cine'),T('其他','Other')];
const PARAMS=[T('强度','Strength'),T('对比','Contrast'),T('高光','Highlights'),T('阴影','Shadows'),T('褪色','Fade'),T('饱和','Saturation'),T('锐度','Sharpness'),T('颗粒','Grain'),T('黑柔','Softness')];
const HINT=['',T('柔和 ↔ 强烈','softer ↔ stronger'),T('压暗 ↔ 提亮','darker ↔ brighter'),T('压暗 ↔ 提亮','darker ↔ brighter'),T('越高越灰','washed-out blacks'),T('淡 ↔ 浓','less ↔ more colour'),'','',T('柔光晕','glow around lights')];
const ERR={rec:T('录像中不能更改滤镜','Filters can’t change while recording'),busy:T('相机正忙，请稍后再试','The camera is busy. Try again in a moment'),gone:T('相机上的滤镜已改变，已刷新','That changed on the camera. Refreshed'),badset:T('无法读取该滤镜包','That filter set could not be read'),failed:T('相机未能应用','The camera could not apply that'),exists:T('已有同名滤镜包，请换个名字','A set with that name exists. Choose another'),badname:T('名称只能用字母、数字、空格、- 和 _','Use letters, numbers, spaces, - and _ in the name'),many:T('存储卡上的滤镜包已满，请先删除一个','The card has as many sets as the camera can list. Delete one first'),nocard:T('没有找到存储卡','No card found in the camera'),nosave:T('无法写入存储卡，原文件未改动','The card could not be written. Nothing was changed'),spare:T('写入中断，滤镜已保存在名为 ZVPSAVE 的滤镜包中','Saving was interrupted. Your filters are safe in the set named ZVPSAVE'),wait:T('相机没有回应','The camera didn’t answer')};
const CSS=`
#lk{padding:0 14px 90px}
#lk button{font-family:inherit;color:var(--fg);cursor:pointer}
.lk-cats{display:flex;gap:8px;overflow-x:auto;padding:12px 14px;margin:0 -14px;scrollbar-width:none}
.lk-cats::-webkit-scrollbar{display:none}
.lk-cats button{flex:none;min-height:40px;padding:0 14px;border-radius:20px;border:1px solid var(--bd);background:var(--card);font-size:14px;white-space:nowrap}
#lk .lk-cats button[aria-pressed=true],#lk .lk-b.w{background:#fff;color:#000;border-color:#fff;font-weight:700}
.lk-cats small{opacity:.75;margin-left:5px}
.lk-grid{display:grid;grid-template-columns:repeat(auto-fill,minmax(136px,1fr));gap:12px}
.lk-t{position:relative;background:var(--card);border-radius:10px;overflow:hidden;box-shadow:0 0 0 1px var(--bd)}
.lk-t.on{box-shadow:0 0 0 3px #fff}
.lk-pick{display:block;width:100%;padding:0;border:0;background:none;text-align:left}
.lk-t canvas,.lk-big canvas{display:block;width:100%;aspect-ratio:2/1;background:#1d2028}
.lk-n{display:block;padding:9px 46px 0 10px;font-size:14px;font-weight:600;line-height:1.25}
.lk-s{display:block;padding:0 10px 9px;font-size:12px;color:#b4bac6;min-height:25px;line-height:16px}
#lk .lk-q{display:block;padding:3px 46px 0 10px;font-size:12px;color:#d5d9e2;font-variant-numeric:tabular-nums}
.lk-t.on .lk-s{color:#fff;font-weight:700}
.lk-star{position:absolute;right:0;bottom:5px;width:46px;height:46px;border:0;background:none;font-size:23px!important;line-height:1}
.lk-none{color:#b4bac6;font-size:14px;line-height:1.5;padding:4px 2px 16px}
.lk-none:empty{display:none}
.lk-now{position:fixed;left:0;right:0;bottom:0;z-index:22;display:flex;gap:10px;align-items:center;padding:10px 14px calc(10px + env(safe-area-inset-bottom));background:#17191f;border-top:1px solid var(--bd)}
.lk-now div{flex:1;min-width:0}
.lk-now small{display:block;color:#b4bac6;font-size:12px}
.lk-now b{display:block;font-size:15px;white-space:nowrap;overflow:hidden;text-overflow:ellipsis}
.lk-b{min-height:44px;padding:0 16px;border-radius:10px;border:1px solid #4a5060;background:#232734;color:#fff;font-size:14px;font-weight:600;cursor:pointer}
.lk-b.w{background:#fff;color:#000;border-color:#fff}
.lk-b:disabled{opacity:.45;cursor:default}
.lk-sheet{position:fixed;inset:0;z-index:40;display:flex;align-items:flex-end;justify-content:center;background:rgba(0,0,0,.6)}
.lk-in{width:100%;max-width:560px;max-height:92vh;display:flex;flex-direction:column;background:#17191f;border-radius:16px 16px 0 0;outline:0}
.lk-hd{display:flex;align-items:center;gap:10px;padding:12px 14px}
.lk-hd h2{flex:1;min-width:0;font-size:17px;overflow:hidden;text-overflow:ellipsis;white-space:nowrap}
.lk-big{position:relative;padding:0 14px 6px;touch-action:none;user-select:none;-webkit-user-select:none;-webkit-touch-callout:none}
.lk-big canvas{border-radius:8px;max-height:26vh;object-fit:cover}
.lk-big span{position:absolute;left:22px;bottom:14px;padding:3px 8px;border-radius:6px;background:rgba(0,0,0,.72);font-size:12px}
.lk-body{overflow-y:auto;padding:4px 14px calc(18px + env(safe-area-inset-bottom))}
.lk-p{padding:9px 0;border-top:1px solid var(--bd)}
.lk-p label{display:flex;align-items:baseline;gap:8px;font-size:14px;font-weight:600}
.lk-p label i{flex:1;font-style:normal;font-weight:400;font-size:12px;color:#b4bac6}
.lk-p label output{font-variant-numeric:tabular-nums;font-size:15px}
.lk-r{display:flex;align-items:center;gap:8px;margin-top:4px}
.lk-r input{flex:1;min-width:0;height:36px;accent-color:#fff}
.lk-r button{width:44px;height:40px;border-radius:10px;border:1px solid #4a5060;background:#232734;color:#fff;font-size:20px;cursor:pointer}
.lk-set{display:flex;width:100%;align-items:center;gap:12px;text-align:left;min-height:58px;padding:8px 12px;margin-top:8px;border-radius:10px;border:1px solid var(--bd);background:#1d2028;color:#fff;font:inherit;cursor:pointer}
.lk-set.on{border:3px solid #fff}
.lk-set span{flex:1;min-width:0;overflow-wrap:anywhere;font-weight:600;font-size:15px}
.lk-row{display:flex;gap:8px;align-items:stretch}
.lk-row .lk-set{flex:1;min-width:0;width:auto}
.lk-row .lk-b{margin-top:8px}
.lk-txt{font-size:14px;line-height:1.5;color:#d5d9e2;margin:10px 0}
.lk-in input[type=text]{width:100%;min-height:46px;margin:4px 0 10px;padding:0 12px;border-radius:10px;border:1px solid #4a5060;background:#101217;color:#fff;font:inherit;font-size:16px}
.lk-in select{min-height:46px;padding:0 34px 0 12px;border-radius:10px;border:1px solid #4a5060;color:#fff;-webkit-appearance:none;appearance:none;background:#101217 url("data:image/svg+xml,%3Csvg xmlns='http://www.w3.org/2000/svg' width='12' height='8'%3E%3Cpath d='M1 1l5 5 5-5' fill='none' stroke='%23fff' stroke-width='2'/%3E%3C/svg%3E") no-repeat right 12px center;font:inherit;font-size:16px;max-width:100%}
#lk-kind{width:100%;margin-top:4px}
.lk-c{padding:12px 0;border-top:1px solid var(--bd)}
.lk-pv{position:relative;touch-action:pan-y;user-select:none;-webkit-user-select:none;-webkit-touch-callout:none}
.lk-pv canvas{display:block;width:100%;aspect-ratio:2/1;max-height:30vh;object-fit:cover;border-radius:8px;background:#1d2028}
.lk-tag{position:absolute;left:8px;bottom:8px;padding:3px 8px;border-radius:6px;background:rgba(0,0,0,.72);font-size:12px}
.lk-tag[hidden]{display:none}
.lk-f{display:flex;flex-wrap:wrap;gap:8px}
.lk-f input[type=text]{flex:1 1 160px;min-width:0;width:auto;margin:0}
.lk-f select{flex:1 1 120px;min-width:0}
.lk-in .lk-lb{display:block;font-size:14px;font-weight:600;margin-top:12px}
.lk-end{display:flex;flex-wrap:wrap;gap:8px;margin-top:14px;padding-top:12px;border-top:1px solid var(--bd)}
.lk-l{list-style:none;padding:0;margin:8px 0;border-top:1px solid var(--bd)}
.lk-l li{display:flex;gap:10px;padding:8px 0;border-bottom:1px solid var(--bd);font-size:14px}
.lk-l b{flex:1;min-width:0;overflow-wrap:anywhere;font-weight:600}
.lk-l span{color:#d5d9e2;font-size:13px}
.lk-set small{display:block;font-weight:400;color:#b4bac6;font-size:12px}
`;
let root,looks=[],builtin=1,rev=0,frev=0,st={id:'',params:[]},cat=-1,pics={},scene=null,busy=0,sheet=null,polls=0,open=false,want=null,sending=false,picJob=0;
const $=(t,c,x)=>{const e=document.createElement(t);if(c)e.className=c;if(x!==undefined)e.textContent=x;return e;};
const btn=(c,x,f)=>{const b=$('button',c,x);b.type='button';b.onclick=f;return b;};
const by=id=>looks.find(l=>l.id===id);
const say=e=>toast(ERR[e]||ERR.wait);
const get=async(u,bin)=>{const r=await fetch(u,{cache:'no-store'});if(!r.ok)throw Error('wait');return bin?r.arrayBuffer():r.json();};
const act=async q=>{busy++;try{
const r=await fetch('/api/look/do?'+new URLSearchParams(q),{method:'POST',cache:'no-store',headers:{'X-ZVP':'1'}});
if(!r.ok)throw Error('wait');
const s=await r.json();if(!s.ok)say(s.err);return s;
}catch(e){say('wait');return null;}finally{busy--;}};

// ---- how close a converted filter is to its .cube
const gap=q=>(q[0]/20).toFixed(1);
const near=q=>q[0]<=20?T('非常接近','very close'):q[0]<=40?T('接近','close'):T('有差异','some differences');

// ---- set files (.zplook), read and rebuilt here; the camera checks them again
const HEAD=24,V1=2604,V2=2656,MAX=72,MAGIC='ZPLOOK01';
const crcT=new Uint32Array(256).map((_,n)=>{for(let k=0;k<8;k++)n=n&1?0xEDB88320^(n>>>1):n>>>1;return n;});
const crc=b=>{let c=~0;for(let i=0;i<b.length;i++)c=crcT[(c^b[i])&255]^(c>>>8);return ~c>>>0;};
const txt=(b,o,n)=>{let e=o;while(e<o+n&&b[e])e++;return new TextDecoder().decode(b.subarray(o,e));};
function readSet(buf){
const b=new Uint8Array(buf),v=new DataView(buf);
if(b.length<HEAD+4||txt(b,0,8)!==MAGIC)return null;
const n=v.getUint32(12,true),z=v.getUint32(16,true),ver=v.getUint32(8,true);
if(!n||n>MAX||z!==(ver===1?V1:ver===2?V2:0)||b.length!==HEAD+n*z+4||crc(b.subarray(0,b.length-4))!==v.getUint32(b.length-4,true))return null;
return Array.from({length:n},(_,i)=>{const e=b.slice(HEAD+i*z,HEAD+(i+1)*z);
return {b:e,id:txt(e,0,32),n:txt(e,32,64),q:e[2598]?[e[2598],e[2599]]:null};});
}
function makeSet(list){
const two=list.some(l=>l.b.length===V2),z=two?V2:V1,o=new Uint8Array(HEAD+list.length*z+4),v=new DataView(o.buffer);
for(let i=0;i<8;i++)o[i]=MAGIC.charCodeAt(i);
v.setUint32(8,two?2:1,true);v.setUint32(12,list.length,true);v.setUint32(16,z,true);
list.forEach((l,i)=>{const at=HEAD+i*z;
if(l.b.length===z)o.set(l.b,at);
else{o.set(l.b.subarray(0,2600),at);v.setUint32(at+z-4,crc(o.subarray(at,at+z-4)),true);}});
v.setUint32(o.length-4,crc(o.subarray(0,o.length-4)),true);return o;
}
const stem=n=>n.replace(/\.(zplook|zpl)$/i,'');
const save=async(q,list)=>{busy++;try{
const r=await fetch('/api/look/save?'+new URLSearchParams(q),{method:'POST',cache:'no-store',headers:{'X-ZVP':'1','Content-Type':'application/octet-stream'},body:makeSet(list)});
if(!r.ok)throw Error('wait');
const s=await r.json();if(!s.ok)say(s.err);return s;
}catch(e){say('wait');return null;}finally{busy--;}};
const cardSet=async x=>{const l=readSet(await get('/api/look/file?path='+encodeURIComponent(x.path),true));if(!l)throw Error('badset');return l;};
// Loading a set turns its first filter on; stay on "no filter" if that was the case.
async function loadSet(path,gone){
const off=!st.id||st.id===gone;
let r=await act({op:'set',path});
if(r&&r.ok&&off)r=await act({op:'select',id:''})||r;
if(r)await apply(r).catch(()=>say('wait'));
return r&&r.ok;
}

// ---- sample pictures: one scene in 256 colours, the camera sends the colours
function paint(cv,pal){
const x=cv.getContext('2d');if(!scene||!pal){x.clearRect(0,0,W,H);return;}
const im=x.createImageData(W,H),d=im.data;
for(let i=0,o=0;i<W*H;i++){const c=scene[i]*3;d[o++]=pal[c];d[o++]=pal[c+1];d[o++]=pal[c+2];d[o++]=255;}
x.putImageData(im,0,0);
}
function canvas(){const c=$('canvas');c.width=W;c.height=H;return c;}
async function fetchPics(first,count){
const at=rev,b=await get('/api/look/pics?first='+first+'&count='+count,true),v=new DataView(b);
if(v.getUint32(0,true)!==at||rev!==at)return false;
for(let i=0,n=v.getUint32(4,true);i<n;i++){const s=first+i,id=s?looks[s-1]&&looks[s-1].id:'';if(id!==undefined)pics[id]=new Uint8Array(b,8+i*768,768);}
return true;
}
async function loadPics(){
const job=++picJob;
try{
if(!scene)scene=new Uint8Array(await get('/api/look/scene',true));
for(;;){
const miss=[''].concat(shown().map(l=>l.id)).find(id=>!pics[id]);
if(miss===undefined||job!==picJob||!open)break;
const s=miss?looks.findIndex(l=>l.id===miss)+1:0;
if(!await fetchPics(s,BATCH)||!pics[miss])break;
repaint();
}}catch(e){}
}
function repaint(){root.querySelectorAll('.lk-t').forEach(t=>paint(t.querySelector('canvas'),pics[t.dataset.id]));if(sheet&&sheet.paint)sheet.paint();}

// ---- the list
const inCat=(l,c)=>c===0?l.f:l.c===c;
const shown=()=>looks.filter(l=>inCat(l,cat));
function firstCat(){
const a=by(st.id);if(a)return a.f&&a.c===0?0:a.c;
return looks.some(l=>l.f)?0:(looks[0]?looks[0].c:1);
}
function render(){
const cats=root.querySelector('.lk-cats'),grid=root.querySelector('.lk-grid'),keep=cats.scrollLeft;
cats.textContent='';
CATS.forEach((n,c)=>{const k=looks.filter(l=>inCat(l,c)).length;if(!k&&c)return;
const b=btn('',(c?'':'★ ')+n,()=>{cat=c;render();loadPics();});b.append($('small','',k));b.setAttribute('aria-pressed',c===cat);cats.append(b);});
cats.append(btn('',T('滤镜包与添加…','Sets & add…'),openSets));
cats.scrollLeft=keep;
const cur=cats.querySelector('[aria-pressed=true]');
if(cur){const x=cur.offsetLeft-cats.offsetLeft;if(x<cats.scrollLeft||x+cur.offsetWidth>cats.scrollLeft+cats.clientWidth)cats.scrollLeft=x-14;}
grid.textContent='';
const L=shown();
if(cat===0&&!L.length)root.querySelector('.lk-none').textContent=T('还没有收藏。点任意滤镜旁的 ☆，它会出现在相机和这里的收藏里。','No favourites yet. Tap ☆ on any filter and it joins Favourites here and on the camera.');
else root.querySelector('.lk-none').textContent=L.some(l=>l.q)?T('数字表示与原 .cube 的色差：越小越好，约 1 以下几乎看不出。','The number is the colour difference from the original .cube file. Lower is better, and about 1 is hard to see.'):'';
[{id:'',n:T('无滤镜','No filter')}].concat(L).forEach(l=>{
const on=l.id===st.id,t=$('div','lk-t'+(on?' on':''));t.dataset.id=l.id;
const p=btn('lk-pick','',()=>pick(l.id));p.setAttribute('aria-pressed',on);
const c=canvas();paint(c,pics[l.id]);
p.append(c,$('span','lk-n',l.n),...(l.q?[$('span','lk-q',gap(l.q)+' · '+near(l.q))]:[]),$('span','lk-s',(on?T('✓ 使用中','✓ In use'):'')+(l.m?(on?' · ':'')+T('已调整','Adjusted'):'')));
t.append(p);
if(l.id){const s=btn('lk-star',l.f?'★':'☆',()=>star(l));s.setAttribute('aria-label',l.f?T('取消收藏 ','Remove from favourites: ')+l.n:T('收藏 ','Add to favourites: ')+l.n);t.append(s);}
grid.append(t);});
const a=by(st.id),now=root.querySelector('.lk-now');
now.querySelector('b').textContent=a?a.n:T('无滤镜','No filter');
now.querySelector('button').disabled=!a;
}
async function reload(){
const j=await get('/api/look/list');if(!j.ok)throw Error('wait');
if(j.rev!==rev)pics={};
looks=j.looks;rev=j.rev;builtin=j.builtin;
}
// Take over what the camera answered; fetch the list again when it changed there.
async function apply(s){
if(!s)return;
const moved=s.rev!==rev,stars=s.frev!==frev;
st=s;frev=s.frev;
if(moved||stars||(s.id&&!by(s.id)))await reload();
const a=by(s.id);if(a)a.m=s.edited;
if(moved||(cat>0&&!shown().length))cat=firstCat();
render();loadPics();
if(sheet&&sheet.state)sheet.state();
}
async function pick(id){
if(id===st.id&&id){openAdjust();return;}
const s=await act({op:'select',id});if(s)await apply(s).catch(()=>say('wait'));
}
async function star(l){
const s=await act({op:'fav',id:l.id,v:l.f?0:1});if(s)await apply(s).catch(()=>say('wait'));
}
async function poll(){
if(!open||document.hidden||busy||sending||want)return;
busy++;let s=null;
try{s=await get('/api/look/state');polls=0;}catch(e){if(++polls===3)say('wait');}finally{busy--;}
if(!s||!s.ok||busy||sending||want)return;
if(s.rev!==rev||s.frev!==frev||s.id!==st.id||JSON.stringify(s.params)!==JSON.stringify(st.params)){
if(s.id)delete pics[s.id];await apply(s).catch(()=>{});}
}

// ---- sheets
function openSheet(title){
closeSheet();
const back=document.activeElement,o=$('div','lk-sheet'),n=$('div','lk-in'),h=$('div','lk-hd'),b=$('div','lk-body');
n.setAttribute('role','dialog');n.setAttribute('aria-modal','true');n.setAttribute('aria-label',title);n.tabIndex=-1;
h.append($('h2','',title),btn('lk-b w',T('完成','Done'),closeSheet));
n.append(h,b);o.append(n);o.onclick=e=>{if(e.target===o)closeSheet();};
o.onkeydown=e=>{if(e.key==='Escape')closeSheet();
if(e.key==='Tab'){const f=[...n.querySelectorAll('button:not(:disabled),input,select')];const at=f.indexOf(document.activeElement);
if(e.shiftKey?at<=0:at===f.length-1){e.preventDefault();f[e.shiftKey?f.length-1:0].focus();}}};
document.body.append(o);n.focus();
sheet={o,h,b,n,back};return sheet;
}
function closeSheet(){if(!sheet)return;const s=sheet;sheet=null;if(s.stop)s.stop();s.o.remove();if(s.back&&s.back.isConnected)s.back.focus();}
const show=(i,v)=>i===0?v*10+'%':(v>0&&st.params[i]&&st.params[i][1]<0?'+':'')+v;

function openAdjust(){
const a=by(st.id);if(!a)return;
const id=a.id,s=openSheet(a.n),big=$('div','lk-big'),cv=canvas(),tag=$('span','',''),rows=[];
let plain=false;
big.append(cv,tag);s.n.insertBefore(big,s.b);
s.paint=()=>{if(pics[id]||plain)paint(cv,pics[plain?'':id]);tag.textContent=plain?T('无滤镜','No filter'):T('按住对比','Hold to compare');};
big.onpointerdown=()=>{plain=true;s.paint();};
big.onpointerup=big.onpointercancel=big.onpointerleave=()=>{plain=false;s.paint();};
big.oncontextmenu=e=>e.preventDefault();
const reset=btn('lk-b',T('重置','Reset'),async()=>{want=null;const r=await act({op:'reset',id});if(r){delete pics[id];await apply(r).catch(()=>say('wait'));}});
s.h.insertBefore(reset,s.h.lastChild);
st.params.forEach((p,i)=>{
const r=$('div','lk-p'),l=$('label',''),o=$('output'),line=$('div','lk-r'),x=$('input');
x.type='range';x.min=p[1];x.max=p[2];x.step=1;x.id='lk-p'+i;l.htmlFor=x.id;
l.append(PARAMS[i],$('i','',HINT[i]),o);
const set=v=>{v=Math.max(p[1],Math.min(p[2],v));x.value=v;o.textContent=show(i,v);send(id,i,v);};
x.oninput=()=>set(+x.value);
const step=d=>{const b=btn('',d<0?'−':'+',()=>set(+x.value+d));b.setAttribute('aria-label',PARAMS[i]+(d<0?T(' 减',' down'):T(' 加',' up')));return b;};
line.append(step(-1),x,step(1));r.append(l,line);s.b.append(r);
rows.push({x,o});});
if(a.q)s.b.append($('p','lk-txt',T('与原 .cube 的色差：平均 '+gap(a.q)+'（'+near(a.q)+'），差异最大处约 '+(a.q[1]/10).toFixed(1)+'。约 1 以下几乎看不出。此为强度 100%、未调整时的计算值。',
'Compared with the original .cube file: '+gap(a.q)+' on average ('+near(a.q)+'), about '+(a.q[1]/10).toFixed(1)+' in the worst areas. Around 1 is hard to see. Calculated at 100% strength, before your own adjustments.')));
if(!a.q&&(a.x||!builtin))s.b.append($('p','lk-txt',T('此滤镜没有记录色差。','No comparison with a .cube file is stored for this filter.')));
const end=$('div','lk-end');
if(a.x)end.append($('p','lk-txt',T('来自其他滤镜包的收藏。取消 ★ 即可移除。','A favourite from another set. Remove its ★ to take it out.')));
else if(builtin)end.append($('p','lk-txt',T('内置滤镜不能删除。','Built-in filters can’t be deleted.')));
else end.append(btn('lk-b',T('删除此滤镜…','Delete this filter…'),()=>askDelete(a)));
s.b.append(end);
s.state=()=>{if(st.id!==id){closeSheet();return;}
if(!want&&!sending)rows.forEach((r,i)=>{const v=st.params[i][0];r.x.value=v;r.o.textContent=show(i,v);r.x.setAttribute('aria-valuetext',show(i,v));});
reset.disabled=!st.edited;};
s.state();s.paint();
}
// Sliders: only the newest value matters, one request at a time.
async function send(id,p,v){
want=want||{};want[p]=v;
if(sending)return;
sending=true;let last=null,bad=false;
while(want){const w=want;want=null;
for(const k in w){const r=await act({op:'param',id,p:k,v:w[k]});if(!r||!r.ok){bad=true;want=null;last=r||last;break;}last=r;}
if(!want&&!bad){const n=looks.findIndex(l=>l.id===id)+1;try{if(n)await fetchPics(n,1);}catch(e){}if(sheet&&sheet.paint)sheet.paint();}
}
sending=false;
if(last)await apply(last).catch(()=>say('wait'));
else if(sheet&&sheet.state)sheet.state();
}
function ask(title,text,yes,run){
const s=openSheet(title),go=btn('lk-b w',yes,async()=>{s.n.querySelectorAll('button').forEach(b=>b.disabled=true);go.textContent=T('请稍候…','Working…');
try{await run();}catch(e){say(e.message);}
if(sheet===s)closeSheet();}),e=$('div','lk-end');
s.h.lastChild.remove();
e.append(btn('lk-b',T('取消','Cancel'),closeSheet),go);
s.b.append($('p','lk-txt',text),e);
}
function askDelete(a){
ask(T('删除滤镜？','Delete this filter?'),T('“'+a.n+'”将从存储卡上的滤镜包中删除'+(a.f?'，并取消收藏':'')+'。此操作无法撤销。','“'+a.n+'” will be deleted from its set on the card'+(a.f?', and from your favourites':'')+'. This can’t be undone.'),T('删除','Delete'),async()=>{
const cur=(await get('/api/look/sets')).sets.find(x=>x.on&&!x.builtin);
if(!cur){toast(T('存储卡上找不到这个滤镜包','This set isn’t on the card in the camera'));return;}
const all=await cardSet(cur),left=all.filter(l=>l.id!==a.id);
if(left.length===all.length)throw Error('gone');
if(left.length){const r=await save({path:cur.path},left);if(!r||!r.ok)return;}
else{const r=await act({op:'del',path:cur.path});if(!r||!r.ok)return;}
if(a.f)await act({op:'fav',id:a.id,v:0});
if(await loadSet(left.length?cur.path:'__EMBEDDED__',a.id))toast(T('已删除','Deleted'));
});
}
function askDeleteSet(x){
ask(T('删除滤镜包？','Delete this set?'),T('“'+stem(x.n)+'”（'+x.count+' 款滤镜）将从存储卡删除。已收藏的滤镜会保留。此操作无法撤销。','“'+stem(x.n)+'” ('+x.count+' filters) will be deleted from the card. Filters you starred stay in Favourites. This can’t be undone.')+(x.on?T(' 相机会换回内置滤镜包。',' The camera goes back to its built-in set.'):''),T('删除','Delete'),async()=>{
const r=await act({op:'del',path:x.path});if(!r||!r.ok)return;
if(!x.on||await loadSet('__EMBEDDED__',null))toast(T('已删除','Deleted'));
});
}

// ---- add filters from files on this phone or computer
function pickFile(sets){
const i=$('input');i.type='file';i.multiple=true;i.hidden=true;document.body.append(i);
i.onchange=async()=>{const F=[...i.files];i.remove();if(!F.length)return;
const C=F.filter(f=>/\.cube$/i.test(f.name));
if(C.length&&C.length===F.length){if(C.length>MAX)toast(T('一次最多 72 个文件','72 files at most'));else openCubes(C,sets);return;}
if(F.length>1){toast(T('请选择 .cube 文件，或一个 .zplook 文件','Choose .cube files, or one .zplook file'));return;}
let l=null;if(F[0].size<=HEAD+MAX*V2+4)try{l=readSet(await F[0].arrayBuffer());}catch(e){}
if(!l){toast(T('这不是有效的 .cube 或 .zplook 文件','That isn’t a valid .cube or .zplook file'));return;}
openAdd(F[0].name,l,sets);};
i.click();
}
// Where to save: list() gives the filters, or null when something is still missing.
function saveTo(s,name,list,sets){
const x=$('input'),lb=$('label','lk-lb',T('存为新滤镜包','Save as a new set')),box=$('div');
const work=async(b,f)=>{const old=b.textContent,add=list();if(!add)return;
s.n.querySelectorAll('button,input,select').forEach(e=>e.disabled=true);b.textContent=T('正在保存…','Saving…');
let ok=false;try{ok=await f(add);}catch(e){say(e.message);}
if(ok){if(sheet===s)closeSheet();toast(T('已保存到相机','Saved to the camera'));return;}
b.textContent=old;s.n.querySelectorAll('button,input,select').forEach(e=>e.disabled=false);};
s.h.lastChild.textContent=T('取消','Cancel');s.h.lastChild.className='lk-b';
x.type='text';x.id='lk-name';x.maxLength=32;x.value=name.replace(/[^A-Za-z0-9 _-]+/g,' ').trim().slice(0,32).trim();lb.htmlFor=x.id;
const nb=btn('lk-b w',T('保存','Save'),()=>work(nb,async add=>{
const n=x.value.trim();if(!/^[A-Za-z0-9][A-Za-z0-9 _-]*$/.test(n)){say('badname');return false;}
const r=await save({name:n},add);return r&&r.ok&&loadSet(r.path,null);}));
box.append(lb,x,nb);
const mine=sets.filter(y=>!y.builtin);
if(mine.length){box.append($('span','lk-lb',T('或加入现有滤镜包','Or add to a set on the card')));
mine.forEach(y=>{const b=btn('lk-set',''),n=$('span','',stem(y.n)),sm=$('small','',y.count+T(' 款滤镜',' filters'));n.append(sm);b.append(n);
b.onclick=()=>work(sm,async add=>{
const old=await cardSet(y),ids=new Set(add.map(l=>l.id)),all=old.filter(l=>!ids.has(l.id)).concat(add);
if(all.length>MAX){toast(T('一个滤镜包最多 72 款滤镜','A set can hold 72 filters at most'));return false;}
const r=await save({path:y.path},all);return r&&r.ok&&loadSet(y.path,null);});
box.append(b);});
box.append($('p','lk-txt',T('同一滤镜已存在时会被新版本替换。','If the set already has one of these filters, the new version replaces it.')));}
return box;
}
function openAdd(file,add,sets){
const s=openSheet(T('添加滤镜','Add filters')),ul=$('ul','lk-l');
add.forEach(l=>{const li=$('li');li.append($('b','',l.n),$('span','',l.q?gap(l.q)+' · '+near(l.q):''));ul.append(li);});
s.b.append($('p','lk-txt',file+' · '+add.length+(ZH?' 款滤镜':add.length===1?' filter':' filters')),saveTo(s,stem(file),()=>add,sets),$('span','lk-lb',T('文件中的滤镜','Filters in this file')),ul);
}

// ---- .cube files: converted here by /cube.js
const GROUPS=[0,'sony-','fuji-','ricoh-','lumix-','leica-','cineon-',''];
const groupOf=id=>/^fuji-/.test(id)?2:/^ricoh-/.test(id)?3:/^(g9m2|lumix|pana)-/.test(id)?4:/^(hassel|hn-|leica-)/.test(id)?5:/^(arri|slog3|red|cineon|kodak)-/.test(id)?6:/^(zve10m2|zv1m2|sony)-/.test(id)?1:7;
const slug=n=>n.toLowerCase().replace(/[^a-z0-9]+/g,'-').replace(/^-|-$/g,'')||'filter';
const bytes=(t,max)=>{const e=new TextEncoder();let o='';for(const c of t){if(e.encode(o+c).length>max)break;o+=c;}return e.encode(o);};
function named(it,used){ // the camera tells filters apart, and groups them, by this id
const n=it.name.value.trim(),tail=it.gray?'-bw':'';let id=slug(n);
if(!it.gray)id=id.replace(/(^|-)(bw|se)(?=-|$)/g,(m,a,b)=>a+b+'0'); // these two words mean black and white there
if(groupOf(id+'-')!==it.group)id=(GROUPS[it.group]||'my-')+id;
const cut=k=>id.slice(0,31-tail.length-k.length).replace(/-$/,'')+k+tail;
let full=cut('');for(let k=2;used.has(full);k++)full=cut('-'+k);
used.add(full);
const b=it.b.slice(),v=new DataView(b.buffer);b.fill(0,0,104);
b.set(bytes(full,31),0);b.set(bytes(n,63),32);b.set(bytes(n.replace(/\s+/g,''),7),96);
v.setUint32(2600,crc(b.subarray(0,2600)),true);
return {b,id:full,n};
}
function openCubes(files,sets){
const s=openSheet(T('添加滤镜','Add filters')),st=$('p','lk-txt'),kind=$('select'),kl=$('label','lk-lb',T('这些文件用于','These files are made for')),items=[];
let w=null,job=0,left=0;
[['srgb',T('普通照片和视频（多数文件）','Normal photos and video (most files)')],['slog3',T('S-Log3 视频','S-Log3 video')],['vlog',T('V-Log 视频','V-Log video')]].forEach(([v,n])=>{const o=$('option','',n);o.value=v;kind.append(o);});
kind.id='lk-kind';kl.htmlFor=kind.id;
const all=files.map(f=>f.name).join(' ');kind.value=/s-?log/i.test(all)?'slog3':/v-?log/i.test(all)?'vlog':'srgb';
st.setAttribute('aria-live','polite');
const list=$('div');
files.forEach(f=>{
const c=$('div','lk-c'),cv=canvas(),tag=$('span','lk-tag'),big=$('div','lk-pv'),q=$('p','lk-txt',T('等待中…','Waiting…')),nm=$('input'),g=$('select'),it={f,c,q,name:nm,group:7,b:null,pic:null};
const title=f.name.replace(/\.cube$/i,'').replace(/[_\s]+/g,' ').trim();
nm.type='text';nm.maxLength=60;nm.value=title===title.toLowerCase()?title.replace(/(^|[ -])[a-z]/g,x=>x.toUpperCase()):title;nm.setAttribute('aria-label',T('名称','Name'));
it.group=groupOf(slug(title)+'-');
CATS.forEach((n,k)=>{if(!k)return;const o=$('option','',n);o.value=k;g.append(o);});g.value=it.group;g.onchange=()=>it.group=+g.value;g.setAttribute('aria-label',T('分类','Group'));
let orig=false;it.paint=()=>{paint(cv,it.pic&&it.pic[orig?'cube':'cam']);tag.textContent=orig?T('原 .cube','Original .cube'):T('相机效果 · 按住看原版','On the camera · hold for original');tag.hidden=!it.pic;};
big.onpointerdown=()=>{orig=true;it.paint();};big.onpointerup=big.onpointercancel=big.onpointerleave=()=>{orig=false;it.paint();};big.oncontextmenu=e=>e.preventDefault();
big.append(cv,tag);it.paint();
const row=$('div','lk-f');row.append(nm,g);
if(files.length>1){const d=btn('lk-b',T('移除','Remove'),()=>{items.splice(items.indexOf(it),1);c.remove();if(!items.length)closeSheet();else status();});row.append(d);}
c.append(big,q,row);list.append(c);items.push(it);});
const status=()=>{const bad=items.filter(i=>i.err).length,wait=items.filter(i=>!i.b&&!i.err).length;
st.textContent=wait?T('正在转换，还剩 '+wait+' 个…','Converting, '+wait+' left…'):bad?T(bad+' 个文件无法转换，不会保存。',bad+(bad===1?' file':' files')+' can’t be converted and will be left out.'):T('转换完成。数字表示与原 .cube 的色差：越小越好，约 1 以下几乎看不出。','Ready. The number is the colour difference from the .cube file. Lower is better, and about 1 is hard to see.');
box.hidden=!!wait||bad===items.length;};
const box=saveTo(s,files.length===1?items[0].name.value:'My filters',()=>{
const ok=items.filter(i=>i.b);if(ok.some(i=>!i.name.value.trim())){toast(T('请为每个滤镜命名','Give every filter a name'));return null;}
const used=new Set();return ok.map(i=>named(i,used));},sets);
s.b.append(kl,kind,st,list,box);
const one=(text,it)=>new Promise((ok,no)=>{w.onerror=()=>no(Error('wait'));
w.onmessage=e=>{const d=e.data;if(d.f!==undefined)it.q.textContent=T('正在转换 ','Converting ')+Math.round(d.f*100)+'%';else ok(d);};
w.postMessage({text,space:kind.value,pal:pics['']});});
const go=async()=>{const me=++job;if(w)w.terminate();w=new Worker('/cube.js');
items.forEach(i=>{i.b=i.pic=i.err=null;i.q.textContent=T('等待中…','Waiting…');i.paint();});status();
try{if(!scene)scene=new Uint8Array(await get('/api/look/scene',true));if(!pics[''])await fetchPics(0,1);
if(!pics[''])throw Error('wait');
for(const it of items.slice()){
if(me!==job||sheet!==s)return;
if(!items.includes(it))continue;
const d=it.f.size>4e7?{err:'cube'}:await one(await it.f.text(),it);
if(me!==job||sheet!==s)return;
if(d.err){it.err=d.err;it.q.textContent=d.err==='cube1d'?T('这是 1D LUT，相机需要 3D LUT。','This is a 1D LUT. The camera needs a 3D one.'):T('无法读取这个 .cube 文件。','This .cube file can’t be read.');}
else{it.b=d.entry;it.gray=d.gray;it.pic=d.pics;const m=[d.entry[2598],d.entry[2599]];
it.q.textContent=gap(m)+' · '+near(m)+T('（差异最大处约 ',' (about ')+(m[1]/10).toFixed(1)+T('）',' in the worst areas)');it.paint();}
status();}
}catch(e){if(me===job&&sheet===s){closeSheet();say('wait');}}
};
kind.onchange=go;s.stop=()=>{job++;if(w)w.terminate();};go();
}
async function openSets(){
const s=openSheet(T('滤镜包','Filter sets'));s.b.append($('p','lk-none',T('正在查找…','Looking…')));
let j;try{j=await get('/api/look/sets');}catch(e){closeSheet();say('wait');return;}
if(sheet!==s)return;
s.b.textContent='';
s.b.append(btn('lk-b w',T('从文件添加滤镜…','Add filters (.cube)…'),()=>pickFile(j.sets)),$('p','lk-txt',T('收藏在每个滤镜包里都会保留。','Your favourites stay available in every set.')));
j.sets.forEach(x=>{const b=btn('lk-set'+(x.on?' on':''),'',async()=>{
s.b.querySelectorAll('button').forEach(e=>e.disabled=true);
const r=await act({op:'set',path:x.path});
if(sheet===s)closeSheet();
if(r)await apply(r).catch(()=>say('wait'));}),row=$('div','lk-row');
const n=$('span','',stem(x.n));n.append($('small','',x.count+T(' 款滤镜 · ',' filters · ')+(x.builtin?T('内置','built in'):T('SD 卡','on the card'))));
b.append(n);if(x.on)b.append($('b','',T('✓ 使用中','✓ In use')));row.append(b);if(!x.builtin){const d=btn('lk-b',T('删除','Delete'),()=>askDeleteSet(x));d.setAttribute('aria-label',T('删除 ','Delete ')+stem(x.n));row.append(d);}
s.b.append(row);});
}

window.ZvpLooks={
async show(el){
root=el;open=true;
if(!root.firstChild){
document.head.append($('style','',CSS));
const now=$('div','lk-now'),n=$('div');n.append($('small','',T('相机当前滤镜','On the camera now')),$('b','','…'));
now.append(n,btn('lk-b w',T('调整','Adjust'),openAdjust));
root.append($('div','lk-cats'),$('p','lk-none',T('正在读取滤镜…','Reading filters…')),$('div','lk-grid'),now);
setInterval(poll,2500);
}
try{const s=await get('/api/look/state');if(!s.ok)throw 0;await apply(s);}
catch(e){root.querySelector('.lk-none').textContent=ERR.wait+T('。请确认相机已开机并停留在拍摄画面。','. Check that it is awake, then open this tab again.');}
},
hide(){open=false;closeSheet();}
};
})();
