// "The same steps with real S100 data" on the FRS page. The numbers are in multihit-data.js.
{const $=s=>document.querySelector(s),{col,rgb,ticks,fmt}=Spectra,D=MULTIHIT,N=n=>n.toLocaleString('en-GB');
const map=(set,k)=>{const a=set.axes,z=new Float32Array(a.nx*a.ny),b=set[k];for(let i=0;i<b.length;i+=3)z[b[i+1]*a.nx+b[i]]=b[i+2];return{...a,z}};
const pid=(k,t)=>({t,h:map(D.pid,k),x:'A/Q (S2 to S4)',y:'Z (MUSIC 41)'}),zoom=(k,t)=>({t,h:map(D.zoom,k),x:'A/Q (S2 to S4)',y:'Z (MUSIC 41)',boxes:D.gates});
const line=(n,h,c)=>({n,c,...h});
const left=k=>`<b>${N(D.ions[k])} ${k==='selected'?'':'possible '}ions, and ${N(D.several[k])} events with more than one.</b> `;
const STEPS=[
 ['1. Every combination',()=>[{t:'Signals per event',x:'Signals in one event',y:'Events',s:[line('SC21 left',D.hits.sc21_left,'--s1'),line('SC41 left',D.hits.sc41_left,'--s2')]},pid('all','Ions with no conditions')],
  left('all')+'More particles cross SC21 than reach SC41, so most events have several signals in SC21 and only one in SC41. c4Root tries them all.','The real ions sit in the bright spot near A/Q 2.55. The long band to the right and the faint one to the upper left are wrong combinations: a flight time that is too long gives an A/Q that is too high, and one that is too short gives an A/Q that is too low. The band to the lower left is mostly real, as step 3 shows.'],
 ['2. Left and right agree',()=>[{t:'Left minus right time in '+(sc?'SC41':'SC21'),x:'Left minus right [ns]',y:'Combinations per 2 ns',log:1,s:[line('Every combination',sc?D.dt41:D.dt21,'--s1')],cut:[-12,12],button:1},pid('lr','Ions with the left-right limit')],
  left('lr')+'The two ends of a scintillator see the same ion within a few ns. That is the tall peak near zero. Everything else pairs signals of different particles, so only the orange range is kept: <code>TFrsConfiguration::Set_scilr_mhtdc_limit(12)</code>.','SC41 has extra peaks near −350 and +320 ns. The first comes from the right side, which often has a second signal 345.5 ns after the first, probably a reflection in the cable. The limit removes both.'],
 ['3. Flight time fits',()=>[{t:'Flight time from SC21 to SC41',x:'Flight time [ns]',y:'Ions per ns',log:1,s:[line('Every combination',D.tof.all,'--soft'),line('Left and right agree',D.tof.lr,'--s1')],cut:[155,163]},pid('selected','Ions with both limits')],
  left('selected')+'The ions of interest take about 159 ns, so only 155 to 163 ns is kept: <code>TFrsConfiguration::Set_tof_limit_4121(155, 163)</code>. The bands disappear.','Choose this limit with care. The smaller peak near 149 ns is real too: these are lighter, faster fragments, near A/Q 2.2 and Z 40, and the TAC sees them as well. To study them, use a wider range.'],
 ['4. Compare with the TAC',()=>[zoom('tac','TAC'),zoom('selected','Multihit TDC with both limits')],
  '<b>The same isotopes appear in both.</b> The boxes are the ion gates used on the <a href="#spectra">Spectra page</a>. The conditions did not remove any ion from these three gates, and no wrong combination fell inside them.','The TAC spots are a little sharper here. The multihit TDC adds S1 to S2 when SC11 is in the beam, and separates ions that arrive close together. In this short file that happened in 109 events.']];
let step=0,sc=0,shown=[];
function draw(i){
 const p=shown[i],cv=$('#mh'+i),W=cv.clientWidth,H=cv.clientHeight;if(!W||!p)return;const R=devicePixelRatio||1,c=cv.getContext('2d');cv.width=W*R;cv.height=H*R;c.setTransform(R,0,0,R,0,0);c.clearRect(0,0,W,H);
 const ink=col('--soft'),L=74,T=12,w=W-L-14,h=H-T-50;let x0,x1,y0,y1,Y;c.font='14px "Red Hat Text",sans-serif';
 if(p.h){[x0,x1,y0,y1]=[p.h.xmin,p.h.xmax,p.h.ymin,p.h.ymax];Y=v=>T+h*(1-(v-y0)/(y1-y0))}
 else{x0=p.s[0].min;x1=p.s[0].max;const m=Math.max(...p.s.flatMap(s=>s.counts));y0=p.log?.8:0;y1=p.log?m*2.2:m*1.1;Y=v=>T+h*(1-(p.log?Math.log(Math.max(v,y0)/y0)/Math.log(y1/y0):v/y1))}
 const X=v=>L+w*(v-x0)/(x1-x0);
 if(p.h){const{nx,ny,z}=p.h,max=Math.max(...z),dark=rgb(col('--bg'))[0]<90,a=dark?[70,86,170]:[160,174,250],m=[69,98,235],b=dark?[232,237,255]:[12,20,82],im=new ImageData(nx,ny);
  for(let j=0;j<ny;j++)for(let k=0;k<nx;k++){const v=z[j*nx+k],o=4*((ny-1-j)*nx+k);if(!v)continue;const t=Math.log1p(v)/Math.log1p(max),q=t<.5?[a,m,t*2]:[m,b,t*2-1];for(let n=0;n<3;n++)im.data[o+n]=q[0][n]+(q[1][n]-q[0][n])*q[2];im.data[o+3]=255}
  const o=document.createElement('canvas');o.width=nx;o.height=ny;o.getContext('2d').putImageData(im,0,0);c.imageSmoothingEnabled=false;c.drawImage(o,L,T,w,h)}
 if(p.cut){c.fillStyle=col('--s2');c.globalAlpha=.28;c.fillRect(X(p.cut[0]),T,X(p.cut[1])-X(p.cut[0]),h);c.globalAlpha=1}
 c.fillStyle=ink;c.strokeStyle=col('--rule');c.lineWidth=1;c.textAlign='right';c.textBaseline='middle';
 for(const v of p.log?[1,10,100,1e3,1e4,1e5].filter(v=>v<y1):ticks(y0,y1,5)){if(!p.h){c.beginPath();c.moveTo(L,Y(v));c.lineTo(L+w,Y(v));c.stroke()}c.fillText(fmt(v),L-7,Y(v))}
 c.textAlign='center';c.textBaseline='top';for(const v of ticks(x0,x1,W<420?4:6))c.fillText(fmt(v),Math.min(X(v),W-17),T+h+7);
 c.strokeStyle=ink;c.strokeRect(L,T,w,h);c.fillText(p.x,L+w/2,H-19);c.save();c.translate(9,T+h/2);c.rotate(-Math.PI/2);c.textBaseline='middle';c.fillText(p.y,0,0);c.restore();
 for(const s of p.s||[]){const d=w/s.counts.length;c.strokeStyle=col(s.c);c.lineWidth=1.8;c.beginPath();s.counts.forEach((v,k)=>{c.lineTo(L+k*d,Y(v));c.lineTo(L+(k+1)*d,Y(v))});c.stroke()}
 for(const{name,gate:[a,b,e,f]}of p.boxes||[]){c.strokeStyle=col('--s2');c.lineWidth=2.5;c.strokeRect(X(a),Y(f),X(b)-X(a),Y(e)-Y(f));const t=name.replace(/^(\d+)(.*)/,'$2-$1'),low=e<64.5,tw=(c.font='600 14px "Red Hat Text",sans-serif',c.measureText(t).width),tx=name==='167Tb'?X(a)+4:name==='166Tb'?X(b)-tw-4:(X(a)+X(b)-tw)/2,ty=low?Y(e)+18:Y(f)-7;c.textAlign='left';c.textBaseline='alphabetic';c.fillStyle=col('--bg');c.fillRect(tx-2,ty-13,tw+4,17);c.fillStyle=col('--ink');c.fillText(t,tx,ty);c.font='14px "Red Hat Text",sans-serif'}
 cv.geo={L,T,w,h,x0,x1,y0,y1}}
const hint='Move over the plot to read values.';
function show(){
 const[,make,a,b]=STEPS[step];shown=make();document.querySelectorAll('#mhchips button').forEach((q,i)=>q.setAttribute('aria-pressed',i===step));$('#mhsay').innerHTML=`<p>${a}</p><p>${b}</p>`;
 shown.forEach((p,i)=>{$('#mht'+i).textContent=p.t;$('#mhr'+i).textContent=hint;$('#mh'+i).setAttribute('aria-label','Measured spectrum: '+p.t+'. '+p.y+' against '+p.x+'.');
  $('#mhk'+i).innerHTML=p.h?'<span class="small">Log colour scale.</span>':p.s.map(s=>`<span><i style="background:var(${s.c})"></i>${s.n}</span>`).join('')+(p.cut?'<span><i style="background:var(--s2);opacity:.5;height:12px"></i>Kept</span>':'')+(p.button?`<button type="button" id="mhsc">Show ${sc?'SC21':'SC41'}</button>`:'');draw(i)});
 const t=$('#mhsc');if(t)t.onclick=()=>{sc=1-sc;show();$('#mhsc').focus()}}
$('#mhchips').innerHTML=STEPS.map(s=>`<button type="button">${s[0]}</button>`).join('');document.querySelectorAll('#mhchips button').forEach((b,i)=>b.onclick=()=>{step=i;show()});
[0,1].forEach(i=>{const cv=$('#mh'+i),out=$('#mhr'+i);cv.onpointermove=e=>{const g=cv.geo,p=shown[i];if(!g)return;const r=cv.getBoundingClientRect(),u=(e.clientX-r.left-g.L)/g.w,v=1-(e.clientY-r.top-g.T)/g.h;if(u<0||u>=1||v<0||v>=1){out.textContent=hint;return}
  const x=g.x0+u*(g.x1-g.x0);out.textContent=p.h?`A/Q ${x.toFixed(3)}, Z ${(g.y0+v*(g.y1-g.y0)).toFixed(1)}: ${p.h.z[Math.floor(v*p.h.ny)*p.h.nx+Math.floor(u*p.h.nx)]} ions`:`${p.x.replace(' [ns]','')} ${fmt(Math.round(x))}${p.x.includes('[ns]')?' ns':''}: `+p.s.map(s=>`${s.n} ${N(s.counts[Math.floor(u*s.counts.length)])}`).join(', ')};
 cv.onpointerleave=()=>out.textContent=hint;new ResizeObserver(()=>draw(i)).observe(cv)});
const all=()=>{draw(0);draw(1)};matchMedia('(prefers-color-scheme:dark)').addEventListener('change',all);document.fonts?.ready.then(all);show()}
