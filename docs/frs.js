// The close-up of the fragment separator. Edit PARTS and FRSMODES to change what it says.
// Order along the beam follows the setup files in config/s115/frs (dist_... values).
const FRSMODES=[
 ['Steer','mag','Four dipole magnets bend the beam. How much an ion bends depends on its momentum per charge, called <b>magnetic rigidity, Bρ</b>. Ions with a different Bρ arrive further to the left or right at S2 and S4.'],
 ['Slow down','deg','Blocks of metal take energy from each ion. The loss depends mostly on its charge, so different elements separate in the next magnets. The energy lost at S2 also helps to spot ions that still carry an electron.'],
 ['Position','pos','The TPCs measure where each ion passes and at what angle. Together with the magnet settings, the position gives the <b>Bρ</b> of that ion. Scintillators can also give a position, but less precisely.'],
 ['Time','tof','Thin plastic scintillators give a fast signal. The time between two of them, over a known path, gives the speed <b>β</b>, as a fraction of the speed of light.'],
 ['Energy loss','de','The MUSIC gas chambers measure the energy an ion leaves in the gas. A higher charge leaves more, and a slower ion leaves more, so energy loss and β together give the charge <b>Z</b>.'],
 ['Identify','all','<b>Bρ and β</b> give the mass-to-charge ratio, A/Q. <b>Energy loss and β</b> give the charge, Z. The two together name the isotope. <code>FrsCal2Hit</code> does this for S1 to S2 and again for S2 to S4.']];
const sc=(n,x,t,c,h)=>[n,'tof','sc',x,'Plastic scintillator',t,{Measures:'Arrival time, energy and a rough position',Spectra:h||`h1_sci_e_${n.slice(2)}, h1_sci_x_${n.slice(2)}`,Setup:c}];
const tpc=(n,x,t,h)=>[n,'pos','tpc',x,'Time projection chamber',t,{Measures:'Position across and up',Spectra:`h1_tpc${n.slice(3)}_rate, ${h}`,Setup:`frs->dist_${n}, tpc->x_offset`}];
const mus=(n,x,t,s)=>[n,'de','mus',x,'MUSIC ionisation chamber',t,{Measures:'Energy loss, on 8 anodes',Spectra:`h1_music${n.slice(5)}_dE, h1_Z${n.slice(5)}`,Setup:s}];
const mag=(n,t,b)=>[n,'mag','mag',0,'Dipole magnet',t,{Measures:'Nothing. The field is set by the operators',Spectra:'h1_brho_0, h1_brho_1',Setup:b}];
// name, group, drawing, x on the schematic, kind, text, facts
const PARTS=[
 mag('D1','Bends the beam between the target and S1. Together with the second dipole it sets the Bρ of ions that reach S2.','frs->bfield[0]'),
 mag('D2','Bends the beam between S1 and S2. Its field is used for the A/Q from S1 to S2.','frs->bfield[1]'),
 mag('D3','Bends the beam between S2 and S3. Its field is lower than in the first half, because the ions lost energy at S2.','frs->bfield[2]'),
 mag('D4','Bends the beam between S3 and S4. With the third dipole, it sets the Bρ used for the A/Q from S2 to S4.','frs->bfield[3]'),
 sc('SC31',0,'An extra scintillator at S3. c4Root reads it and plots its energy, but does not use it to identify ions.','frs->dist_SC31','h1_sci_e_31'),
 ['S1 degrader','deg','slab',52,'Metal block','Slows the ions so that the magnets after it remove more of the unwanted ones early.',{Measures:'Nothing. It is a block of metal',Setup:'frs->dist_focS1'}],
 sc('SC11',114,'Starts the clock for the flight from S1 to S2. It sees the highest rate, so it is read by a multi-hit TDC that can record several ions in one event.','frs->dist_SC11, id->use_sc11x','h1_sci_e_11, h1_sci_tof_11_21_mhtdc'),
 tpc('TPC21',202,'The first of four position chambers at S2. A pair of chambers gives the track, and so the position and angle at the focus.','h1_x2, h1_a2'),
 sc('SC21',264,'The most used timing detector. It stops the clock for S1 to S2 and starts it for S2 to S4.','frs->dist_SC21, id->tof_s4_select'),
 ['S2 degrader','deg','wedge',326,'Metal wedge','A wedge, thicker on one side. It separates the elements while keeping each isotope together. c4Root compares Bρ before and after it to find the energy lost, which helps to separate charge states.',{Measures:'Nothing, but the energy lost in it is worked out',Spectra:'h1_dEdegZ41, h2_dEdegZ41_vs_Z41',Setup:'range->dist_wedge_disk'}],
 tpc('TPC22',388,'Sits just after the degrader. Pairs with TPC21 or with TPC24.','h1_x2, h1_a2'),
 sc('SC22',450,'A second scintillator at S2. It can replace SC21 in the time of flight.','frs->dist_SC22, id->tof_s4_select = 3'),
 tpc('TPC23',512,'Pairs with TPC24. Both are after the degrader.','h1_x2, h1_a2'),
 mus('MUSIC21',574,'Gives a first value of Z at S2, using the speed from S1 to S2. Not every experiment installs it.','frs->dist_MUSIC21, id->vel_music21_a'),
 mus('MUSIC22',636,'A second chamber at S2. It checks the first.','frs->dist_MUSIC22, id->vel_music22_a'),
 tpc('TPC24',698,'The last position chamber at S2.','h1_x2, h1_a2'),
 tpc('TPC41',786,'With TPC42, gives the position and angle at S4. These set the Bρ for the second half.','h1_x4, h1_a4'),
 mus('MUSIC41',848,'Gives the main value of Z. It is the vertical axis of the usual identification plot, Z against A/Q.','frs->dist_MUSIC41, id->vel_music41_a'),
 mus('MUSIC42',910,'A second measurement of Z. Ions where the two disagree often changed charge on the way, and can be removed with a gate.','frs->dist_MUSIC42, id->vel_music42_a'),
 tpc('TPC42',972,'With TPC41, gives the position and angle at S4.','h1_x4, h1_a4'),
 sc('SC41',1034,'Stops the clock for the flight from S2 to S4. This time gives the speed used for the final A/Q and Z.','frs->dist_SC41, id->tof_s4_select'),
 ['S4 degrader','deg','slab',1096,'Metal blocks','Slows the ions so that they stop inside AIDA instead of flying through. Its thickness decides which layer they stop in.',{Measures:'Nothing. It is a block of metal',Setup:'Not used in the identification'}],
 sc('SC42',1158,'The last detector before the DESPEC setup. Its energy shows ions that broke up in the S4 degrader, which a gate can remove.','frs->dist_SC42, id->tof_s4_select = 2')];
