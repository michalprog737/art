// Potok: źródło → retusz (separacja częstotliwości) → dodge & burn → wywołanie → warstwy → ekran
const BLENDS=['Normalny','Ciemniej','Mnożenie','Ściemnianie koloru','Liniowe ściemnianie','Jaśniej','Ekran','Rozjaśnianie koloru','Liniowe rozjaśnianie','Nakładka','Łagodne światło','Ostre światło','Światło liniowe','Różnica','Barwa','Nasycenie','Kolor','Jasność'];
const VS=`#version 300 es
in vec2 p;out vec2 uv;void main(){uv=p*.5+.5;gl_Position=vec4(p,0,1);}`;
const HD=`#version 300 es
precision highp float;in vec2 uv;out vec4 o;uniform sampler2D A,B,C,D,E;uniform float u[36];uniform int T,M;uniform float op;uniform vec2 px;
float L(vec3 c){return dot(c,vec3(.3,.59,.11));}`;
const FBLUR=HD+`void main(){vec3 s=vec3(0);float w=0.;for(int i=-14;i<=14;i++){float t=float(i)/14.*2.6,g=exp(-.5*t*t);s+=texture(A,uv+px*t).rgb*g;w+=g;}o=vec4(s/w,1);}`;
const FRET=HD+`void main(){vec3 s=texture(A,uv).rgb,l=texture(B,uv).rgb;if(T==0){o=vec4(s,1);return;}
 vec3 h=s-l,l2=texture(C,uv).rgb;float ml=texture(D,uv).r*u[0],mh=texture(E,uv).r*u[1];
 vec2 q=uv+px;vec3 h2=texture(A,q).rgb-texture(B,q).rgb;h=mix(h,h2,mh);l=mix(l,l2,ml);
 o=vec4(M==1?l:M==2?h*1.6+.5:l+h,1);}`;
