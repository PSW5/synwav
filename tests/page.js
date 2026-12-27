// node page.js <dir of the lab page>: runs the page in a stand-in for the browser, 3 units, 2, 3, AirMIDI, back
const fs=require('fs'),vm=require('vm'),D=process.argv[2]+'/';
const all={};let puts={};
class N{constructor(t){this.tag=t;this.children=[];this.dataset={};this.style={setProperty(){},cssText:''};this.at={};this.clientWidth=400;this.offsetParent={};this.cl=new Set();const s=this.cl;this.classList={toggle:(c,o)=>{(o===undefined?!s.has(c):o)?s.add(c):s.delete(c)},add:c=>s.add(c),remove:c=>s.delete(c)};this.textContent='';this._h=''}
set innerHTML(h){this._h=h}get innerHTML(){return this._h}setAttribute(k,v){this.at[k]=String(v)}getAttribute(k){return this.at[k]??null}append(...a){this.children.push(...a)}replaceChildren(...a){this.children=a}contains(){return true}addEventListener(){}closest(){return this}
querySelector(s){return q(s,this)}getContext(){const me=this;return new Proxy({createImageData:()=>({data:new Uint8ClampedArray(230400)}),putImageData:()=>{puts[me.cid||me.className||'dev']=(puts[me.cid||me.className||'dev']||0)+1}},{get:(o,k)=>o[k]||(()=>{}),set:()=>true})}}
function q(s,r){if(r&&r instanceof N&&s[0]=='.')return new N(s);return all[s]||(all[s]=new N(s))}
q('#cnt').children=[2,3].map(n=>{const b=new N('b');b.dataset.n=String(n);return b});q('#loss').value='0';
const raf=[];let T=0;const store={};
const g={console,document:{querySelector:(s)=>q(s),createElement:t=>new N(t),documentElement:new N('h'),head:{append:s=>{vm.runInContext(fs.readFileSync(D+s.src.split('?')[0],'utf8'),c);setTimeout(()=>s.onload(),0)}},hidden:false,elementFromPoint(){}},matchMedia:()=>({matches:false}),localStorage:{getItem:k=>store[k]??null,setItem:(k,v)=>store[k]=v},location:{hash:'#synwav'},history:{replaceState(){}},addEventListener(){},requestAnimationFrame:f=>raf.push(f),performance:{now:()=>T},atob,Blob,URL,setTimeout,getComputedStyle:()=>({getPropertyValue:()=>'#000'}),devicePixelRatio:1,WebAssembly,navigator:{},HTMLElement:N};
g.window=g;const c=vm.createContext(g);
for(const f of['projects.js','engine.js','app.js'])vm.runInContext(fs.readFileSync(D+f,'utf8')+(f=='engine.js'?';globalThis.Fm1Air=Fm1Air':''),c,{filename:f});
const run=async n=>{for(let i=0;i<n;i++){T+=33;for(const f of raf.splice(0))f(T);if(i%20==0)await new Promise(r=>setTimeout(r,1))}};
(async()=>{const st=()=>console.log(q('#devs').children.length,'devs',q('#tabs').children.length,'tabs',q('#pair').children.length,q('#pair').className,JSON.stringify(q('#cnt').children.map(b=>b.at['aria-pressed'])),q('#devs').children.map(d=>d.children[0].children[1].textContent).join(' / '),JSON.stringify(puts),q('#msg').textContent);
await new Promise(r=>setTimeout(r,300));await run(500);st();puts={};q('#cnt').onclick({target:q('#cnt').children[0]});await new Promise(r=>setTimeout(r,300));await run(400);st();puts={};q('#cnt').onclick({target:q('#cnt').children[1]});await new Promise(r=>setTimeout(r,300));await run(400);st();
g.location.hash='#airmidi';vm.runInContext('go()',c);await new Promise(r=>setTimeout(r,300));await run(100);st();g.location.hash='#synwav';vm.runInContext('go()',c);await new Promise(r=>setTimeout(r,300));await run(200);st()})();
