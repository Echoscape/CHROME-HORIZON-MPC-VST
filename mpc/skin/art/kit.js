// Drawing helpers, and the registry that turns one description of a page into pictures (../images) and controls (../layout.json).
const W=1280,H=628,CLEAR='clear';
let c;                                                             // the canvas being drawn on
const images=new Map(),pages=[];let page;

// ---------------------------------------------------------------- registry
function img(name,w,h,draw,frames=1){if(!images.has(name))images.set(name,{name,w:Math.round(w),h:Math.round(h),frames,draw});return images.get(name)}
const thumbs=[];function thumb(name,w,h,draw){img(name,w,h,draw).thumb=true;thumbs.push(name)}
function add(o){page.items.push(o);return o}
const box=(x,y,w,h)=>({x:Math.round(x),y:Math.round(y),w:Math.round(w),h:Math.round(h)});
const at=(param,step,count)=>[param,step,count];                   // "only while this parameter is at this step"
function newPage(name,fn,sub,qlinks,bg){page={name,fn,sub,qlinks,items:[]};pages.push(page);img('bg_'+name.toLowerCase(),W,H,bg).opaque=true;add({t:'pic',img:'bg_'+name.toLowerCase(),...box(0,0,W,H)})}
function pic(name,x,y,w,h,draw,when){img(name,w,h,draw);add({t:'pic',img:name,...box(x,y,w,h),when})}
// a strip of pictures that follows a parameter
function follow(name,param,x,y,when){const o=images.get(name);add({t:'strip',img:name,frames:o.frames,param,...box(x,y,o.w,o.h),when})}
// touch areas: toggle(param) flips a switch, choose(param, step, count) picks one of several. On top of everything they cover.
const toggle=(param,x,y,w,h,when)=>add({t:'button',img:CLEAR,off:CLEAR,step:1,count:1,param,...box(x,y,w,h),when});
const choose=(param,step,count,x,y,w,h,when)=>add({t:'button',img:CLEAR,off:CLEAR,step,count,param,...box(x,y,w,h),when});
const value=(param,x,y,w,h,z,col,just='centre',when)=>add({t:'value',param,z,col,just,...box(x,y,w,h),when});
const label=(str,x,y,w,h,z,col,just='centre',when)=>add({t:'text',str,z,col,just,...box(x,y,w,h),when});
const menu=(param,x,y,w,h,z,col,just='centre',when)=>add({t:'menu',param,z,col,just,...box(x,y,w,h),when});
const drag=(param,x,y,w,h,z,col,when)=>add({t:'drag',param,z,col,...box(x,y,w,h),when});

function build(){pages.length=0;img(CLEAR,8,8,()=>{});definePages();
 for(const p of pages)if(['VOICE','TIDES','POLISH'].includes(p.name))p.items=[...p.items.filter(i=>i.t!='button'),...p.items.filter(i=>i.t=='button')];   // the glow round a dial must not take a button's taps
 defineThumbnails();return{thumbs,images:[...images.values()].filter(o=>!o.thumb).map(({name,w,h,frames,opaque})=>({name,w,h,frames,opaque:!!opaque})),pages}}
async function render(name){await Promise.all(['40px Mich','600 40px Tit','700 40px Tit'].map(f=>document.fonts.load(f)));
 const o=images.get(name),k=document.createElement('canvas');k.width=o.w;k.height=o.h*o.frames;c=k.getContext('2d',{alpha:!o.opaque});
 for(let i=0;i<o.frames;i++){c.save();c.translate(0,i*o.h);c.beginPath();c.rect(0,0,o.w,o.h);c.clip();o.draw(i);c.restore()}
 return k.toDataURL('image/png').split(',')[1]}

// ---------------------------------------------------------------- the one palette: plum night, sunset, chrome, ice
const TEXT='#fff1e6',SOFT='#d3b6d0',CORAL='#ff6b4a',AMBER='#ffb648',ICE='#9fc4ff',CHROME='#dfe8ff',INK='#1a0b2c',NIGHT='#150a24';
const CABLE=['#ff6b4a','#ffb648','#9fc4ff','#ff8fc0','#f4f0ff','#b48cff'];
const rgba=(h,a)=>`rgba(${parseInt(h.slice(1,3),16)},${parseInt(h.slice(3,5),16)},${parseInt(h.slice(5,7),16)},${a})`;
const mix=(a,b,t)=>'#'+[1,3,5].map(i=>Math.round(parseInt(a.slice(i,i+2),16)*(1-t)+parseInt(b.slice(i,i+2),16)*t).toString(16).padStart(2,'0')).join('');
function rng(s){return()=>{s|=0;s=s+0x6D2B79F5|0;let t=Math.imul(s^s>>>15,1|s);t=t+Math.imul(t^t>>>7,61|t)^t;return((t^t>>>14)>>>0)/4294967296}}

