// Rysowane portrety przykładowe (żadnych prawdziwych osób). Celowo mają niedoskonałości do retuszu.
function drawPortrait(o){
  const W=800,H=1200,c=document.createElement('canvas');c.width=W;c.height=H;
  const x=c.getContext('2d');let s=o.seed*7919+13;const R=()=>(s=(s*16807)%2147483647)/2147483647;
  const rg=(cx,cy,r,a,b,r0=0)=>{const g=x.createRadialGradient(cx,cy,r0,cx,cy,r);g.addColorStop(0,a);g.addColorStop(1,b);return g};
  const blob=(col,bl,f,op='source-over',al=1)=>{x.save();x.filter=bl?`blur(${bl}px)`:'none';x.globalCompositeOperation=op;x.globalAlpha=al;x.fillStyle=x.strokeStyle=col;x.beginPath();f();x.restore()};
  const el=(a,b,rx,ry,rot=0)=>{x.ellipse(a,b,rx,ry,rot,0,7);x.fill()};
  x.fillStyle=rg(250,380,1000,o.bg[0],o.bg[1]);x.fillRect(0,0,W,H);
  x.save();x.translate(400,560);x.scale(o.z||1,o.z||1);x.rotate(o.rot||0);x.translate(-400,-560+(o.dy||0));if(o.flip){x.translate(800,0);x.scale(-1,1)}
  const [sk,sh,hi,lip]=o.skin,[h0,h1,h2]=o.hair;
  // włosy z tyłu
  const back=()=>{if(o.long){x.moveTo(400,190);x.bezierCurveTo(170,180,160,420,170,640);x.bezierCurveTo(176,820,130,930,120,1090);x.quadraticCurveTo(200,1150,270,1070);x.lineTo(530,1070);x.quadraticCurveTo(600,1150,680,1090);x.bezierCurveTo(680,930,620,800,632,640);x.bezierCurveTo(646,400,620,185,400,190)}else{x.ellipse(400,415,212,232,0,0,7)}x.fill()};
  blob(h0,3,back);
  // szyja i ubranie
  const neck=()=>{x.moveTo(302,690);x.bezierCurveTo(312,850,290,900,150,955);x.lineTo(150,1300);x.lineTo(650,1300);x.lineTo(650,955);x.bezierCurveTo(515,900,490,850,500,690);x.fill()};
  blob(sk,1,neck);
  x.save();x.beginPath();x.moveTo(302,690);x.bezierCurveTo(312,850,290,900,150,955);x.lineTo(150,1300);x.lineTo(650,1300);x.lineTo(650,955);x.bezierCurveTo(515,900,490,850,500,690);x.clip();
  blob(sh,34,()=>el(425,775,130,78),'multiply',.95);blob(sh,30,()=>{x.rect(505,700,170,400);x.fill()},'multiply',.7);
  blob(sh,7,()=>{x.lineWidth=9;x.moveTo(230,985);x.quadraticCurveTo(330,985,385,1030);x.moveTo(570,985);x.quadraticCurveTo(480,985,420,1030);x.stroke()},'multiply',.6);x.restore();
  blob(o.cloth[0],1,()=>{x.moveTo(-200,1300);x.bezierCurveTo(-60,1010,90,965,205,930);x.bezierCurveTo(250,1090,340,1130,402,1132);x.bezierCurveTo(470,1130,555,1090,597,930);x.bezierCurveTo(720,965,860,1010,1000,1300);x.fill()});
  blob(o.cloth[1],22,()=>{x.lineWidth=30;x.moveTo(110,1010);x.quadraticCurveTo(140,1120,120,1260);x.moveTo(640,1010);x.quadraticCurveTo(700,1120,690,1260);x.stroke()},'source-over',.55);
  // uszy
  if(!o.long){blob(sh,2,()=>{el(217,500,24,54,-.12);el(583,500,24,54,.12)})}
  // twarz
  const face=()=>{x.moveTo(400,235);x.bezierCurveTo(268,232,216,335,222,470);x.bezierCurveTo(226,590,262,668,316,722);x.bezierCurveTo(352,757,376,768,402,768);x.bezierCurveTo(430,768,452,755,486,722);x.bezierCurveTo(540,668,574,590,578,470);x.bezierCurveTo(584,335,532,232,400,235)};
  blob(sk,1,()=>{face();x.fill()});x.save();x.beginPath();face();x.clip();
  blob(hi,46,()=>{el(330,340,95,62);el(298,560,52,58)},'screen',.42);
  blob(sh,38,()=>{x.moveTo(600,240);x.lineTo(530,380);x.quadraticCurveTo(505,570,455,790);x.lineTo(660,790);x.lineTo(640,240);x.fill()},'multiply',.92);
  blob(sh,24,()=>{x.moveTo(215,560);x.quadraticCurveTo(270,650,330,730);x.lineTo(210,760);x.fill()},'multiply',.62);
  blob(sh,20,()=>{x.moveTo(230,235);x.quadraticCurveTo(400,190,570,235);x.lineTo(560,290);x.quadraticCurveTo(400,240,245,300);x.fill()},'multiply',.6);
  blob(lip,34,()=>{el(290,582,50,34,-.3);el(508,582,44,34,.3)},'multiply',.3);
  // oczodoły, nos
  blob(sh,17,()=>{el(312,462,60,25);el(488,462,60,25)},'multiply',.75);
  blob(sh,9,()=>{x.moveTo(424,470);x.quadraticCurveTo(436,540,446,590);x.quadraticCurveTo(436,622,406,622);x.quadraticCurveTo(428,560,416,470);x.fill()},'multiply',.72);
  blob(hi,8,()=>{x.moveTo(394,430);x.lineTo(405,430);x.lineTo(409,570);x.lineTo(391,570);x.fill();el(399,583,14,13)},'screen',.5);
  blob(sh,6,()=>{el(402,622,42,7)},'multiply',.9);blob('#3a1712',3,()=>{el(378,611,10,5,-.25);el(423,611,10,5,.25)},'multiply',.72);
  blob(sh,5,()=>{x.lineWidth=5;x.moveTo(352,592);x.quadraticCurveTo(346,611,358,619);x.moveTo(449,592);x.quadraticCurveTo(456,611,442,619);x.stroke()},'multiply',.65);
  // usta
  blob(lip,1.6,()=>{x.moveTo(333,676);x.bezierCurveTo(360,660,380,650,400,658);x.bezierCurveTo(420,650,442,660,469,676);x.bezierCurveTo(440,712,424,716,401,716);x.bezierCurveTo(378,716,362,712,333,676);x.fill()});
  blob('#4a1a1a',1.6,()=>{x.lineWidth=3.5;x.moveTo(335,677);x.bezierCurveTo(365,676,385,683,401,680);x.bezierCurveTo(418,683,440,676,467,677);x.stroke()},'multiply',.85);
  blob('#fff',6,()=>el(388,697,24,5),'screen',.35);blob(sh,9,()=>el(403,731,42,7),'multiply',.8);
  // oczy
  for(const e of [312,488]){const d=e<400?1:-1,eye=()=>{x.moveTo(e-43*d,469);x.bezierCurveTo(e-24*d,447,e+14*d,445,e+38*d,474);x.bezierCurveTo(e+14*d,489,e-22*d,488,e-43*d,469)};
    x.save();x.beginPath();eye();x.fillStyle='#ddd5cf';x.fill();x.clip();
    x.fillStyle=rg(e,466,21,o.eye[0],o.eye[1],5);x.beginPath();x.arc(e,464,18.5,0,7);x.fill();x.fillStyle='#0c0908';x.beginPath();x.arc(e,464,8,0,7);x.fill();
    blob('#2b1a16',5,()=>{x.rect(e-50,436,100,17);x.fill()},'multiply',.65);x.fillStyle='#fff';x.beginPath();x.arc(e-7,457,4.6,0,7);x.fill();x.restore();
    blob('#1d1210',.8,()=>{x.lineWidth=5;x.lineCap='round';x.moveTo(e-46*d,468);x.bezierCurveTo(e-24*d,445,e+14*d,443,e+39*d,474);x.stroke()});
    blob(sh,1.5,()=>{x.lineWidth=3;x.moveTo(e-44*d,454);x.bezierCurveTo(e-22*d,428,e+14*d,427,e+37*d,456);x.stroke()},'multiply',.9);
    blob(sh,8,()=>{x.lineWidth=8;x.moveTo(e-32*d,494);x.quadraticCurveTo(e,511,e+38*d,494);x.stroke()},'multiply',.72);
    x.strokeStyle='#1d1210';x.lineWidth=1.5;for(let i=0;i<15;i++){const t=i/14,px=e-46*d+t*76*d,py=468-Math.sin(t*2.75)*20;x.beginPath();x.moveTo(px,py);x.quadraticCurveTo(px-(1-t)*8*d,py-6,px-(1-t)*15*d,py-11);x.stroke()}
    x.strokeStyle=h0;x.globalAlpha=.62;for(let i=0;i<190;i++){const t=R(),px=e+(48-t*104)*d,py=424-Math.sin(.35+t*2.2)*18+(R()-.5)*(5+Math.sin(t*2.6)*10);x.lineWidth=1.3+R();x.beginPath();x.moveTo(px,py);x.lineTo(px-(8+R()*6)*d,py-4+t*7);x.stroke()}x.globalAlpha=1}
  // niedoskonałości
  for(let i=0;i<17;i++){const a=[[335,320],[290,590],[500,600],[400,300],[372,742]][i%5],px=a[0]+(R()-.5)*115,py=a[1]+(R()-.5)*62,r=1.6+R()*2.6;blob('#c0685c',r*.6,()=>el(px,py,r*1.8,r*1.6),'multiply',.6);blob('#fff',1,()=>el(px-1.5,py-1.5,r*.35,r*.35),'source-over',.22)}
  if(o.freck)for(let i=0;i<150;i++){const px=400+(R()+R()-1)*165,py=555+(R()-.5)*95;blob('#8a4a2c',.6,()=>el(px,py,1+R()*1.7,1+R()*1.4),'multiply',.5)}
  x.restore();
  // włosy z przodu: pasma
  const strand=(ax,ay,bx,by,cx,cy,dx,dy,n,sp)=>{for(let i=0;i<n;i++){const t=R()-.5,q=R();x.strokeStyle=q<.45?h0:q<.84?h1:h2;x.globalAlpha=.5+R()*.4;x.lineWidth=1+R()*3;x.beginPath();x.moveTo(ax+t*sp*.4,ay+Math.abs(t)*12);x.bezierCurveTo(bx+t*sp,by+t*sp*.7,cx+t*sp,cy,dx+t*sp*1.1,dy+(R()-.5)*70);x.stroke()}x.globalAlpha=1};
  if(o.long){blob(h0,2,()=>{x.moveTo(372,196);x.bezierCurveTo(225,200,190,360,196,560);x.lineTo(228,560);x.bezierCurveTo(222,420,262,330,372,196);x.moveTo(372,196);x.bezierCurveTo(545,190,606,350,604,560);x.lineTo(572,560);x.bezierCurveTo(580,410,520,320,372,196);x.fill()});
    for(const [m,q] of [[1,372],[-1,428]])for(let i=0;i<360;i++){const t=R(),X=v=>m>0?v:800-v,a=172+t*62,e=130+t*125,k=R();x.strokeStyle=k<.45?h0:k<.86?h1:h2;x.globalAlpha=.35+R()*.4;x.lineWidth=.8+R()*2.6;x.beginPath();x.moveTo(X(q),198+t*22);x.bezierCurveTo(X(a+60),225+t*70,X(a-6),380,X(a),600);x.bezierCurveTo(X(a+5),760,X(e-26),900,X(e),1040+R()*70-Math.abs(t-.5)*70);x.stroke()}x.globalAlpha=1}
  else{blob(h0,2,()=>{x.moveTo(204,440);x.bezierCurveTo(170,150,630,130,598,440);x.lineTo(572,440);x.bezierCurveTo(560,330,520,300,470,285);x.bezierCurveTo(400,318,290,290,236,440);x.fill()});
    strand(520,215,400,160,250,220,215,395,240,56);strand(500,205,570,220,592,310,590,410,120,30);strand(520,225,440,205,340,225,265,285,190,58)}
  x.restore();
  // światło i faktura
  x.globalCompositeOperation='soft-light';x.fillStyle=rg(200,250,1050,'#fff9','#0009');x.fillRect(0,0,W,H);x.globalCompositeOperation='source-over';
  const d=x.getImageData(0,0,W,H),p=d.data;let pr=0;for(let i=0;i<p.length;i+=4){const n=(R()-.5)*15,m=n*.65+pr*.5;pr=n;p[i]+=m;p[i+1]+=m;p[i+2]+=m}x.putImageData(d,0,0);return c}
