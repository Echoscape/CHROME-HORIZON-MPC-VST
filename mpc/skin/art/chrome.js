// The 3D part of the artwork: chrome sculptures, one for each sound, and the liquid chrome sea, lit by one sunset.
import * as T from 'three';
import {RoundedBoxGeometry} from './three/RoundedBoxGeometry.js';

// ---------------------------------------------------------------- the sunset every surface mirrors
const SKY=[[0,'#0d0a2e'],[.16,'#2b2470'],[.29,'#8f8fe0'],[.37,'#eef2ff'],[.42,'#ffe2c4'],[.462,'#ffb04a'],[.488,'#ff6a45'],[.4995,'#c22a5c']];
const SEA=[[.5005,'#12051c'],[.53,'#2a0b34'],[.6,'#7a1f52'],[.7,'#ff7d56'],[.78,'#ffd9a8'],[.86,'#a4508f'],[1,'#160a2a']];
function envCanvas(sun=1){const k=document.createElement('canvas');k.width=2048;k.height=1024;const c=k.getContext('2d'),g=c.createLinearGradient(0,0,0,1024);
 for(const[p,q]of[...SKY,...SEA])g.addColorStop(p,q);c.fillStyle=g;c.fillRect(0,0,2048,1024);
 // soft boxes of light, as in an airbrush studio picture
 const blob=(x,y,w,h,col,a)=>{c.save();c.globalAlpha=a;c.filter='blur(22px)';c.fillStyle=col;c.beginPath();c.ellipse(x,y,w,h,0,0,7);c.fill();c.restore()};
 blob(420,230,190,60,'#ffffff',.9);blob(1500,190,260,46,'#cfe0ff',.85);blob(960,120,120,36,'#fff',.6);
 if(sun){blob(1024,440,230,120,'#ffd27a',.8);blob(1024,452,70,62,'#fff8e2',1)}
 blob(200,452,300,20,'#fff0d8',.7);blob(1800,452,300,20,'#fff0d8',.7);return k}
let R,env,sculptEnv;
function start(){if(R)return;R=new T.WebGLRenderer({antialias:true,alpha:true,preserveDrawingBuffer:true});R.toneMapping=T.NoToneMapping;R.outputColorSpace=T.SRGBColorSpace;
 const tex=new T.CanvasTexture(envCanvas());tex.mapping=T.EquirectangularReflectionMapping;tex.colorSpace=T.SRGBColorSpace;env=tex;
 sculptEnv=new T.PMREMGenerator(R).fromEquirectangular(tex).texture}
const M=(o={})=>new T.MeshStandardMaterial({color:'#ffffff',metalness:1,roughness:.07,envMap:sculptEnv,envMapIntensity:1.12,...o});

// ---------------------------------------------------------------- building blocks
const V=(x,y,z=0)=>new T.Vector3(x,y,z),PI=Math.PI;
const mesh=(g,m)=>new T.Mesh(g,m||M());
const group=(...a)=>{const g=new T.Group();a.flat().forEach(o=>g.add(o));return g};
const put=(o,x=0,y=0,z=0,rx=0,ry=0,rz=0,s=1)=>{o.position.set(x,y,z);o.rotation.set(rx,ry,rz);o.scale.setScalar(s);return o};
const slab=(w,h,d,r=.06)=>mesh(new RoundedBoxGeometry(w,h,d,6,Math.min(r,w/2,h/2,d/2)));
const ball=r=>mesh(new T.SphereGeometry(r,96,64));
const rod=(r,h,r2=r)=>mesh(new T.CylinderGeometry(r,r2,h,72,1));
const ring=(r,t)=>mesh(new T.TorusGeometry(r,t,40,140));
const tube=(pts,r,closed=false,n=400)=>mesh(new T.TubeGeometry(new T.CatmullRomCurve3(pts,closed,'catmullrom',.5),n,r,32,closed));
const lathe=(p,n=140)=>{const c=new T.CatmullRomCurve3(p.map(q=>V(q[0],q[1])),false,'centripetal');const m=mesh(new T.LatheGeometry(c.getPoints(160).map(q=>new T.Vector2(Math.max(0,q.x),q.y)),n));m.material.side=T.DoubleSide;return m};
// a flat outline blown up to thick, soft-edged metal
function plump(shape,d=.34,b=.09,holes=[]){const s=shape instanceof T.Shape?shape:new T.Shape(shape.map(p=>new T.Vector2(...p)));s.holes.push(...holes);
 const g=new T.ExtrudeGeometry(s,{depth:d,bevelEnabled:true,bevelThickness:b,bevelSize:b,bevelSegments:12,curveSegments:48,steps:1});g.translate(0,0,-d/2);return mesh(g)}
