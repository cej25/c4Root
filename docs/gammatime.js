// "Cutting out the flash, on real S100 data". The gammas are REAL.energy_time in real-data.js. The outline is an example drawn for this page.
{const $=s=>document.querySelector(s),{col,ticks,fmt}=Spectra,N=n=>n.toLocaleString('en-GB'),font='14px "Red Hat Text",sans-serif',L=64,R=12,T=10,B=50;
// Corners of the example cut: time [µs], energy [keV]
const CUT=[[-.1,-20],[.48,-20],[.44,60],[.36,110],[.26,200],[.16,400],[.1,1100],[-.1,1100]],LIMIT=.5,END=2;
const inside=(x,y)=>{let r=false;for(let i=0,j=CUT.length-1;i<CUT.length;j=i++){const[a,b]=CUT[i],[c,d]=CUT[j];if(b>y!==d>y&&x<(c-a)*(y-b)/(d-b)+a)r=!r}return r};
const KEEP=[()=>true,(t,e)=>!inside(t,e),t=>t>LIMIT];
const SAY=[g=>`<b>${N(g.all)} gammas, and ${Math.round(100*(1-g.kept[1]/g.all))}% of them fall inside the flash cut.</b> Ions that hit the detector make a burst of gamma rays and other radiation. The energy spectrum shows almost nothing else.`,
 g=>`<b>${N(g.kept[1])} gammas are left.</b> The outline follows the edge of the flash closely, and the flash lasts longest at low energy. Late gammas stay, also the early ones with a high energy.`,
 g=>`<b>${N(g.kept[2])} gammas are left.</b> One time limit for all energies removes the flash too. But it also loses ${N(g.kept[1]-g.kept[2])} gammas that the outline keeps. That matters most for isomers that decay quickly.`];
const plain=n=>n.replace(/^(\d+)(.*)/,'$2-$1');let who=Math.max(0,REAL.ions.findIndex(i=>i.name==='164Gd')),step=0;
const data=REAL.ions.map(i=>{const p=REAL.energy_time[i.name],w=(p.xmax-p.xmin)/p.nx,h=(p.ymax-p.ymin)/p.ny,g={i,w,h,top:p.ymax,all:0,kept:[0,0,0],c:[],e:KEEP.map(()=>new Array(p.ny/2).fill(0))};
 for(let k=0;k<p.bins.length;k+=3){const t=p.xmin+(p.bins[k]+.5)*w,e=p.ymin+(p.bins[k+1]+.5)*h,n=p.bins[k+2];g.all+=n;g.c.push([t,e,n]);KEEP.forEach((f,s)=>{if(f(t,e)){g.kept[s]+=n;g.e[s][p.bins[k+1]>>1]+=n}})}return g});
const start=cv=>{const W=cv.clientWidth,H=cv.clientHeight;if(!W)return;const D=devicePixelRatio||1,c=cv.getContext('2d');cv.width=W*D;cv.height=H*D;c.setTransform(D,0,0,D,0,0);c.clearRect(0,0,W,H);c.font=font;return[c,W-L-R,H-T-B]};
function frame(c,w,h,X,Y,xt,yt,x,y){c.fillStyle=c.strokeStyle=col('--soft');c.lineWidth=1;c.textAlign='right';c.textBaseline='middle';for(const v of yt)c.fillText(fmt(v),L-7,Y(v));c.textAlign='center';c.textBaseline='top';for(const v of xt)c.fillText(fmt(v),Math.min(X(v),L+w-8),T+h+7);
 c.strokeRect(L,T,w,h);c.fillText(x,L+w/2,T+h+29);c.save();c.translate(11,T+h/2);c.rotate(-Math.PI/2);c.textBaseline='middle';c.fillText(y,0,0);c.restore()}
function map(){const s=start($('#gt0'));if(!s)return;const[c,w,h]=s,g=data[who],X=t=>L+w*(t+.2)/(END+.2),Y=e=>T+h*(1-e/g.top),on=col('--s1'),off=col('--soft'),m=Math.log1p(Math.max(...g.c.map(q=>q[2])));
 c.save();c.beginPath();c.rect(L,T,w,h);c.clip();
 for(const[t,e,n]of g.c){if(t>END)continue;const k=KEEP[step](t,e);c.globalAlpha=(k?.55:.22)+(k?.45:.4)*Math.log1p(n)/m;c.fillStyle=k?on:off;const a=X(t-g.w/2),b=X(t+g.w/2),y=Y(e+g.h/2);c.fillRect(a,y,Math.max(b-a,2.2),Math.max(Y(e-g.h/2)-y,2.2))}
 c.globalAlpha=1;c.strokeStyle=col('--s2');c.lineWidth=2.5;if(step===1){c.beginPath();CUT.forEach(([t,e],i)=>c[i?'lineTo':'moveTo'](X(t),Y(e)));c.closePath();c.stroke()}if(step===2){c.setLineDash([7,5]);c.beginPath();c.moveTo(X(LIMIT),T);c.lineTo(X(LIMIT),T+h);c.stroke();c.setLineDash([])}c.restore();
 frame(c,w,h,X,Y,ticks(-.2,END,w<340?4:6),ticks(0,g.top,6),'Time after the ion [µs]','Energy [keV]')}
function spec(){const s=start($('#gt1'));if(!s)return;const[c,w,h]=s,g=data[who],all=g.e[0],kept=g.e[step],top=Math.max(...all)*3,lo=.7,X=e=>L+w*e/g.top,Y=v=>T+h*(1-Math.log(Math.max(v,lo)/lo)/Math.log(top/lo)),d=w/all.length;
 c.strokeStyle=col('--rule');c.lineWidth=1;const yt=[1,10,100,1000].filter(v=>v<top);for(const v of yt){c.beginPath();c.moveTo(L,Y(v));c.lineTo(L+w,Y(v));c.stroke()}
 const bars=(a,k,o)=>{c.fillStyle=col(k);c.globalAlpha=o;a.forEach((v,i)=>{if(v)c.fillRect(L+i*d,Y(v),d+.3,T+h-Y(v))});c.globalAlpha=1};if(step)bars(all,'--soft',.28);bars(kept,'--s1',1);
 c.fillStyle=c.strokeStyle=col('--s2');c.textAlign='center';c.textBaseline='top';let last=-99,row=0;for(const e of g.i.lines){const x=X(e);row=x-last<36?1-row:0;last=x;c.fillText(e,x,T+5+row*16);c.beginPath();c.moveTo(x,T+22+row*16);c.lineTo(x,T+36+row*16);c.stroke()}
 frame(c,w,h,X,Y,ticks(0,g.top,w<340?4:6),yt,'Energy [keV]',`Gammas per ${2*g.h} keV`)}
const key=a=>a.map(([c,t,o])=>`<span><i class="sq" style="background:var(${c});opacity:${o||1}"></i>${t}</span>`).join('');
function show(){const g=data[who];document.querySelectorAll('#gtchips button').forEach((b,i)=>b.setAttribute('aria-pressed',i===step));$('#gtsay').innerHTML=`<p>${SAY[step](g)}</p>`;
 $('#gtk0').innerHTML=key(step?[['--s1','Kept'],['--soft','Removed',.5],['--s2',step===1?'Flash cut':'Limit at 0.5 µs']]:[['--s1','All gammas']]);$('#gtk1').innerHTML=key([['--s1',step?'Kept':'All gammas'],...(step?[['--soft','Before the cut',.4]]:[]),['--s2','Known gamma rays of this ion']]);
 $('#gt0').setAttribute('aria-label',`Measured gamma energy against time for ${plain(g.i.name)}, ${N(g.kept[step])} of ${N(g.all)} gammas kept.`);$('#gt1').setAttribute('aria-label',`Measured energy spectrum of the ${N(g.kept[step])} gammas kept.`);map();spec()}
$('#gtchips').innerHTML=['No cut','Flash cut','Only a time limit'].map(t=>`<button type="button">${t}</button>`).join('')+`<label>Ion <select id="gtion">${REAL.ions.map((i,k)=>`<option value="${k}"${k===who?' selected':''}>${plain(i.name)}</option>`).join('')}</select></label>`;
document.querySelectorAll('#gtchips button').forEach((b,i)=>b.onclick=()=>{step=i;show()});$('#gtion').onchange=e=>{who=+e.target.value;show()};
$('#gtsrc').innerHTML=`<b class="sim real">Real data</b> ${REAL.source}, DEGAS gammas of the ions in each gate. The time is the White Rabbit time, zero at the flash. In the SC41 plots that you draw your own cut on, the same flash sits at about −270 ns, so this outline cannot be copied. The plot stops at 2 µs, but the numbers count every gamma in the data, for the Tb ions up to 6 µs. The cut is an example drawn for this page, not one used in the experiment.`;
const all=()=>{map();spec()};['#gt0','#gt1'].forEach(q=>new ResizeObserver(all).observe($(q)));matchMedia('(prefers-color-scheme:dark)').addEventListener('change',all);new MutationObserver(all).observe(document.documentElement,{attributes:true,attributeFilter:['data-theme']});document.fonts?.ready.then(all);show()}
