// .cube -> camera filter, on the phone. Runs as a worker of the Filters tab.
// The same model and the same steps as tools/train_zve10_look.py, with the derivatives
// written out. D (camera constants) comes from docs/zve10_calibrated_response.json.
// Regenerate include/zvp_share_cube.h with tools/gen_share_js.py after editing.
'use strict';
const clamp=(v,a,b)=>v<a?a:v>b?b:v;
const rint=v=>{const f=Math.floor(v),d=v-f;return d<.5?f:d>.5?f+1:f%2?f+1:f;};
const toLin=u=>u<=.04045?u/12.92:Math.pow((u+.055)/1.055,2.4);
const toGam=l=>l<=.0031308?l*12.92:1.055*Math.pow(l,1/2.4)-.055;
const lin=(a,b,n)=>Array.from({length:n},(_,i)=>a+(b-a)*i/(n-1));

// ---- .cube file
function parseCube(text){
let n=0,lo=[0,0,0],hi=[1,1,1];const v=[];
for(const raw of text.split(/\r\n|\n|\r/)){
const l=raw.trim();if(!l||l[0]==='#')continue;
const p=l.split(/\s+/),k=p[0].toUpperCase();
if(k==='LUT_3D_SIZE'){n=+p[1];if(!(n>1&&n<=129))throw Error('cube');}
else if(k==='DOMAIN_MIN')lo=p.slice(1,4).map(Number);
else if(k==='DOMAIN_MAX')hi=p.slice(1,4).map(Number);
else if(k.startsWith('LUT_'))throw Error('cube1d');
else if(p.length===3&&!/^[A-Z]/.test(k))v.push(+p[0],+p[1],+p[2]);
}
if(!n)n=Math.round(Math.cbrt(v.length/3));
if(n<2||v.length!==n*n*n*3||v.some(x=>!isFinite(x))||lo.concat(hi).some(x=>!isFinite(x)))throw Error('cube');
let gray=true;for(let i=0;gray&&i<v.length;i+=3)gray=Math.max(v[i],v[i+1],v[i+2])-Math.min(v[i],v[i+1],v[i+2])<.02;
return {n,lo,hi,gray,v:Float64Array.from(v)};
}
function lookUp(c,r,g,b){
const n=c.n,at=(x,k)=>clamp((x-c.lo[k])/Math.max(c.hi[k]-c.lo[k],1e-8),0,1)*(n-1);
const x=at(r,0),y=at(g,1),z=at(b,2),i=Math.min(x|0,n-2),j=Math.min(y|0,n-2),k=Math.min(z|0,n-2),out=[0,0,0];
for(let q=0;q<8;q++){const a=q&1,d=q>>1&1,e=q>>2,w=(a?x-i:1-x+i)*(d?y-j:1-y+j)*(e?z-k:1-z+k),o=((k+e)*n*n+(j+d)*n+i+a)*3;
for(let m=0;m<3;m++)out[m]+=w*c.v[o+m];}
return out.map(t=>clamp(t,0,1));
}
// What a .cube made for log video expects, from ordinary linear light.
const mul=(m,v)=>[0,1,2].map(i=>m[i][0]*v[0]+m[i][1]*v[1]+m[i][2]*v[2]);
const INPUT={
srgb:(l,s)=>s,
slog3:l=>mul([[.640693,.273828,.085479],[.068808,.875842,.05535],[.015678,.097727,.886595]],l).map(v=>{v=Math.max(v,0);
return clamp((v>=.01125?420+Math.log10((v+.01)/.19)*261.5:v*(171.2102946929-95)/.01125+95)/1023,0,1);}),
vlog:l=>mul([[.58519615,.32264162,.09216223],[.07858857,.81962711,.10178432],[.02279424,.11421702,.86298874]],l).map(v=>{v=Math.max(v,0);
return clamp(v<.01?5.6*v+.125:.241514*Math.log10(v+.00873)+.598206,0,1);})
};

// ---- the colours that are compared
const hsv=(h,s,v)=>{const i=Math.floor(h*6),f=h*6-i,p=v*(1-s),q=v*(1-s*f),t=v*(1-s*(1-f));return [[v,t,p],[q,v,p],[p,v,t],[p,q,v],[t,p,v],[v,p,q]][i%6];};
function samples(cube,space){
const s=[],gray=[],l=[],g=lin(.02,.98,11);
for(const r of g)for(const y of g)for(const b of g)s.push([r,y,b]);
for(const v of lin(.01,.98,33))s.push([v,v,v]);
for(let i=0;i<24;i++)for(const a of[.45,.85])s.push(hsv(i/24,a,.78));
s.push([.75,.54,.45],[.86,.68,.58],[.58,.41,.34],[.91,.77,.66],[.45,.31,.25],[.72,.56,.48]);
for(const p of s){l.push(p.map(toLin));gray.push(p[0]===p[1]&&p[1]===p[2]);}
if(space!=='srgb'){ // brighter than white, up to one stop
for(const v of lin(1.03,2,32)){l.push([v,v,v]);gray.push(true);}
for(const pk of lin(1.12,2,4))for(let i=0;i<12;i++){l.push(hsv(i/12,.35,1).map(v=>v*pk));gray.push(false);}
for(let i=s.length;i<l.length;i++)s.push(l[i].map(toGam));
}
return {s,l,gray,t:s.map((p,i)=>lookUp(cube,...INPUT[space](l[i],p)))};
}