// a line made of thick ribbon, for the wave shapes
function ribbon(pts,w=.17,d=.62){const L=[],Q=[];pts.forEach((p,i)=>{const a=pts[Math.max(0,i-1)],b=pts[Math.min(pts.length-1,i+1)],n1=norm(a,p),n2=norm(p,b);let n=[n1[0]+n2[0],n1[1]+n2[1]];const l=Math.hypot(...n)||1;n=[n[0]/l,n[1]/l];const k=w/Math.max(.35,n[0]*(n1[0]||n2[0])+n[1]*(n1[1]||n2[1]));L.push([p[0]+n[0]*k,p[1]+n[1]*k]);Q.push([p[0]-n[0]*k,p[1]-n[1]*k])});return plump([...L,...Q.reverse()],d,.06)}
const norm=(a,b)=>{const x=b[0]-a[0],y=b[1]-a[1],l=Math.hypot(x,y);return l?[-y/l,x/l]:[0,0]};
const voxels=(rows,s=.25)=>group(rows.flatMap((r,j)=>[...r].flatMap((q,i)=>q==='#'?[put(slab(s*.95,s*.95,s*1.7,.05),(i-(r.length-1)/2)*s,((rows.length-1)/2-j)*s,0)]:[])));

// ---------------------------------------------------------------- the 31 sculptures, in the order of the plugin's Model list
const SCULPT={
 Supersaw:()=>group([0,1,2,3,4,5,6].map(i=>{const a=(i-3)*.30;return put(plump([[-.09,0],[.62,0],[-.09,2.15]],.10,.045),Math.sin(a)*.62,-1.05+Math.cos(a)*.18,-Math.abs(i-3)*.17,0,-.12*(i-3),-a)})),
 Saw:()=>ribbon([[-1.35,-.75],[-.45,.8],[-.45,-.75],[.45,.8],[.45,-.75],[1.35,.8]].map(p=>p),.13,.6),
 Square:()=>ribbon([[-1.35,-.7],[-.9,-.7],[-.9,.7],[0,.7],[0,-.7],[.9,-.7],[.9,.7],[1.35,.7]],.15,.6),
 'Chip Pulse':()=>voxels(['..#.....#..','...#...#...','..#######..','.##.###.##.','###########','#.#######.#','#.#.....#.#','...##.##...'],.25),
 'Chip Tri':()=>voxels(['.....#.....','....###....','...#####...','..###.###..','.###...###.','###########'],.26),
 SID:()=>{const g=group(slab(2.5,1.25,.42,.09));for(let i=0;i<7;i++)for(const s of[-1,1])g.add(put(slab(.16,.42,.12,.04),-1.02+i*.34,s*.8,-.1));g.add(put(ring(.13,.045),-.98,0,.22));g.add(put(slab(1.3,.16,.08,.04),.25,.12,.22));g.add(put(slab(.8,.16,.08,.04),0,-.2,.22));return g},
 Sine:()=>tube([...Array(41)].map((_,i)=>V(-1.4+i*.07,Math.sin(i/40*PI*2.98-.1)*.82,0)),.2),
 Triangle:()=>group([0,1,2].map(i=>{const a=i*PI*2/3+PI/2,b=a+PI*2/3,p=V(Math.cos(a)*1.25,Math.sin(a)*1.25),q=V(Math.cos(b)*1.25,Math.sin(b)*1.25),m=slab(p.distanceTo(q)+.34,.34,.5,.12);m.position.copy(p).add(q).multiplyScalar(.5);m.rotation.z=Math.atan2(q.y-p.y,q.x-p.x);return m})),
 'FM Bell':()=>group(lathe([[0,1.0],[.28,.98],[.5,.8],[.6,.4],[.68,0],[.82,-.38],[1.12,-.72],[1.14,-.8],[1.02,-.8],[.7,-.45],[.5,0],[.4,.6]]),put(ring(.2,.075),0,1.2,0),put(ball(.25),0,-.86,0)),
 'FM Keys':()=>group(tube([V(-.42,1.3),V(-.42,.5),V(-.42,0),V(-.3,-.34),V(0,-.48),V(.3,-.34),V(.42,0),V(.42,.5),V(.42,1.3)],.15),put(ball(.15),-.42,1.3),put(ball(.15),.42,1.3),put(rod(.13,.85),0,-.88),put(ball(.24),0,-1.32)),
 'FM Bass':()=>group([0,1,2,3,4].map(i=>put(lathe([[0,.17],[.95-i*.17,.17],[1.1-i*.17,0],[.95-i*.17,-.17],[0,-.17]]),0,-.85+i*.42,0))),
 Pluck:()=>{const s=new T.Shape();s.moveTo(0,-1.2);s.bezierCurveTo(-.55,-.75,-1.15,.1,-1.05,.62);s.bezierCurveTo(-.95,1.05,.95,1.05,1.05,.62);s.bezierCurveTo(1.15,.1,.55,-.75,0,-1.2);const h=new T.Path();h.absarc(0,.28,.26,0,PI*2,true);return plump(s,.16,.13,[h])},
 Organ:()=>group([1.15,1.6,2.05,2.4,2.05,1.6,1.15].map((h,i)=>{const x=(i-3)*.4;return group(put(rod(.17,h),x,-1.0+h/2,0),put(rod(.17,.32,.05),x,-1.16,0),put(slab(.17,.1,.1,.03),x,-.72,.16),put(ring(.15,.035),x,-1+h,0,PI/2))})),
 Strings:()=>{const s=new T.Shape();s.moveTo(0,.62);s.bezierCurveTo(.45,.68,.62,.42,.5,.16);s.bezierCurveTo(.42,.02,.36,-.08,.5,-.22);s.bezierCurveTo(.92,-.55,.72,-1.25,0,-1.22);s.bezierCurveTo(-.72,-1.25,-.92,-.55,-.5,-.22);s.bezierCurveTo(-.36,-.08,-.42,.02,-.5,.16);s.bezierCurveTo(-.62,.42,-.45,.68,0,.62);
  return group(plump(s,.2,.1),put(slab(.17,1.35,.13,.04),0,.75,.2),put(tube([V(0,1.4,.2),V(0,1.55,.16),V(0,1.62,.02),V(0,1.54,-.08)],.075,false,60),0,0,0),put(slab(.42,.07,.12,.03),0,-.45,.3),[-1,1].map(q=>put(slab(.06,.42,.05,.02),q*.29,-.32,.21,0,0,q*.18)),put(slab(.055,2.6,.055,.02),.72,.12,.5,0,0,-.42))},
 Choir:()=>group([[-.78,.86],[.78,.86],[0,1.12]].map(([x,k],i)=>put(group(lathe([[0,.62],[.16,.56],[.3,.28],[.42,-.3],[.56,-.98],[.5,-1.06],[0,-1.06]]),put(ball(.3),0,.86,0),put(ring(.1,.045),0,.84,.27)),x,0,i==2?.35:-.2,0,0,0,k))),
 Brass:()=>group(put(lathe([[.1,1.5],[.11,.7],[.14,.1],[.22,-.3],[.42,-.62],[.86,-.84],[.9,-.88],[.8,-.86],[.36,-.6],[.1,0]]),.35,0,0,0,0,PI/2+.0),tube([V(-1.1,0),V(-1.3,-.18),V(-1.2,-.5),V(-.6,-.55),V(.1,-.55),V(.3,-.32),V(.12,-.06)],.095),[0,1,2].map(i=>group(put(rod(.125,.72),-.62+i*.3,-.25,0),put(rod(.05,.3),-.62+i*.3,.22,0),put(ball(.09),-.62+i*.3,.38,0)))),
 Reese:()=>mesh(new T.TorusKnotGeometry(.78,.27,420,48,2,3)),
 Sub:()=>ball(1.18),
 Piano:()=>{const s=new T.Shape();s.moveTo(-1.15,-.85);s.lineTo(1.1,-.85);s.lineTo(1.1,.05);s.bezierCurveTo(1.05,.5,.55,.35,.3,.65);s.bezierCurveTo(.05,1.05,-.3,1.3,-.8,1.25);s.bezierCurveTo(-1.1,1.2,-1.15,1,-1.15,.7);const lid=plump(s,.12,.05);
  return group(plump(s,.4,.05),put(lid,-1.2,0,.42,0,-.75,0),[...Array(10)].map((_,i)=>put(slab(.19,.42,.1,.03),-.93+i*.21,-1.08,.16)),[0,1,3,4,5,7,8].map(i=>put(slab(.1,.26,.12,.03),-.82+i*.21,-1.0,.25)))},
 Mallet:()=>group([-1,1].map(q=>put(group(put(rod(.065,2.2),0,0,0),put(ball(.36),0,1.15,0)),q*.12,0,q*.16,0,0,q*.55)),[-1.5,-.5,.5,1.5].map((i,k)=>put(slab(.42,.9-k*.1,.14,.05),i*.52,-.95,-.45,-.7))),
 Hoover:()=>tube([...Array(161)].map((_,i)=>{const t=i/160,a=t*PI*9;return V(Math.cos(a)*(.12+t*1.02),-1.2+t*2.3,Math.sin(a)*(.12+t*1.02))}),.115,false,1400),
 Digital:()=>{const p=[V(0,1.25),V(0,-1.25),V(1.05,0),V(-1.05,0),V(0,0,1.05),V(0,0,-1.05)],g=group(p.map(q=>{const b=ball(.2);b.position.copy(q);return b}));for(let i=0;i<6;i++)for(let j=i+1;j<6;j++)if((i>>1)!=(j>>1)){const m=rod(.065,p[i].distanceTo(p[j]));m.position.copy(p[i]).add(p[j]).multiplyScalar(.5);m.quaternion.setFromUnitVectors(V(0,1,0),p[j].clone().sub(p[i]).normalize());g.add(m)}g.add(mesh(new T.OctahedronGeometry(.5,0),M({flatShading:true})));return g},
 Noise:()=>{const g=new T.IcosahedronGeometry(.72,3),p=g.attributes.position,seen=new Map(),o=group(ball(.72));for(let i=0;i<p.count;i++){const v=V(p.getX(i),p.getY(i),p.getZ(i)).normalize(),k=v.toArray().map(q=>q.toFixed(3)).join();if(seen.has(k))continue;seen.set(k,1);const h=.28+((Math.sin(seen.size*12.9898)*43758.5453)%1+1)%1*.42,m=mesh(new T.ConeGeometry(.095,h+.12,20));m.position.copy(v).multiplyScalar(.68+h/2);m.quaternion.setFromUnitVectors(V(0,1,0),v);o.add(m)}return o},
 Guitar:()=>{const s=new T.Shape();s.moveTo(-.12,.05);s.bezierCurveTo(-.2,-.05,-.3,.3,-.52,.28);s.bezierCurveTo(-.72,.2,-.5,-.2,-.5,-.42);s.bezierCurveTo(-.55,-.7,-.85,-.75,-.75,-1.15);s.bezierCurveTo(-.6,-1.55,.6,-1.6,.75,-1.15);s.bezierCurveTo(.85,-.75,.5,-.65,.46,-.42);s.bezierCurveTo(.44,-.25,.62,-.02,.42,.08);s.bezierCurveTo(.28,.12,.2,-.05,.12,.05);
  return group(plump(s,.14,.08),put(slab(.17,1.7,.12,.04),0,.65,.13),put(plump([[-.1,0],[.12,0],[.24,.5],[-.12,.4]],.08,.04),0,1.45,.1),[-.55,-.85].map(y=>put(slab(.44,.11,.1,.04),0,y,.2)),put(slab(.5,.1,.14,.04),0,-1.18,.2),[0,1].map(i=>put(rod(.07,.1),.45,-1.05-i*.2,.2,PI/2)))},
 Flute:()=>group(put(rod(.15,2.9),0,0,0),[-1.1,-.62,.72,1.38].map(y=>put(ring(.155,.045),0,y,0,PI/2)),[-.95,-.76,-.45,-.25,-.05,.15,.35].map(y=>put(lathe([[0,.05],[.1,.05],[.12,0],[0,0]],60),0,y,.15,PI/2)),put(slab(.36,.24,.09,.045),0,1.05,.15)),
 Kick:()=>group(put(rod(1.05,.85),0,0,0,PI/2),[.44,-.44].map(z=>put(ring(1.08,.085),0,0,z)),put(ball(.4),0,0,.24),[...Array(8)].map((_,i)=>put(slab(.1,.1,1.0,.04),Math.cos(i*PI/4+.4)*1.14,Math.sin(i*PI/4+.4)*1.14,0))),
 Snare:()=>group(put(rod(1.05,.55),0,-.45,0),[-.18,-.72].map(y=>put(ring(1.07,.075),0,y,0,PI/2)),[...Array(10)].map((_,i)=>put(slab(.09,.5,.09,.03),Math.cos(i*PI/5)*1.12,-.45,Math.sin(i*PI/5)*1.12)),[-1,1].map(q=>put(group(put(rod(.05,1.9,.075),0,.3,0),put(ball(.1),0,-.66,0)),q*.35,.42,.25,.35,0,-q*.85))),
 Clap:()=>{const n=9,p=[...Array(n*2)].map((_,i)=>{const r=i%2?.55:1.25,a=i*PI/n;return[Math.sin(a)*r,Math.cos(a)*r]});return group(plump(p,.18,.1),put(plump(p.map(q=>[q[0]*.5,q[1]*.5]),.2,.06),0,0,.22))},
 'Hi-Hat':()=>group([1,-1].map(q=>put(lathe([[0,.2],[.2,.2],[.3,.06],[1.2,-.08],[1.2,-.1],[.3,.02],[0,.12]]),0,.35+q*.13,0,q<0?PI:0)),put(rod(.055,2.7),0,-.1,0),put(ball(.11),0,1.28,0),[0,1,2].map(i=>{const a=i*PI*2/3+.5;return tube([V(0,-.75),V(Math.cos(a)*.3,-1.05,Math.sin(a)*.3),V(Math.cos(a)*.75,-1.42,Math.sin(a)*.75)],.055,false,60)})),
 Cymbal:()=>put(lathe([[0,.3],[.22,.28],[.36,.1],[1.4,-.12],[1.4,-.15],[.36,.05],[0,.2]]),0,0,0,.55,0,-.35),
 'Drum Kit':()=>group(put(rod(.78,.6),0,-.45,0,PI/2),[.32,-.32].map(z=>put(ring(.8,.06),0,-.45,z)),put(ball(.28),0,-.45,.14),[-1,1].map(q=>group(put(rod(.36,.42),q*.42,.58,.1,.5),put(ring(.37,.045),q*.42,.76,.2,PI/2+.5))),[-1,1].map(q=>group(put(lathe([[0,.1],[.1,.1],[.16,.04],[.62,-.05],[.62,-.07],[.16,.01],[0,.06]]),q*1.15,1.0,-.1,.3,0,-q*.28),put(rod(.035,2.2),q*1.15,-.1,-.1)))),
 // the seven effects
 fxBitcrusher:()=>group([0,1,2].flatMap(x=>[0,1,2].flatMap(y=>[0,1,2].map(z=>{const o=(x+y+z)%2*.12;return (x==2&&y==2&&z>0)||(x==0&&y==2&&z==2)?null:put(slab(.62,.62,.62,.06),(x-1)*.68+(x-1)*o,(y-1)*.68+(y-1)*o,(z-1)*.68)}).filter(Boolean)))),
 fxChorus:()=>group([-1,0,1].map(q=>put(ring(.86,.15),q*.42,0,q*.1,0,.55,0))),
 fxDelay:()=>group([0,1,2,3].map(i=>put(ball(.72-i*.155),-.85+[0,.98,1.66,2.1][i],0,0))),
 fxDistortion:()=>{const g=new T.IcosahedronGeometry(1.15,2),p=g.attributes.position;for(let i=0;i<p.count;i++){const v=V(p.getX(i),p.getY(i),p.getZ(i)),k=1-.24*Math.abs(Math.sin(v.x*3.1+1)*Math.cos(v.y*2.7+v.z*3.3));p.setXYZ(i,v.x*k,v.y*k,v.z*k)}g.computeVertexNormals();return mesh(g,M({flatShading:true}))},
 fxEqualizer:()=>group([-1,0,1].map((q,i)=>group(put(rod(.085,2.3),q*.72,0,0),put(slab(.5,.36,.42,.1),q*.72,[.45,-.42,.72][i],.05)))),
 fxPhaser:()=>group([.32,.62,.92,1.2].map((r,i)=>put(ring(r,.095),0,0,-i*.12,.5,.35+i*.12,0))),
 fxReverb:()=>group([0,1,2,3].map(i=>{const k=1-i*.2;return put(tube([V(-1.1,-1.1),V(-1.1,.1),V(-.75,.85),V(0,1.15),V(.75,.85),V(1.1,.1),V(1.1,-1.1)],.13/k*.95),0,-.12*i,-i*.62,0,0,0,k)}))
};
const TILT={Supersaw:[-.12,-.3],Saw:[-.22,-.42],Square:[-.24,-.42],Pluck:[-.24,.3,.12],Strings:[-.2,.34,.1],Guitar:[-.2,.34,-.22],Clap:[-.24,.25],'Chip Pulse':[-.2,-.42],'Chip Tri':[-.2,-.42],Sub:[0,0],Reese:[.1,.2],Cymbal:[.1,.3],Snare:[.42,.3],Kick:[.12,-.5],'Drum Kit':[.16,-.28],'Hi-Hat':[.3,.3],Brass:[.12,-.42],Piano:[-.55,.22],Organ:[.1,-.35],Choir:[.14,-.25],Hoover:[.3,0],'FM Bass':[.38,0],'FM Bell':[.12,.2],Flute:[.15,.25,-.75],Digital:[.28,.42],fxBitcrusher:[.5,.7],fxReverb:[.16,-.42],fxEqualizer:[.2,-.45],Mallet:[.15,-.2],fxDelay:[.1,-.45],Triangle:[-.2,-.5],SID:[-.35,.45,.12]};

