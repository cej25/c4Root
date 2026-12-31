// Example spectra. Entries with real:1 show the measured data in real-data.js. All others are simulated here.
const Spectra=(()=>{
const $=s=>document.querySelector(s);
const rng=seed=>()=>{seed=seed+0x6D2B79F5|0;let t=Math.imul(seed^seed>>>15,1|seed);t=t+Math.imul(t^t>>>7,61|t)^t;return((t^t>>>14)>>>0)/4294967296};
const gaussOf=r=>()=>Math.sqrt(-2*Math.log(1-r()))*Math.cos(2*Math.PI*r());
const poisOf=(r,g)=>m=>{if(m>40)return Math.max(0,Math.round(m+Math.sqrt(m)*g()));let L=Math.exp(-m),k=0,p=1;do{k++;p*=r()}while(p>L);return k-1};
const once=f=>{let v;return()=>v??=f()};
const hist2=(nx,x0,x1,ny,y0,y1)=>({nx,x0,x1,ny,y0,y1,z:new Float32Array(nx*ny),fill(x,y){const i=Math.floor((x-x0)/(x1-x0)*nx),j=Math.floor((y-y0)/(y1-y0)*ny);if(i>=0&&j>=0&&i<nx&&j<ny)this.z[j*nx+i]++}});
// Measured data
const sup=n=>n.replace(/^(\d+)/,'<sup>$1</sup>'),plain=n=>n.replace(/^(\d+)(.*)/,'$2-$1');
const real2=(p,bins=p.bins)=>{const h=hist2(p.nx,p.xmin,p.xmax,p.ny,p.ymin,p.ymax);let n=0;for(let i=0;i<bins.length;i+=3){h.z[bins[i+1]*p.nx+bins[i]]=bins[i+2];n+=bins[i+2]}return{h,n}};
const realPid=once(()=>real2(REAL.pid));
const ion=()=>REAL.ions[st.ion];
const spotPick='<label for="c-spot">Ions <select id="c-spot"><option value="all">All implants</option>'+REAL.ions.map(i=>`<option value="${i.name}">${plain(i.name)}</option>`).join('')+'</select></label><label for="c-dssd">Layer <select id="c-dssd"><option value="0">DSSD 1</option><option value="1">DSSD 2</option></select></label>';
const ionPick='<label for="c-ion">Ion <select id="c-ion">'+REAL.ions.map((i,k)=>`<option value="${k}">${plain(i.name)}</option>`).join('')+'</select></label>';
const erfc=x=>{const z=Math.abs(x),t=1/(1+.5*z),y=t*Math.exp(-z*z-1.26551223+t*(1.00002368+t*(.37409196+t*(.09678418+t*(-.18628806+t*(.27886807+t*(-1.13520398+t*(1.48851587+t*(-.82215223+t*.17087277)))))))));return x>=0?y:2-y};
const st={ion:0,spot:'all',dssd:0,pid:1,log:1,life:300,half:200,bg:1};
const timing=()=>{const r=rng(9),g=gaussOf(r),P=poisOf(r,g),s=.136,t=Math.max(st.life,1)/1000,p=[],d=[];for(let i=0;i<150;i++){const x=-1+(i+.5)*.04,G=Math.exp(-((x/s)**2)/2)/(s*2.507);p.push(P(24000*.04*G+.6));const e=st.life<15?G:Math.exp(Math.min(700,s*s/2/t/t-x/t))*erfc((s/t-x/s)/1.41421)/(2*t);d.push(P(24000*.04*e+.6))}return{p,d}};
const decay=()=>{const r=rng(21),g=gaussOf(r),P=poisOf(r,g),n=60,w=.01,tau=st.half/693.147,y=[],f=[];for(let i=0;i<n;i++){const t=(i+.5)*w,b=st.bg?38:0,m=5200*w/tau*Math.exp(-t/tau)+b;y.push(P(m));f.push(m)}return{y,f}};

const ALL=[
{id:'pid',real:1,tab:'Ion identification',name:'Which ions reached the detectors',
 ctl:'<label><input type="checkbox" id="c-pid"> <span>Show three ion gates</span></label>',
 look:['Each spot is one isotope. A row shares the same element, and moving right adds neutrons.','The boxes are gates. The ions inside each one are used for the isomer plots on this page.'],
 watch:['Spots can sit away from their true place. The true A/Q of '+sup('167Tb')+' is 2.569, but here its spot is near 2.560. Z was also raised by 1 for all ions, so that the saved gates line up.','Check the names with known isomers. The delayed gamma rays on the next tabs match these three ions.'],
 where:'The matching c4Root histogram is <code>h2_Z41_vs_AoQs2s4</code>, made by <code>FrsOnlineSpectra</code>.',
 spec:()=>({kind:2,h:realPid().h,x:'A/Q (S2 to S4)',y:'Z (MUSIC 41)',boxes:st.pid?REAL.ions:[],sum:realPid().n.toLocaleString('en-GB')+' ions.'})},
{id:'spot',real:1,tab:'Implant position',name:'Where ions stop in the silicon',ctl:spotPick,
 look:['Each cell is a small area of an AIDA silicon layer (DSSD), found from the X and Y strips that fired. The wide layout here has three segments side by side.','With all implants shown, several spots sit side by side. Choose an ion to see only the implants that match its gate. Each of the three stops in its own place.'],
 watch:['Most ions in the gates have no matching implant. Between 11% and 13% of them do.','c4Root counts the last layer hit as the one where the ion stopped, so DSSD 2 can also hold ions that passed through both.','Noisy strips have not been removed. A very bright single strip is usually noise. <a href="#noise">How to cut noise</a>.'],
 where:'<code>AidaOnlineSpectra</code> makes the stopped implant hit pattern for all ions. The plots for one ion were made in a separate analysis.',
 spec:()=>{const m=REAL.implants,k=st.spot,{h,n}=real2(m.axes,m[k][st.dssd]),N=n.toLocaleString('en-GB'),i=REAL.ions.find(q=>q.name===k),both=k==='all'?0:real2(m.axes,m[k][0]).n+real2(m.axes,m[k][1]).n;
  return{kind:2,h,x:'X strip',y:'Y strip',sum:i?`${N} ${plain(k)} ions stopped in DSSD ${st.dssd+1}. In both layers: ${both} of the ${i.ions.toLocaleString('en-GB')} ions in the gate.`:`${N} stopped implants in DSSD ${st.dssd+1}. About half of all implants match an FRS ion.`}}},
{id:'isomer',real:1,tab:'Energy against time',name:'Finding isomers after the flash',ctl:ionPick,
 look:['The dense band at zero is the flash made when ions hit the detector. It lasts longest at low energy.','An isomer shows up as extra counts along a horizontal line after the flash. Each pair of dashed lines encloses a known gamma ray of the chosen ion.'],
 watch:['With 89 seconds of data the lines are only a few scattered counts. The next tab adds up the counts after the flash, which makes the peaks easier to see.','No implant was required here. Asking for one as well leaves too few counts.'],
 where:'c4Root fills this plot for all ions in <code>h2_degas_energy_summed_vs_tsci41</code>, using the SC41 time. These plots select one ion at a time and use the White Rabbit time. They were made in a separate analysis.',
 spec:()=>{const i=ion(),{h}=real2(REAL.energy_time[i.name]);return{kind:2,h,x:'Time after the ion [µs]',y:'Energy [keV]',rules:i.lines,from:i.window[0],sum:`${i.ions.toLocaleString('en-GB')} ions in the ${plain(i.name)} gate.`}}},
{id:'late',real:1,tab:'Gamma energy',name:'Gamma rays that arrive after the ion',ctl:ionPick,
 look:['An isomer is a state that lives long enough to decay after the ion has stopped. Its gamma rays arrive late, when the flash of the implant is over.','The labels mark known gamma rays of the chosen ion. The other counts are mostly background.'],
 watch:['Each peak here has few counts, because the file is only 89 seconds long. A peak in the right place, for the right ion, is what makes it convincing.','<sup>166</sup>Tb is the weakest of the three, with about 10 counts above background.'],
 where:'c4Root fills energy against time for all ions in <code>h2_degas_energy_summed_vs_tsci41</code>. These spectra select one ion at a time, and were made in a separate analysis.',
 spec:()=>{const i=ion(),e=i.energy_keV,w=(e.max-e.min)/e.counts.length;return{kind:1,x0:e.min,x1:e.max,x:'Energy [keV]',y:`Counts per ${Math.round(w)} keV`,s:[{n:`${sup(i.name)}, ${i.window[0]} to ${i.window[1]} µs after the ion`,y:e.counts,c:'--s1'}],marks:i.lines.map(l=>[l,String(l)]),sum:`${i.ions.toLocaleString('en-GB')} ions in the ${plain(i.name)} gate.`}}},
{id:'isohalf',real:1,tab:'Isomer half-life',name:'How quickly an isomer decays',ctl:ionPick,
 look:['Each bin counts the gamma rays in the labelled peaks at that time after the ion. The fitted curve falls by half every half-life, down to the background.','The published half-life is a check on the whole chain, from the ion gate to the clocks.'],
 watch:['With so few counts, the uncertainty is large. All three results are within 1.5 standard deviations of the published value.','The background comes from neighbouring energies.'],
 where:'c4Root does not do this fit. It was made in a separate analysis.',
 spec:()=>{const i=ion(),t=i.time_us,w=(t.max-t.min)/t.counts.length;return{kind:1,x0:t.min,x1:t.max,x:'Time after the ion [µs]',y:`Counts per ${w.toFixed(2)} µs`,s:[{n:`${sup(i.name)}, ${i.lines.join(' + ')} keV`,y:t.counts,c:'--s1'},{n:'Background',y:t.background,c:'--soft',line:1},{n:'Fit',y:t.fit,c:'--s2',line:1}],
  result:`<b>${sup(i.name)} half-life: ${i.half_life_us} µs</b> (+${i.plus.toFixed(2)}, −${i.minus.toFixed(2)}), from about ${i.signal} counts. <a href="${i.src}">Published</a>: ${i.published_us} ± ${i.published_error} µs.`,sum:'Move over the plot to read values.'}}},
{id:'decay',tab:'Beta half-life',name:'Time from implant to beta decay',h:'implant_beta_dt',task:'IonCorrelations',
 ctl:'<label for="c-half">Half-life <input type="range" id="c-half" min="50" max="500" step="10"><output id="o-half"></output></label><label><input type="checkbox" id="c-bg"> Add random matches</label>',
 look:['The curve falls by half every half-life.','Random matches add a flat floor. They are betas paired with the wrong ion.'],
 watch:['Fit the curve and the floor together. Ignoring the floor makes the half-life look too long.','<code>SubtractRandomBackground()</code> measures the floor and fills <code>implant_beta_dt_subtracted</code> without it. c4Root does not do the fit for you.'],
 spec:()=>{const d=decay();return{kind:1,x0:0,x1:.6,x:'Time since implant [s]',y:'Decays per 10 ms',s:[{n:'Matched decays',y:d.y,c:'--s1'},{n:'Shape used to simulate it',y:d.f,c:'--s2',line:1}],sum:'Simulated decays in a 600 ms window.'}}},
{id:'timing',tab:'Fast timing',name:'Lifetimes in picoseconds with FATIMA',h:'Time difference, start to stop',task:'FatimaTimingAnalysis',
 ctl:'<label for="c-life">Mean lifetime <input type="range" id="c-life" min="0" max="1000" step="20"><output id="o-life"></output></label><label><input type="checkbox" id="c-log"> Log scale</label>',
 look:['One gamma ray starts the clock and the next one stops it.','A state with a measurable lifetime shifts the peak to the right and adds a tail.'],
 watch:['On a log scale, the tail is a straight line. Its slope gives the lifetime.','For very short lifetimes there is no visible tail, so the small shift is measured instead.'],
 spec:()=>{const d=timing();return{kind:1,x0:-1,x1:5,x:'Time difference [ns]',y:'Counts per 40 ps',log:st.log,s:[{n:'No delay',y:d.p,c:'--s2'},{n:'With this lifetime',y:d.d,c:'--s1'}],sum:'Simulated with 320 ps time resolution (FWHM).'}}}];

let cur=ALL[0],geo=null;const cv=$('#cv'),ctx=cv.getContext('2d');
const col=v=>{const e=document.createElement('i');e.style.color=`var(${v})`;document.body.append(e);const c=getComputedStyle(e).color;e.remove();return c};
const rgb=c=>{const x=document.createElement('canvas').getContext('2d',{willReadFrequently:true});x.fillStyle=c;x.fillRect(0,0,1,1);return[...x.getImageData(0,0,1,1).data]};
const ticks=(a,b,n)=>{const r=(b-a)/n,p=10**Math.floor(Math.log10(r)),s=[1,2,5,10].find(k=>k*p>=r)*p,o=[];for(let v=Math.ceil(a/s-1e-9)*s;v<=b+s*1e-6;v+=s)o.push(+v.toPrecision(10));return o};
const fmt=v=>Math.abs(v)>=10000?v.toLocaleString('en-GB'):String(v).replace('-','−');
function draw(){
 const W=cv.clientWidth,H=cv.clientHeight;if(!W)return;const D=devicePixelRatio||1;cv.width=W*D;cv.height=H*D;ctx.setTransform(D,0,0,D,0,0);ctx.clearRect(0,0,W,H);
 const p=cur.spec(),ink=col('--soft'),rule=col('--rule'),L=64,R=14,T=18,B=52,w=W-L-R,h=H-T-B;ctx.font='14px "Red Hat Text",sans-serif';ctx.lineWidth=1;
 let x0,x1,y0,y1,Y;
 if(p.kind===2){({x0,x1,y0,y1}=p.h);Y=v=>T+h*(1-(v-y0)/(y1-y0));
  const z=p.h.z,max=Math.max(...z)||1,bg=rgb(col('--bg')),dark=bg[0]<90,a=dark?[36,48,110]:[205,214,255],m=[69,98,235],c=dark?[232,237,255]:[12,20,82],im=new ImageData(p.h.nx,p.h.ny);
  for(let j=0;j<p.h.ny;j++)for(let i=0;i<p.h.nx;i++){const v=z[j*p.h.nx+i],k=4*((p.h.ny-1-j)*p.h.nx+i);if(!v)continue;const t=Math.log1p(v)/Math.log1p(max),q=t<.5?[a,m,t*2]:[m,c,t*2-1];for(let n=0;n<3;n++)im.data[k+n]=q[0][n]+(q[1][n]-q[0][n])*q[2];im.data[k+3]=255}
  const o=document.createElement('canvas');o.width=p.h.nx;o.height=p.h.ny;o.getContext('2d').putImageData(im,0,0);ctx.imageSmoothingEnabled=false;ctx.drawImage(o,L,T,w,h);
 }else{({x0,x1}=p);const mx=Math.max(...p.s.flatMap(s=>s.y));y0=p.log?.8:0;y1=p.log?mx*2.2:mx*1.12;Y=v=>T+h*(1-(p.log?Math.log(Math.max(v,y0)/y0)/Math.log(y1/y0):v/y1))}
 const X=v=>L+w*(v-x0)/(x1-x0);
 const yt=p.kind===1&&p.log?[1,10,100,1e3,1e4,1e5].filter(v=>v<y1):ticks(y0,y1,6);
 ctx.fillStyle=ink;ctx.strokeStyle=rule;ctx.textAlign='right';ctx.textBaseline='middle';
 for(const v of yt){if(p.kind===1){ctx.beginPath();ctx.moveTo(L,Y(v));ctx.lineTo(L+w,Y(v));ctx.stroke()}ctx.fillText(fmt(v),L-8,Y(v))}
 ctx.textAlign='center';ctx.textBaseline='top';for(const v of ticks(x0,x1,W<500?4:7)){ctx.fillText(fmt(v),Math.min(X(v),W-21),T+h+8)}
 ctx.strokeStyle=ink;ctx.strokeRect(L,T,w,h);ctx.fillText(p.x,L+w/2,H-20);ctx.save();ctx.translate(13,T+h/2);ctx.rotate(-Math.PI/2);ctx.textBaseline='middle';ctx.fillText(p.y,0,0);ctx.restore();
 if(p.kind===1){ctx.save();ctx.beginPath();ctx.rect(L,T,w,h);ctx.clip();
  for(const s of p.s){const n=s.y.length,dx=w/n;ctx.strokeStyle=col(s.c);ctx.lineWidth=s.line?2.5:1.6;ctx.beginPath();if(s.line)s.y.forEach((v,i)=>ctx.lineTo(L+(i+.5)*dx,Y(v)));else{s.y.forEach((v,i)=>{ctx.lineTo(L+i*dx,Y(v));ctx.lineTo(L+(i+1)*dx,Y(v))})}ctx.stroke()}ctx.restore();
  ctx.fillStyle=col('--ink');ctx.textBaseline='bottom';const s=p.s.at(-1).y;for(const[E,t]of p.marks||[]){const i=Math.floor((E-x0)/(x1-x0)*s.length),m=Math.max(...p.s.flatMap(q=>q.y.slice(Math.max(0,i-2),i+3)));ctx.fillText(t,Math.min(X(E),L+w-16),Math.max(T+15,Y(m)-3))}
 }
 // Dashed lines just above and below each gamma ray, so that they do not cover its counts
 for(const E of p.rules||[]){ctx.strokeStyle=col('--s2');ctx.lineWidth=1.5;ctx.setLineDash([5,5]);for(const d of[-5,5]){ctx.beginPath();ctx.moveTo(X(p.from),Y(E)+d);ctx.lineTo(L+w,Y(E)+d);ctx.stroke()}ctx.setLineDash([]);
  const t=E+' keV',below=p.rules.some(q=>q>E&&Y(E)-Y(q)<40),ty=below?Y(E)+21:Y(E)-9;ctx.font='600 14px "Red Hat Text",sans-serif';ctx.textAlign='right';ctx.textBaseline='alphabetic';const tw=ctx.measureText(t).width;ctx.fillStyle=col('--bg');ctx.fillRect(L+w-tw-10,ty-12,tw+6,15);ctx.fillStyle=col('--ink');ctx.fillText(t,L+w-7,ty)}
 for(const i of p.boxes||[]){const[a,b,c,d]=i.gate,below=c<Math.max(...p.boxes.map(q=>q.gate[2]));ctx.strokeStyle=col('--s2');ctx.lineWidth=2.5;ctx.strokeRect(X(a),Y(d),X(b)-X(a),Y(c)-Y(d));
  // The label is a raised mass number and a symbol. Boxes side by side push their labels apart
  const[,m,e]=i.name.match(/^(\d+)(.*)/),big='600 16px "Red Hat Text",sans-serif',small='600 11px "Red Hat Text",sans-serif';ctx.textAlign='left';ctx.textBaseline='alphabetic';ctx.font=small;const mw=ctx.measureText(m).width+1;ctx.font=big;const tw=mw+ctx.measureText(e).width;
  const beside=k=>p.boxes.some(q=>q!==i&&q.gate[2]===c&&q.gate[k]===i.gate[1-k]),tx=beside(0)?X(b)-tw-3:beside(1)?X(a)+3:(X(a)+X(b)-tw)/2,ty=below?Y(c)+20:Y(d)-7;
  ctx.fillStyle=col('--bg');ctx.fillRect(tx-2,ty-15,tw+4,19);ctx.fillStyle=col('--ink');ctx.fillText(e,tx+mw,ty);ctx.font=small;ctx.fillText(m,tx,ty-5)}
 geo={L,T,w,h,x0,x1,y0,y1,p};$('#read').textContent=p.sum;$('#result').innerHTML=p.result||'';
 $('#key').innerHTML=p.kind===1?p.s.map(s=>`<span><i style="background:var(${s.c})"></i>${s.n}</span>`).join(''):'<span class="small">'+(rgb(col('--bg'))[0]<90?'Brighter':'Darker')+' means more counts, on a log scale.</span>';
}
cv.onpointermove=e=>{if(!geo)return;const b=cv.getBoundingClientRect(),{L,T,w,h,x0,x1,y0,y1,p}=geo,u=(e.clientX-b.left-L)/w,v=1-(e.clientY-b.top-T)/h;if(u<0||u>=1||v<0||v>=1){$('#read').textContent=p.sum;return}
 const x=x0+u*(x1-x0),d=(x1-x0)>50?0:(x1-x0)>1?2:3,xs=fmt(+x.toFixed(d));
 if(p.kind===2){const c=p.h.z[Math.floor(v*p.h.ny)*p.h.nx+Math.floor(u*p.h.nx)];$('#read').textContent=`${p.x}: ${xs}. ${p.y}: ${fmt(+(y0+v*(y1-y0)).toFixed(y1-y0<50?1:0))}. Counts: ${c}`}
 else $('#read').textContent=`${p.x}: ${xs}. `+p.s.map(s=>`${s.n.replace(/<[^>]+>/g,'')}: ${(v=>p.result&&s.line?v.toFixed(1):Math.round(v).toLocaleString('en-GB'))(s.y[Math.floor(u*s.y.length)])}`).join('. ')};
cv.onpointerleave=()=>geo&&($('#read').textContent=geo.p.sum);
function pick(s){cur=s;document.querySelectorAll('#pick button').forEach((b,i)=>b.setAttribute('aria-pressed',ALL[i]===s));$('#sname').innerHTML=s.name;cv.setAttribute('aria-label',((s.real?'Measured':'Simulated')+' spectrum: '+s.name+'. '+s.look.join(' ')).replace(/<[^>]+>/g,''));$('#sbadge').innerHTML=s.real?`<b class="sim real">Real data</b> <span class="small">${REAL.source}</span>`:'<b class="sim">Simulated</b> <span class="small">These counts do not come from any experiment.</span>';$('#ctl').innerHTML=s.ctl;$('#ctl').style.display=s.ctl?'':'none';
 $('#notes').innerHTML=`<h3>How to read it</h3><ul>${s.look.map(t=>`<li>${t}</li>`).join('')}</ul><h3>What to look out for</h3><ul>${s.watch.map(t=>`<li>${t}</li>`).join('')}</ul><h3>Where to find it</h3><p>${s.where||`Histogram <code>${s.h}</code><br>Made by <code>${s.task}</code>`}</p>`;for(const[k,f]of[['spot',String],['dssd',Number]]){const e=$('#c-'+k);if(e){e.value=st[k];e.onchange=()=>{st[k]=f(e.value);draw()}}}const io=$('#c-ion');if(io){io.value=st.ion;io.onchange=()=>{st.ion=+io.value;draw()}}
 for(const k of['pid','log','bg']){const e=$('#c-'+k);if(e){e.checked=!!st[k];e.onchange=()=>{st[k]=+e.checked;draw()}}}
 for(const[k,u]of[['half','ms'],['life','ps']]){const e=$('#c-'+k);if(e){const o=$('#o-'+k),f=()=>o.textContent=st[k]+' '+u;e.value=st[k];f();e.oninput=()=>{st[k]=+e.value;f();draw()}}}
 draw()}
$('#pick').innerHTML=ALL.map(s=>`<button type="button">${s.tab}</button>`).join('');document.querySelectorAll('#pick button').forEach((b,i)=>b.onclick=()=>pick(ALL[i]));pick(cur);
const ro=new ResizeObserver(()=>draw());ro.observe(cv);matchMedia('(prefers-color-scheme:dark)').addEventListener('change',draw);const mo=new MutationObserver(draw);mo.observe(document.documentElement,{attributes:true,attributeFilter:['data-theme']});document.fonts?.ready.then(draw);
return{draw,col,rgb,ticks,fmt};
})();