// ---- colour difference
const XYZ=[[.4124564/.95047,.3575761/.95047,.1804375/.95047],[.2126729,.7151522,.072175],[.0193339/1.08883,.119192/1.08883,.9503041/1.08883]];
const T3=(6/29)**3,FK=1/(3*(6/29)**2);
const lab=p=>{const l=p.map(v=>toLin(clamp(v,0,1))),f=mul(XYZ,l).map(x=>x>T3?Math.cbrt(x):x*FK+4/29);return [116*f[1]-16,500*(f[0]-f[1]),200*(f[1]-f[2])];};
const RAD=Math.PI/180,cosd=d=>Math.cos(d*RAD),deg=(b,a)=>{const d=Math.atan2(b,a)/RAD;return d<0?d+360:d;};
const hueT=h=>1-.17*cosd(h-30)+.24*cosd(2*h)+.32*cosd(3*h+6)-.2*cosd(4*h-63);
function de00(p,q){
const cb=(Math.hypot(p[1],p[2])+Math.hypot(q[1],q[2]))/2,g=1.5-.5*Math.sqrt(cb**7/(cb**7+25**7));
const a1=p[1]*g,a2=q[1]*g,c1=Math.hypot(a1,p[2]),c2=Math.hypot(a2,q[2]),h1=c1>1e-12?deg(p[2],a1):0,h2=c2>1e-12?deg(q[2],a2):0,nz=c1*c2>1e-12;
let d=h2-h1,h=h1+h2;
if(nz){if(Math.abs(d)<=180)h/=2;else{h=(h+(h<360?360:-360))/2;d+=d>180?-360:360;}}else d=0;
const dh=2*Math.sqrt(c1*c2)*Math.sin(d*RAD/2),L=((p[0]+q[0])/2-50)**2,c=(c1+c2)/2;
const x=(q[0]-p[0])/(1+.015*L/Math.sqrt(20+L)),y=(c2-c1)/(1+.045*c),z=dh/(1+.015*c*hueT(h));
const rt=-Math.sin(60*Math.exp(-(((h-275)/25)**2))*RAD)*2*Math.sqrt(c**7/(c**7+25**7));
return Math.sqrt(Math.max(0,x*x+y*y+z*z+rt*y*z));
}
function gap(P,Q){
const d=P.map((p,i)=>de00(lab(p),lab(Q[i]))).sort((a,b)=>a-b),k=.95*(d.length-1),i=Math.floor(k);
return {mean:d.reduce((a,b)=>a+b,0)/d.length,p95:d[i]+(k-i)*((i+1<d.length?d[i+1]:d[i])-d[i])};
}