function shoot(obj,w,h,o={}){start();R.setPixelRatio(1);const S=o.ss||3;R.setSize(w*S,h*S,false);const s=new T.Scene();s.add(obj);if(o.env)s.background=env;
 const b=new T.Box3().setFromObject(obj),c=b.getCenter(V(0,0)),r=Math.max((b.max.x-b.min.x)/w*h,b.max.y-b.min.y)/2*(o.room||1.1),fov=24,d=r/Math.tan(fov/2*PI/180)+(b.max.z-c.z)*.6;
 const cam=new T.PerspectiveCamera(fov,w/h,.1,100);cam.position.set(c.x,c.y,c.z+d);R.setClearColor(0,0);R.render(s,cam);
 const k=document.createElement('canvas');k.width=w;k.height=h;const x=k.getContext('2d');x.imageSmoothingQuality='high';x.drawImage(R.domElement,0,0,w,h);return k}
const cache=new Map();
export function sculpture(name,size,o={}){const key=name+size+JSON.stringify(o);if(cache.has(key))return cache.get(key);start();const t=TILT[name]||[.12,-.38];const g=group(SCULPT[name]());g.rotation.set(t[0]+(o.rx||0),t[1]+(o.ry||0),t[2]||0);
 g.updateMatrixWorld(true);const k=shoot(group(g),size,size,o);cache.set(key,k);return k}
