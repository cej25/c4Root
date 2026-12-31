// "The cuts on real S100 data" and "Watch out for the beam spills". The numbers are in noise-data.js.
{const $=s=>document.querySelector(s),{col,ticks,fmt}=Spectra,D=NOISE,N=n=>n.toLocaleString('en-GB'),font='14px "Red Hat Text",sans-serif';
const SIDES={dssd2_x:'DSSD 2, X',dssd2_y:'DSSD 2, Y',dssd1_x:'DSSD 1, X',dssd1_y:'DSSD 1, Y'};let side='dssd2_x',step=0,shown=[];
const time=k=>({x:'Beta time minus ion time [s]',y:'Matches per 0.25 s',min:D.pairs.min,max:D.pairs.max,counts:D.pairs[k].counts,color:i=>i<20?'--soft':'--s1',key:[['--soft','Before the ion: random'],['--s1','After the ion']],
 say:(i,a,b)=>`${fmt(+a.toFixed(2))} to ${fmt(+b.toFixed(2))} s: ${N(D.pairs[k].counts[i])} matches`});
const strips=cut=>{const c=D.strips[side],bad=new Set(cut?D.noisy_strips[side]:[]);return{x:SIDES[side]+' strip',y:'Decay hits, without cuts',log:1,min:0,max:c.length,counts:c,color:i=>bad.has(i)?'--s2':'--s1',pick:1,key:cut?[['--s1','Kept'],['--s2','Skipped']]:[['--s1','All hits']],
 say:i=>`Strip ${i}: ${N(c[i])} hits${bad.has(i)?', skipped':''}`}};
const hits=()=>({x:'Decay hits in the event',y:'Events, without cuts',names:D.hits.bins.map(b=>b.replace('-','–').replace('over ','>')),min:0,max:8,counts:D.hits.events,color:i=>i<3?'--s1':'--s2',key:[['--s1','Kept'],['--s2','Skipped']],say:i=>`${D.hits.bins[i].replace('-',' to ')} hits: ${N(D.hits.events[i])} events`});
const total=k=>`<b>${N(D.pairs[k].before)} matches before the ion and ${N(D.pairs[k].after)} after.</b> `;
const STEPS=[
 ['No cuts','no_cuts',()=>strips(0),'Both sides are about the same height, so nearly all matches are random. There are about 2,200 ions here, which gives about 25 random matches for each ion in 5 s.','Some strips count hundreds of times more than others. In DSSD 2, X, whole blocks of strips are noisy.'],
 ['Only an event limit','limit5',hits,'Skipping every event with more than 5 decay hits removes about 90% of the matches. But it also skips half of all events, and hides over a quarter of the time from real decays.','The waves have the rhythm of the <a href="#spills">beam spills</a>. This is why an event limit should not be the only cut.'],
 ['Skip noisy strips','strips',()=>strips(1),'Skipping 152 of the 1,024 strips removes even more, and no events are lost. The price is the decays of 20% of the ions, which stopped on those strips.','The peaks are about 3.3 s apart, again like the spills. The extra matches after the ion are not a decay signal: random positions in the detector give a similar excess.'],
 ['Strips, then an event limit','strips_limit5',()=>strips(1),'Both cuts together leave about 60 times fewer matches than at the start, and most of the peaks are gone. After the strip cut, the limit only skips 3% of the events.','There is no clear decay signal: the two sides differ by about as much as chance and the remaining noise allow. One 89 s file holds too few ions, but cuts like these make it possible to add up many files.']];
function panel(c,p,L,T,w,h){
 const m=Math.max(...p.counts),y0=p.log?.8:0,y1=p.log?m*2:m*1.1,Y=v=>T+h*(1-(p.log?Math.log(Math.max(v,y0)/y0)/Math.log(y1/y0):v/y1)),X=v=>L+w*(v-p.min)/(p.max-p.min),n=p.counts.length,d=w/n;
 c.font=font;c.fillStyle=col('--soft');c.strokeStyle=col('--rule');c.lineWidth=1;c.textAlign='right';c.textBaseline='middle';
 for(const v of p.log?[1,10,100,1e3,1e4,1e5,1e6].filter(v=>v<y1):ticks(0,y1,p.rows||5)){c.beginPath();c.moveTo(L,Y(v));c.lineTo(L+w,Y(v));c.stroke();c.fillText(fmt(v),L-7,Y(v))}
 const gap=p.names?.16*d:0,colors={};p.counts.forEach((v,i)=>{if(!v)return;const k=p.color(i);c.fillStyle=colors[k]??=col(k);const a=L+i*d+gap,b=L+(i+1)*d-gap;c.fillRect(a,Y(v),Math.max(b-a,.6)+(gap?0:.4),T+h-Y(v))});
 c.fillStyle=col('--soft');c.textAlign='center';c.textBaseline='top';
 if(p.names)p.names.forEach((t,i)=>{if(d<44)c.font='12px "Red Hat Text",sans-serif';c.fillText(t,L+(i+.5)*d,T+h+7)});else if(!p.bare)for(const v of ticks(p.min,p.max,w<340?4:6))c.fillText(fmt(v),X(v),T+h+7);
 c.font=font;c.strokeStyle=col('--soft');c.strokeRect(L,T,w,h);if(!p.bare)c.fillText(p.x,L+w/2,T+h+31);
 if(p.min<0){c.strokeStyle=col('--ink');c.lineWidth=2;c.setLineDash([5,4]);c.beginPath();c.moveTo(X(0),T);c.lineTo(X(0),T+h);c.stroke();c.setLineDash([])}
 c.fillStyle=col('--soft');c.save();c.translate(9,T+h/2);c.rotate(-Math.PI/2);c.textBaseline='middle';c.fillText(p.y,0,0);c.restore()}
const start=cv=>{const W=cv.clientWidth,H=cv.clientHeight;if(!W)return;const R=devicePixelRatio||1,c=cv.getContext('2d');cv.width=W*R;cv.height=H*R;c.setTransform(R,0,0,R,0,0);c.clearRect(0,0,W,H);return[c,W,H]};
const key=a=>a.map(([c,t])=>`<span><i class="sq" style="background:var(${c})"></i>${t}</span>`).join('');
const hint='Move over the plot to read values.',LEFT=92;
function draw(i){const cv=$('#nz'+i),s=shown[i]&&start(cv);if(s)panel(s[0],shown[i],LEFT,10,s[1]-LEFT-12,s[2]-60)}
// Two panels with one time axis
const S=D.spills,spill=[{y:'Ions stopped',counts:S.stopped_implants,color:()=>'--s1',bare:1,rows:3},{y:'Decay events',x:'Time in the file [s]',counts:S.decay_events_up_to_5_hits,color:()=>'--s2',rows:3}].map(p=>({min:S.min,max:S.max,...p}));
function drawSpills(){const s=start($('#nz2'));if(!s)return;const h=(s[2]-76)/2;spill.forEach((p,i)=>panel(s[0],p,LEFT,10+i*(h+16),s[1]-LEFT-12,h))}
function show(){
 const[,k,right,a,b]=STEPS[step];shown=[time(k),right()];document.querySelectorAll('#nzchips button').forEach((q,i)=>q.setAttribute('aria-pressed',i===step));$('#nzsay').innerHTML=`<p>${total(k)}${a}</p><p>${b}</p>`;
 $('#nz1').closest('figure').querySelector('h3').textContent=shown[1].pick?'Decay hits on each strip':'Decay hits in each event';
 shown.forEach((p,i)=>{$('#nzr'+i).textContent=hint;$('#nz'+i).setAttribute('aria-label',`Measured spectrum: ${p.y} against ${p.x}.`);
  $('#nzk'+i).innerHTML=key(p.key)+(p.pick?`<label>Side <select id="nzside">${Object.entries(SIDES).map(([v,t])=>`<option value="${v}"${v===side?' selected':''}>${t}</option>`).join('')}</select></label>`:'');draw(i)});
 const e=$('#nzside');if(e)e.onchange=()=>{side=e.value;show();$('#nzside').focus()}}
$('#nzchips').innerHTML=STEPS.map(s=>`<button type="button">${s[0]}</button>`).join('');document.querySelectorAll('#nzchips button').forEach((b,i)=>b.onclick=()=>{step=i;show()});
$('#nzsrc').innerHTML=`<b class="sim real">Real data</b> ${D.source}. The matches are for ions in the <sup>164</sup>Gd, <sup>166</sup>Tb and <sup>167</sup>Tb gates, added together. The strip and event plots show all decay hits before any cut. The event limit is 5.`;
$('#nzk2').innerHTML=key([['--s1','Ions stopped in AIDA, per 0.1 s'],['--s2','AIDA events with 1 to 5 decay hits, per 0.1 s']]);$('#nz2').setAttribute('aria-label','Measured rates over 40 seconds. Ions arrive in spills of about 1.3 seconds, often every 3.3 seconds. The rate of decay events drops during each spill.');$('#nzr2').textContent=hint;
const at=(cv,e)=>{const r=cv.getBoundingClientRect(),u=(e.clientX-r.left-LEFT)/(cv.clientWidth-LEFT-12);return u>=0&&u<1?u:-1};
[0,1].forEach(i=>{const cv=$('#nz'+i),out=$('#nzr'+i);cv.onpointermove=e=>{const p=shown[i],u=at(cv,e);if(u<0){out.textContent=hint;return}const k=Math.floor(u*p.counts.length),w=(p.max-p.min)/p.counts.length;out.textContent=p.say(k,p.min+k*w,p.min+(k+1)*w)};cv.onpointerleave=()=>out.textContent=hint;new ResizeObserver(()=>draw(i)).observe(cv)});
{const cv=$('#nz2'),out=$('#nzr2');cv.onpointermove=e=>{const u=at(cv,e);if(u<0){out.textContent=hint;return}const k=Math.floor(u*S.bins);out.textContent=`${(k/10).toFixed(1)} s: ${N(S.stopped_implants[k])} ions, ${N(S.decay_events_up_to_5_hits[k])} decay events`};cv.onpointerleave=()=>out.textContent=hint;new ResizeObserver(drawSpills).observe(cv)}
const all=()=>{draw(0);draw(1);drawSpills()};matchMedia('(prefers-color-scheme:dark)').addEventListener('change',all);new MutationObserver(all).observe(document.documentElement,{attributes:true,attributeFilter:['data-theme']});document.fonts?.ready.then(all);show()}