// ---- the camera
const sym=t=>Float64Array.from(t.slice(1).reverse().map(v=>-v).concat(t));
const FWD=sym(D.fwd),INV=sym(D.inv),CC=.75;
const inv3=m=>{const [a,b,c]=m[0],[d,e,f]=m[1],[g,h,i]=m[2],q=a*(e*i-f*h)-b*(d*i-f*g)+c*(d*h-e*g);
return [[e*i-f*h,c*h-b*i,b*f-c*e],[f*g-d*i,a*i-c*g,c*d-a*f],[d*h-e*g,b*g-a*h,a*e-b*d]].map(r=>r.map(v=>v/q));};
const TI=inv3(D.t);
const knots=e=>{const x=[0];e.forEach((k,s)=>{const n=1<<k;for(let j=1;j<=n;j++)x.push(D.start[s]+j*D.width[s]/n);});return x;};
const interp=(x,X,Y)=>{const n=X.length;if(x<=X[0])return Y[0];if(x>=X[n-1])return Y[n-1];
let a=0,b=n-1;while(b-a>1){const m=a+b>>1;if(x>=X[m])a=m;else b=m;}return Y[a]+(x-X[a])/(X[b]-X[a])*(Y[b]-Y[a]);};
const X1=knots(D.exps1),Y1=[0].concat(D.y1);
// From a picture without filter back to the signal in front of the filter.
function before(p){
p=p.map(v=>Math.max(v,0));
const l=p.map(toLin),pk=Math.max(...l);
if(pk>1+1e-6)return before(l.map(v=>toGam(v/pk))).map(v=>clamp(v*pk,0,8192));
const [r,g,b]=p.map(v=>v*255),y=.299*r+.587*g+.114*b,u=-.168736*r-.331264*g+.5*b,v=.5*r-.418688*g-.081312*b,c=D.coef;
const um=u/((u<0?c[5]:c[7])/64),vm=v/((v>=0?c[4]:c[6])/64);let ui=0,vi=0;
for(const su of[1,-1])for(const sv of[1,-1]){
const k=c[su>0?3:1]/D.den[0],m=c[sv>0?0:2]/D.den[1],q=1-k*m,a=(um-m*vm)/q,e=(vm-k*um)/q;
if((su>0?a>=-1e-6:a<1e-6)&&(sv>0?e>=-1e-6:e<1e-6)){ui=a;vi=e;}}
return [y+1.402*vi,y-.344136*ui-.714136*vi,y+1.772*ui].map(w=>interp(clamp(w,0,255)/255*65500,Y1,X1));
}
const NL=1215;
function lutLimits(o,i){ // lightness steps the hardware takes at the dark and bright end
const c=i%3,k=(i-c)/3,y=Math.floor(k/81);
if(c||y%4)return null;
if(!y)return [-2,63];
const a=Math.floor(k%81/9),b=k%9;
return [a===4&&b===4?-8:a>2&&a<6&&b>2&&b<6?-10:-64,0];
}
const LIM=Array.from({length:NL},(_,i)=>lutLimits(0,i));
// Whole numbers as the camera stores them; K = how much of a change gets through.
function whole(P,cross){
const q={m:P.m.map(v=>rint(clamp(v,-4096,4096))),y:P.y.map(v=>rint(clamp(v,0,65500))),
c:P.c.map((v,i)=>rint(i<4?clamp(v,-cross,cross):clamp(v,0,255))),l:new Float64Array(NL),kl:new Float64Array(NL)};
for(let i=0;i<NL;i++){const v=P.l[i];let w=rint(clamp(v,-64,63)),k=v>=-64&&v<=63?1:0;const m=LIM[i];
if(m){if(m[1]===63){if(w<m[0]){w=m[0];k=0;}}
else{if(w<m[0]){w=m[0];k=0;}else if(w===m[0])k*=.5;if(w>0){w=0;k=0;}else if(w===0)k*=.5;}}
q.l[i]=w;q.kl[i]=k;}
return q;
}
const mm=(a,b)=>a.map(r=>[0,1,2].map(j=>r[0]*b[0][j]+r[1]*b[1][j]+r[2]*b[2][j]));
const tr=a=>[0,1,2].map(i=>a.map(r=>r[i]));
const three=v=>[0,3,6].map(i=>[v[i],v[i+1],v[i+2]]);
const effective=m=>mm(mm(D.t,three(m.map(v=>v/1024))),TI);

