// node colour.js <engine.js> <app.wasm> <dir>: the hue, the knobs on HSL, and two units with the same colour (must agree and end apart)
const {Fm1Air,FM1_B:b}=require(process.argv[2]),fs=require('fs'),dir=process.argv[4];
(async()=>{const a=new Fm1Air();await a.load(fs.readFileSync(process.argv[3]),2,()=>a.now+5,'synwav');const L=new Float32Array(128),R=new Float32Array(128),to=ms=>{while(a.now<ms)a.render(L,R,128)},st=(u,n)=>a.u[u].ex.web_st(n);
const hex=u=>{const v=st(u,17);return '#'+[(v>>11)<<3,(v>>5&63)<<2,(v&31)<<3].map(x=>x.toString(16).padStart(2,'0')).join('')},s=n=>{a.u.forEach((x,k)=>fs.writeFileSync(`${dir}/h_${n}_${k}.raw`,Buffer.from(new Uint8Array(x.ex.memory.buffer,x.ex.web_fb(),115200))));console.log(n,'A',st(0,18)*5,hex(0),'B',st(1,18)*5,hex(1))};
const enc=(u,r,n)=>{const d=Math.sign(n);for(let i=0;i<Math.abs(n);i++){a.u[u].ex.web_enc(r,d);to(a.now+12)}to(a.now+400)};
to(3500);s('start');console.log('linked',st(0,0),st(1,0));
enc(0,1,20);s('A+100');enc(1,1,30);s('B+150');let lo=st(0,16)===0?0:1,bad=0;
for(let i=0;i<72;i++){enc(1-lo,2,1);const d=Math.abs(st(0,18)-st(1,18)),c=Math.min(d,72-d);if(c<15)bad++;}
console.log('72 hues round: too close',bad,'lower id',lo);s('round');
for(const k of [4,5,6]){enc(0,k,-40);s('A K'+(k-2)+' 0');enc(0,k,40);s('A K'+(k-2)+' 100');enc(0,k,-17)}
s('back');a.queue([[0,0,'b',b.PLAY,80],[0,1,'b',b.PLAY,80]]);while(st(0,1)!==2||st(1,1)!==2)to(a.now+5);a.queue([[100,0,'k',5,4000],[300,0,'k',14,4000],[500,1,'k',9,4000],[700,1,'k',20,700]]);to(a.now+1900);s('fight');
const h=st(0,18);enc(0,1,5);console.log('hue held in a fight',h===st(0,18));})();