// ---------------------------------------------------------------- drawing
function sea(o={}){c.drawImage(Chrome.sea(W,H,o),0,0)}
function shade(a,x=0,y=0,w=W,h=H){c.fillStyle=`rgba(18,8,32,${a})`;c.fillRect(x,y,w,h)}
function txt(s,x,y,z,col=TEXT,al='left',o={}){c.save();c.font=`${o.w||700} ${z}px ${o.f||'Tit'}`;c.textAlign=al;c.fillStyle=col;if(o.max)while(c.measureText(s).width>o.max){z--;c.font=`${o.w||700} ${z}px ${o.f||'Tit'}`}c.fillText(s,x,y);c.restore()}
// a word cast in chrome: sky in the upper half, sunset in the lower
function title(s,x,y,z=34,al='left',max){c.save();c.font=`${z}px Mich`;if(max)while(c.measureText(s).width>max){z--;c.font=`${z}px Mich`}
 const g=c.createLinearGradient(0,y-z*.78,0,y+z*.04);[[0,'#ffffff'],[.42,'#c3cdf8'],[.52,'#ffffff'],[.6,'#ffd9b0'],[1,'#ff9c6a']].forEach(v=>g.addColorStop(...v));
 c.textAlign=al;c.shadowColor='rgba(20,4,40,.85)';c.shadowBlur=8;c.shadowOffsetY=2;c.fillStyle=g;c.fillText(s,x,y);c.restore()}
function rr(x,y,w,h,r){c.beginPath();c.roundRect(x,y,w,h,r)}
function plate(x,y,w,h,r=16,o={}){rr(x,y,w,h,r);c.fillStyle=o.fill||'rgba(20,9,36,.76)';c.fill();const g=c.createLinearGradient(0,y,0,y+h);g.addColorStop(0,'rgba(223,232,255,.62)');g.addColorStop(.5,'rgba(223,232,255,.16)');g.addColorStop(1,'rgba(255,156,106,.5)');c.strokeStyle=g;c.lineWidth=o.lw||1.8;c.stroke()}
// a slab of polished chrome: everything that is switched on. The evening is reflected in it.
function slab(x,y,w,h,r=12,glow=16){c.save();c.shadowColor='rgba(255,120,80,.9)';c.shadowBlur=glow;rr(x,y,w,h,r);const g=c.createLinearGradient(0,y,0,y+h);
 [[0,'#ffffff'],[.1,'#eef2ff'],[.46,'#bcc8f8'],[.5,'#a79fdc'],[.53,'#ff9a68'],[.72,'#ffc894'],[1,'#fff0d8']].forEach(v=>g.addColorStop(...v));c.fillStyle=g;c.fill();c.shadowBlur=0;
 c.clip();const s=c.createLinearGradient(x,0,x+w,0);s.addColorStop(0,'rgba(60,20,90,.30)');s.addColorStop(.12,'rgba(255,255,255,.28)');s.addColorStop(.5,'rgba(255,255,255,0)');s.addColorStop(1,'rgba(60,20,90,.32)');c.fillStyle=s;c.fillRect(x,y,w,h);c.restore();
 rr(x+1,y+1,w-2,h-2,r-1);c.strokeStyle='rgba(255,255,255,.92)';c.lineWidth=1.8;c.stroke()}
function bead(x,y,r,col=CORAL){c.save();c.shadowColor=col;c.shadowBlur=r;const g=c.createRadialGradient(x-r*.35,y-r*.4,r*.1,x,y,r);[[0,'#ffffff'],[.35,'#e6ecff'],[.62,'#8a84c4'],[.75,'#ffb27a'],[1,'#fff0d8']].forEach(v=>g.addColorStop(...v));c.fillStyle=g;c.beginPath();c.arc(x,y,r,0,7);c.fill();c.restore()}
function path(p,close=true){c.beginPath();p.forEach((v,j)=>c[j?'lineTo':'moveTo'](...v));if(close)c.closePath()}
const arrow=(x,y,s,k=1)=>{path([[x+s*12*k,y],[x-s*10*k,y-20*k],[x-s*10*k,y+20*k]]);c.fillStyle=AMBER;c.fill()};
const down=(x,y,k=1)=>{path([[x-11*k,y-6*k],[x+11*k,y-6*k],[x,y+8*k]]);c.fillStyle=AMBER;c.fill()};
function sunset(x0,y0,x1,y1){const g=c.createLinearGradient(x0,y0,x1,y1);[[0,'#8a3a8e'],[.4,'#ff5f58'],[.75,'#ff9a4e'],[1,'#ffd27a']].forEach(v=>g.addColorStop(...v));return g}
function ice(x0,y0,x1,y1){const g=c.createLinearGradient(x0,y0,x1,y1);[[0,'#5a53b8'],[.45,'#7f9cf4'],[1,'#e6f0ff']].forEach(v=>g.addColorStop(...v));return g}