// Runs all samples through the camera. With G it also collects the slopes of the error.
function run(q,ex,S,useLut,out,G,W){
const n=S.n,X=S.x,M=effective(q.m),KX=ex.k,at=ex.at,Y=q.y,c=q.c,L=q.l;
const [[a00,a01,a02],[a10,a11,a12],[a20,a21,a22]]=M,gM=new Float64Array(9),gY=G&&new Float64Array(97),gC=new Float64Array(8),gL=G&&new Float64Array(NL);
const id=[0,0,0],tt=[0,0,0],sl=[0,0,0],xx=[0,0,0],e=[0,0,0],rgb=[0,0,0],gr=[0,0,0],lp=[0,0,0],nx=[0,0,0],w8=new Float64Array(8),o8=new Int32Array(8);
for(let s=0;s<n;s++){
const x0=X[3*s],x1=X[3*s+1],x2=X[3*s+2];
xx[0]=a00*x0+a01*x1+a02*x2;xx[1]=a10*x0+a11*x1+a12*x2;xx[2]=a20*x0+a21*x1+a22*x2;
for(let i=0;i<3;i++){
const v=xx[i]<0?0:xx[i]>8192?8192:xx[i];let k=at[v|0];while(k<95&&v>=KX[k+1])k++;
const lo=k?Y[k-1]:0,h=KX[k+1]-KX[k],d=Y[k]-lo,t=(v-KX[k])/h;
id[i]=k;tt[i]=t;sl[i]=xx[i]>=0&&xx[i]<=8192?d/h:0;e[i]=(lo+t*d)*(255/65500);
}
const y=.299*e[0]+.587*e[1]+.114*e[2],u=-.168736*e[0]-.331264*e[1]+.5*e[2],v=.5*e[0]-.418688*e[1]-.081312*e[2];
const iu=u>=0?3:1,iv=v>=0?0:2,ku=c[iu]/D.den[0],kv=c[iv]/D.den[1],vm=v+ku*u,um=u+kv*v,jv=vm>=0?4:6,ju=um<0?5:7,gv=c[jv]/64,gu=c[ju]/64;
let yy=y,uu=gu*um,vv=gv*vm,ky=1,du=0,dv=0,fu=0,fv=0,dyU=0,dyV=0,ddU=[0,0,0],ddV=ddU,ddY=ddU;
if(useLut){
let p=uu*4+512,r=vv*4+512,ok=p>=0&&p<=1024;p=p<0?0:p>1024?1024:p;let i=p|0;if(i>1023)i=1023;du=ok?4*(INV[i+1]-INV[i]):0;const cu=INV[i]+(p-i)*(INV[i+1]-INV[i]);
ok=r>=0&&r<=1024;r=r<0?0:r>1024?1024:r;i=r|0;if(i>1023)i=1023;dv=ok?4*(INV[i+1]-INV[i]):0;const cv=INV[i]+(r-i)*(INV[i+1]-INV[i]);
const py=clamp(yy/64,0,4),pu=clamp(cu/32+4,0,8),pv=clamp(cv/32+4,0,8),iy=Math.min(py|0,3),ia=Math.min(pu|0,7),ib=Math.min(pv|0,7),ty=py-iy,ta=pu-ia,tb=pv-ib;
const d=[0,0,0],sy=yy>=0&&yy<=256?1/64:0,sa=cu>=-128&&cu<=128?1/32:0,sb=cv>=-128&&cv<=128?1/32:0;ddY=[0,0,0];ddU=[0,0,0];ddV=[0,0,0];
for(let z=0;z<8;z++){const h=z&1,j=z>>1&1,k=z>>2,wy=k?ty:1-ty,wa=j?ta:1-ta,wb=h?tb:1-tb,o=((iy+k)*81+(ia+j)*9+ib+h)*3,w=wy*wa*wb;w8[z]=w;o8[z]=o;
const gy=(k?1:-1)*wa*wb*sy,ga=(j?1:-1)*wy*wb*sa,gb=(h?1:-1)*wy*wa*sb;
for(let m=0;m<3;m++){const q=L[o+m];d[m]+=w*q;ddY[m]+=gy*q;ddU[m]+=ga*q;ddV[m]+=gb*q;}}
const yo=yy+d[0];ky=yo>=0&&yo<=255?1:0;yy=clamp(yo,0,255);
p=cu+d[1]*CC+128;ok=p>=0&&p<=256;p=p<0?0:p>256?256:p;i=p|0;if(i>255)i=255;fu=ok?(FWD[i+1]-FWD[i])/4:0;uu=(FWD[i]+(p-i)*(FWD[i+1]-FWD[i]))/4;
p=cv+d[2]*CC+128;ok=p>=0&&p<=256;p=p<0?0:p>256?256:p;i=p|0;if(i>255)i=255;fv=ok?(FWD[i+1]-FWD[i])/4:0;vv=(FWD[i]+(p-i)*(FWD[i+1]-FWD[i]))/4;
}
rgb[0]=(yy+1.402*vv)/255;rgb[1]=(yy-.344136*uu-.714136*vv)/255;rgb[2]=(yy+1.772*uu)/255;
if(out){out[s]=rgb.map(a=>clamp(a,0,1));}
if(!G)continue;
// error of this sample and its slopes, back to front
for(let i=0;i<3;i++){const a=rgb[i]<0?0:rgb[i]>1?1:rgb[i];lp[i]=toLin(a);nx[i]=a<=.04045?1/12.92:2.4*lp[i]/(a+.055);gr[i]=a;}
const fx=XYZ[0][0]*lp[0]+XYZ[0][1]*lp[1]+XYZ[0][2]*lp[2],fy=XYZ[1][0]*lp[0]+XYZ[1][1]*lp[1]+XYZ[1][2]*lp[2],fz=XYZ[2][0]*lp[0]+XYZ[2][1]*lp[1]+XYZ[2][2]*lp[2];
const qx=fx>T3?Math.cbrt(fx):fx*FK+4/29,qy=fy>T3?Math.cbrt(fy):fy*FK+4/29,qz=fz>T3?Math.cbrt(fz):fz*FK+4/29;
const R=S.ref,o=11*s,dl=116*qy-16-R[o],da=500*(qx-qy)-R[o+1],db=200*(qy-qz)-R[o+2];
const el=dl*R[o+3],ec=da*R[o+4]+db*R[o+5],eh=da*R[o+6]+db*R[o+7],E=Math.sqrt(el*el+ec*ec+eh*eh+1e-6),F=W.plain*Math.sqrt(dl*dl+da*da+db*db+1e-6)||1,w=W.w[s];
const pl=W.plain*W.plain/F;
let hl=w*(el*R[o+3]/E+pl*dl),ha=w*((ec*R[o+4]+eh*R[o+6])/E+pl*da),hb=w*((ec*R[o+5]+eh*R[o+7])/E+pl*db);
if(W.gray&&S.gray[s]){ha+=W.gray*da;hb+=W.gray*db;}
const kx=500*ha*(fx>T3?qx/(3*fx):FK),kY=(116*hl-500*ha+200*hb)*(fy>T3?qy/(3*fy):FK),kz=-200*hb*(fz>T3?qz/(3*fz):FK);
for(let i=0;i<3;i++)gr[i]=rgb[i]>=0&&rgb[i]<=1?((kx*XYZ[0][i]+kY*XYZ[1][i]+kz*XYZ[2][i])*nx[i]+W.mse*(gr[i]-R[o+8+i]))/255:0;
let by=gr[0]+gr[1]+gr[2],bu=-.344136*gr[1]+1.772*gr[2],bv=1.402*gr[0]-.714136*gr[1];
if(useLut){by*=ky;const zu=bu*fu*CC,zv=bv*fv*CC;
for(let z=0;z<8;z++){const p=o8[z],k=w8[z];gL[p]+=k*by;gL[p+1]+=k*zu;gL[p+2]+=k*zv;}
const nu=(bu*fu+by*ddU[0]+zu*ddU[1]+zv*ddU[2])*du,nv=(bv*fv+by*ddV[0]+zu*ddV[1]+zv*ddV[2])*dv;by+=by*ddY[0]+zu*ddY[1]+zv*ddY[2];bu=nu;bv=nv;}
gC[ju]+=bu*um/64;gC[jv]+=bv*vm/64;bu*=gu;bv*=gv;
gC[iu]+=bv*u/D.den[0];gC[iv]+=bu*v/D.den[1];const tu=bu+ku*bv;bv+=kv*bu;bu=tu;
if(W.onlyC)continue;
const ge=[.299*by-.168736*bu+.5*bv,.587*by-.331264*bu-.418688*bv,.114*by+.5*bu-.081312*bv];
for(let i=0;i<3;i++){const g=ge[i]*(255/65500),t=tt[i],k=id[i],z=g*sl[i];gY[k]+=g*(1-t);gY[k+1]+=g*t;gM[3*i]+=z*x0;gM[3*i+1]+=z*x1;gM[3*i+2]+=z*x2;}
}
if(!G)return;
G.c=gC;if(W.onlyC)return;
G.m=mm(mm(tr(D.t),three(gM)),tr(TI)).flat().map(v=>v/1024);G.y=gY.slice(1);G.l=gL;
}

