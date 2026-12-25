// node test/portal.cjs — jalankan skrip portal dengan DOM dan ESP32 simulasi.
const fs=require('node:fs'),vm=require('node:vm'),assert=require('node:assert/strict');
const html=fs.readFileSync('data/index.html','utf8');
const elements={};
function element(){
 return {children:[],style:{},classList:{toggle(){}},append(x){this.children.push(x)},
 add(){},focus(){},click(){this.onclick()},insertAdjacentHTML(_,markup){register(markup)}};
}
function register(markup){
 for(const m of markup.matchAll(/id="([^"]+)"/g)) elements[m[1]]=element();
}
register(html);
const state={phase:0,index:0,clock:1,volume:15,track:0,logs:[],left:60,capacity:1310720,version:'1.0.0',
 rows:Array.from({length:6},(_,i)=>['Tahap '+(i+1),60,15])};
let offline=false,post;
const nav=element(),tabs=[element(),element(),element(),element()],chunks=[];
let finished=false,calibration;
const ctx=vm.createContext({document:{getElementById:id=>elements[id],createElement:element,
 querySelector:()=>nav,querySelectorAll:q=>q==='nav button'?tabs:[]},window:{scrollTo(){}},btoa,Option:function(){},AbortController,URLSearchParams,setTimeout(){},clearTimeout(){},
 fetch:async(url,opts)=>{
  if(offline)throw Error();
  if(url.startsWith('/ota/')){
    if(url==='/ota/login')return {ok:opts.body==='test-only',status:401,json:async()=>({token:'mock-session'})};
    assert.equal(opts.headers['X-Admin'],'mock-session');
    if(url==='/ota/calibrate')calibration=opts.body;
    if(url==='/ota/chunk'){
      assert.equal(Number(opts.headers['X-Offset']),chunks.length*4096);
      chunks.push(Buffer.from(opts.body,'base64'));
    }
    if(url==='/ota/finish')finished=true;
    return {ok:true,json:async()=>({})};
  }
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
 elements.d0.value='00:00:60';assert.equal(ctx.timers(),null);
 elements.d0.value='00:00:15';assert.equal(ctx.timers(),null);
 assert.equal(ctx.parseTime('99:59:59'),359999);
 assert.equal(ctx.parseTime('100:00:00'),-1);
 assert.equal(vm.runInContext('fmt(360000)',ctx),'100:00:00');
 elements.d0.value='20:10:00';elements.w0.value='00:00:30';elements.copy.onclick();
 assert.equal(ctx.timers().d5,72600);
 await ctx.send('save','',ctx.timers());assert.equal(post.w5,'30');
 state.phase=2;await ctx.request();assert.equal(elements.edit.disabled,true);
 assert.equal(elements.otaCard.disabled,true);
 assert.equal(elements.start.disabled,true);
 state.phase=4;await ctx.request();assert.equal(elements.start.disabled,false);
 await elements.start.onclick();assert.equal(post.action,'confirm');
 state.phase=5;await ctx.request();assert.equal(elements.start.disabled,true);
 offline=true;await ctx.request();assert.equal(elements.timer.textContent,'--:--:--');
 offline=false;state.phase=0;await ctx.request();assert.equal(elements.edit.disabled,false);
 assert.equal(elements.otaCard.disabled,false);
 state.battery=9;state.batteryMv=3470;state.lowBattery=true;await ctx.request();
 assert.equal(elements.battery.textContent,'Baterai lemah · 9%');
 state.battery=72;state.batteryMv=3920;state.lowBattery=false;await ctx.request();
 assert.equal(elements.battery.textContent,'Baterai 72%');
 elements.otaCard.click();
 const event={preventDefault(){}};
 elements.adminPass.value='bad';
 await elements.loginForm.onsubmit(event);
 assert.match(elements.loginError.textContent,/salah/);
 elements.adminPass.value='test-only';
 await elements.loginForm.onsubmit(event);
 assert.equal(elements.updatePage.hidden,false);
 elements.reference.value='5';await elements.calForm.onsubmit(event);
 assert.equal(calibration,undefined);
 elements.reference.value='3,85';await elements.calForm.onsubmit(event);
 assert.equal(calibration,'3850');
 await elements.resetCal.onclick();assert.equal(calibration,'reset');
 const file=new Blob([Buffer.alloc(8500,42)]);
 file.name='test.bin';elements.binary.files=[file];elements.binary.onchange();
 await elements.update.onclick();
 assert.equal(finished,true);assert.equal(elements.otaBar.value,100);
 assert.deepEqual(Buffer.concat(chunks),Buffer.alloc(8500,42));
 console.log('Portal simulation OK');
})().catch(e=>{console.error(e);process.exitCode=1});
