// node test/portal.cjs — jalankan skrip portal dengan DOM dan ESP32 simulasi.
const fs=require('node:fs'),vm=require('node:vm'),assert=require('node:assert/strict');
const html=fs.readFileSync('data/index.html','utf8');
const elements={};
function element(){
 return {children:[],style:{},classList:{toggle(){}},append(x){this.children.push(x)},
 add(){},insertAdjacentHTML(_,markup){register(markup)}};
}
function register(markup){
 for(const m of markup.matchAll(/id="([^"]+)"/g)) elements[m[1]]=element();
}
register(html);
const state={phase:0,index:0,clock:1,volume:15,track:0,logs:[],left:60,
 rows:Array.from({length:6},(_,i)=>['Tahap '+(i+1),60,15])};
let offline=false,post;
const ctx=vm.createContext({document:{getElementById:id=>elements[id],createElement:element,
 querySelectorAll:()=>[]},Option:function(){},AbortController,URLSearchParams,setTimeout(){},clearTimeout(){},
 fetch:async(url,opts)=>{
  if(offline)throw Error();
  if(opts.body)post=Object.fromEntries(opts.body);
  return {ok:true,json:async()=>state};
 }});
vm.runInContext(html.split('<script>')[1].split('</script>')[0].replace(/poll\(\);\s*$/,''),ctx);
(async()=>{
 await ctx.request();
 assert.equal(elements.start.disabled,false);
 elements.start.onclick();assert.equal(elements.startPanel.hidden,false);
 elements.cancelStart.onclick();assert.equal(post,undefined);
 elements.start.onclick();state.index=2;await ctx.request();
 elements.acceptStart.onclick();assert.equal(post,undefined);
 elements.start.onclick();await ctx.request();await elements.acceptStart.onclick();
 assert.equal(post.action,'start');assert.equal(post.index,'2');
 assert.equal(elements.startPanel.hidden,true);
 state.index=0;
 assert.equal(elements.choices.children.length,6);
 assert.equal(ctx.timers().d0,60);
 elements.d0.value='00:60';assert.equal(ctx.timers(),null);
 elements.d0.value='00:15';assert.equal(ctx.timers(),null);
 elements.d0.value='10:00';elements.w0.value='30';elements.copy.onclick();
 assert.equal(ctx.timers().d5,600);
 await ctx.send('save','',ctx.timers());assert.equal(post.w5,'30');
 state.phase=2;await ctx.request();assert.equal(elements.edit.disabled,true);
 assert.equal(elements.start.disabled,true);
 state.phase=4;await ctx.request();assert.equal(elements.start.disabled,false);
 await elements.start.onclick();assert.equal(post.action,'confirm');
 state.phase=5;await ctx.request();assert.equal(elements.start.disabled,true);
 offline=true;await ctx.request();assert.equal(elements.timer.textContent,'--:--');
 offline=false;state.phase=0;await ctx.request();assert.equal(elements.edit.disabled,false);
 console.log('Portal simulation OK');
})().catch(e=>{console.error(e);process.exitCode=1});
