// node three.js <engine.js> <app.wasm> [loss] [secs] [frames dir]: three units play each other; do they all see one match?
// Then: one is switched off in a fight, the other two go on; it comes back, and is in the next match.
const {Fm1Air,FM1_B:b}=require(process.argv[2]),fs=require('fs'),loss=+(process.argv[4]||0),secs=+(process.argv[5]||180),dir=process.argv[6];
(async()=>{const a=new Fm1Air();await a.load(fs.readFileSync(process.argv[3]),3,()=>a.now+5,'synwav');const st=(u,n)=>a.u[u].ex.web_st(n),L=new Float32Array(128),R=new Float32Array(128),N=[0,1,2];
let pk=0,bad=0,sq=0,cnt=0;const step=()=>{L.fill(0);R.fill(0);a.render(L,R,128);for(let i=0;i<128;i++){if(!isFinite(L[i]+R[i]))bad++;pk=Math.max(pk,Math.abs(L[i]),Math.abs(R[i]));sq+=L[i]*L[i];cnt++}},to=ms=>{while(a.now<ms)step()};
const snap=n=>dir&&a.u.forEach((x,k)=>fs.writeFileSync(`${dir}/t_${n}_${k}.raw`,Buffer.from(new Uint8Array(x.ex.memory.buffer,x.ex.web_fb(),115200))));
const col=u=>[17,21,22].map(n=>st(u,n)),seat=N.map(()=>0);
const wins=()=>N.map(u=>{const w=[];w[st(u,16)]=st(u,6);w[(st(u,16)+1)%3]=st(u,7);w[(st(u,16)+2)%3]=st(u,23);return w.join('')});
a.u.forEach((x,u)=>{for(let k=0;k<u;k++)a.queue([[700+k*300,u,'b',b.OCTUP,60]])});a.input({type:'loss',value:loss});
to(6000);console.log('party',N.map(u=>st(u,19)),'linked',N.map(u=>st(u,0)),'seats',N.map(u=>st(u,16)));snap('pick');
N.forEach(u=>{const s=st(u,16);for(const v of N)if(st(v,16)===(s+1)%3&&col(u)[1]!==col(v)[0])console.log('COLOUR differs',u,v)});
a.input({type:'demo',on:true});let ph=[-1,-1,-1],mis=0,ck=0,run=0,mr=0,outs=0,snaps=0,over=0;const end=a.now+secs*1000;let t0=Date.now();
while(a.now<end){step();if(cnt/128%35)continue;
 N.forEach(u=>{if(st(u,1)!==ph[u]){ph[u]=st(u,1);if(!u){console.log((a.now/1000).toFixed(1),'phase',ph[0],'forms',N.map(v=>st(v,4)).join('/'),'wins',wins().join(' '));if(ph[0]===4)over++;}}});
 if(N.every(u=>st(u,1)===2)){ck++;let d=0;N.forEach(u=>{const s=st(u,16),v=N.find(v=>st(v,16)===(s+1)%3),w=N.find(v=>st(v,16)===(s+2)%3);if(st(u,5)!==st(v,4))d=1;let n=0;for(let m=st(u,20);m;m&=m-1)n++;if(n!==st(w,4))d=1});if(d){mis++;run++;mr=Math.max(mr,run)}else run=0;
  const z=N.filter(u=>!st(u,4)).length;if(z===1){outs++;if(outs===25)snap('out')}if(ck===90)snap('fight')}}
console.log('matches',over,'samples with one out',outs,'views differ',mis+'/'+ck,'longest',(mr*.1016).toFixed(1)+'s','peak',pk.toFixed(2),'rms',Math.sqrt(sq/cnt).toFixed(3),'NaN',bad,'cpu',((Date.now()-t0)/secs/10).toFixed(0)+'%');
if(+process.argv[7]){while(!(st(0,1)===2&&st(0,4)>4))step();const g=N.find(u=>st(u,16)===0);a.input({type:'power',unit:g,on:false});const o=N.filter(u=>u!==g);console.log('off: seat 0, at',(a.now/1000).toFixed(1));to(a.now+3500);console.log('others',o.map(u=>['phase',st(u,1),'n',st(u,19),'left',st(u,5)&&1,'right',st(u,20)&&1].join(' ')));
 const t=a.now;while(a.now<t+240000&&!o.every(u=>st(u,1)===4))step();console.log('match ended for the two:',o.map(u=>st(u,1)),((a.now-t)/1000).toFixed(0)+'s');a.input({type:'power',unit:g,on:true});to(a.now+15000);console.log('back: party',N.map(u=>st(u,19)),'phase',N.map(u=>st(u,1)));}
})();