// ---- keeping the result smooth and natural
const LW=(()=>{const c=lin(-128,128,9).map(v=>FWD[v+128]/4),w=[];
for(let y=0;y<5;y++)for(const u of c)for(const v of c){const Y=y*64,r=[Y+1.402*v,Y-.344136*u-.714136*v,Y+1.772*u].every(k=>k/255>=-.01&&k/255<=1.01),h=Math.hypot(u,v),e=y%4===0&&h>=48;
w.push(!r||e?2.5:h<=72?.5:1);}return w;})();
const LAP=[[81,5],[9,9],[1,9]].map(([st,n],ax)=>{const r=[];for(let k=0;k<405;k++){const p=ax===0?Math.floor(k/81):ax===1?Math.floor(k/9)%9:k%9;
if(p>0&&p<n-1)r.push([k,st,clamp(.5*LW[k]+.25*(LW[k+st]+LW[k-st]),.5,2.5)]);}return r;});
function keep(q,G,useLut,cross){
const m=q.m,rs=[0,1,2].map(i=>m[3*i]+m[3*i+1]+m[3*i+2]),a=(rs[0]+rs[1]+rs[2])/3;
for(let i=0;i<9;i++){G.m[i]+=120*(rs[Math.floor(i/3)]-a)/1048576+80*(a-1024)/1048576;if(i%4)G.m[i]+=12/9*m[i]/1048576;}
const y=q.y;for(let i=1;i<96;i++)if(1-(y[i]-y[i-1])>0){G.y[i]-=.05;G.y[i-1]+=.05;}
for(let i=1;i<95;i++){const g=.5/94*(y[i+1]-2*y[i]+y[i-1])/429025;G.y[i+1]+=g;G.y[i]-=2*g;G.y[i-1]+=g;}
const c=q.c;
if(cross>0){for(let i=0;i<4;i++)G.c[i]+=.04*c[i]/256;for(let i=0;i<2;i++){const d=.12*(c[i]-c[i+2])/256;G.c[i]+=d;G.c[i+2]-=d;}}
else for(let i=0;i<4;i++)G.c[i]+=.01*c[i]/4096;
for(let i=4;i<8;i++)G.c[i]+=.01*(c[i]-D.coef[i])/4096;
if(useLut){const L=q.l,g=G.l;
for(const r of LAP){const f=.016/(r.length*3);for(const [k,st,w] of r)for(let j=0;j<3;j++){const o=k*3+j,s=st*3,d=f*w*(L[o+s]-2*L[o]+L[o-s]);g[o+s]+=d;g[o]-=2*d;g[o-s]+=d;}}
for(let i=0;i<NL;i++)g[i]=(g[i]+.05*L[i]/(3969*NL))*q.kl[i];}
}
class Adam{
constructor(a){this.a=a.map(([p,lr])=>({p,lr,m:new Float64Array(p.length),v:new Float64Array(p.length)}));this.t=0;}
step(gs,rate){const t=++this.t,b=1-.9**t,d=Math.sqrt(1-.999**t);
this.a.forEach(({p,lr,m,v},k)=>{const g=gs[k],r=rate(lr)/b;for(let i=0;i<p.length;i++){m[i]=.9*m[i]+.1*g[i];v[i]=.999*v[i]+.001*g[i]*g[i];p[i]-=r*m[i]/(Math.sqrt(v[i])/d+1e-8);}});}
}
const slow=(t,T,end)=>lr=>end+(lr-end)*(1+Math.cos(Math.PI*t/T))/2;
const curve=e=>{const k=knots(e),at=new Uint8Array(8193);let j=0;for(let v=0;v<=8192;v++){while(j<95&&v>=k[j+1])j++;at[v]=j;}return {e,k,at};};

