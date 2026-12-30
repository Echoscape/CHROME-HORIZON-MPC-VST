// The pages of Chrome Horizon: chrome sculptures over a liquid sea at sunset.
const MODELS=['Supersaw','Saw','Square','Chip Pulse','Chip Tri','SID','Sine','Triangle','FM Bell','FM Keys','FM Bass','Pluck','Organ','Strings','Choir','Brass','Reese','Sub','Piano','Mallet','Hoover','Digital','Noise','Guitar','Flute','Kick','Snare','Clap','Hi-Hat','Cymbal','Drum Kit'];
const SOUNDS=['Horizon Supersaw','Chip Arp 1-3-5','Game Over Arp','Gameboy Octave Arp','SID Glide Bass','Hyperpop Bell Arp','Slushwave Haze Pad','Future R&B Keys','Trance Gate Lift','Reese Underpass','808 Glide Sub','K-Pop Glass Pluck','PlugnB Glide Lead','Neon Choir','Chip Tri Bassline','Drum Kit (C=Kick)','Chrome Hoover','Tropical Strum'];
const FX=['None','Bitcrusher','Chorus','Delay','Distortion','Equalizer','Phaser','Reverb'];
const Q=(...a)=>a;                                                 // Q-Links, top row of knobs first
const DUSK={horizon:.4,sunY:.17,r:.2},NIGHTSEA={horizon:.36,night:1,sunY:-2,r:.02,dim:.85};