const FLAY=HD+`
vec3 clipc(vec3 c){float l=L(c),n=min(c.r,min(c.g,c.b)),x=max(c.r,max(c.g,c.b));if(n<0.)c=l+(c-l)*l/(l-n);if(x>1.)c=l+(c-l)*(1.-l)/(x-l);return c;}
vec3 setL(vec3 c,float l){return clipc(c+l-L(c));}
float sat(vec3 c){return max(c.r,max(c.g,c.b))-min(c.r,min(c.g,c.b));}
vec3 setS(vec3 c,float s){float n=min(c.r,min(c.g,c.b)),d=sat(c);return d>0.?(c-n)*s/d:vec3(0);}
vec3 ov(vec3 a,vec3 b){return mix(2.*a*b,1.-2.*(1.-a)*(1.-b),step(.5,a));}
vec3 bl(vec3 b,vec3 s){
 if(M==1)return min(b,s);if(M==2)return b*s;if(M==3)return 1.-min(vec3(1),(1.-b)/max(s,1e-4));if(M==4)return max(b+s-1.,0.);
 if(M==5)return max(b,s);if(M==6)return 1.-(1.-b)*(1.-s);if(M==7)return min(vec3(1),b/max(1.-s,1e-4));if(M==8)return min(b+s,1.);
 if(M==9)return ov(b,s);if(M==10){vec3 d=mix(((16.*b-12.)*b+4.)*b,sqrt(b),step(.25,b));return mix(b-(1.-2.*s)*b*(1.-b),b+(2.*s-1.)*(d-b),step(.5,s));}
 if(M==11)return ov(s,b);if(M==12)return clamp(b+2.*s-1.,0.,1.);if(M==13)return abs(b-s);
 if(M==14)return setL(setS(s,sat(b)),L(b));if(M==15)return setL(setS(b,sat(s)),L(b));if(M==16)return setL(s,L(b));if(M==17)return setL(b,L(s));return s;}
vec3 dev(vec3 c){c=pow(c,vec3(2.2));c*=vec3(1.+u[0]*.35,1.-u[1]*.22,1.-u[0]*.42);c*=exp2(u[2]);c=pow(max(c,0.),vec3(1./2.2));
 float l=L(c);c+=u[4]*.32*smoothstep(.35,1.,l)*(1.-.45*l);c+=u[5]*.34*smoothstep(.62,.0,l)*min(1.,l*4.+.12);
 c+=u[6]*.22*smoothstep(.5,1.,l);c+=u[7]*.18*(1.-smoothstep(0.,.5,l));
 c=mix(c,c+(c-.5)*.9*(1.-abs(c-.5)*1.2),u[3]);l=L(c);float s=sat(c);c=l+(c-l)*(1.+u[9])*(1.+u[8]*(1.-clamp(s*1.6,0.,1.)));return clamp(c,0.,1.);}
vec3 bw(vec3 c){float x=max(c.r,max(c.g,c.b)),n=min(c.r,min(c.g,c.b)),m=c.r+c.g+c.b-x-n;
 float a=x==c.r?u[0]:x==c.g?u[2]:u[4],b=n==c.b?u[1]:n==c.r?u[3]:u[5];return vec3(clamp(n+(x-m)*a+(m-n)*b,0.,1.));}
vec3 sel(vec3 c){float x=max(c.r,max(c.g,c.b)),n=min(c.r,min(c.g,c.b)),m=c.r+c.g+c.b-x-n;float w[9];
 w[0]=x==c.r?x-m:0.;w[1]=n==c.b?m-n:0.;w[2]=x==c.g?x-m:0.;w[3]=n==c.r?m-n:0.;w[4]=x==c.b?x-m:0.;w[5]=n==c.g?m-n:0.;
 w[6]=max(0.,n-.5)*2.;w[7]=max(0.,1.-abs(x-.5)-abs(n-.5));w[8]=max(0.,.5-x)*2.;vec3 d=vec3(0);
 for(int i=0;i<9;i++){float k=u[i*4+3];vec3 a=vec3(u[i*4],u[i*4+1],u[i*4+2]);d+=clamp((-1.-a)*k-a,-c,1.-c)*(1.-c)*w[i];}return clamp(c+d*1.5,0.,1.);}
void main(){vec3 b=texture(A,uv).rgb,s=b;
 if(T==1){o=vec4(dev(b),1);return;}
 if(T==2)s=vec3(texture(B,vec2(b.r*.996+.002,.5)).r,texture(B,vec2(b.g*.996+.002,.5)).g,texture(B,vec2(b.b*.996+.002,.5)).b);
 if(T==3)s=u[3]+(u[4]-u[3])*pow(clamp((b-u[0])/max(u[2]-u[0],.004),0.,1.),vec3(1./u[1]));
 if(T==4)s=bw(b);if(T==5)s=sel(b);if(T==6)s=vec3(u[0],u[1],u[2]);
 o=vec4(mix(b,clamp(bl(b,s),0.,1.),op*texture(D,uv).r),1);}`;
const FOUT=HD+`void main(){vec3 c=texture(A,uv).rgb;if(u[0]>0.&&uv.x<u[0])c=texture(B,uv).rgb;
 else{if(M==1){float l=dot(c,vec3(.15,.55,.3));l=smoothstep(.12,.88,l);l=mix(l,smoothstep(.0,1.,l),.8);c=vec3(l);}
 if(T==1)c=mix(c,vec3(.95,.12,.1),texture(D,uv).r*.55);if(T==2)c=vec3(texture(D,uv).r);}o=vec4(c,1);}`;