// ---- where the tone curve needs its points
function smooth(X,Y){ // monotone cubic
const n=X.length,h=[],s=[],d=new Float64Array(n);for(let i=0;i<n-1;i++){h.push(X[i+1]-X[i]);s.push((Y[i+1]-Y[i])/h[i]);}
for(let k=1;k<n-1;k++)if(s[k-1]*s[k]>0){const a=2*h[k]+h[k-1],b=h[k]+2*h[k-1];d[k]=(a+b)/(a/s[k-1]+b/s[k]);}
const end=(h0,h1,s0,s1)=>{const v=((2*h0+h1)*s0-h0*s1)/(h0+h1);return v*s0<=0?0:Math.abs(v)>3*Math.abs(s0)?3*s0:v;};
d[0]=end(h[0],h[1],s[0],s[1]);d[n-1]=end(h[n-2],h[n-3],s[n-2],s[n-3]);
return x=>{x=clamp(x,X[0],X[n-1]);let a=0,b=n-1;while(b-a>1){const m=a+b>>1;if(x>=X[m])a=m;else b=m;}
const t=(x-X[a])/h[a],u=t*t,w=u*t;return (2*w-3*u+1)*Y[a]+(w-2*u+t)*h[a]*d[a]+(3*u-2*w)*Y[a+1]+(w-u)*h[a]*d[a+1];};
}
const rising=y=>{for(let i=1;i<y.length;i++)if(y[i]<y[i-1])y[i]=y[i-1];return y;};
function betterPoints(old,y,xs){
const f=smooth(knots(old),rising([0].concat(Array.from(y)))),N=xs.length;
const cost=(s,e)=>{const a=D.start[s],b=a+D.width[s],dx=lin(a,b,33),dy=dx.map(f),kx=lin(a,b,(1<<e)+1),ky=kx.map(f);
const u=dx.reduce((m,x,i)=>m+((interp(x,kx,ky)-dy[i])/65500)**2,0)/33*Math.max((dy[32]-dy[0])/65500,.02),p=xs.filter(x=>(s?x>a:x>=a)&&x<=b);
return p.length<8?u:p.reduce((m,x)=>m+((interp(x,kx,ky)-f(x))/65500)**2,0)/N+.15*u;};
const C=D.width.map((w,s)=>(w<2048?[1,2,3,4,5]:[2,3,4,5]).map(e=>[e,cost(s,e)]));
let best=new Map([[0,[0,[]]]]);
for(const cs of C){const nx=new Map();for(const [cap,[v,p]] of best)for(const [e,k] of cs){const t=cap+(1<<e);if(t<=96&&!(nx.has(t)&&nx.get(t)[0]<=v+k))nx.set(t,[v+k,p.concat(e)]);}best=nx;}
const was=old.reduce((t,e,s)=>t+(C[s].find(k=>k[0]===e)||[0,cost(s,e)])[1],0),r=best.get(96);
return !r||was<=1e-12||r[0]>=.92*was?old:r[1];
}