function definePages(){
 // ------------------------------------------------ HORIZON
 const SZ=308,SX=640-SZ/2,SY=18,HY=Math.round(H*(1-DUSK.horizon));
 img('sculpture',SZ,SZ,k=>{c.shadowColor='rgba(60,8,50,.75)';c.shadowBlur=16;c.shadowOffsetY=5;c.drawImage(Chrome.sculpture(MODELS[k],SZ),0,0)},31);
 img('mirrored',SZ,96,k=>{c.save();c.scale(1,-1);c.globalAlpha=.5;c.drawImage(Chrome.sculpture(MODELS[k],SZ),0,SZ*.42,SZ,SZ*.58,0,-96,SZ,96);c.restore();c.globalCompositeOperation='destination-in';const g=c.createLinearGradient(0,0,0,96);g.addColorStop(0,'rgba(0,0,0,.9)');g.addColorStop(1,'rgba(0,0,0,0)');c.fillStyle=g;c.fillRect(0,0,SZ,96);c.globalCompositeOperation='source-over'},31);
 img('glow',460,360,k=>{if(!k)return;const a=k/7,g=c.createRadialGradient(230,190,40,230,190,180+a*46);g.addColorStop(0,`rgba(255,236,190,${.75*a})`);g.addColorStop(.5,`rgba(255,150,90,${.42*a})`);g.addColorStop(1,'rgba(255,110,80,0)');c.fillStyle=g;c.fillRect(0,0,460,360);
  c.save();c.translate(230,190);for(let i=0;i<24;i++){c.rotate(Math.PI/12);c.fillStyle=`rgba(255,226,170,${.13*a})`;path([[0,-7],[150+a*70*(i%2?1:.7),0],[0,7]]);c.fill()}c.restore();
  c.globalCompositeOperation='destination-in';const v=c.createRadialGradient(230,180,120,230,180,180);v.addColorStop(0,'#000');v.addColorStop(1,'rgba(0,0,0,0)');c.fillStyle=v;c.fillRect(0,0,460,360);c.globalCompositeOperation='source-over'},8);
 newPage('HORIZON',0,0,Q('Cutoff','Resonance','Shape','Octave','Attack','Decay','Release','Volume','Sustain','Env Amount','Unison','Detune','Glide','Chord','Reverb Wet','Delay Wet'),()=>{sea(DUSK);
  const l=c.createLinearGradient(0,0,430,0);l.addColorStop(0,'rgba(18,8,32,.55)');l.addColorStop(1,'rgba(18,8,32,0)');c.fillStyle=l;c.fillRect(0,0,430,H);const r=c.createLinearGradient(W,0,W-430,0);r.addColorStop(0,'rgba(18,8,32,.55)');r.addColorStop(1,'rgba(18,8,32,0)');c.fillStyle=r;c.fillRect(W-430,0,430,H);
  plate(420,492,512,112);arrow(462,548,-1,1.15);arrow(890,548,1,1.15);field('Chord',952,492,142,112);field('Voices',1108,492,142,112)});
 follow('glow','Vis Glow',410,-2);follow('mirrored','Model',SX,HY-14);follow('sculpture','Model',SX,SY+14);
 img('soundname',352,60,k=>{if(k)title(SOUNDS[k-1],176,42,30,'center',344)},19);
 follow('soundname','Sound',500,518);value('Sound',500,516,352,64,30,TEXT,'centre',[at('Sound',0,19)]);
 button('arp','ARP','Arp',1,1,30,492,116,112,30);button('gate','GATE','Gate',1,1,160,492,116,112,30);button('fx','FX','FX',1,1,290,492,116,112,30);
 [['Cutoff','Cutoff',0],['Resonance','Resonance',0],['Shape','Shape',0],['Octave','Octave',0,1]].forEach(([n,p,k,bi],i)=>dial(p,n,104+i%2*186,98+(i>>1)*204,62,k,{bi}));
 [['Attack','Attack'],['Decay','Decay'],['Release','Release'],['Volume','Volume']].forEach(([n,p],i)=>dial(p,n,990+i%2*186,98+(i>>1)*204,62,1));
 menu('Sound',504,496,344,104,0,TEXT);toggle('Sound Back',420,492,84,112);toggle('Sound Forward',848,492,84,112);fieldMenu('Chord',952,492,142,112);fieldMenu('Voicing',1108,492,142,112);

 // ------------------------------------------------ LIBRARY
 const LEFT=[['Bank','Bank','Bank'],['Folder','Folder','Folder'],['Preset','Preset','Preset']],RIGHT=[['Arp pattern','Arp Pattern','Arp File'],['Gate pattern','Gate Pattern','Gate File'],['Effect','FX Preset','FX File']];
 newPage('LIBRARY',0,1,Q('Bank','Folder','Preset','','Arp Pattern','Gate Pattern','FX Preset','Volume'),()=>{sea({horizon:.28,sunY:-2,r:.02,dim:.8});title('Your library',34,60,38);
  LEFT.forEach(([n],i)=>field(n,30,86+i*122,730,108,{arrows:1}));RIGHT.forEach(([n],i)=>field(n,790,86+i*122,460,108,{arrows:1}));
  plate(30,456,1220,148);txt('Loaded',58,512,26,SOFT,'left',{w:600});txt('Plays with',58,572,26,SOFT,'left',{w:600});txt('Drag a name to travel through the list.',1222,512,24,SOFT,'right',{w:600});txt('The arrows go one at a time.',1222,572,24,SOFT,'right',{w:600})});
 LEFT.forEach(([n,p,f],i)=>browse(p,f,30,86+i*122,730,108));RIGHT.forEach(([n,p,f],i)=>browse(p,f,790,86+i*122,460,108));
 value('Loaded',190,478,560,50,30,TEXT,'left');value('Source',190,538,560,50,30,AMBER,'left');

 // ------------------------------------------------ SOUND: the gallery
 const TW=148,TH=144,tx=i=>20+i%8*156,ty=i=>14+(i>>3)*152;
 newPage('SOUND',1,0,Q('Shape','Ring','Octave','Volume','Cutoff','Resonance','Attack','Release'),()=>{sea({...NIGHTSEA,horizon:.12});shade(.2);
  MODELS.forEach((n,i)=>{const x=tx(i),y=ty(i);plate(x,y,TW,TH,14,{fill:'rgba(26,12,46,.7)'});const g=c.createRadialGradient(x+TW/2,y+96,6,x+TW/2,y+70,80);g.addColorStop(0,'rgba(255,107,74,.36)');g.addColorStop(1,'rgba(255,107,74,0)');c.save();rr(x+2,y+2,TW-4,TH-4,13);c.clip();c.fillStyle=g;c.fillRect(x,y,TW,TH);c.restore();
   c.drawImage(Chrome.sculpture(n,108),x+20,y+2);txt(n,x+TW/2,y+133,24,TEXT,'center')});plate(tx(31),ty(31),TW,TH,14)});
 img('chosen',TW+28,TH+28,()=>{c.shadowColor=CORAL;c.shadowBlur=14;for(let i=0;i<2;i++){rr(16,16,TW-4,TH-4,13);c.strokeStyle='#ffd9b0';c.lineWidth=5;c.stroke()}c.shadowBlur=0;rr(16,16,TW-4,TH-4,13);c.strokeStyle='#fff';c.lineWidth=2;c.stroke()});
 MODELS.forEach((n,i)=>pic('chosen',tx(i)-14,ty(i)-14,TW+28,TH+28,null,[at('Model',i,31)]));MODELS.forEach((n,i)=>choose('Model',i,31,tx(i),ty(i),TW,TH));
 dial('Shape','Shape',tx(31)+TW/2,ty(31)+57,41,0,{z:22,lw:140});

 // ------------------------------------------------ VOICE
 newPage('VOICE',1,1,Q('Octave','Tune','Fine','Ring','Unison','Detune','Glide','Bend Range','Vib Rate','Vib Depth','Noise Amt','Shape','Chord','Key Scale','Voicing','Play'),()=>{sea({horizon:.5,sunY:-2,r:.02,dim:.75});
  const P=(n,x,y,w)=>{plate(x,y,w,290,18);title(n,x+22,y+44,27)};P('Tuning',30,16,604);P('Voices',650,16,600);P('Playing',30,322,366);P('Vibrato',412,322,410);P('Noise',838,322,412);
  for(const[n,y]of[['Chord',384],['Keys',456]]){plate(50,y,326,64,12);txt(n,68,y+41,25,SOFT,'left',{w:600});down(354,y+34,.8)}field('Type',862,424,176,92)});
 [['Octave','Octave',1],['Semitones','Tune',1],['Fine','Fine',1],['Ring out','Ring']].forEach(([n,p,bi],i)=>dial(p,n,112+i*146,162,54,0,{bi}));
 ['Poly','Mono','Legato'].forEach((n,i)=>button('voi'+i,n,'Voicing',i,3,842+i*132,32,122,58,26));[['Unison','Unison'],['Detune','Detune'],['Glide','Glide'],['Bend','Bend Range']].forEach(([n,p],i)=>dial(p,n,732+i*145,188,50,1));
 menu('Chord',54,388,318,56,0,TEXT);menu('Key Scale',54,460,318,56,0,TEXT);value('Chord',150,392,186,48,29,AMBER,'right');value('Key Scale',150,464,186,48,29,AMBER,'right');
 button('fwd','Forward','Play',0,2,50,532,158,62,26);button('rev','Reverse','Play',1,2,218,532,158,62,26);
 button('vib','ON','Vibrato',1,1,700,338,104,58,26,{off:'OFF'});dial('Vib Rate','Speed',520,478,58,0);dial('Vib Depth','Depth',706,478,58,0);
 button('noi','ON','Noise',1,1,1126,338,104,58,26,{off:'OFF'});fieldMenu('Noise Type',862,424,176,92);dial('Noise Amt','Amount',1136,482,58,1);

 // ------------------------------------------------ SUN: the filter
 newPage('SUN',2,0,Q('Cutoff','Resonance','Flt Drive','Env Amount','Flt Vel','Env Vel','Key>Decay','Filter LFO Dep','F.Attack','F.Decay','F.Sustain','F.Release','Filter','Slope','Shape','Volume'),()=>{sea({horizon:.34,sunY:-2,r:.02});
  const g=c.createLinearGradient(0,0,850,0);g.addColorStop(0,'rgba(12,4,26,.72)');g.addColorStop(1,'rgba(12,4,26,0)');c.fillStyle=g;c.fillRect(0,0,850,470);
  plate(858,16,392,592,18);plate(30,496,398,112);plate(444,496,398,112);txt('Cutoff',54,562,28,SOFT,'left',{w:600});txt('Resonance',468,562,28,SOFT,'left',{w:600});
  txt('dark',34,466,28);txt('bright',834,466,28,TEXT,'right');txt('ringing',434,44,28,TEXT,'center');txt('smooth',434,466,28,TEXT,'center');field('Filter',876,34,356,92)});
 img('sunpuck',212,212,()=>{const g=c.createRadialGradient(106,106,60,106,106,106);g.addColorStop(0,'rgba(255,140,80,.75)');g.addColorStop(1,'rgba(255,90,70,0)');c.fillStyle=g;c.fillRect(0,0,212,212);const d=c.createLinearGradient(0,38,0,174);d.addColorStop(0,'#fff0b8');d.addColorStop(.5,'#ff9e58');d.addColorStop(1,'#ff4f5e');c.fillStyle=d;c.beginPath();c.arc(106,106,68,0,7);c.fill();c.strokeStyle='rgba(255,255,255,.65)';c.lineWidth=2;c.stroke()});
 add({t:'xy',px:'Cutoff',py:'Resonance',img:'sunpuck',...box(30,16,812,464)});value('Cutoff',200,524,206,56,36,AMBER,'right');value('Resonance',616,524,204,56,36,AMBER,'right');
 fieldMenu('Filter',876,34,356,92);['6 dB','12 dB','24 dB'].forEach((n,i)=>button('slope'+i,n,'Slope',i,3,876+i*121,140,114,60,26));
 [['Drive','Flt Drive'],['Envelope','Env Amount',1],['Velocity','Flt Vel',1],['Env velocity','Env Vel'],['Key to decay','Key>Decay',1],['Wobble','Filter LFO Dep',1]].forEach(([n,p,bi],i)=>dial(p,n,926+i%3*128,284+(i/3|0)*182,i<6?46:46,i>2?1:0,{bi,nz:22,z:20}));

 // ------------------------------------------------ PEAKS: the envelopes as mountains of chrome
 const MW=86,MH=262;
 img('peak',MW,MH,i=>{const v=i/(FR-1),x=MW/2,b=MH-4,t=b-14-(MH-52)*v,q=rng(5);c.fillStyle='rgba(12,4,26,.5)';rr(3,3,MW-6,MH-6,12);c.fill();c.strokeStyle='rgba(223,232,255,.22)';c.lineWidth=1.5;c.stroke();
  c.save();rr(4,4,MW-8,MH-8,11);c.clip();const L=[[x,t]],R=[[x,t]];const n=6;for(let k=1;k<=n;k++){const u=k/n;L.push([x-(x+6)*u+(q()-.5)*9*(k<n),t+(b+6-t)*u]);R.push([x+(x+6)*u+(q()-.5)*9*(k<n),t+(b+6-t)*u])}
  const mid=[];for(let k=n;k>=0;k--){const u=k/n;mid.push([x+(k%2?7:-5)*u*1.4,t+(b+6-t)*u])}
  let g=c.createLinearGradient(0,t,0,b);[[0,'#ffffff'],[.28,'#c9d3ff'],[.5,'#8d86cc'],[.56,'#ffb27a'],[1,'#ff6b4a']].forEach(a=>g.addColorStop(...a));c.fillStyle=g;path([...L,...mid]);c.fill();
  g=c.createLinearGradient(0,t,0,b);[[0,'#cfd6ff'],[.3,'#5d549e'],[.52,'#2a1547'],[.6,'#8c2f55'],[1,'#3a1446']].forEach(a=>g.addColorStop(...a));c.fillStyle=g;path([...R,...mid]);c.fill();c.restore();
  bead(x,Math.max(14,t-2),10)},FR);
 const EN=[['Volume','',30],['Filter','F.',440],['Pitch','P.',850]];
 newPage('PEAKS',2,1,Q('Attack','Decay','Sustain','Release','F.Attack','F.Decay','F.Sustain','F.Release','P.Attack','P.Decay','P.Sustain','P.Release','P.Env Amt','Env Amount','Flt Vel','Vel Sens'),()=>{sea({horizon:.55,sunY:-2,r:.02,dim:.8});EN.forEach(([n,,x])=>{plate(x,16,400,592,18);title(n,x+22,62,29)})});
 EN.forEach(([n,p,x])=>{['Attack','Decay','Sustain','Release'].forEach((s,i)=>{const X=x+15+i*95;add({t:'knob',img:'peak',frames:FR,drag:'Vertical',param:p+s,...box(X,84,MW,MH)});value(p+s,X-4,348,MW+8,34,22,AMBER);label(s,X-6,380,MW+12,34,23,TEXT)});
  if(p!='P.')[['Attack','Atk '],['Decay','Dcy '],['Release','Rel ']].forEach(([s,q],i)=>dial(p?p+q+'Shp':q+'Shape',s+' curve',x+76+i*124,492,42,p?1:0,{bi:1,nz:21,z:20}));
  else dial('P.Env Amt','How far',x+116,490,58,0,{bi:1})});
 label('Zero: steady pitch.',1046,440,190,34,20,SOFT);label('Up starts sharp,',1046,474,190,34,20,SOFT);label('down starts flat.',1046,508,190,34,20,SOFT);

 // ------------------------------------------------ TIDES: the three LFOs
 const waves=[t=>Math.sin(t*12.566),t=>1-4*Math.abs((t*2+.25)%1-.5),t=>(t*2)%1<.5?1:-1,t=>2*((t*2)%1)-1,t=>1-2*((t*2)%1),t=>[.3,-.7,.9,-.2,.6,-1,.1,.8][Math.min(7,t*8|0)],t=>Math.sin(t*9)*.5+Math.sin(t*21+1)*.5],WAVES=['Sine','Triangle','Square','Rise','Fall','Random','Drift'];
 img('tide',364,112,k=>{const f=x=>44-waves[k](x/364)*30;c.save();rr(0,0,364,112,12);c.clip();c.fillStyle='rgba(12,4,26,.6)';c.fillRect(0,0,364,112);path([[0,112],...Array.from({length:183},(_,i)=>[i*2,f(i*2)]),[364,112]]);const g=c.createLinearGradient(0,10,0,112);[[0,'#e6ecff'],[.3,'#7f86cf'],[.5,'#3a2060'],[.62,'#ff8a5c'],[.8,'#8a2f5a'],[1,'#2a1040']].forEach(a=>g.addColorStop(...a));c.fillStyle=g;c.fill();
  c.beginPath();for(let x=0;x<=364;x+=1)c[x?'lineTo':'moveTo'](x,f(x));c.strokeStyle='#fff';c.lineWidth=3.5;c.stroke();txt(WAVES[k],350,102,24,'#fff','right');c.restore();c.beginPath()},7);
 const LF=[['Volume','Amp LFO ',30,0],['Pitch','Pitch LFO ',440,1],['Filter','Filter LFO ',850,0]];
 newPage('TIDES',3,0,Q(...LF.flatMap(([,p])=>[p+'Dep',p+'Rate',p+'Phase',p+'Fade'])),()=>{sea({horizon:.7,sunY:-2,r:.02,seed:3,dim:.85});LF.forEach(([n,,x])=>{plate(x,16,400,592,18);title(n,x+22,60,29)})});
 LF.forEach(([n,p,x],i)=>{follow('tide',p+'Wave',x+18,76);menu(p+'Wave',x+18,76,364,112,0,TEXT);dial(p+'Dep','Depth',x+106,274,56,i==1?1:0,{bi:i>0});
  const s=[at(p+'Sync',1,2)],u=[at(p+'Sync',0,2)];dial(p+'Rate','Speed',x+294,274,56,i==1?1:0,{when:u});pic('timefield',x+216,218,156,104,()=>field('Every',1,1,154,102),s);fieldMenu(p+'Div',x+216,218,156,104,AMBER,s);
  button('sync'+i,'IN TIME',p+'Sync',1,1,x+18,376,176,58,25,{off:'FREE SPEED'});button('trig'+i,'RUNS ON',p+'Trig',1,1,x+206,376,176,58,25,{off:'EACH NOTE'});
  dial(p+'Phase','Starts at',x+106,502,46,i==1?1:0);dial(p+'Fade','Fades in',x+294,502,46,i==1?1:0)});

 // ------------------------------------------------ PADS
 const icon=(k,x,y,z)=>{const e=z/100,T=a=>a.map(([u,v])=>[x+u*e,y+v*e]);c.save();c.lineJoin='round';c.lineCap='round';const g=c.createLinearGradient(0,y-50*e,0,y+50*e);[[0,'#fff'],[.4,'#b9c5f7'],[.5,'#6f63b4'],[.55,'#ff9a68'],[1,'#ffe3bd']].forEach(a=>g.addColorStop(...a));c.fillStyle=g;c.strokeStyle=g;c.lineWidth=11*e;c.shadowColor='rgba(20,4,40,.9)';c.shadowBlur=8;
  const up=(o,s)=>{path(T([[0,-34*s+o],[34,6*s+o],[14,6*s+o],[14,34*s+o],[-14,34*s+o],[-14,6*s+o],[-34,6*s+o]]));c.fill()};
  if(k==1){path(T([[8,-48],[-30,8],[-4,8],[-12,48],[32,-12],[4,-12]]));c.fill()}if(k==2)up(0,1.2);if(k==6)up(0,-1.2);
  if(k==3){const R=44*e,r=35*e,d=22*e,a=Math.acos((d*d+R*R-r*r)/(2*d*R)),b=Math.acos((d*d+r*r-R*R)/(2*d*r)),t=-.45;c.beginPath();c.arc(x,y,R,t+a,t-a+2*Math.PI);c.arc(x+Math.cos(t)*d,y+Math.sin(t)*d,r,t-Math.PI+b,t+Math.PI-b,true);c.fill()}
  if(k==4){c.beginPath();for(let i=0;i<=60;i++)c[i?'lineTo':'moveTo'](x+(i-30)*1.5*e,y-Math.sin(i/60*12.566)*26*e);c.stroke()}
  if(k==5){c.beginPath();c.arc(x,y,20*e,0,7);c.fill();for(let i=0;i<8;i++){const a=i*Math.PI/4;c.lineWidth=8*e;c.beginPath();c.moveTo(x+Math.cos(a)*31*e,y+Math.sin(a)*31*e);c.lineTo(x+Math.cos(a)*45*e,y+Math.sin(a)*45*e);c.stroke()}}
  if(k==7)txt('5',x,y+37*e,104*e,g,'center',{f:'Mich',w:400});
  if(k==8){c.lineWidth=9*e;c.beginPath();c.arc(x-16*e,y,27*e,0,7);c.stroke();rr(x-4*e,y-27*e,54*e*.95,54*e,4*e);c.stroke()}
  if(k==9){path(T([[-46,0],[-32,-24],[-18,24],[-4,-34],[10,34],[24,-24],[34,14],[46,0]]),false);c.lineWidth=9*e;c.stroke()}c.restore()};
 const PX=36,PY=24,PS=292,qx=i=>PX+i%2*(PS+4),qy=i=>PY+(i>>1)*(PS-2),CN=['Pad Top Left','Pad Top Right','Pad Low Left','Pad Low Right'];
 newPage('PADS',3,1,Q('','','','','Attack','Release','Shape','Volume'),()=>{sea({...NIGHTSEA,horizon:.3});rr(PX-12,PY-12,PS*2+28,PS*2+22,30);c.fillStyle='rgba(12,4,26,.7)';c.fill();
  CN.forEach((n,i)=>{const x=qx(i),y=qy(i);rr(x,y,PS,PS-6,22);const g=c.createLinearGradient(x,y,x,y+PS);g.addColorStop(0,'#4a2a6a');g.addColorStop(.5,'#2c1546');g.addColorStop(.52,'#5a2350');g.addColorStop(1,'#2a1040');c.fillStyle=g;c.fill();c.strokeStyle='rgba(223,232,255,.5)';c.lineWidth=2;c.stroke();down(x+PS-30,y+30,1)});
  title('Four corners',672,58,34);txt('Play the corners of an MPCe pad. Each one',672,102,26,TEXT,'left',{w:600});txt('bends the note its own way. Tap a corner',672,136,26,TEXT,'left',{w:600});txt('to choose what it does.',672,170,26,TEXT,'left',{w:600});
  plate(660,404,590,204,18);txt('Pads silent on this page?',684,448,27,AMBER);txt('MPE must also be on for the track: open the',684,488,25,TEXT,'left',{w:600});txt('track settings on the MPC and turn on MPE.',684,522,25,TEXT,'left',{w:600});txt('Pads without corners play as they always did.',684,574,25,SOFT,'left',{w:600})});
 img('lit',PS+30,PS+24,()=>{c.shadowColor=CORAL;c.shadowBlur=14;rr(15,15,PS,PS-6,22);const g=c.createLinearGradient(0,0,0,PS);g.addColorStop(0,'rgba(255,214,150,.55)');g.addColorStop(1,'rgba(255,107,74,.6)');c.fillStyle=g;c.fill();c.shadowBlur=0;c.strokeStyle='#fff';c.lineWidth=4;c.stroke()});
 img('cornericon',160,160,k=>icon(k,80,80,140),10);
 CN.forEach((n,i)=>{pic('lit',qx(i)-15,qy(i)-15,PS+30,PS+24,null,[at('Vis Corner',i+2,6)]);follow('cornericon',n,qx(i)+PS/2-80,qy(i)+36);menu(n,qx(i),qy(i),PS,PS-6,0,TEXT);value(n,qx(i)+10,qy(i)+206,PS-20,52,31,TEXT)});
 img('finger',72,72,()=>bead(36,36,20,AMBER));add({t:'xy',px:'Vis Pad X',py:'Vis Pad Y',img:'finger',...box(PX,PY,PS*2+4,PS*2-6),when:[['Vis Corner',2,5,6]],hidden:1});
 CN.forEach((n,i)=>menu(n,qx(i),qy(i),PS,PS-6,0,TEXT));
 button('padon','CORNERS ON','MPCe Pads',1,1,672,204,566,78,32,{off:'CORNERS OFF'});button('hit','STAY WHERE I HIT','Pad Style',0,2,672,304,276,74,26);button('slide','FOLLOW MY FINGER','Pad Style',1,2,962,304,276,74,26);

 // ------------------------------------------------ CABLES
 const SRC=['Mod wheel','Velocity','Key','Pressure','Pad across','Pad up','Chance','Slow wave','Beat wave'],DST=['Cutoff','Resonance','Shape','Pitch','Vibrato','Noise','Level','Pan','Drive','Reverb'];
 const CY=62,CH=546,sy=i=>30+i*61,dy=i=>27+i*54.6,ry=k=>43+k*92,JW=116;
 newPage('CABLES',3,2,Q(...[1,2,3,4,5,6].map(i=>`Cable ${i} Amount`)),()=>{sea({...NIGHTSEA,horizon:.45});title('Plug a mover into the sound',30,44,29);txt('Drag the middle for how much',1250,42,25,SOFT,'right',{w:600});
  const jack=(x,y)=>{const g=c.createRadialGradient(x-3,y-4,1,x,y,15);g.addColorStop(0,'#fff');g.addColorStop(.6,'#8a84c4');g.addColorStop(1,'#ffcfa0');c.fillStyle=g;c.beginPath();c.arc(x,y,15,0,7);c.fill();c.fillStyle='#0c041a';c.beginPath();c.arc(x,y,8,0,7);c.fill()};
  plate(24,CY,176,CH,16);plate(1080,CY,176,CH,16);SRC.forEach((n,i)=>{txt(n,158,CY+sy(i)+8,24,TEXT,'right');jack(182,CY+sy(i))});DST.forEach((n,i)=>{txt(n,1122,CY+dy(i)+8,24,TEXT);jack(1098,CY+dy(i))});
  for(let k=0;k<6;k++){const y=CY+ry(k)-42;plate(304,y,672,84,14);c.fillStyle=CABLE[k];rr(304,y+16,7,52,3);c.fill();rr(969,y+16,7,52,3);c.fill();down(496,y+44,.8);down(950,y+44,.8)}});
 const rope=(x0,y0,x1,y1,col)=>{const sag=26,d=()=>{c.beginPath();c.moveTo(x0,y0);c.bezierCurveTo(x0+52,y0+sag,x1-52,y1+sag,x1,y1);c.stroke()};c.save();c.lineCap='round';c.shadowColor='rgba(8,2,20,.9)';c.shadowBlur=6;c.strokeStyle=mix(col,'#1a0b2c',.55);c.lineWidth=11;d();c.shadowBlur=0;c.strokeStyle=col;c.lineWidth=7;d();c.translate(0,-1.8);c.strokeStyle='rgba(255,255,255,.7)';c.lineWidth=2;d();c.restore();bead(x0,y0,8,col);bead(x1,y1,8,col)};
 for(let k=0;k<6;k++){img('from'+k,JW+24,CH,i=>{if(i)rope(12,sy(i-1),JW+10,ry(k),CABLE[k])},10);img('to'+k,JW+24,CH,i=>{if(i)rope(12,ry(k),JW+10,dy(i-1),CABLE[k])},11);follow('from'+k,`Cable ${k+1} From`,172,CY);follow('to'+k,`Cable ${k+1} To`,968,CY)}
 img('much',200,56,i=>{const v=(i/(FR-1)-.5)*2,m=100,y=30,x=m+v*78;c.lineCap='round';c.strokeStyle='#38214f';c.lineWidth=12;c.beginPath();c.moveTo(18,y);c.lineTo(182,y);c.stroke();if(Math.abs(v)>.01){c.strokeStyle=v<0?ice(182,0,18,0):sunset(18,0,182,0);c.lineWidth=9;c.beginPath();c.moveTo(m,y);c.lineTo(x,y);c.stroke()}c.fillStyle=SOFT;c.fillRect(m-1,y-14,2,28);bead(x,y,12,v<0?ICE:CORAL)},FR);
 for(let k=0;k<6;k++){const y=CY+ry(k)-42,n=`Cable ${k+1} `;menu(n+'From',318,y+2,196,80,29,TEXT,'left');add({t:'knob',img:'much',frames:FR,drag:'Horizontal',param:n+'Amount',...box(540,y+2,200,56)});value(n+'Amount',580,y+50,120,32,24,AMBER);menu(n+'To',762,y+2,208,80,29,TEXT,'left')}

 // ------------------------------------------------ ARP: the night skyline
 const CW=74,cx=i=>48+i*CW,TOW=64,THT=236,AY=112;
 const tower=(top,seed,lit)=>{const q=rng(seed),x=5,w=TOW-10;const g=c.createLinearGradient(x,0,x+w,0);[[0,'#cfd8ff'],[.12,'#6a5fae'],[.45,'#2c1748'],[.8,'#4a2a6a'],[1,'#ff9a68']].forEach(a=>g.addColorStop(...a));c.fillStyle=g;c.fillRect(x,top,w,THT-top);for(let y=top+12;y<THT-6;y+=14)for(let u=0;u<4;u++){c.fillStyle=q()>.36?mix(AMBER,'#ffe9b8',q()):'rgba(12,4,26,.8)';c.fillRect(x+7+u*11,y,7,8)}c.fillStyle='#fff';c.fillRect(x,top,w,3)};
 const lane=(name,n,f)=>img(name,TOW,THT,k=>{c.fillStyle='rgba(12,4,26,.42)';c.fillRect(2,0,TOW-4,THT);f(k)},n);
 lane('tvel',FR,k=>{const v=k/(FR-1),t=THT-8-v*(THT-40);tower(t,9,1);if(v>0){c.strokeStyle='#dfe8ff';c.lineWidth=2;c.beginPath();c.moveTo(32,t);c.lineTo(32,t-16);c.stroke()}bead(32,Math.max(12,t-18),6)});
 const around=(name,n,half,sign)=>lane(name,n,k=>{const v=k-half,m=THT/2,s=(THT/2-36)/half,y=m-v*s;c.fillStyle='rgba(223,232,255,.35)';c.fillRect(2,m-1,TOW-4,2);if(v){const a=Math.min(m,y),b=Math.max(m,y);c.save();c.beginPath();c.rect(0,a,TOW,b-a);c.clip();if(v>0)tower(y,9);else{c.translate(0,b+a);c.scale(1,-1);c.translate(0,0);tower(a,9)}c.restore()}bead(32,y,8,v<0?ICE:CORAL);txt((v>0?'+':'')+v,32,v>=0?y-13:y+31,25,'#fff','center')});
 around('toct',7,3);around('tsemi',25,12);lane('tlen',16,k=>{const n=k+1,s=(THT-46)/16;for(let i=0;i<16;i++){c.fillStyle=i<n?mix(CORAL,'#ffe0a0',i/16):'rgba(223,232,255,.12)';rr(8,THT-8-(i+1)*s,TOW-16,s-3,3);c.fill()}txt(n,32,THT-14-n*s,25,'#fff','center')});
 newPage('ARP',4,0,Q('Arp Steps','Arp Loop','Arp Octaves','Arp Length','Arp Swing','Arp Strum','Arp Rate','Arp Mode'),()=>{sea({...NIGHTSEA,horizon:.27});shade(.22);
  field('Direction',344,14,220,82);field('Speed',578,14,180,82);plate(30,AY-6,1220,316,16,{fill:'rgba(20,9,36,.5)'});plate(436,440,814,170,18)});
 button('arpon','ARP ON','Arp',1,1,30,14,168,82,29,{off:'ARP OFF'});button('ahold','HOLD','Arp Hold',1,1,210,14,122,82,27);fieldMenu('Arp Mode',344,14,220,82);fieldMenu('Arp Rate',578,14,180,82);
 button('av0','STEPS 1-16','Arp View',0,2,772,14,232,82,27);button('av1','STEPS 17-32','Arp View',1,2,1018,14,232,82,27);
 const lamp=()=>{const g=c.createLinearGradient(0,0,0,310);g.addColorStop(0,'rgba(255,240,200,.75)');g.addColorStop(1,'rgba(255,150,90,.18)');c.fillStyle=g;rr(0,0,CW,310,8);c.fill()};
 for(const on of[0,1])img('win'+on,TOW,58,()=>{if(on){slab(3,3,TOW-6,52,10,3)}else{plate(3,3,TOW-6,52,10)}});
 const VW=['Velocity','Octave','Semitone','Length'],ST=['tvel','toct','tsemi','tlen'],PN=['Vel','Oct','Semi','Len'];
 for(let i=0;i<32;i++){const x=cx(i%16),v=at('Arp View',i>>4,2),n=i+1;pic('lamp',x-5,AY-3,CW,310,lamp,[v,at('Arp',1,2),at('Arp Step',i,32)]);
  PN.forEach((p,l)=>add({t:'knob',img:ST[l],frames:images.get(ST[l]).frames,drag:'Vertical',param:`Arp ${p} ${n}`,...box(x,AY,TOW,THT),when:[v,at('Arp Lane',l,4)]}));
  add({t:'button',img:'win1',off:'win0',step:1,count:1,param:`Arp On ${n}`,...box(x,AY+THT+6,TOW,58),when:[v]});label(String(n),x,AY+THT+12,TOW,46,23,SOFT,'centre',[v,at(`Arp On ${n}`,0,2)]);label(String(n),x,AY+THT+12,TOW,46,23,INK,'centre',[v,at(`Arp On ${n}`,1,2)]);
  if(i)pic('beyond',x-3,AY-2,CW-4,308,()=>{c.fillStyle='rgba(14,5,28,.68)';rr(0,0,CW-4,308,8);c.fill()},[v,['Arp Steps',0,i-1,32]])}
 for(let i=0;i<32;i++)toggle(`Arp On ${i+1}`,cx(i%16),AY+THT+6,TOW,58,[at('Arp View',i>>4,2)]);
 label('Turn up Steps to play these',340,AY+140,600,46,30,AMBER,'centre',[at('Arp View',1,2),['Arp Steps',0,15,32]]);
 VW.forEach((n,i)=>button('lane'+i,n,'Arp Lane',i,4,30+i%2*200,440+(i>>1)*88,188,82,27));
 [['Steps','Arp Steps'],['Loop to','Arp Loop'],['Octaves','Arp Octaves'],['Length','Arp Length'],['Swing','Arp Swing'],['Strum','Arp Strum']].forEach(([n,p],i)=>dial(p,n,504+i*135,506,46,i>2?1:0));

 // ------------------------------------------------ GATE: lights and their reflections
 const GY=118,GH=140;
 const beam=(on,up,dimmed)=>{const h=GH;c.save();if(!up){c.translate(0,h);c.scale(1,-1)}if(on){c.globalAlpha=dimmed?.55:1;const g=c.createLinearGradient(0,0,0,h);[[0,'#ffffff'],[.3,'#cdd6ff'],[.55,'#ffb27a'],[1,'#ff6b4a']].forEach(a=>g.addColorStop(...a));c.shadowColor=CORAL;c.shadowBlur=dimmed?0:8;c.fillStyle=g;rr(8,8,TOW-16,h-8,[10,10,0,0]);c.fill();c.shadowBlur=0;c.fillStyle='rgba(255,255,255,.5)';c.fillRect(14,16,6,h-20)}else{rr(8,h-34,TOW-16,34,[8,8,0,0]);c.fillStyle='rgba(20,9,36,.8)';c.fill();c.strokeStyle='rgba(223,232,255,.45)';c.lineWidth=1.8;c.stroke()}c.restore()};
 for(const on of[0,1]){img('gup'+on,TOW,GH,()=>beam(on,1));img('gdn'+on,TOW,GH,()=>beam(on,0));img('gre'+on,TOW,GH,()=>beam(on,0,1))}
 newPage('GATE',4,1,Q('Gate Steps','Gate Loop','Gate Mix','Gate Smooth','Gate Width','Gate Swing','Gate Rate',''),()=>{sea({horizon:1-(GY+GH)/H,sunY:-2,r:.02,dim:.7});shade(.18);field('Speed',578,14,180,82);plate(30,GY-14,1220,GH*2+28,16,{fill:'rgba(20,9,36,.42)'});c.fillStyle='rgba(255,217,176,.8)';c.fillRect(34,GY+GH-1,1212,2);plate(30,440,1220,170,18)});
 button('gateon','GATE ON','Gate',1,1,30,14,168,82,28,{off:'GATE OFF'});button('ghold','HOLD','Gate Hold',1,1,210,14,122,82,27);button('gster','LEFT + RIGHT','Gate Stereo',1,1,344,14,220,82,26,{off:'MIRRORED'});fieldMenu('Gate Rate',578,14,180,82);
 button('gv0','STEPS 1-16','Gate View',0,2,772,14,232,82,27);button('gv1','STEPS 17-32','Gate View',1,2,1018,14,232,82,27);
 for(let i=0;i<32;i++){const x=cx(i%16),v=at('Gate View',i>>4,2),n=i+1,B=(a,p,y,w)=>add({t:'button',img:a+1,off:a+0,step:1,count:1,param:p,...box(x,y,TOW,GH),when:w});
  pic('glamp',x-5,GY-10,CW,GH*2+20,()=>{const g=c.createLinearGradient(0,0,0,300);g.addColorStop(0,'rgba(255,240,200,.2)');g.addColorStop(.5,'rgba(255,240,200,.75)');g.addColorStop(1,'rgba(255,240,200,.2)');c.fillStyle=g;rr(0,0,CW,300,8);c.fill()},[v,at('Gate',1,2),at('Gate Step',i,32)]);
  B('gup',`Gate L ${n}`,GY,[v]);B('gdn',`Gate R ${n}`,GY+GH,[v,at('Gate Stereo',1,2)]);B('gre',`Gate L ${n}`,GY+GH,[v,at('Gate Stereo',0,2)]);
  if(i)pic('gbeyond',x-3,GY-8,CW-4,GH*2+16,()=>{c.fillStyle='rgba(14,5,28,.68)';rr(0,0,CW-4,GH*2+16,8);c.fill()},[v,['Gate Steps',0,i-1,32]])}
 label('Turn up Steps to play these',340,GY+118,600,46,30,AMBER,'centre',[at('Gate View',1,2),['Gate Steps',0,15,32]]);
 for(let i=0;i<32;i++){const x=cx(i%16),v=at('Gate View',i>>4,2),n=i+1;toggle(`Gate L ${n}`,x,GY,TOW,GH,[v]);toggle(`Gate R ${n}`,x,GY+GH,TOW,GH,[v,at('Gate Stereo',1,2)]);toggle(`Gate L ${n}`,x,GY+GH,TOW,GH,[v,at('Gate Stereo',0,2)])}
 [['Steps','Gate Steps'],['Loop to','Gate Loop'],['Mix','Gate Mix'],['Smooth','Gate Smooth'],['Width','Gate Width'],['Swing','Gate Swing']].forEach(([n,p],i)=>dial(p,n,132+i*203,506,46,i>1?1:0));

 // ------------------------------------------------ FX: six sculptures on the horizon
 const fxx=i=>30+i*204.6,FW=196;
 newPage('FX',5,0,Q('Bits','Chorus Wet','Delay Wet','Dist Wet','High Gain','Phaser Wet','Reverb Wet','Rev Size','Crush Rate','Chorus Rate','Feedback','Threshold','Low Gain','Phaser Rate','Rev Decay','Volume'),()=>{sea({horizon:.68,sunY:.13,r:.19});c.strokeStyle='rgba(255,217,176,.5)';c.lineWidth=2;c.setLineDash([2,9]);c.beginPath();c.moveTo(30,110);c.lineTo(1250,110);c.stroke();c.setLineDash([]);for(let i=0;i<6;i++){plate(fxx(i),190,FW,62,12);down(fxx(i)+FW-22,222,.8)}plate(30,272,1220,336,18)});
 img('fxhalo',FW+20,178,()=>{const g=c.createRadialGradient(108,88,20,108,88,88);g.addColorStop(0,'rgba(255,226,170,.8)');g.addColorStop(.6,'rgba(255,130,80,.35)');g.addColorStop(1,'rgba(255,107,74,0)');c.fillStyle=g;c.fillRect(0,0,FW+20,178)});
 img('fxframe',FW+16,78,()=>{c.shadowColor=CORAL;c.shadowBlur=8;rr(9,9,FW-2,60,12);c.strokeStyle='#ffe3bd';c.lineWidth=4;c.stroke()});
 img('fxsculpt',164,164,k=>{if(k)c.drawImage(Chrome.sculpture('fx'+FX[k],164),0,0);else{c.setLineDash([4,10]);c.strokeStyle='rgba(223,232,255,.6)';c.lineWidth=3;c.beginPath();c.arc(82,88,46,0,7);c.stroke();c.setLineDash([]);c.strokeStyle=CHROME;c.lineWidth=5;c.lineCap='round';c.beginPath();c.moveTo(82,70);c.lineTo(82,106);c.moveTo(64,88);c.lineTo(100,88);c.stroke()}},8);
 for(let i=0;i<6;i++){const v=[at('FX View',i,6)],x=fxx(i);pic('fxhalo',x-10,8,FW+20,178,null,v);pic('fxframe',x-8,182,FW+16,78,null,v);follow('fxsculpt',`FX Slot ${i+1}`,x+16,16);
  pic('bypassed',x+16,16,164,164,()=>{c.fillStyle='rgba(20,9,36,.62)';c.beginPath();c.arc(82,86,74,0,7);c.fill();rr(28,68,108,38,10);c.fillStyle='rgba(12,4,26,.9)';c.fill();txt('SKIPPED',82,95,24,AMBER,'center')},[at(`Bypass ${i+1}`,1,2)])}
 for(let i=0;i<6;i++){const x=fxx(i);choose('FX View',i,6,x,6,FW,182);menu(`FX Slot ${i+1}`,x+2,192,FW-4,58,27,TEXT,'left')}
 const V='Vis FX',ED=[[],[['Bits','Bits'],['Rate','Crush Rate'],['Wet','Crush Wet'],['Dry','Crush Dry']],[['Speed','Chorus Rate'],['Delay','Chorus Delay'],['Width','Chorus Width'],['Wet','Chorus Wet'],['Dry','Chorus Dry']],[['Feedback','Feedback'],['Low cut','Delay LoCut'],['High cut','Delay HiCut'],['Wet','Delay Wet'],['Dry','Delay Dry']],[['Threshold','Threshold'],['Feedback','Dist Feedback'],['Wet','Dist Wet'],['Dry','Dist Dry']],[['Low freq','Low Freq'],['Low','Low Gain'],['Mid','Mid Gain'],['High','High Gain'],['High freq','High Freq'],['Wet','EQ Wet'],['Dry','EQ Dry']],[['Speed','Phaser Rate'],['Feedback','Phaser Fb'],['Spread','Phaser Spread'],['Wet','Phaser Wet'],['Dry','Phaser Dry']],[['Size','Rev Size'],['Decay','Rev Decay'],['Predelay','Predelay'],['Damping','Damping'],['Density','Density'],['Low cut','Rev LoCut'],['Bandwidth','Bandwidth'],['Early','Early Mix'],['Wet','Reverb Wet'],['Dry','Reverb Dry']]];
 ED.forEach((d,t)=>{const v=[at(V,t,8)];if(!t)return;pic('fxname'+t,48,284,300,62,()=>title(FX[t],6,42,30,'left',290),v);
  const two=d.length>5&&t==7,per=two?5:d.length,x0=t==3||two?476:380,gap=(1166-x0)/(per-1);d.forEach(([n,p],i)=>{const wd=/Wet|Dry/.test(n);if(two)dial(p,n,x0+i%5*gap,352+(i/5|0)*152,44,wd?1:0,{when:v});else dial(p,n,x0+i*gap,430,d.length>5?50:60,wd?1:0,{when:v})})});
 {const v=[at(V,3,8)];pic('dlfields',52,356,336,238,()=>{plate(1,1,334,74,12);txt('Kind',20,46,25,SOFT,'left',{w:600});down(310,40,.8);field('Left',1,82,164,94);field('Right',171,82,164,94)},v);menu('Delay Mode',56,360,328,66,0,TEXT,'centre',v);value('Delay Mode',150,370,190,48,29,AMBER,'right',v);fieldMenu('Delay L',53,438,164,94,AMBER,v);fieldMenu('Delay R',223,438,164,94,AMBER,v)}
 label('Tap a name to put an effect there.',240,400,800,60,34,TEXT,'centre',[at(V,0,8)]);label('Sound travels from left to right.',240,456,800,50,27,SOFT,'centre',[at(V,0,8)]);
 for(let i=0;i<6;i++)button('skip','SKIPPED',`Bypass ${i+1}`,1,1,52,544,164,54,24,{off:'SKIP IT',when:[at('FX View',i,6),[V,1,7,8]]});
 button('fxall','ALL FX ON','FX',1,1,228,544,164,54,24,{off:'ALL FX OFF'});

 // ------------------------------------------------ POLISH
 newPage('POLISH',5,1,Q('Drive Amt','Shine Amt','Width','Stereo Dly','Volume','Level','Pan','Vel Sens'),()=>{sea({horizon:.5,sunY:-2,r:.02,dim:.85});const P=(n,x,y,w)=>{plate(x,y,w,290,18);title(n,x+22,y+48,29)};P('Drive',30,16,296);P('Shine',342,16,296);P('Stereo',654,16,596);P('Output',30,322,1220)});
 const sw=(id,p,x)=>button(id,'ON',p,1,1,x,34,96,58,26,{off:'OFF'});
 sw('drv','Drive',212);sw('shn','Shine',524);sw('ste','Stereo',1136);
 dial('Drive Amt','Amount',178,184,70,0);dial('Shine Amt','Dull to bright',490,184,70,1,{bi:1});dial('Width','Width',820,184,70,0);dial('Stereo Dly','Offset',1066,184,70,1);
 [['Volume','Volume',0],['Sound level','Level',0],['Left to right','Pan',1,1],['Touch','Vel Sens',1]].forEach(([n,p,k,bi],i)=>dial(p,n,236+i*270,480,72,k,{bi}));
}

// pictures for the MPC's browser
function defineThumbnails(){
 thumb('mpc-tile-270x110',270,110,()=>{c.drawImage(Chrome.sea(540,220,{horizon:.36,sunY:.2,r:.3,sun:.76}),0,0,270,110);c.drawImage(Chrome.sculpture('Supersaw',220),160,2,96,96);txt('ECHOSCAPE',12,24,13,AMBER);title('Chrome',11,58,25);title('Horizon',11,88,25)});
 thumb('mpc-track-64',64,64,()=>{c.beginPath();c.arc(32,32,32,0,7);c.clip();c.drawImage(Chrome.sea(256,256,{horizon:.4,sunY:.16,r:.3}),0,0,64,64);c.drawImage(Chrome.sculpture('Supersaw',192),6,4,52,52);c.shadowColor='#1a0b2c';c.shadowBlur=6;c.fillStyle='#fff';path([[24,19],[46,32],[24,45]]);c.fill();c.fill()})}