const SKIN={a:['#d9ab93','#b38a7c','#ffe4cf','#b5635c'],b:['#a5745a','#7f5a4d','#eab68e','#8c4540'],c:['#c79474','#9f7767','#f7cfa9','#a4534b'],d:['#7a5342','#684c44','#c38d6a','#6d3836']};
const HAIR={br:['#2a1912','#4d2f20','#7d5236'],bl:['#7d5a35','#b28b55','#e0c08a'],bk:['#12100f','#26211f','#463e3a'],rd:['#4a2418','#7d4129','#b0704a']};
const LOOKS=[
 {skin:SKIN.a,hair:HAIR.rd,eye:['#7d9c86','#31453b'],bg:['#7d8580','#2a302e'],cloth:['#28353a','#42565d'],long:1,freck:1,z:1.06},
 {skin:SKIN.a,hair:HAIR.rd,eye:['#7d9c86','#31453b'],bg:['#7d8580','#2a302e'],cloth:['#28353a','#42565d'],long:1,freck:1,z:1.3,rot:-.05},
 {skin:SKIN.a,hair:HAIR.rd,eye:['#7d9c86','#31453b'],bg:['#7d8580','#2a302e'],cloth:['#28353a','#42565d'],long:1,freck:1,z:.86,rot:.06,flip:1},
 {skin:SKIN.c,hair:HAIR.br,eye:['#8a5f39','#3a2314'],bg:['#b9a58e','#5a4a3c'],cloth:['#e4ddd2','#b9ae9f'],z:1},
 {skin:SKIN.c,hair:HAIR.br,eye:['#8a5f39','#3a2314'],bg:['#b9a58e','#5a4a3c'],cloth:['#e4ddd2','#b9ae9f'],z:1.24,rot:.05,flip:1},
 {skin:SKIN.d,hair:HAIR.bk,eye:['#5a3620','#1e110b'],bg:['#a3503a','#43190f'],cloth:['#d9a441','#a5742a'],long:1,z:1.05},
 {skin:SKIN.d,hair:HAIR.bk,eye:['#5a3620','#1e110b'],bg:['#a3503a','#43190f'],cloth:['#d9a441','#a5742a'],long:1,z:.88,rot:-.06},
 {skin:SKIN.b,hair:HAIR.bk,eye:['#6b4326','#24140c'],bg:['#5b6d84','#1d2530'],cloth:['#1c1d21','#3a3c44'],z:1.08},
 {skin:SKIN.a,hair:HAIR.bl,eye:['#7fa3c4','#2f4a66'],bg:['#cfcac4','#8a8580'],cloth:['#7d2f36','#a24d54'],long:1,z:1.02},
 {skin:SKIN.a,hair:HAIR.bl,eye:['#7fa3c4','#2f4a66'],bg:['#cfcac4','#8a8580'],cloth:['#7d2f36','#a24d54'],long:1,z:1.26,rot:.06}];