// ---- the whole conversion
function refer(S,T){const R=S.ref=new Float64Array(S.n*11);
T.forEach((t,i)=>{const o=i*11,[L,a,b]=lab(t),c=Math.sqrt(a*a+b*b+1e-8),q=(L-50)**2,sc=1/(1+.045*c),sh=1/(1+.015*c*hueT(deg(b,a))),k=c>1e-2;
R.set([L,a,b,1/(1+.015*q/Math.sqrt(20+q)),k?a/c*sc:sc,k?b/c*sc:0,k?-b/c*sh:0,k?a/c*sh:sh,t[0],t[1],t[2]],o);});}
const mono=m=>[0,1,2].every(c=>Math.max(Math.abs(m[c]-m[3+c]),Math.abs(m[c]-m[6+c]),Math.abs(m[3+c]-m[6+c]))<=48);
const spread=v=>{const a=v.reduce((x,y)=>x+y,0)/v.length;return Math.sqrt(v.reduce((x,y)=>x+(y-a)**2,0)/v.length);};
function convert(cube,space,say){
const {s,t,gray}=samples(cube,space),n=s.length,S={n,gray,x:new Float64Array(3*n)};
s.forEach((p,i)=>S.x.set(before(p),3*i));refer(S,t);
const flat=spread(t.map(p=>-.168736*p[0]-.331264*p[1]+.5*p[2]))<.015&&spread(t.map(p=>.5*p[0]-.418688*p[1]-.081312*p[2]))<.015;
const same=t.reduce((a,p,i)=>a+p.reduce((b,v,k)=>b+Math.abs(v-clamp(s[i][k],0,1)),0),0)/(3*n)<.015,cross=flat||same?0:24;
const w=s.map((p,i)=>{if(gray[i]||Math.max(...p)>1.0001)return 1;const [L,a,b]=lab(p),c=Math.hypot(a,b),h=Math.atan2(b,a)/RAD;
return 1+(c>=6&&c<=55?.5:0)+(h>=15&&h<=75&&L>=25&&L<=85&&c>=8&&c<=48?2:0);}),sw=w.reduce((a,b)=>a+b,0);
const W={w:w.map(v=>v/sw),plain:.15,mse:80/(3*n),gray:.08/gray.filter(Boolean).length};
const P={m:Float64Array.from([1024,0,0,0,1024,0,0,0,1024]),y:Float64Array.from(D.y1),c:Float64Array.from(D.coef,(v,i)=>i<4?0:v),l:new Float64Array(NL)};
if(S.x.some(v=>v>4096.5)){const a=Math.min(65490,Math.max(P.y[78]+20,65050));lin(a,65495,17).forEach((v,i)=>P.y[79+i]=v);}
let ex=curve(D.exps1),done=0,total=2050;const tick=()=>{if(++done%25===0)say(Math.min(done/total,.99));};
const G={};
const hold=()=>{for(let i=0;i<4;i++)P.c[i]=clamp(P.c[i],-cross,cross);};
const slopes=(useLut)=>{const q=whole(P,cross);run(q,ex,S,useLut,null,G,W);keep(q,G,useLut,cross);
for(let i=0;i<9;i++)if(Math.abs(P.m[i])>4096)G.m[i]=0;for(let i=0;i<96;i++)if(P.y[i]<0||P.y[i]>65500)G.y[i]=0;
for(let i=4;i<8;i++)if(P.c[i]<0||P.c[i]>255)G.c[i]=0;};
let o=new Adam([[P.m,25],[P.y,25]]);
for(let k=0;k<350;k++){slopes(false);o.step([G.m,G.y],slow(k,350,2));tick();}
const first={m:P.m.slice(),y:P.y.slice(),c:P.c.slice()};

const finish=()=>{
let o=new Adam([[P.c,1.2],[P.m,3],[P.y,12]]);
for(let k=0;k<250;k++){slopes(false);o.step([G.c,G.m,G.y],r=>r);hold();tick();}
o=new Adam([[P.l,.45],[P.c,.35],[P.m,1.5],[P.y,6]]);
for(let k=0;k<600;k++){slopes(true);o.step([G.l,G.c,G.m,G.y],slow(k,600,.05));hold();tick();}
const q=whole(P,cross);rising(q.y);
const out=[];run(q,ex,S,true,out);
const m=Array.from(q.m),c=Array.from(q.c),g=gap(out,t),live={m,c};
if(!(mono(m)||flat||Math.max(...m.map((v,i)=>Math.abs(v-(i%4?0:1024))))<=160)){ // the screen: a milder matrix, matched to the photo
live.m=m.map((v,i)=>rint((i%4?0:1024)+(v-(i%4?0:1024))*.9));
const Z={n,gray,x:S.x};refer(Z,out);
const V={w:new Float64Array(n).fill(1/n),plain:0,mse:40/(3*n),gray:0,onlyC:true},B={m:live.m,y:q.y,c:Float64Array.from(c,(v,i)=>i<4?clamp(v,-cross+.02,cross-.02):v),l:q.l};
const a=new Adam([[B.c,.8]]),H={};
for(let k=0;k<60;k++){const r={...B,c:B.c.map((v,i)=>rint(i<4?clamp(v,-cross,cross):clamp(v,0,255)))};run(r,ex,Z,true,null,H,V);
for(let i=0;i<2;i++){const d=.08*(r.c[i]-r.c[i+2])/256;H.c[i]+=d;H.c[i+2]-=d;}
a.step([H.c],r=>r);for(let i=0;i<8;i++)B.c[i]=i<4?clamp(B.c[i],-cross,cross):clamp(B.c[i],1,255);}
const tries=[Array.from(B.c,(v,i)=>rint(i<4?clamp(v,-cross,cross):clamp(v,0,255))),c.map((v,i)=>{const r=rint(D.coef[i]+(v-D.coef[i])*.95);return i<4?clamp(r,-cross,cross):r;})];
const e=tries.map(k=>{const r=[];run({...B,c:k},ex,S,true,r);return gap(r,out).mean;});live.c=tries[e[0]<=e[1]?0:1];
}
return {m,c,live,y:Array.from(q.y),l:Array.from(q.l),ex,...g};
};
const M=effective(whole(P,cross).m),xs=[];
for(let i=0;i<n;i++)for(const v of mul(M,[S.x[3*i],S.x[3*i+1],S.x[3*i+2]]))xs.push(clamp(v,0,8192));
const e2=betterPoints(D.exps1,P.y,xs);
if(e2===D.exps1)total=1200;
let best=finish();
if(e2!==D.exps1){
const f=smooth(X1,rising([0].concat(Array.from(first.y))));ex=curve(e2);
P.m.set(first.m);P.c.set(first.c);P.l.fill(0);P.y.set(rising(ex.k.slice(1).map(x=>clamp(f(x),0,65500))));
const two=finish();if(two.mean<=best.mean&&two.mean+.15*two.p95<best.mean+.15*best.p95)best=two;
}
return best;
}

