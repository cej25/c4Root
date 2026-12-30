// The example with two ions on the "FRS" page. combine() follows ProcessSci_MHTDC and ProcessIDs_MHTDC in FrsCal2Hit.cxx,
// for a setup that takes the S2 position from the TPCs. All times are in ns.
const Tracking=(()=>{
const LENGTH={s1s2:57.08,s2s4:124.59}; // flight path divided by the speed of light, from an s115 setup file
const DEFAULT={lr:40,lr4121:200,tof2111:[0,400],tof4121:[0,400]};
const LIMITS={lr:40,lr4121:40,tof2111:[65,85],tof4121:[160,190]}; // what SelectIons() uses in the example
// ions: [time at SC11, at SC21, at SC41]. The left and right signals of one ion get the same time here.
function combine(ions,lim){
 const hits=(k,lr)=>ions.flatMap((a,i)=>ions.map((b,j)=>({t:(a[k]+b[k])/2,own:i===j?i:-1,ok:Math.abs(a[k]-b[k])<lr})));
 const pairs=(from,to,[lo,hi],path)=>to.flatMap((b,j)=>from.flatMap((a,i)=>{const tof=b.t-a.t;return a.ok&&b.ok&&tof>lo&&tof<hi&&path/tof<1?[{a:a.t,b:b.t,i,j,real:a.own>=0&&a.own===b.own}]:[]}));
 const s1s2=pairs(hits(0,lim.lr),hits(1,lim.lr),lim.tof2111,LENGTH.s1s2),s2s4=pairs(hits(1,lim.lr4121),hits(2,lim.lr4121),lim.tof4121,LENGTH.s2s4);
 // One ion from S1 to S4: both parts use the same SC21 hit
 const both=s1s2.flatMap(p=>s2s4.filter(q=>q.i===p.j).map(q=>({p,q,real:p.real&&q.real})));
 return{s1s2,s2s4,both}}
return{LENGTH,DEFAULT,LIMITS,combine}})();
if(typeof document!=='undefined'){(()=>{
const $=s=>document.querySelector(s),B=[[.78,.72],[.77,.71]],Y=[56,142,300],X=t=>96+t/600*690;
const MODES=[['TAC','tac'],['Multihit TDC','all'],['Multihit TDC with SelectIons()','sel']];
let mode='tac',gap=150;
const count=(n,w)=>`${n} ${w}${n===1?'':'s'}`;
function draw(){
 const ions=B.map(([b1,b2],k)=>{const t=20+k*gap,u=t+Tracking.LENGTH.s1s2/b1;return[t,u,u+Tracking.LENGTH.s2s4/b2]});
 const r=mode==='tac'?null:Tracking.combine(ions,mode==='all'?Tracking.DEFAULT:Tracking.LIMITS);
 const line=(a,ya,b,yb,c,w,o,d='')=>`<path d="M${X(a)} ${ya}L${X(b)} ${yb}" stroke="${c}" stroke-width="${w}" stroke-opacity="${o}" ${d}/>`;
 let s='';
 for(let t=0;t<=600;t+=100)s+=`<path d="M${X(t)} 40V316" stroke="currentColor" stroke-opacity=".13"/><text x="${X(t)}" y="338" text-anchor="middle">${t}</text>`;
 ['SC11','SC21','SC41'].forEach((n,i)=>s+=`<path d="M96 ${Y[i]}H786" stroke="currentColor" stroke-opacity=".5" stroke-width="1.5"/><text x="84" y="${Y[i]+5}" text-anchor="end" font-weight="600">${n}</text>`);
 s+='<text x="441" y="364" text-anchor="middle">Time (ns)</text>';
 if(!r){ions.forEach((q,k)=>{const d=k?'stroke-dasharray="4 7"':'',c=k?'currentColor':'var(--s1)',o=k?.55:1;s+=line(q[0],Y[0],q[1],Y[1],c,k?2:4,o,d)+line(q[1],Y[1],q[2],Y[2],c,k?2:4,o,d)})}
 else{const seen=new Set(),add=(l,y0,y1,real)=>l.filter(p=>p.real===real).forEach(p=>{const k=[y0,p.a.toFixed(1),p.b.toFixed(1),real].join();if(seen.has(k))return;seen.add(k);s+=real?line(p.a,y0,p.b,y1,'var(--s1)',4,1):line(p.a,y0,p.b,y1,'var(--s2)',2,.9,'stroke-dasharray="7 5"')});
  for(const real of[false,true]){add(r.s1s2,Y[0],Y[1],real);add(r.s2s4,Y[1],Y[2],real)}}
 ions.forEach((q,k)=>q.forEach((t,i)=>{const off=!r&&k;s+=`<circle cx="${X(t)}" cy="${Y[i]}" r="6.5" fill="${off?'var(--bg)':'currentColor'}" stroke="currentColor" stroke-width="2"/>`}));
 ions.forEach((q,k)=>s+=`<text x="${X(q[0])}" y="${gap<60&&k?20:36}" text-anchor="${gap<60?'start':'middle'}" font-weight="600">Ion ${k+1}</text>`);
 $('#twosvg').innerHTML=s;
 const wrong=r&&[r.s1s2,r.s2s4].map(l=>l.filter(p=>!p.real).length);
 const sum=r&&`From SC11 to SC21, ${count(r.s1s2.length,'combination')} kept. From SC21 to SC41, ${count(r.s2s4.length,'combination')} kept. `;
 $('#twokey').innerHTML=r?'<span><i style="background:var(--s1)"></i>Same ion</span><span><i style="background:var(--s2)"></i>Signals of different ions</span>':'<span><i style="background:var(--s1)"></i>Measured</span><span><i style="background:var(--soft)"></i>Lost</span>';
 $('#twosay').innerHTML=mode==='tac'?'<b>One ion is measured.</b> Each TAC gives one time per event. This drawing assumes that they all caught ion 1, so ion 2 leaves no time of its own. If a TAC starts on one ion and stops on the other, its time is wrong, and nothing in the event shows it.'
  :mode==='all'?`<b>Both ions are there, along with wrong combinations.</b> ${sum}Only 2 of each are real, and some lines lie on top of each other. The wrong ones mix the two ions${gap<200?', and even the left signal of one ion with the right signal of the other':''}. They give a wrong speed, so they end up spread over the identification plot.`
  :wrong[0]+wrong[1]?`<b>These ions are too close to separate fully.</b> ${sum}Only 2 of each are real. Mixed signals now fit the limits too. Tighter limits help, but only down to the spread of the real ions.`
  :`<b>Each ion is followed from S1 to S4.</b> ${sum}The two parts that use the same SC21 hit belong together, which gives ${count(r.both.length,'ion')} with a speed in both halves of the FRS.`;
 $('#gapout').textContent=gap+' ns';$('#twochips').querySelectorAll('button').forEach((b,i)=>b.setAttribute('aria-pressed',MODES[i][1]===mode))}
$('#twochips').innerHTML=MODES.map(m=>`<button type="button">${m[0]}</button>`).join('');
$('#twochips').querySelectorAll('button').forEach((b,i)=>b.onclick=()=>{mode=MODES[i][1];draw()});
$('#gap').oninput=e=>{gap=+e.target.value;draw()};draw()})()}
if(typeof module!=='undefined')module.exports=Tracking;
