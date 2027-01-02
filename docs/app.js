{
const $=s=>document.querySelector(s),all=s=>[...document.querySelectorAll(s)];
document.body.classList.remove('no-js');
const views=all('main>section');
const codebox=(k,label)=>`<div class="codebox"><div><span>${label}</span><button class="copy" data-k="${k}">Copy</button></div><pre tabindex="0"><code>${CODE[k].replace(/&/g,'&amp;').replace(/</g,'&lt;')}</code></pre></div>`;
const steps=a=>a.map(([t,p,k,l])=>`<li><div><h3>${t}</h3><p>${p}</p></div>${codebox(k,l)}</li>`).join('');
$('#runsteps').innerHTML=steps(RUN);$('#extsteps').innerHTML=steps(EXT);$('#stitchsteps').innerHTML=steps(STITCH);$('#gatesteps').innerHTML=steps(GATES);
$('#ioncode').innerHTML=codebox('ion','Your macro');$('#valcode').innerHTML=codebox('val','Terminal');$('#yamlcode').innerHTML=codebox('yaml','Your macro');$('#selectcode').innerHTML=codebox('select','Your macro');
$('#flashcode').innerHTML=codebox('flashdraw','ROOT, after drawing the shape')+codebox('flashuse','Your macro');
$('#spillcode').innerHTML=codebox('spills','Your macro')+codebox('veto','AIDA.txt, in the Analysis section');
$('#noisecode').innerHTML=codebox('noiseplot','Your macro')+codebox('noisefind','Terminal, between the two runs');
$('#macro').innerHTML=MACRO.map(([t,p,c])=>`<li><b>${t}</b><span>${p}</span><code>${c}</code></li>`).join('');
$('#fix').innerHTML=FIX.map(r=>`<tr>${r.map(c=>`<td>${c}</td>`).join('')}</tr>`).join('');
$('#folders').innerHTML=FOLDERS.map(([a,b])=>`<tr><td><code>${a}</code></td><td>${b}</td></tr>`).join('');
const det=([n,svg,p,d,note])=>`<article class="det">${svg}<div><h2>${n}</h2><p>${p}</p>${note?`<p class="small">${note}</p>`:''}</div><dl>${Object.entries(d).map(([k,v])=>`<dt>${k}</dt><dd><code>${v}</code></dd>`).join('')}</dl></article>`;
Object.entries(GROUPS).forEach(([g,names])=>$('#dets-'+g).innerHTML=names.map(n=>det(DETS.find(d=>d[0]===n))).join(''));
$('#win').innerHTML=WINDOWS.map(([n,a,b])=>{const f=v=>(v+1500)/22500*100;return `<p><span>${n}</span><span class="t"><i style="left:${f(a)}%;width:max(4px,${f(b)-f(a)}%)"></i><i style="left:${f(0)}%;top:0;height:22px;width:1.5px;border-radius:0;background:var(--soft)"></i></span><span>${a/1000} to ${b/1000} µs</span></p>`}).join('').replace(/-(?=[\d.]+( to| µs))/g,'−');
let g='';for(let i=0;i<=7;i++)g+=`<path d="M${10+i*30} 20v210M10 ${20+i*30}h210"/>`;$('#grid').innerHTML=g;
document.addEventListener('click',async e=>{const b=e.target.closest('.copy');if(!b)return;try{await navigator.clipboard.writeText(CODE[b.dataset.k]);b.textContent='Copied'}catch{b.textContent='Select the text to copy'}setTimeout(()=>b.textContent='Copy',1800)});
// Follow one ion
const say=i=>{all('#steps button').forEach((b,j)=>b.setAttribute('aria-pressed',i===j));$('#say').innerHTML=STEPS[i][2];$('#trail').setAttribute('stroke-dasharray',STEPS[i][1]+' 100');$('#ion').style.opacity=i?1:0;all('.lit').forEach(n=>n.classList.toggle('now',i===4||+n.dataset.s===i))};
$('#steps').innerHTML=STEPS.map(s=>`<button type="button">${s[0]}</button>`).join('');
all('#steps button').forEach((b,i)=>b.onclick=()=>say(i));say(4);
// Detector chain
const stage=['Read','Calibrate','Build hits','Plot'];
const chain=n=>{all('#chainpick button').forEach(b=>b.setAttribute('aria-pressed',b.textContent===n));$('#chain').innerHTML='<li><b>Unpack</b><span>UCESB decodes the electronics</span><code>File or live stream</code></li>'+CHAINS[n].map(([c,b,s],i)=>`<li><b>${stage[i]}</b><code>${c}</code>${s?`<span>${s}</span>`:''}${b?`<span>Writes: ${b.split(', ').join(',<br>')}</span>`:''}</li>`).join('')};
$('#chainpick').innerHTML=Object.keys(CHAINS).map(n=>`<button type="button">${n}</button>`).join('');
all('#chainpick button').forEach(b=>b.onclick=()=>chain(b.textContent));chain('DEGAS');
// One view per hash
const show=()=>{const id=(location.hash||'#home').slice(1).replace(/^detectors$/,'despec'),at=document.getElementById(id),v=views.find(x=>x===at||x.contains(at))||views[0];views.forEach(x=>x.classList.toggle('on',x===v));all('nav a').forEach(a=>a.getAttribute('href')==='#'+v.id?(a.setAttribute('aria-current','page'),a.parentNode.scrollLeft=a.offsetLeft-a.parentNode.offsetLeft-60):a.removeAttribute('aria-current'));at&&at!==v?at.scrollIntoView():scrollTo(0,0);if(v.id==='spectra')Spectra.draw()};
addEventListener('hashchange',show);show();
}