// chrome shapes for buttons and dials
export function solid(name,w,h,make,o={}){const key='s'+name+w+'x'+h;if(!cache.has(key)){start();cache.set(key,shoot(make({T,M,mesh,group,put,slab,ball,rod,ring,tube,lathe,plump,V}),w,h,o))}return cache.get(key)}

// ---------------------------------------------------------------- the sea: a sheet of liquid chrome under the evening sky
export function sea(w,h,o={}){const key='sea'+w+h+JSON.stringify(o);if(cache.has(key))return cache.get(key);start();
 const S=2;R.setPixelRatio(1);R.setSize(w*S,h*S,false);const s=new T.Scene();
 const mat=new T.ShaderMaterial({uniforms:{hor:{value:o.horizon??.5},asp:{value:w/h},seed:{value:o.seed||0},sunx:{value:o.sun??.5},suny:{value:o.sunY??.1},amp:{value:o.amp??1},dim:{value:o.dim??1},sr:{value:o.r??.17},night:{value:o.night??0}},
 vertexShader:'varying vec2 u;void main(){u=uv;gl_Position=vec4(position.xy,0.,1.);}',
 fragmentShader:`precision highp float;varying vec2 u;uniform float hor,asp,seed,sunx,suny,amp,dim,sr,night;
 vec3 mixs(vec3 a,vec3 b,float x){return mix(a,b,smoothstep(0.,1.,clamp(x,0.,1.)));}
 float h2(vec2 p){return fract(sin(dot(p,vec2(127.1,311.7)))*43758.5453);}
 float vn(vec2 p){vec2 i=floor(p),f=fract(p);f=f*f*f*(f*(f*6.-15.)+10.);return mix(mix(h2(i),h2(i+vec2(1,0)),f.x),mix(h2(i+vec2(0,1)),h2(i+vec2(1,1)),f.x),f.y);}
 vec3 sky(float e,float x){ // e: height over the horizon 0..1
  vec3 a=vec3(1.,.66,.32),b=vec3(.96,.33,.27),c=vec3(.56,.12,.36),d=vec3(.23,.075,.33),f=vec3(.085,.04,.18),g=vec3(.04,.022,.10);
  a=mix(a,vec3(.72,.22,.34),night);b=mix(b,vec3(.38,.09,.32),night);c=mix(c,vec3(.19,.06,.28),night);d=mix(d,vec3(.10,.045,.21),night);
  vec3 k=mixs(a,b,e/.07);k=mixs(k,c,(e-.05)/.15);k=mixs(k,d,(e-.17)/.2);k=mixs(k,f,(e-.34)/.28);k=mixs(k,g,(e-.6)/.3);
  float dx=(x-sunx)*asp;k*=1.-.45*smoothstep(.15,1.2,abs(dx))*(1.-smoothstep(.0,.6,e));return k;}
 vec3 metal(float e){ // what liquid chrome shows of the same evening: bands of dark, light and fire
  vec3 k=mixs(vec3(.95,.55,.33),vec3(.62,.15,.30),e/.05);k=mixs(k,vec3(.13,.035,.16),(e-.04)/.09);k=mixs(k,vec3(.10,.05,.22),(e-.13)/.08);
  k=mixs(k,vec3(.52,.50,.86),(e-.23)/.09);k=mixs(k,vec3(.90,.90,1.),(e-.33)/.05);k=mixs(k,vec3(.34,.30,.68),(e-.385)/.07);k=mixs(k,vec3(.07,.04,.19),(e-.45)/.2);return k;}
 vec3 scene(vec2 q){float e=q.y;vec3 k=sky(max(e,0.),q.x);vec2 d=vec2((q.x-sunx)*asp,e-suny);float r=length(d);
  k+=vec3(.95,.30,.16)*exp(-r*r/(sr*sr*4.))*.42*(1.-.5*night);
  float disc=smoothstep(sr+.002,sr-.002,r);vec3 sun=mix(vec3(1.,.36,.33),vec3(1.,.90,.62),smoothstep(-sr,sr*.9,d.y));k=mix(k,sun,disc*(1.-.12*night));return k;}
 float wave(vec2 p){float v=0.,a=.55;mat2 m=mat2(.8,.6,-.6,.8);for(int i=0;i<4;i++){v+=a*vn(p);p=m*p*1.93+7.3;a*=.42;}return v;}
 void main(){vec2 q=u;float e=q.y-hor;vec3 k;
  if(e>=0.){k=scene(vec2(q.x,e));
    float st=h2(floor(q*vec2(asp*314.,314.)));k+=smoothstep(.9988,1.,st)*smoothstep(.36,.7,e)*vec3(.9,.85,1.);}
  else{float z=.10/(-e+.0035);vec2 p=vec2((q.x-.5)*asp*z*2.5,z*3.4)+seed*17.;float s=.03;
    float n=wave(p),nx=(wave(p+vec2(s,0))-n)/s,nz=(wave(p+vec2(0,s))-n)/s;
    float far=smoothstep(0.,.13,-e);float am=amp*(.04+.34*far);
    vec2 r=vec2(q.x+nx*am*.2,-e*1.02+nz*am*.34);
    float d2=-e*.55+.05+nz*am*.62+nx*am*.12;
    k=metal(abs(d2))*mix(.8,.62,far);
    vec2 sd=vec2((r.x-sunx)*asp,abs(r.y)-suny);float disc=smoothstep(sr+.006,sr-.006,length(sd));
    vec3 sun=mix(vec3(1.,.36,.30),vec3(1.,.86,.60),smoothstep(-sr,sr*.9,sd.y));k=mix(k,sun*.94,disc*(1.-.55*far*clamp(.5+nz,0.,1.))*(1.-.4*night));
    k+=vec3(.95,.32,.18)*exp(-dot(sd*vec2(1.,.5),sd*vec2(1.,.5))/(sr*sr*3.))*.20*(1.-night);
    k*=1.-.35*smoothstep(.2,1.1,abs(q.x-sunx)*asp);
    k*=mix(.45,1.,smoothstep(0.,.02,-e));}
  float gr=(h2(q*917.3+seed)-.5)*.022;gl_FragColor=vec4(pow(max(k*dim+gr,0.),vec3(1.)),1.);}`});
 s.add(new T.Mesh(new T.PlaneGeometry(2,2),mat));R.render(s,new T.OrthographicCamera(-1,1,1,-1,0,1));
 const k=document.createElement('canvas');k.width=w;k.height=h;const x=k.getContext('2d');x.imageSmoothingQuality='high';x.drawImage(R.domElement,0,0,w,h);cache.set(key,k);return k}
export const NAMES=Object.keys(SCULPT);
Object.assign(window,{Chrome:{sculpture,solid,sea,NAMES}});