class Engine{
  constructor(cv){this.cv=cv;const g=this.g=cv.getContext('webgl2',{alpha:false,antialias:false,preserveDrawingBuffer:true});if(!g)throw Error('webgl2');
    this.fl=!!g.getExtension('EXT_color_buffer_float')&&!!g.getExtension('OES_texture_float_linear')||!!g.getExtension('EXT_color_buffer_float');
    const sh=(t,s)=>{const h=g.createShader(t);g.shaderSource(h,s);g.compileShader(h);if(!g.getShaderParameter(h,g.COMPILE_STATUS))throw Error(g.getShaderInfoLog(h));return h};
    this.P={};for(const [k,f] of Object.entries({blur:FBLUR,ret:FRET,lay:FLAY,out:FOUT})){const p=g.createProgram();g.attachShader(p,sh(g.VERTEX_SHADER,VS));g.attachShader(p,sh(g.FRAGMENT_SHADER,f));g.bindAttribLocation(p,0,'p');g.linkProgram(p);if(!g.getProgramParameter(p,g.LINK_STATUS))throw Error(g.getProgramInfoLog(p));
      const l={};for(const n of ['A','B','C','D','E','u','T','M','op','px'])l[n]=g.getUniformLocation(p,n);this.P[k]={p,l}}
    g.bindBuffer(g.ARRAY_BUFFER,g.createBuffer());g.bufferData(g.ARRAY_BUFFER,new Float32Array([-1,-1,3,-1,-1,3]),g.STATIC_DRAW);g.enableVertexAttribArray(0);g.vertexAttribPointer(0,2,g.FLOAT,false,0,0);
    this.tx=new Map();this.one=this.solid(255);this.zero=this.solid(0);this.lut=this.tex();this.hf=this.fbo(100,150,true)}
  tex(){const g=this.g,t=g.createTexture();g.bindTexture(g.TEXTURE_2D,t);for(const [a,b] of [[g.TEXTURE_MIN_FILTER,g.LINEAR],[g.TEXTURE_MAG_FILTER,g.LINEAR],[g.TEXTURE_WRAP_S,g.CLAMP_TO_EDGE],[g.TEXTURE_WRAP_T,g.CLAMP_TO_EDGE]])g.texParameteri(g.TEXTURE_2D,a,b);return t}
  solid(v){const g=this.g,t=this.tex();g.texImage2D(g.TEXTURE_2D,0,g.RGBA,1,1,0,g.RGBA,g.UNSIGNED_BYTE,new Uint8Array([v,v,v,255]));return t}
  fbo(w,h,b8){const g=this.g,t=this.tex(),f=g.createFramebuffer(),hf=this.fl&&!b8;g.texImage2D(g.TEXTURE_2D,0,hf?g.RGBA16F:g.RGBA8,w,h,0,g.RGBA,hf?g.HALF_FLOAT:g.UNSIGNED_BYTE,null);g.bindFramebuffer(g.FRAMEBUFFER,f);g.framebufferTexture2D(g.FRAMEBUFFER,g.COLOR_ATTACHMENT0,g.TEXTURE_2D,t,0);return {t,f,w,h}}
  up(c){if(!c)return null;let e=this.tx.get(c);const g=this.g;if(!e){e={t:this.tex(),d:1};this.tx.set(c,e)}if(e.d){g.bindTexture(g.TEXTURE_2D,e.t);g.pixelStorei(g.UNPACK_FLIP_Y_WEBGL,true);g.texImage2D(g.TEXTURE_2D,0,g.RGBA,g.RGBA,g.UNSIGNED_BYTE,c);g.pixelStorei(g.UNPACK_FLIP_Y_WEBGL,false);e.d=0}return e.t}
  dirty(c){const e=this.tx.get(c);if(e)e.d=1}
  drop(c){const e=this.tx.get(c);if(e){this.g.deleteTexture(e.t);this.tx.delete(c)}}
  run(k,dst,tx,{T=0,M=0,op=1,px=[0,0],u=[]}={}){const g=this.g,{p,l}=this.P[k];g.useProgram(p);g.bindFramebuffer(g.FRAMEBUFFER,dst?dst.f:null);g.viewport(0,0,dst?dst.w:this.cv.width,dst?dst.h:this.cv.height);
    ['A','B','C','D','E'].forEach((n,i)=>{g.activeTexture(g.TEXTURE0+i);g.bindTexture(g.TEXTURE_2D,tx[i]||this.zero);g.uniform1i(l[n],i)});
    g.uniform1i(l.T,T);g.uniform1i(l.M,M);g.uniform1f(l.op,op);g.uniform2f(l.px,...px);const a=new Float32Array(36);a.set(u);g.uniform1fv(l.u,a);g.drawArrays(g.TRIANGLES,0,3)}
  size(w,h){if(this.cv.width===w&&this.cv.height===h&&this.f)return;this.cv.width=w;this.cv.height=h;for(const f of this.f||[]){this.g.deleteTexture(f.t);this.g.deleteFramebuffer(f.f)}this.f=[0,1,2,3,4].map(()=>this.fbo(w,h));this.bk=''}
  // v: {fs:0|1|2, helper, mask:canvas, mview:1|2, split}
  render(ph,v={}){const g=this.g,w=ph.src.width,h=ph.src.height,S=ph.st;this.size(w,h);const [a,b,lo,lo2,tmp]=this.f,src=this.up(ph.src);
    const f=S.fs,m=ph.masks;const bk=ph.id+'|'+f.r+'|'+f.sr;if(this.bk!==bk&&f.on){const q=(i,o,r)=>{this.run('blur',tmp,[i],{px:[r/w,0]});this.run('blur',o,[tmp.t],{px:[0,r/h]})};q(src,lo,f.r);q(lo.t,lo2,f.sr);this.bk=bk}
    this.run('ret',a,[src,lo.t,lo2.t,this.up(m._low),this.up(m._high)],{T:f.on?1:0,M:v.fs||0,px:[f.ox/w,f.oy/h],u:[f.tone/100,f.tex/100]});
    let i=a,o=b;const sw=()=>{[i,o]=[o,i]};
    const pass=y=>{if(!y.on)return;const k=y.type,T={curves:2,dodge:2,burn:2,levels:3,bw:4,sel:5,fill:6}[k];let u=[];const p=y.p;
        if(T===2){g.activeTexture(g.TEXTURE1);g.bindTexture(g.TEXTURE_2D,this.lut);g.texImage2D(g.TEXTURE_2D,0,g.RGBA,256,1,0,g.RGBA,g.UNSIGNED_BYTE,lutOf(p))}
        if(T===3)u=[p.b/255,p.g,p.w/255,p.ob/255,p.ow/255];if(T===4)u=p.map(n=>n/100);if(T===5)u=p.flat().map(n=>n/100);if(T===6)u=[1,3,5].map(n=>parseInt(p.c.slice(n,n+2),16)/255);
        this.run('lay',o,[i.t,this.lut,0,m[y.id]?this.up(m[y.id]):this.one],{T,M:y.bl,op:y.op/100,u});sw()};
    if(!v.fs){if(S.db.on){pass(S.db.burn);pass(S.db.dodge)}const d=S.dev;this.run('lay',o,[i.t],{T:1,u:[(d.temp-5200)/4000,d.tint/100,d.exp,d.con/100,d.hi/100,d.sha/100,d.wh/100,d.bk/100,d.vib/100,d.sat/100]});sw();
      for(const y of S.layers)pass(y)}
    const O={M:v.helper?1:0,T:v.mask?v.mview||1:0,u:[v.split||0]},tx=[i.t,src,0,v.mask?this.up(v.mask):0];this.run('out',null,tx,O);
    if(v.hist){this.run('out',this.hf,[i.t],{});const d=new Uint8Array(60000);g.readPixels(0,0,100,150,g.RGBA,g.UNSIGNED_BYTE,d);return d}}
}
// monotoniczna interpolacja krzywej
function spline(P){const n=P.length,o=new Float32Array(256);if(n<2)return o.fill(P[0]?P[0][1]:0);const d=[],m=[];for(let i=0;i<n-1;i++)d[i]=(P[i+1][1]-P[i][1])/Math.max(P[i+1][0]-P[i][0],1e-4);m[0]=d[0];m[n-1]=d[n-2];for(let i=1;i<n-1;i++)m[i]=d[i-1]*d[i]<=0?0:2*d[i-1]*d[i]/(d[i-1]+d[i]);
  for(let i=0,k=0;i<256;i++){const x=i/255;if(x<=P[0][0]){o[i]=P[0][1];continue}if(x>=P[n-1][0]){o[i]=P[n-1][1];continue}while(x>P[k+1][0])k++;const h=P[k+1][0]-P[k][0],t=(x-P[k][0])/h,a=t*t,b=a*t;o[i]=Math.min(1,Math.max(0,(2*b-3*a+1)*P[k][1]+(b-2*a+t)*h*m[k]+(3*a-2*b)*P[k+1][1]+(b-a)*h*m[k+1]))}return o}
function lutOf(p){const [a,r,g,b]=p.map(spline),o=new Uint8Array(1024);for(let i=0;i<256;i++){const at=c=>a[Math.round(c[i]*255)]*255;o[i*4]=at(r);o[i*4+1]=at(g);o[i*4+2]=at(b);o[i*4+3]=255}return o}
