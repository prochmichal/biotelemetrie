// =====================================================================
//  web_page.h – webová stránka telemetrie (posílá ji ESP32 na 192.168.4.1)
//  Živá data chodí přes Server-Sent Events (/events) 25x za sekundu.
// =====================================================================
#pragma once
static const char WEB_PAGE[] = R"HTML(<!doctype html>
<html lang="cs"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1,viewport-fit=cover">
<title>Biotelemetrie</title>
<style>
:root{--bg:#0a0e1a;--card:#131a2c;--line:#24304d;--tx:#e8edf8;--mut:#8a97b5;--acc:#36d1ff;--red:#ff3b5c;--grn:#3dff9a;--yel:#ffd23d;--vio:#b46bff}
*{box-sizing:border-box;-webkit-tap-highlight-color:transparent}
body{margin:0;background:radial-gradient(circle at 20% -10%,#1b2650 0,var(--bg) 55%);color:var(--tx);font:15px/1.4 system-ui,-apple-system,Segoe UI,Roboto,sans-serif;min-height:100vh}
header{display:flex;align-items:center;gap:10px;padding:14px 16px 6px}
header h1{font-size:19px;margin:0;font-weight:700;letter-spacing:.2px}
.dot{width:9px;height:9px;border-radius:50%;background:#555;box-shadow:0 0 0 3px #5552}
.dot.on{background:var(--grn);box-shadow:0 0 10px var(--grn)}
#sub{color:var(--mut);font-size:12px;margin-left:auto;text-align:right}
.strip{display:flex;gap:12px;justify-content:center;padding:12px 0 14px}
.lp{width:46px;height:46px;border-radius:50%;background:#111;border:2px solid var(--line);cursor:pointer;transition:background .08s,box-shadow .08s}
.pal{display:grid;grid-template-columns:repeat(10,1fr);gap:6px;align-items:center}
.sw{aspect-ratio:1;border-radius:50%;border:2px solid #0000;cursor:pointer}
.sw.act{border-color:#fff;box-shadow:0 0 0 2px #fff4}
.btn.on{border-color:var(--acc);color:var(--acc)}
nav{display:flex;gap:6px;overflow-x:auto;padding:0 12px 10px;scrollbar-width:none}
nav button{flex:0 0 auto;border:1px solid var(--line);background:var(--card);color:var(--mut);padding:8px 14px;border-radius:999px;font-size:14px}
nav button.act{color:#001018;background:var(--acc);border-color:var(--acc);font-weight:700}
main{padding:0 12px 30px;max-width:760px;margin:0 auto}
.card{background:var(--card);border:1px solid var(--line);border-radius:18px;padding:14px;margin-bottom:12px}
.row{display:flex;gap:12px;align-items:center;flex-wrap:wrap}
.big{font-size:54px;font-weight:800;line-height:1;font-variant-numeric:tabular-nums}
.unit{color:var(--mut);font-size:14px}
.lbl{color:var(--mut);font-size:12px;text-transform:uppercase;letter-spacing:.8px}
canvas{width:100%;height:190px;display:block}
.heart{font-size:44px;transition:transform .12s;color:var(--red)}
.heart.b{transform:scale(1.35)}
.warn{color:var(--yel);font-size:14px}
.tiles{display:grid;grid-template-columns:repeat(3,1fr);gap:8px}
.tile{background:#0d1324;border-radius:12px;padding:8px 10px}
.tile b{display:block;font-size:20px;font-variant-numeric:tabular-nums}
.bar{height:16px;background:#0d1324;border-radius:9px;overflow:hidden}
.bar i{display:block;height:100%;width:0;background:linear-gradient(90deg,var(--grn),var(--yel),var(--red));transition:width .08s}
.grid{display:grid;grid-template-columns:repeat(auto-fill,minmax(104px,1fr));gap:8px}
.grid button,.btn{border:1px solid var(--line);background:#0d1324;color:var(--tx);padding:10px 8px;border-radius:12px;font-size:13px}
.grid button.act{border-color:var(--acc);color:var(--acc)}
.btn.p{background:var(--acc);color:#001018;font-weight:700;border-color:var(--acc)}
input[type=range]{width:100%;accent-color:var(--acc)}
input[type=text]{flex:1;min-width:0;background:#0d1324;border:1px solid var(--line);color:var(--tx);border-radius:12px;padding:10px}
.scene{perspective:500px;width:150px;height:150px;margin:10px auto}
.cube{width:90px;height:90px;position:relative;margin:30px auto;transform-style:preserve-3d}
.cube div{position:absolute;width:90px;height:90px;border:2px solid var(--acc);background:#36d1ff18;display:flex;align-items:center;justify-content:center;font-weight:700;color:var(--acc)}
.f1{transform:translateZ(45px)}.f2{transform:rotateY(180deg) translateZ(45px)}.f3{transform:rotateY(90deg) translateZ(45px)}
.f4{transform:rotateY(-90deg) translateZ(45px)}.f5{transform:rotateX(90deg) translateZ(45px)}.f6{transform:rotateX(-90deg) translateZ(45px)}
.hide{display:none}
.seg{display:grid;grid-template-columns:repeat(4,1fr);gap:6px;margin-top:6px}
.seg button{border:1px solid var(--line);background:#0d1324;color:var(--mut);padding:9px 4px;border-radius:10px;font-size:13px}
.seg button.act{background:var(--red);border-color:var(--red);color:#fff;font-weight:700}
.seg button.act.ir{background:var(--vio);border-color:var(--vio)}
.seg button.act.o2{background:var(--acc);border-color:var(--acc);color:#001018}
footer{color:var(--mut);font-size:11px;text-align:center;padding:8px}
</style></head><body>
<header><span class="dot" id="dot"></span><h1>Biotelemetrie</h1><div id="sub">připojuji…</div></header>
<nav id="nav"></nav>
<main>
<section data-t="ppg">
 <div class="card"><div class="row"><span class="heart" id="h1">&#10084;</span><div><div class="big" id="ppgBpm">--</div><div class="unit">tepů/min · PPG</div></div>
 <div style="margin-left:auto;text-align:right" class="warn" id="ppgSt"></div></div></div>
 <div class="card"><div class="lbl">Přísvit prstu</div><div class="seg" id="led"><button data-v="0">Vyp</button><button data-v="1">Červená</button><button data-v="2" class="irb">IR</button><button data-v="3" class="o2b">SpO2</button></div>
 <div class="row hide" id="spoBox" style="margin-top:12px"><div><div class="big" id="spo2" style="color:var(--acc)">--</div><div class="unit">% SpO2 · orientačně</div></div>
 <div style="margin-left:auto;text-align:right"><div class="unit" id="spoR"></div><div class="warn" id="spoPh"></div>
 <a href="#" class="unit" style="display:inline-block;margin-top:6px;color:var(--mut)" onclick="$('calBox').classList.toggle('hide');return false">kalibrovat…</a>
 <div class="unit hide" id="calBox" style="margin-top:4px">oxymetr ukazuje <input id="calV" type="number" min="80" max="100" value="98" style="width:52px"> % <button onclick="cmd('cal='+$('calV').value);$('calBox').classList.add('hide')">OK</button></div></div></div></div>
 <div class="card"><div class="lbl">Pulzní vlna (prst na senzoru) · <span id="ledNow"></span></div><canvas id="cPpg"></canvas></div>
</section>
<section data-t="ekg" class="hide">
 <div class="card"><div class="row"><span class="heart" id="h2">&#10084;</span><div><div class="big" id="ekgBpm">--</div><div class="unit">tepů/min · EKG</div></div>
 <div style="margin-left:auto" class="warn" id="ekgSt"></div></div></div>
 <div class="card"><div class="lbl">EKG (0,5–40 Hz, notch 50 Hz)</div><canvas id="cEkg"></canvas></div>
</section>
<section data-t="emg" class="hide">
 <div class="card"><div class="lbl">Síla stahu</div><div class="row"><div class="big" id="emgP">0</div><div class="unit">% maxima</div></div><div class="bar"><i id="emgBar"></i></div></div>
 <div class="card"><div class="lbl">Obálka EMG</div><canvas id="cEmg"></canvas></div>
</section>
<section data-t="imu" class="hide">
 <div class="card"><div class="scene"><div class="cube" id="cube"><div class="f1">BIO</div><div class="f2"></div><div class="f3">X</div><div class="f4"></div><div class="f5">Y</div><div class="f6"></div></div></div>
 <div class="tiles"><div class="tile"><span class="lbl">náklon X</span><b id="iR">–</b></div><div class="tile"><span class="lbl">náklon Y</span><b id="iP">–</b></div><div class="tile"><span class="lbl">kroky</span><b id="iS">–</b></div></div></div>
 <div class="card"><div class="lbl">Zrychlení X / Y / Z [g]</div><canvas id="cImu"></canvas></div>
</section>
<section data-t="tch" class="hide">
 <div class="card"><div class="row"><div class="big" id="tR">–</div><div class="unit">touchRead(IO4)<br><span id="tS"></span></div></div></div>
 <div class="card"><div class="lbl">Kapacitní senzor (nižší = prst)</div><canvas id="cTch"></canvas></div>
</section>
<section data-t="ctl" class="hide">
 <div class="card"><div class="lbl">LED na desce · ťukni na LED a obarvi ji</div>
 <div class="strip" id="strip"></div>
 <div class="pal" id="pal"></div>
 <div class="grid" style="margin-top:10px"><button onclick="fillAll()">vše touto barvou</button><button onclick="grad()">duha</button><button onclick="allOff()">zhasnout</button>
 <button onclick="shift(-1)">◀ posun</button><button onclick="shift(1)">posun ▶</button><button id="rotB" onclick="rot()">▶ rotovat</button></div>
 <div class="row" style="margin-top:8px"><span class="unit" id="lmode"></span><button class="btn" style="margin-left:auto" onclick="stopRot();cmd('lrel=1')">vrátit desce</button></div></div>
 <div class="card"><div class="lbl">Světelná show</div><div class="grid" id="fx"></div>
 <div class="row" style="margin-top:10px"><span class="lbl">jas</span><input type="range" min="5" max="100" id="bri"></div>
 <div class="row"><span class="lbl">rychlost</span><input type="range" min="0" max="4" id="spd"></div></div>
 <div class="card"><div class="lbl">Zvuk a vibrace</div><div class="grid" id="songs"></div>
 <div class="grid" style="margin-top:8px"><button onclick="cmd('song=-1')">■ stop</button><button onclick="cmd('beep=2000')">pípnout</button><button onclick="cmd('vib=400')">vibrace</button></div></div>
 <div class="card"><div class="lbl">Zpráva na displej</div><div class="row"><input type="text" id="msg" maxlength="40" placeholder="Ahoj z mobilu!"><button class="btn p" id="msgB" onclick="sendMsg()">poslat</button></div></div>
 <div class="card"><div class="lbl">Otevřít na desce</div><div class="grid" id="apps"></div></div>
</section>
</main>
<footer>ESP32 · WiFi AP · Server-Sent Events 25 Hz · <span id="rate"></span></footer>
<script>
const $=s=>document.getElementById(s);
const TABS=[["ppg","Tep"],["ekg","EKG"],["emg","EMG"],["imu","Pohyb"],["tch","Dotyk"],["ctl","Ovládání"]];
let tab="ppg",info={},last={},n=0,t0=Date.now();
const B={p:[],b:[],m:[],ax:[],ay:[],az:[],tr:[]};
function push(a,v,max){for(const x of v)a.push(x);if(a.length>max)a.splice(0,a.length-max)}
TABS.forEach(([k,l])=>{const b=document.createElement('button');b.textContent=l;b.onclick=()=>show(k);b.id='t_'+k;$('nav').appendChild(b)});
// kreslení na LED: px = barvy, které posíláme; sel = vybraná barva
const PAL=[0xff0000,0xff6a00,0xffd000,0x00ff40,0x00e5ff,0x0040ff,0x9000ff,0xff00a0,0xffffff,0];
let px=[0,0,0,0,0],sel=0xff0000,rotT=0;
for(let i=0;i<5;i++){const d=document.createElement('div');d.className='lp';d.onclick=()=>paint(i);$('strip').appendChild(d)}
PAL.forEach(c=>{const d=document.createElement('div');d.className='sw';d.style.background=c?hex(c):'#000';if(!c)d.style.border='2px solid #445';
 d.onclick=()=>{sel=c;[...$('pal').children].forEach(x=>x.classList.toggle('act',x==d))};$('pal').appendChild(d)});
$('pal').children[0].classList.add('act');
function h6(c){return c.toString(16).padStart(6,'0')}
function syncPx(){if(last.lr!=1&&last.l)px=last.l.slice()}
function sendAll(){cmd('pxa='+px.map(h6).join(','))}
function paint(i){syncPx();px[i]=px[i]==sel?0:sel;cmd('px='+i+','+h6(px[i]))}
function fillAll(){px=[sel,sel,sel,sel,sel];sendAll()}
function allOff(){stopRot();px=[0,0,0,0,0];sendAll()}
function grad(){px=px.map((_,i)=>{const h=i/5*6,x=1-Math.abs(h%2-1),k=[[1,x,0],[x,1,0],[0,1,x],[0,x,1],[x,0,1],[1,0,x]][Math.floor(h)];
 return (Math.round(k[0]*255)<<16)|(Math.round(k[1]*255)<<8)|Math.round(k[2]*255)});sendAll()}
function shift(d){syncPx();px=d>0?[px[4],...px.slice(0,4)]:[...px.slice(1),px[0]];sendAll()}
function stopRot(){clearInterval(rotT);rotT=0;$('rotB').classList.remove('act')}
function rot(){if(rotT){stopRot();return}syncPx();rotT=setInterval(()=>shift(1),220);$('rotB').classList.add('act')}
function show(k){tab=k;document.querySelectorAll('section').forEach(s=>s.classList.toggle('hide',s.dataset.t!=k));
 TABS.forEach(([x])=>$('t_'+x).classList.toggle('act',x==k))}
show('ppg');
function cmd(q){fetch('/cmd?'+q).catch(()=>{})}
function sendMsg(){const e=$('msg'),v=e.value.trim()||e.placeholder;cmd('msg='+encodeURIComponent(v));e.value='';
 const b=$('msgB');b.textContent='odesláno ✓';setTimeout(()=>b.textContent='poslat',1500)}
$('msg').onkeydown=e=>{if(e.key=='Enter')sendMsg()}
fetch('/info').then(r=>r.json()).then(j=>{info=j;
 j.effects.forEach((e,i)=>{const b=document.createElement('button');b.textContent=e;b.onclick=()=>{stopRot();cmd('led='+i);mark('fx',i)};$('fx').appendChild(b)});
 j.songs.forEach((e,i)=>{const b=document.createElement('button');b.textContent='♪ '+e;b.onclick=()=>cmd('song='+i);$('songs').appendChild(b)});
 j.apps.forEach((e,i)=>{const b=document.createElement('button');b.textContent=e;b.onclick=()=>cmd('app='+i);$('apps').appendChild(b)});
 mark('fx',j.effect);$('bri').value=j.bright;$('spd').value=j.speed;$('sub').textContent=j.name+' · FW '+j.fw});
function mark(id,i){[...$(id).children].forEach((b,k)=>b.classList.toggle('act',k==i))}
$('bri').onchange=e=>cmd('bri='+e.target.value);$('spd').onchange=e=>cmd('spd='+e.target.value);
[...$('led').children].forEach(b=>b.onclick=()=>cmd('ppg='+b.dataset.v));
function ledSel(v){[...$('led').children].forEach(b=>{const on=b.dataset.v==v;b.classList.toggle('act',on);b.classList.toggle('ir',on&&v==2);b.classList.toggle('o2',on&&v==3)})}
const PH=['ustaluji červenou…','měřím červenou','ustaluji IR…','měřím IR'];
function beat(id){const h=$(id);h.classList.add('b');setTimeout(()=>h.classList.remove('b'),130)}
function hex(c){return '#'+c.toString(16).padStart(6,'0')}
function onData(d){
 n++;push(B.p,d.p,750);push(B.b,d.b,750);push(B.m,d.m,200);push(B.tr,[d.tr],150);
 if(d.a){push(B.ax,[d.a[0]],150);push(B.ay,[d.a[1]],150);push(B.az,[d.a[2]],150)}
 $('ppgBpm').textContent=d.hr>0?Math.round(d.hr):'--';$('ekgBpm').textContent=d.er>0?Math.round(d.er):'--';
 if(last.hc!==undefined&&d.hc!=last.hc)beat('h1');if(last.ec!==undefined&&d.ec!=last.ec)beat('h2');
 $('ppgSt').textContent=!d.f?'Přilož prst na senzor':(d.s?'Ustaluji…':'');
 $('ekgSt').textContent=d.lo?'Připoj elektrody':'';
 ledSel(d.pl);$('ledNow').textContent=d.pl==0?'LED vypnuté':(d.ir?'svítí IR':'svítí červená');
 $('spoBox').classList.toggle('hide',!(d.pl==3||d.o2>0));
 $('spo2').textContent=d.o2>0?Math.round(d.o2):'--';$('spoR').textContent=d.rr>0?'R = '+d.rr.toFixed(2):'';
 $('spoPh').textContent=!d.f?'přilož prst':(d.pm==1?'saturuje – dej A1 i A2 na 8k66 (nejnižší zisk)':(d.pm==2?'slabý signál':(d.pl==3?PH[d.ph]+(d.ph%2?' '+d.pb+'/5':''):'')));
 const pc=Math.max(0,Math.round(d.ep*100));$('emgP').textContent=pc;$('emgBar').style.width=Math.min(100,pc)+'%';
 if(d.im){$('iR').textContent=d.o[0].toFixed(1)+'°';$('iP').textContent=d.o[1].toFixed(1)+'°';$('iS').textContent=d.st;
  $('cube').style.transform=`rotateX(${-d.o[1]}deg) rotateY(${d.o[0]}deg) rotateZ(${-d.o[2]}deg)`}else{$('iR').textContent='bez MPU'}
 $('tR').textContent=d.tr;$('tS').textContent=(d.tt?'DOTYK':'volno')+' · mez '+d.th;
 if(tab=='ctl'){const L=$('strip').children;d.l.forEach((c,i)=>{const h=hex(c);L[i].style.background=c?h:'#111';L[i].style.boxShadow=c?`0 0 18px ${h}`:'none'});
  $('lmode').textContent=d.lr==1?'LED ovládáš ty':(d.lr==2?'efekt z webu':'LED ovládá deska')}
 last=d;
}
function chart(id,series,colors,fixed){
 const c=$(id);if(c.offsetParent===null)return;const r=window.devicePixelRatio||1,w=c.clientWidth,h=c.clientHeight;
 if(c.width!=w*r){c.width=w*r;c.height=h*r}const g=c.getContext('2d');g.setTransform(r,0,0,r,0,0);g.clearRect(0,0,w,h);
 g.strokeStyle='#1d2742';g.lineWidth=1;for(let i=1;i<4;i++){g.beginPath();g.moveTo(0,h*i/4);g.lineTo(w,h*i/4);g.stroke()}
 let lo=1e9,hi=-1e9;series.forEach(s=>s.forEach(v=>{if(v<lo)lo=v;if(v>hi)hi=v}));
 if(fixed){lo=fixed[0];hi=fixed[1]}if(hi-lo<1){hi+=1;lo-=1}const m=(hi-lo)*0.1;lo-=m;hi+=m;
 series.forEach((s,k)=>{if(s.length<2)return;g.strokeStyle=colors[k];g.lineWidth=2;g.lineJoin='round';g.beginPath();
  const N=s.length;for(let i=0;i<N;i++){const x=i/(N-1)*w,y=h-(s[i]-lo)/(hi-lo)*h;i?g.lineTo(x,y):g.moveTo(x,y)}g.stroke()})}
function loop(){
 if(tab=='ppg')chart('cPpg',[B.p],['#ff3b5c']);
 if(tab=='ekg')chart('cEkg',[B.b],['#3dff9a']);
 if(tab=='emg')chart('cEmg',[B.m],['#ffd23d']);
 if(tab=='imu')chart('cImu',[B.ax,B.ay,B.az],['#ff3b5c','#3dff9a','#36d1ff']);
 if(tab=='tch')chart('cTch',[B.tr],['#36d1ff']);
 requestAnimationFrame(loop)}
loop();
setInterval(()=>{$('rate').textContent=(n*1000/(Date.now()-t0)).toFixed(0)+' snímků/s';n=0;t0=Date.now()},2000);
function connect(){const es=new EventSource('/events');
 es.onopen=()=>{$('dot').classList.add('on')};
 es.onmessage=e=>{try{onData(JSON.parse(e.data))}catch(x){}};
 es.onerror=()=>{$('dot').classList.remove('on')}}
connect();
</script></body></html>)HTML";
