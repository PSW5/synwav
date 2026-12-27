// node cpu.js app.wasm idle/demo engine.js
const {Fm1Air}=require(process.argv[4]),fs=require('fs'),idle=process.argv[3]=='idle';
(async()=>{const a=new Fm1Air();await a.load(fs.readFileSync(process.argv[2]),2,()=>a.now+5,'synwav');a.input({type:'power',unit:1,on:false});
if(!idle)a.input({type:'demo',on:true});else a.queue([[4800,0,'b',10,80]]);let ph=-1,L=new Float32Array(441),R=new Float32Array(441),log=[],rec=Array(9).fill(0),e=a.u[0].ex;
for(let i=0;i<32000;i++){L.fill(0);R.fill(0);a.render(L,R,441);const p=e.web_st(1);if(p!=ph){ph=p;log.push((a.now/1000).toFixed(1)+' p'+p+' '+e.web_st(4)+'/'+e.web_st(5)+' w'+e.web_st(6)+':'+e.web_st(7));
 if(p==3)a.snap=a.now+900;}
 if(a.snap&&a.now>a.snap){a.snap=0;if(!a.done){a.done=1;fs.writeFileSync('f_ko_'+(idle?1:0)+'.raw',Buffer.from(new Uint8Array(e.memory.buffer,e.web_fb(),115200)));}}
 if(p==1&&!a.ro&&idle){a.ro=1;}}
console.log(idle?'idle':'demo',log.join(' | '));})();