// ---------------------------------------------------------------- controls
const PAD=14;                                                      // room for the glow round a button
// a button with its words in the picture; count 1 is a switch
function button(name,words,param,step,count,x,y,w,h,z=26,o={}){
 for(const on of [0,1])img(name+(on?'_on':'_off'),w+PAD*2,h+PAD*2,()=>{if(on)slab(PAD,PAD,w,h);else plate(PAD,PAD,w,h,12);
  if(o.draw)o.draw(on);else txt(on||!o.off?words:o.off,PAD+w/2,PAD+h/2+z*.35,z,on?INK:TEXT,'center',{max:w-16})});
 add({t:'button',img:name+'_on',off:name+'_off',step,count,param,...box(x-PAD,y-PAD,w+PAD*2,h+PAD*2),when:o.when})}

// Dials. The lit ring is one small picture; a shared strip of dark covers on top hides the part that is not lit.
const A0=Math.PI*.75,A1=Math.PI*2.25,FR=31,ROOM=17;
function ring(R,k){const d=(R+ROOM)*2,name=`ring${R}_${k}`;img(name,d,d,()=>{const x=R+ROOM,y=x;
  c.beginPath();c.arc(x,y,R,0,7);c.fillStyle='rgba(16,6,30,.84)';c.fill();
  // the bowl of the dial: a little evening of its own
  const g=c.createRadialGradient(x,y+R*.9,R*.1,x,y+R*.5,R*1.1);g.addColorStop(0,k?'rgba(127,156,244,.42)':'rgba(255,107,74,.42)');g.addColorStop(1,'rgba(0,0,0,0)');c.save();c.beginPath();c.arc(x,y,R-6,0,7);c.clip();c.fillStyle=g;c.fillRect(0,0,d,d);c.restore();
  if(R>=54)for(let i=0;i<=20;i++){const u=A0+(A1-A0)*i/20,L=i%5?4:9;c.beginPath();c.moveTo(x+Math.cos(u)*(R-9),y+Math.sin(u)*(R-9));c.lineTo(x+Math.cos(u)*(R-9-L),y+Math.sin(u)*(R-9-L));c.strokeStyle='rgba(223,232,255,.45)';c.lineWidth=1.6;c.stroke()}
  c.lineCap='round';c.strokeStyle=(k?ice:sunset)(x-R,0,x+R,0);c.lineWidth=9;c.beginPath();c.arc(x,y,R,A0,A1);c.stroke();
  c.strokeStyle='rgba(255,255,255,.5)';c.lineWidth=1.6;c.beginPath();c.arc(x,y,R+2,A0,A1);c.stroke()});return name}
function cover(R,bi){const d=(R+ROOM)*2,name=`cover${R}${bi?'b':''}`;img(name,d,d,i=>{const x=R+ROOM,y=x,a=A0+(A1-A0)*i/(FR-1),m=(A0+A1)/2;
  c.save();c.lineWidth=12;c.strokeStyle='#38214f';const arc=(u,v)=>{if(v-u<.001)return;c.beginPath();c.arc(x,y,R,u-(u==A0?.1:0),v+(v==A1?.1:0));c.stroke()};
  if(bi){arc(A0,Math.min(a,m));arc(Math.max(a,m),A1)}else arc(a,A1);bead(x+Math.cos(a)*R,y+Math.sin(a)*R,10.5);c.restore()},FR);return name}
// name goes under the dial
// Three sizes only: every size costs the MPC two strips of pictures.
function dial(param,name,x,y,R,k=0,o={}){R=R<52?46:R<66?58:70;const d=R+ROOM;pic(ring(R,k),x-d,y-d,d*2,d*2,null,o.when);
 const z=o.z||(R>=60?27:R>=48?23:21);value(param,x-R+4,y-18,R*2-8,36,z,TEXT,'centre',o.when);
 add({t:'knob',img:cover(R,o.bi),frames:FR,drag:'Vertical',param,...box(x-d,y-d,d*2,d*2),when:o.when});if(name)label(name,x-(o.lw||150)/2,y+R+6,o.lw||150,34,o.nz||25,TEXT,'centre',o.when)}

// a framed choice: tap it and the list opens. The frame is part of the background.
function field(name,x,y,w,h,o={}){plate(x,y,w,h,14);txt(name,x+w/2,y+h*.36,23,SOFT,'center',{w:600});if(o.arrows){arrow(x+34,y+h*.55,-1,1);arrow(x+w-34,y+h*.55,1,1)}else down(x+w-24,y+h*.66)}
const fieldMenu=(param,x,y,w,h,col=AMBER,when)=>menu(param,x+4,y+4,w-8,h-8,31,col,'low',when);
// a choice from a long list: step with the arrows, or drag the name to travel
const browse=(param,file,x,y,w,h)=>{drag(param,x+76,y+h*.4,w-152,h*.54,31,AMBER);toggle(file+' Back',x,y,76,h);toggle(file+' Forward',x+w-76,y,76,h)};