(()=>{
const $=s=>document.querySelector(s),all=s=>[...document.querySelectorAll(s)],Y=360;
const draw={
 sc:x=>`<rect x="${x-4}" y="${Y-62}" width="8" height="124" rx="2" fill="#9fe0ff"/>`,
 tpc:x=>`<rect x="${x-17}" y="${Y-52}" width="34" height="104" rx="4" fill="#ffffff1c" stroke="#fff" stroke-width="2.5"/><path d="M${x-17} ${Y-30}h34M${x-17} ${Y+30}h34" stroke="#fff" stroke-dasharray="3 3"/>`,
 mus:x=>`<rect x="${x-24}" y="${Y-46}" width="48" height="92" rx="4" fill="#ff9a5c26" stroke="#ffc49f" stroke-width="2.5"/><path d="M${[-18,-12,-6,0,6,12,18].map(d=>`${x+d} ${Y-46}v92`).join('M')}" stroke="#ffc49f" stroke-opacity=".7"/>`,
 slab:x=>`<rect x="${x-9}" y="${Y-52}" width="18" height="104" rx="2" fill="url(#fmetal)"/>`,
 wedge:x=>`<path d="M${x-13} ${Y-52}h12l14 104h-26z" fill="url(#fmetal)"/>`};
const top={D1:[180,96,-52],D2:[400,96,52],D3:[720,96,-52],D4:[930,96,52],SC31:[830,62,0]};
$('#frsparts').innerHTML=PARTS.map(([n,g,d,x,kind],i)=>{
 const t=top[n];let s;
 if(d==='mag')s=`<rect class="back" x="${t[0]-34}" y="${t[1]-25}" width="68" height="50" rx="6" transform="rotate(${t[2]} ${t[0]} ${t[1]})"/><rect x="${t[0]-34}" y="${t[1]-25}" width="68" height="50" rx="6" fill="url(#fmag)" transform="rotate(${t[2]} ${t[0]} ${t[1]})"/><text x="${t[0]}" y="${t[1]+6}" font-weight="600">${n}</text>`;
 else if(t)s=`<rect x="${t[0]-28}" y="${t[1]-30}" width="56" height="90" fill="transparent"/><rect x="${t[0]-4}" y="${t[1]-26}" width="8" height="52" rx="2" fill="#9fe0ff"/><text x="${t[0]}" y="${t[1]+48}">${n}</text>`;
 else{const j=n.split(' ');s=`<rect class="hit" x="${x-30}" y="${Y-76}" width="60" height="186" rx="8"/>${draw[d](x)}<text x="${x}" y="${Y+90}"${d==='mus'?' font-size="12.5"':''}>${j[1]||n}</text>`}
 return `<g class="part" data-i="${i}" data-g="${g}" tabindex="0" role="button" aria-label="${n}, ${kind}">${s}</g>`}).join('');
const parts=all('.part'),btns=$('#frsmodes'),out=$('#frssay'),ball=$('#fion'),ball2=$('#fion2'),path=$('#fpath'),go=$('#frsgo'),stage=$('#frs .stage');
let run=0;
const stop=()=>{cancelAnimationFrame(run);run=0;ball.style.opacity=ball2.style.opacity=0;go.textContent='Send an ion through'};
const press=k=>[...btns.children].forEach((b,j)=>b.setAttribute('aria-pressed',j===k));
const mode=k=>{press(k);const g=FRSMODES[k][1];parts.forEach(p=>{p.classList.toggle('now',g==='all'||p.dataset.g===g);p.classList.remove('sel')});
 out.innerHTML=`<div><h3>${FRSMODES[k][0]}</h3><p>${FRSMODES[k][2]}</p></div><dl>${k===5?'<dt>A/Q</dt><dd>Bρ ÷ (3.107 × β × γ), with Bρ in tesla metres</dd><dt>γ</dt><dd>1 ÷ √(1 − β²)</dd><dt>Z</dt><dd>√(energy loss ÷ loss expected at that β), scaled by the calibration</dd>':'<dt>Parts</dt><dd>'+PARTS.filter(p=>p[1]===FRSMODES[k][1]).map(p=>p[0]).join(', ')+'</dd>'}</dl>`};
const pick=i=>{press(-1);const [n,g,,,kind,t,f]=PARTS[i];parts.forEach((p,j)=>{p.classList.toggle('now',p.dataset.g===g);p.classList.toggle('sel',j===i)});
 out.innerHTML=`<div><h3>${n} <small>${kind}</small></h3><p>${t}</p></div><dl>${Object.entries(f).map(([k,v])=>`<dt>${k}</dt><dd>${k==='Measures'||/^Not/.test(v)?v:`<code>${v}</code>`}</dd>`).join('')}</dl>`};
btns.innerHTML=FRSMODES.map(m=>`<button type="button">${m[0]}</button>`).join('');
[...btns.children].forEach((b,k)=>b.onclick=()=>{stop();mode(k)});
parts.forEach((p,i)=>{p.onclick=()=>{stop();pick(i)};p.onkeydown=e=>{if(e.key==='Enter'||e.key===' '){e.preventDefault();stop();pick(i)}}});
// One ion: it moves along the beam line above, and through each close-up while it is at that focus
const zones=[[262,318,20,146],[490,640,172,728],[1010,1150,756,1188]];
go.onclick=()=>{
 if(run){stop();return mode(5)}
 press(-1);parts.forEach(p=>p.classList.remove('sel','now'));
 if(matchMedia('(prefers-reduced-motion:reduce)').matches)return mode(5);
 go.textContent='Stop';ball.style.opacity=1;
 const L=path.getTotalLength(),T=[];let t0,last='';
 // Slow down inside each focus, so that every part can be seen
 for(let s=0,t=0;s<=L;s+=2){const x=path.getPointAtLength(s).x;T.push([t,s]);t+=zones.some(z=>x>=z[0]&&x<=z[1])?45:7}
 const end=T[T.length-1][0];let k=0;
 out.innerHTML='<div><h3 id="frsat">Target</h3><p>Follow the ion along the beam line, and through each close-up as it arrives there.</p></div><dl></dl>';
 const tick=now=>{t0??=now;const t=now-t0;while(k<T.length-1&&T[k+1][0]<=t)k++;
  if(t>=end+400){stop();return mode(5)}
  const a=T[k],b=T[Math.min(k+1,T.length-1)],p=path.getPointAtLength(a[1]+(b[0]>a[0]?Math.min(1,(t-a[0])/(b[0]-a[0]))*2:0));
  ball.setAttribute('cx',p.x);ball.setAttribute('cy',p.y);
  const z=zones.find(z=>p.x>=z[0]&&p.x<=z[1]),x2=z?z[2]+(p.x-z[0])/(z[1]-z[0])*(z[3]-z[2]):-99;
  ball2.style.opacity=z?1:0;if(z)ball2.setAttribute('cx',x2);
  // On a narrow screen, keep the ion in view
  if(stage.scrollWidth>stage.clientWidth)stage.scrollLeft=(z?x2:p.x)/1200*stage.scrollWidth-stage.clientWidth/2;
  let at='';PARTS.forEach((q,i)=>{const near=top[q[0]]?Math.abs(top[q[0]][0]-p.x)<34:Math.abs(q[3]-x2)<31;parts[i].classList.toggle('now',near);if(near)at=q[0]+': '+q[4].toLowerCase().replace('music','MUSIC')});
  if(at&&at!==last){last=at;$('#frsat').textContent=at}
  run=requestAnimationFrame(tick)};
 run=requestAnimationFrame(tick)};
mode(5);
})();