// ---- into the camera's file format (one version 1 entry; name and checksum are added by the page)
function entry(r){
const b=new Uint8Array(2604),v=new DataView(b.buffer),i16=(o,a)=>a.forEach((x,i)=>v.setInt16(o+2*i,x,true)),u32=(o,a)=>a.forEach((x,i)=>v.setUint32(o+4*i,x,true));
b[109]=10;u32(112,[15,2]);i16(120,r.m);i16(138,r.live.m);i16(156,r.c);i16(172,r.live.c);b.set([32,32,1,0],188);
D.perm.forEach((p,i)=>v.setUint32(192+4*p,(r.l[3*i]&127)<<16|(r.l[3*i+1]&127)<<8|r.l[3*i+2]&127,true));
const x1=r.ex.k.slice(1),k=x1.map((x,i)=>r.y[i]/Math.max(interp(x,X1.slice(1),D.y1),1));
u32(1812,rising(knots(D.exps0).slice(1).map((x,i)=>clamp(rint(D.y0[i]*interp(x,x1,k)),0,65500))));u32(2196,r.y);
b.set(D.exps0,2580);b.set(r.ex.e,2589);b[2598]=clamp(rint(r.mean*20),1,255);b[2599]=clamp(rint(r.p95*10),0,255);return b;
}
// The sample picture (colours as bytes): as the .cube makes it, and as the camera will.
function preview(cube,space,r,pal){
const n=pal.length/3,p=Array.from({length:n},(_,i)=>[pal[3*i]/255,pal[3*i+1]/255,pal[3*i+2]/255]),S={n,x:Float64Array.from(p.flatMap(before))},o=[];
run({m:r.m,y:r.y,c:r.c,l:r.l},r.ex,S,true,o);
const by=a=>Uint8Array.from(a.flat(),v=>rint(v*255));
return {cube:by(p.map(q=>lookUp(cube,...INPUT[space](q.map(toLin),q)))),cam:by(o)};
}
if(typeof importScripts==='function')onmessage=e=>{const {text,space,pal}=e.data;
try{const c=parseCube(text),r=convert(c,space,f=>postMessage({f}));postMessage({entry:entry(r),gray:c.gray,pics:preview(c,space,r,pal)});}
catch(x){postMessage({err:x.message==='cube1d'?'cube1d':'cube'});}};
