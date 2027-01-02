'use strict';
(()=>{
 const $=s=>document.querySelector(s), all=s=>[...document.querySelectorAll(s)];
 const root=document.documentElement, body=document.body, stage=$('#hero-pet');
 const deck=$('#playground'), dialog=$('#panel-dialog'), samples=$('#sample'), size=$('#size'), distance=$('#distance');
 const cake=$('#cake-dialog'),modalOpen=()=>dialog.open||cake.open;
 const reduced=matchMedia('(prefers-reduced-motion: reduce)').matches;
 const coarse=matchMedia('(hover: none)').matches;
 const flags={paused:reduced,inside:false,hidden:false,heroVisible:true,pilotVisible:false,drag:false};
 const names=['皮卡丘','杰尼龟','妙蛙种子','小火龙','梦幻','鲤鱼王','波加曼','伊布','基拉祈','电飞鼠','藤藤蛇','木木枭'];
 const descriptions=[
  '按住左键，红脸颊上会闪出细小的黄色闪电。滚动时它会团成一颗小球。',
  '按住时它会伸出前爪。轻轻滚动滚轮，它就边转边缩进龟壳。',
  '按住左键，两条藤鞭会从背上的种子两侧伸出。拖一拖，看它怎么转身。',
  '长按时用小爪子抓住圆点，滚动时尾巴会和身体一起蜷成球。',
  '它会飘着跟随鼠标。单击踢一下，双击连踢两下，滚动时蜷起来翻转。',
  '它侧躺着拍打尾巴，一蹦一跳地跟着你。滚动一下，看看咸鱼翻身。',
  '波加曼晃着小翅膀追赶圆点。拨动滚轮，它会把小嘴藏起来，滚成一团。',
  '停一会儿，伊布会坐下或挠挠小爪子。再移动鼠标，它就起身追上来了。',
  '滚动时，基拉祈的星形脑袋会发光。停下来等它合掌，看看有没有流星划过。',
  '慢一点，电飞鼠会迈步跟着走。快速移动鼠标，看它助跑起跳，展开飞膜滑翔。',
  '单击挥出一条藤鞭，双击左右连击。试试右键，两条藤鞭会同时出击。',
  '滚动鼠标，木木枭会展开翅膀原地旋转。停下来时，留意它的小脑袋。'
 ];
 const hints=['长按试试',coarse?'点我试试':'滚动试试','长按试试','长按试试','点我两下','戳戳我','滚动试试','摸摸我','许个愿','摸摸我','点我两下','转一圈'];
 const clamp=(x,a,b)=>Math.min(b,Math.max(a,x));
 const px=x=>x+'px', clock=()=>performance.now();
 const mouse={x:0,y:0,link:0,pin:0,arrived:false,first:true,down:0,changed:0};
 const art=i=>window.PT_ART?window.PT_ART[i]:'art/pose'+i+'.png';
 let active=7,option='win',runtime,film,wasm,enabled=false,demo=null,worker,ctx,heroDraw;
 let heroReady=false,framePending=false,previousHero=0,tap=0,held=false,wheelImpulse=0;
 const loaded=new Set();
 const pages=all('.pet-window .pets'),dots=all('.pet-dots i');
 let group=1;
 const poster=$('.poster'),hero=$('#hero-canvas');
 const current=$('#selection');
 let toastId=0;
 function notify(msg){
   const box=$('#toast');box.textContent=msg;box.hidden=false;
   clearTimeout(toastId);toastId=setTimeout(()=>{box.hidden=true},3600);
 }

 function pref(key,val){
   try{if(val===undefined)return localStorage.getItem('pt-'+key);localStorage.setItem('pt-'+key,val)}catch{}
 }
 function setMode(night){
   root.classList.toggle('dark',night);
   const name=night?'切换浅色模式':'切换深色模式';
   $('.theme').title=name;$('.theme').setAttribute('aria-label',name);
   $('meta[name="theme-color"]').content=night?'#191a1e':'#f5f5f3';
   pref('mode',night?'dark':'day');
 }
 setMode(pref('mode')==='dark');
 $('.theme').onclick=()=>setMode(!root.classList.contains('dark'));
 function tab(which,focus=false){
   option=which;
   all('.tabs button').forEach(el=>{
     const on=el.dataset.guide===which;
     el.setAttribute('aria-selected',String(on));el.tabIndex=on?0:-1;
     $('#guide-'+el.dataset.guide).hidden=!on;
     if(on&&focus)el.focus({preventScroll:true});
   });
 }
 tab(/Mac|iPhone|iPad/.test(navigator.platform)?'mac':'win');
 all('[data-guide]').forEach(link=>link.onclick=()=>tab(link.dataset.guide));
 $('.tabs').onkeydown=e=>{
   if(['ArrowLeft','ArrowRight','Home','End'].includes(e.key)){
     e.preventDefault();tab(e.key==='Home'?'win':e.key==='End'?'mac':option==='mac'?'win':'mac',true);
   }
 };
 // Exclude the open panel from the centered hero row. Reserve its space below instead.
 const past=$('.history'),pastPanel=$('.history-panel');
 const guidePack=$('#offline');
 function showPack(){
   guidePack.open=true;
   requestAnimationFrame(()=>guidePack.scrollIntoView({behavior:reduced?'instant':'smooth',block:'start'}));
 }
 $('.offline-link').onclick=()=>{guidePack.open=true;if(location.hash==='#offline')showPack()};
 if(location.hash==='#offline')showPack();
 window.addEventListener('hashchange',()=>{if(location.hash==='#offline')showPack()});
 $('.pack-zip').onclick=()=>notify('解压后，把 CompanionStore 放到主程序旁边，再重新打开应用。');
 if(past&&pastPanel&&'ResizeObserver' in window){
   const heroRow=past.closest('.hero');
   const reserve=()=>heroRow.style.setProperty('--history-height',px(past.open?pastPanel.offsetHeight:0));
   past.addEventListener('toggle',reserve);
   new ResizeObserver(reserve).observe(pastPanel);
 }
 all('a[data-os]').forEach(a=>a.addEventListener('click',()=>{
   const kind=a.dataset.os;tab(kind);
   notify((kind==='win'?'Windows 版':'Mac 测试版')+' · 下载完成后请先解压，安装教程已切换。');
 }));
 for(const [trigger,panel] of [[$('#zoom-panel'),dialog],[$('.cake-link'),cake]]){
   trigger.onclick=()=>{hide();panel.showModal()};
   panel.onclick=e=>{if(e.target===panel)panel.close()};
 }
 const methods=all('.pay-method'),tip=$('#cake-note');
 function selectMethod(current){
   const expand=current&&!cake.classList.contains('has-code')&&!reduced&&cake.animate;
   const first=expand?cake.getBoundingClientRect():null;
   for(const button of methods){
     const selected=button===current;
     button.setAttribute('aria-pressed',String(selected));
     document.getElementById(button.getAttribute('aria-controls')).hidden=!selected;
   }
   cake.classList.toggle('has-code',!!current);
   tip.textContent=current?'已显示'+current.textContent.trim()+'赞赏码':'谢谢你支持 PokéTrail！';
   tip.classList.toggle('sr-only',!!current);
   if(first){
     const last=cake.getBoundingClientRect();
     const bounds=r=>({height:px(r.height),width:px(r.width),overflow:'hidden'});
     cake.animate([bounds(first),bounds(last)],{duration:265,easing:'cubic-bezier(.23,.76,.25,1)'});
   }
 }
 methods.forEach(button=>button.onclick=()=>selectMethod(button));
 cake.addEventListener('close',()=>selectMethod(null));
 function observe(el,key){
   new IntersectionObserver(([e])=>{flags[key]=e.isIntersecting},{rootMargin:'80px'}).observe(el);
 }
 observe(stage,'heroVisible');observe(deck,'pilotVisible');
 function power(){
   const btn=$('#pause'),on=!flags.paused;
   btn.setAttribute('aria-pressed',String(on));btn.lastElementChild.textContent=on?'网页指针已开启':'网页指针已暂停';
   if(!on){hide();wheelImpulse=0;}
 }
 $('#pause').onclick=()=>{flags.paused=!flags.paused;power()};
 size.oninput=distance.oninput=()=>{
   $('#size-out').value=size.value+' px';
   $('#distance-out').value='+'+distance.value+' px';
   mouse.changed=clock();
   if(flags.paused){flags.paused=false;power()}
 };
 let edge=$('#edge'),grip=$('#resize'),edgeStart=0,edgeWidth=0;
 function resizeInput(width){edge.style.width=px(clamp(width,154,deck.clientWidth-45))}
 grip.onpointerdown=e=>{
   edgeStart=e.clientX;edgeWidth=edge.offsetWidth;flags.drag=true;grip.setPointerCapture(e.pointerId);
   const x=edge.offsetLeft;edge.style.right='auto';edge.style.left=px(x);e.preventDefault();
 };
 grip.onpointermove=e=>{
   if(flags.drag){
     const want=edgeWidth+e.clientX-edgeStart;
     if(edge.offsetLeft+want>deck.clientWidth-16)edge.style.left=px(Math.max(16,deck.clientWidth-16-want));
     resizeInput(want);
   }
 };
 grip.onlostpointercapture=()=>{flags.drag=false};
 grip.onkeydown=e=>{
   if(['ArrowLeft','ArrowRight'].includes(e.key)){e.preventDefault();edge.style.left='auto';edge.style.right='17px';resizeInput(edge.offsetWidth+(e.key==='ArrowRight'?18:-18))}
 };
 grip.onclick=e=>{if(e.detail===0){edge.removeAttribute('style');samples.focus()}};
 window.addEventListener('resize',()=>{edge.removeAttribute('style');mouse.first=true});
 let failed=false;
 function unavailable(e){
   console.warn('PokéTrail renderer',e);hide();failed=true;
   const note=$('#engine-note');note.hidden=false;note.textContent='当前环境无法运行实时 3D。请用新版浏览器访问，或下载桌面版体验完整动作。';
   $('#pause').disabled=true;$('#pause').lastElementChild.textContent='静态预览';
   all('[data-demo],#size,#distance').forEach(x=>x.disabled=true);
 }
 function plainHero(){
   if(worker)worker.terminate();worker=null;framePending=false;
   heroDraw=TrailKit.preview(hero,runtime.api);
   heroReady=loaded.has(active);
 }
 function bootWorker(){
   if(!window.OffscreenCanvas||!window.Worker){plainHero();return}
   try{
     worker=new Worker(window.PT_WORKER||'lib/hero.js');
     ctx=hero.getContext('2d');worker.onerror=(e)=>{e.preventDefault();plainHero()};
     worker.onmessage=async ({data:m})=>{
       if(m.type==='ready'){worker.ready=true;await pushHero(active)}
       else if(m.type==='installed'){
         if(m.i===active&&m.seq===choice)heroReady=true;
       }else if(m.type==='done'){
         framePending=false;
         if(m.i===active&&m.seq===choice){
           ctx.clearRect(0,0,hero.width,hero.height);ctx.drawImage(m.frame,0,0);
           stage.classList.add('rendered');
         }
         m.frame.close();
       }else if(m.type==='fail')plainHero();
     };
     worker.postMessage({type:'boot',wasm});
   }catch{plainHero()}
 }
 async function pushHero(i){
   if(i!==active||!loaded.has(i))return;
   if(!worker){heroReady=true;return}
   if(!worker.ready)return;
   const bytes=(await TrailKit.model(i)).slice();
   if(worker&&i===active)worker.postMessage({type:'install',seq:choice,i,bytes},[bytes.buffer]);
 }
 async function prepare(i){
   const bytes=await TrailKit.model(i);
   if(!runtime||i!==active)return;
   runtime.install(i,bytes);loaded.clear();loaded.add(i);
   if(film)film.install(i,bytes);
   TrailKit.keep(i);
   enabled=true;mouse.first=true;previousHero=0;
   await pushHero(i);
 }
 // Browsing a page must not fetch a rig or replace the active partner.
 // Both six-card rows share a single track, including reversals mid-slide.
 const strip=$('#pet-pages');
 let slide=null,queued=0;
 function expose(page){
   group=page;
   pages.forEach((row,n)=>{row.inert=n!==page;dots[n].classList.toggle('here',n===page)});
   $('#roster-status').textContent=pages[page].getAttribute('aria-label');
 }
 function finishSlide(){
   const old=slide;slide=null;
   if(old)for(const motion of old.moves)motion.cancel();
   pages.forEach((row,n)=>{row.hidden=n!==group});
   if(queued){const step=queued;queued=0;turnPage(step)}
 }
 function showGroup(page,step=page>group?1:-1){
   queued=0;
   if(page===group)return;
   if(slide){
     if(page===slide.from){
       slide.from=group;slide.step=-slide.step;
       expose(page);slide.moves.forEach(m=>m.reverse());return;
     }
     finishSlide();
   }
   const old=pages[group],next=pages[page],from=group;
   next.hidden=false;expose(page);
   if(reduced||!next.animate){finishSlide();return}
   const travel=(row,l,r)=>row.animate([{transform:'translateX('+l+'%)'},{transform:'translateX('+r+'%)'}],
       {duration:234,easing:'cubic-bezier(.333,0,.667,1)',fill:'both'});
   const moves=[travel(old,0,-step*102),travel(next,step*102,0)];
   slide={from,step,moves};
   moves[1].onfinish=()=>{if(slide?.moves===moves)finishSlide()};
 }
 function turnPage(step){
   if(slide&&step===slide.step){queued=step;return}
   if(queued){queued=0;return}
   showGroup((group+step+pages.length)%pages.length,step);
 }
 for(const button of all('[data-turn]')){
   button.onclick=()=>turnPage(+button.dataset.turn);
   button.onkeydown=e=>{
     if(e.key!=='ArrowLeft'&&e.key!=='ArrowRight')return;
     e.preventDefault();turnPage(e.key==='ArrowLeft'?-1:1);
   };
 }
 let swipe;
 strip.addEventListener('pointerdown',e=>{
   if(e.pointerType==='touch'&&e.isPrimary)swipe={id:e.pointerId,x:e.clientX,y:e.clientY};
 });
 strip.addEventListener('pointercancel',()=>{swipe=null});
 strip.addEventListener('pointerup',e=>{
   if(swipe?.id!==e.pointerId)return;
   const dx=e.clientX-swipe.x,dy=e.clientY-swipe.y;swipe=null;
   if(Math.abs(dx)>Math.max(34,1.45*Math.abs(dy))){
     turnPage(dx>0?-1:1);
     const block=ev=>{ev.preventDefault();ev.stopPropagation()};
     strip.addEventListener('click',block,{capture:true,once:true});
     setTimeout(()=>strip.removeEventListener('click',block,true),240);
   }
 });
 let requestId=0,choice=0,loadingSince=-1;
 function pick(i,prepared=false){
   if(!Number.isInteger(i)||i<0||i>=names.length)return;
   const token=++requestId;
   loadingSince=-1;
   if(active===i&&enabled){TrailKit.keep(i);tap=1;if(!heroReady)pushHero(i);return}
   // Keep the current partner responsive while fetching the next one.
   // A cache hit doesn't interrupt its animation or show a busy flash.
   if(enabled&&!prepared&&!loaded.has(i)&&!failed){
     loadingSince=clock();
     TrailKit.model(i).then(()=>{
       if(token===requestId)pick(i,true);
     }).catch(()=>{
       if(token!==requestId)return;
       loadingSince=-1;notify('模型加载未完成，点击头像可以重试。');
     });
     return;
   }

   ++choice;
   const arrived=mouse.arrived;
   hide();mouse.arrived=arrived;active=i;enabled=false;heroReady=false;held=false;tap=wheelImpulse=0;
   stage.classList.remove('rendered','enter');
   const button=$('[data-choice="'+i+'"]');root.dataset.pet=String(i);
   root.style.setProperty('--accent',button.style.getPropertyValue('--dot'));
   root.style.setProperty('--tint',button.style.getPropertyValue('--tone'));
   all('.pet').forEach(p=>p.setAttribute('aria-pressed',String(p===button)));
   current.textContent='当前伙伴为'+names[i];$('.speech span').textContent=hints[i];
   poster.src=art(i);poster.alt=names[i];$('.placeholder').src=poster.src;
   $('.placeholder').hidden=false;$('#pilot').style.display='none';
   stage.setAttribute('aria-label','与'+names[i]+'互动');
   $('#play-partner').textContent=names[i];$('#trait').textContent=descriptions[i];
   if(!reduced){void stage.offsetWidth;stage.classList.add('enter')}
   resetDemo();
   if(!failed)prepare(i).catch(()=>{if(active===i)notify('模型加载未完成，点击头像可以重试。')});
 }
 all('.pet').forEach(p=>{
   const i=Number(p.dataset.choice);p.onclick=()=>pick(i);
 });
 stage.onpointerdown=e=>{if(e.button===0){tap=1;held=true}};
 stage.onkeydown=e=>{
   if(e.code==='Space'||e.key==='Enter'){e.preventDefault();if(!held)tap=1;held=true}
 };
 stage.onkeyup=()=>{held=false};
 stage.onblur=()=>{held=false};
 stage.oncontextmenu=e=>{if(coarse)e.preventDefault()};
 window.addEventListener('keydown',e=>{
   if(/INPUT|TEXTAREA/.test(e.target.tagName)||e.metaKey||e.altKey||e.ctrlKey||modalOpen())return;
   const focused=e.target.closest('.pet');
   let step=/^[1-6]$/.test(e.key)?group*6+Number(e.key)-1:-1;
   if(focused&&['ArrowLeft','ArrowRight'].includes(e.key)){
     step=(Number(focused.dataset.choice)+(e.key==='ArrowLeft'?names.length-1:1))%names.length;
     showGroup(Math.floor(step/6),e.key==='ArrowLeft'?-1:1);
   }
   if(step>=0){
     e.preventDefault();pick(step);
     if(focused)$('[data-choice="'+step+'"]').focus({preventScroll:true});
   }
   if(e.key==='Escape'){
     if(past?.open&&past.contains(e.target)){
       past.open=false;
       past.querySelector('summary').focus({preventScroll:true});
       return;
     }
     flags.paused=!flags.paused;power()
   }
 });
 function showBig(t){
   if(!flags.heroVisible){wheelImpulse=0;return}
   if(!heroReady||framePending||!enabled)return;
   const gap=t-previousHero;
   if(gap<(worker?32:58)||((reduced||flags.paused)&&!held&&!tap&&!wheelImpulse&&stage.classList.contains('rendered')))return;
   const r=stage.getBoundingClientRect(),dx=(mouse.x-r.left-r.width/2)/r.width,dy=(mouse.y-r.top-r.height/2)/r.height;
   const w=mouse.arrived&&!flags.paused?Math.exp(-Math.max(0,t-mouse.changed-1900)/700):0;
   const m={type:'paint',seq:choice,i:active,x:clamp(dx,-1,1)*w,y:clamp(dy,-1,1)*w,dt:previousHero?Math.min(gap*.001,.09):.01,flags:tap|(held?2:0)|wheelImpulse};
   previousHero=t;tap=wheelImpulse=0;
   if(worker){framePending=true;worker.postMessage(m)}
   else if(heroDraw){heroDraw(m);stage.classList.add('rendered')}
 }
 function animator(engine,canvas){
   const api=engine.api,draw=TrailKit.render(canvas,api);
   let prev=0,theme=-1,displaySize=0,scale=0;
   function reset(x,y,n){
     if(!api.selectPet(active,x,y,n,+distance.value))throw Error("Model not ready");
     theme=active;prev=0;
   }
   function send(e,a,x,y){if(theme===active)api.sendEvent(e,a,x,y)}
   function paint(t,x,y,w,h,pin,link,n){
     if(theme!==active||(prev&&t-prev>380))reset(x,y,n);
     const dt=prev?Math.min(.09,(t-prev)/1000):1/90;prev=t;
     const dpi=clamp(devicePixelRatio,1,1.75);
     if(n>displaySize||scale!==dpi||!displaySize){
       displaySize=Math.min(112,Math.max(76,n+10));scale=dpi;
       const span=displaySize*5+98;canvas.width=canvas.height=Math.ceil(span*dpi);
       canvas.style.width=canvas.style.height=px(canvas.width/dpi);
     }
     const ox=Math.round(canvas.width*.5-x*dpi)/dpi,oy=Math.round(canvas.height*.5-y*dpi)/dpi;
     // Keep a single, unobscured demo on screen while choosing actions.
     // The live click point stays on top and remains fully responsive.
     const quiet=canvas.id==='buddy'&&demo&&mouse.onControls;
     api.followPet(x,y,dt,w,h,7|(link?16:0)|(quiet?32:0),pin,n,56,dpi,+distance.value);
     draw(ox,oy,dpi);canvas.style.transform='translate3d('+px(-ox)+','+px(-oy)+',0)';
     return api.status();
   }
   return {send,paint,reset};
 }
 let buddy,pilot,prevFollow=0,lastBits=0,inPlay=false,hasPointer=false;
 const textRange=document.createRange();
 let prose=null;
 function hide(){
   body.classList.remove('live');mouse.first=true;
   mouse.down=0;mouse.arrived=false;hasPointer=false;held=false;inPlay=false;
 }
 power();
 function aim(e){
   if(modalOpen())return;
   if(e.pointerType==='touch')return;
   if(e.clientX>=document.documentElement.clientWidth||e.clientY>=innerHeight||e.clientX<0||e.clientY<0){hide();return}
   const el=e.target;
   const t=clock();
   if(mouse.x!==e.clientX||mouse.y!==e.clientY||mouse.first)mouse.changed=t;
   mouse.x=e.clientX;mouse.y=e.clientY;mouse.arrived=true;
   if(el instanceof Element){
     inPlay=deck.contains(el);
     mouse.onControls=!!el.closest('.play-copy');
     mouse.pin=flags.drag||grip.contains(el)||el===size||el===distance?2:el===samples?1:0;
     mouse.link=!mouse.pin&&!!el.closest('a,button,summary,[role="button"]');
     prose=mouse.pin||mouse.link?null:el.closest('p,h1,h2,h3');
   }
   if(!buddy||!enabled||flags.paused)return;
   if(mouse.first){
     buddy.reset(mouse.x,mouse.y,+size.value);mouse.first=false;hasPointer=true;
   }
 }
 function interact(e,down){
   if(!down)held=false;
   if(e.pointerType==='touch'||e.button>2||e.button<0)return;
   aim(e);
   if(!hasPointer)return;
   const type=[0,4,2][e.button]+(down?0:1);
   buddy.send(type,0,mouse.x,mouse.y);mouse.changed=clock();mouse.down=e.buttons;
 }
 window.addEventListener('pointermove',aim,{passive:true});
 window.addEventListener('pointerdown',e=>interact(e,true),true);
 window.addEventListener('pointerup',e=>interact(e,false),true);
 document.documentElement.addEventListener('pointerleave',hide);
 window.addEventListener('pointercancel',hide);
 window.addEventListener('blur',hide);
 document.addEventListener('visibilitychange',()=>{if(document.hidden)hide()});
 window.addEventListener('wheel',e=>{
   if(e.ctrlKey||e.metaKey||flags.paused||!buddy||!enabled||!hasPointer)return;
   const d=Math.abs(e.deltaX)>Math.abs(e.deltaY)?e.deltaX:e.deltaY;
   if(!d)return;
   if(flags.heroVisible&&!reduced&&stage.contains(e.target))wheelImpulse=d<0?4:8;
   buddy.send(6,clamp(-d/(e.deltaMode?3:100),-5,5),e.clientX,e.clientY);
   mouse.changed=clock();
 },{passive:true});
 window.addEventListener('scroll',()=>{
   if(mouse.arrived){
     const el=document.elementFromPoint(mouse.x,mouse.y);
     if(el)aim({clientX:mouse.x,clientY:mouse.y,target:el});
   }
 },{passive:true});
 function follow(t){
   if(flags.paused||modalOpen()||!enabled||!mouse.arrived||!buddy)return;
   if(mouse.first){buddy.reset(mouse.x,mouse.y,+size.value);mouse.first=false;hasPointer=true}
   const waiting=loadingSince>=0&&t-loadingSince>85;
   const slow=!waiting&&t-mouse.changed>1900&&!mouse.down&&!(lastBits&(1024|2048|48));
   if(slow&&t-prevFollow<31)return;
   prevFollow=t;
   // Sample line boxes once per displayed frame, not on every mouse
   // report. Keep empty space at the end of a paragraph as a dot.
   if(prose){
     textRange.selectNodeContents(prose);
     for(const r of textRange.getClientRects()){
       if(mouse.x>=r.left&&mouse.x<r.right&&mouse.y>=r.top&&mouse.y<r.bottom){mouse.pin=1;break}
     }
     prose=null;
   }
   lastBits=buddy.paint(t,mouse.x,mouse.y,document.documentElement.clientWidth,innerHeight,waiting?8:mouse.pin,!waiting&&mouse.link,+size.value);
   if(!body.classList.contains('live'))body.classList.add('live');
 }
 const lines={move:'移动鼠标，看看它怎么转身',tap:'单击一次，再连点两下',hold:'按住左键，慢慢拖动',roll:'滚动滚轮，连续翻转',spin:'同向快速画圈，第 3、4 或 5 圈随机转晕'};
 let playAt=0,spinAt=-1,markers=new Set(),loading=false,playTime=0,noticed=false;
 function resetDemo(){
   playAt=0;markers.clear();demo=null;
   all('[data-demo]').forEach(b=>b.setAttribute('aria-pressed','false'));
   $('#play-note').textContent='移入这里，或点按动作演示';
 }
 function play(kind){
   if(!enabled){notify('正在准备伙伴，请稍后再试');return}
   playAt=0;markers.clear();demo=kind;
   all('[data-demo]').forEach(b=>b.setAttribute('aria-pressed',String(b.dataset.demo===demo)));
   $('#play-note').textContent=lines[kind];
 }
 all('[data-demo]').forEach(b=>b.onclick=()=>play(b.dataset.demo));
 async function loadPilot(){
   loading=true;
   try{
     const next=await TrailKit.engine(wasm);
     for(;;){
       const i=active,bytes=await TrailKit.model(i);
       if(i!==active)continue;
       next.install(i,bytes);film=next;
       pilot=animator(film,$('#pilot'));break;
     }
   }finally{loading=false}
 }
 function pilotFrame(t){
   if(!flags.pilotVisible||!enabled)return;
   if(!pilot){if(!loading&&!noticed)loadPilot().catch(()=>{noticed=true;notify('此浏览器内存不足，请关闭其他标签页再试。')});return}
   const el=$('#pilot'),note=$('#play-note');
   if(inPlay&&hasPointer&&!flags.paused){
     if(demo)resetDemo();
     if(el.style.display!=='none')el.style.display='none';
     if(!$('.placeholder').hidden)$('.placeholder').hidden=true;
     playAt=0;
     if(note.textContent!=='现在由你控制')note.textContent='现在由你控制';
     return;
   }
   if(!demo&&note.textContent==='现在由你控制')note.textContent='移入这里，或点按动作演示';
   if((reduced||flags.paused)&&!demo&&playAt)return;
   if(playAt&&t-playTime<16)return;
   const width=deck.clientWidth,height=deck.clientHeight,n=+size.value;
   if(!film||!loaded.has(active))return;
   const midX=width*.5,midY=height*.46,tier=Math.min(n,width*.23);
   if(!playAt){
     playAt=t;playTime=t;spinAt=-1;markers.clear();
     const start=demo==='spin'?midX-.73*tier:midX-.31*width;
     pilot.reset(start,midY,tier);
   }
   const sec=(t-playAt)*.001;playTime=t;
   if(sec>(demo==='spin'?(spinAt<0?7.25:spinAt+4.48):demo?3.6:6.9)){resetDemo();return}
   let x=midX-.18*tier,y=midY+.15*tier;
   const send=(key,at,e,a=0)=>{
     if(sec>=at&&!markers.has(key)){pilot.send(e,a,x,y);markers.add(key)}
   };
   if(demo==='spin'){
     const wrist=spinAt<0?sec:spinAt+.046*(1-Math.exp(-(sec-spinAt)/.046));
     const theta=Math.PI+Math.PI*2*Math.min(5.10,wrist/.52);
     x=midX+Math.cos(theta)*tier*.73;y=midY+Math.sin(theta)*tier*.73;
   }else if(demo==='tap'){
     x-=Math.max(0,.33-sec)*width*.74;
     send(0,.48,0);send(1,.56,1);send(2,1.6,0);send(3,1.68,1);send(4,1.79,0);send(5,1.87,1);
   }else if(demo==='hold'){
     x=midX+width*.245*Math.sin(sec*2.37-1.57);
     y=midY+tier*.45+height*.095*Math.sin(sec*3.2);
     send(0,.23,0);send(1,2.83,1);
   }else if(demo==='roll'){
     x=midX-width*.26*Math.cos(sec*1.34);
     for(let i=0;i<11;i++)send(i,.22+.13*i,6,1);
   }else{
     const a=Math.min(demo?3.3:4.6,sec);
     x=midX-width*.295*Math.cos(a*1.72);
     y=midY+height*.135*Math.sin(a*2.59);
     if(!demo){send(1,2.18,0);send(2,2.27,1)}
   }
   const bits=pilot.paint(t,x,y,width,height,0,false,tier);
   if(demo==='spin'&&(bits&32)){
     if(spinAt<0)spinAt=sec;
     if(bits&512)markers.add('landed');
     const label=bits&512?'转晕了，休息一下':markers.has('landed')?'慢慢起身':'第 '+((bits>>12)&7)+' 圈 · 晕乎乎地打转';
     if(note.textContent!==label)note.textContent=label;
   }else if(demo==='spin'&&spinAt>=0&&note.textContent!=='恢复跟随')note.textContent='恢复跟随';
   $('.placeholder').hidden=true;el.style.display='block';
 }
 function loop(t){
   if(failed)return;
   try{follow(t);showBig(t);pilotFrame(t)}catch(e){unavailable(e);return}
   requestAnimationFrame(loop);
 }
 (async()=>{
   try{
     const source=TrailKit.raw('lib/trail.wasm');
     const first=TrailKit.model(active).catch(()=>null);wasm=await source;
     runtime=await TrailKit.engine(wasm);bootWorker();buddy=animator(runtime,$('#buddy'));
     await first;await prepare(active);requestAnimationFrame(loop);
   }catch(e){unavailable(e)}
 })();
})();
