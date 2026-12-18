
// 与 CPU sample 使用同一混合定义。重叠过渡按从暗到亮依次混合。
uniform float fateRampEnabled, fateRampAA;
uniform int fateRampCount;
uniform float fateRampEdges[7], fateRampSoft[7];
uniform vec3 fateRampColors[8];
vec4 fateRamp(float x) {
  vec3 rgb=fateRampColors[0]; float progress=0.0;
  // 在动态分支之外求导，避免非一致控制流导致未定义导数。
  float aa=fwidth(x)*0.75*fateRampAA;
  for(int i=0;i<7;i++) {
    if(i+1 < fateRampCount) {
      float e=fateRampEdges[i], w=max(fateRampSoft[i],aa);
      float t=w>0.0?smoothstep(e-w,e+w,x):step(e,x);
      rgb=mix(rgb,fateRampColors[i+1],t);
      progress=mix(progress,float(i+1)/float(fateRampCount-1),t);
    }
  }
  return vec4(rgb,progress);
}

uniform vec3 nprKey,nprRim,nprAmbient,nprFront,nprSide,nprPulsePosition;
uniform float nprPulse;
uniform float nprKind,nprBands,nprA,nprB,nprSoft,nprShade,nprFill,nprRimStrength,nprShine,nprMask,nprMode;
float nprEdge(float x,float e){
 float w=max(nprSoft,max(fwidth(x)*.75,.003));
 return smoothstep(e-w,e+w,x);
}
vec3 applyNpr(vec3 base, vec3 N, vec3 V, vec3 pView){
 vec3 L=normalize(nprKey);
 vec3 H=normalize(L+V);
 float d=dot(N,L)*.5+.5;
 float front=smoothstep(-.26,.22,dot(N,nprFront));
 float side=dot(N,nprSide), Lside=dot(L,nprSide);
 if (nprKind>.5 && nprKind<1.5){
   // Head-local cheek mask keeps nose micro-normals from driving the face terminator.
   float mask=.66+Lside*side*.29-abs(side)*.14;
   float frontal=smoothstep(.12,.80,dot(N,nprFront));
   float eyeSafe=mix(.89,.997,frontal);
   d=mix(d,mask,max(nprMask,eyeSafe)*front);
 }
 float a=nprEdge(d,nprA), b=nprEdge(d,nprB);
 float band=a;
 if(nprKind>.5&&nprKind<1.5&&nprMode==0.)band=smoothstep(nprA-.025,nprA+.023,d);
 if(nprBands>2.5)band=.56*a+.44*b;
 if(nprBands>3.5)band=.28*nprEdge(d,nprA)+.34*nprEdge(d,(nprA+nprB)*.5)+.38*b;
 vec3 shadow=mix(vec3(nprShade),nprAmbient*nprShade,.34);
 if(nprMode==0. && nprKind<.5){
   // Posterize low-contrast textile details into larger fields without changing garment hue.
   float y=dot(base,vec3(.2126,.7152,.0722));
   float quant=floor(sqrt(y)*10.+.5)/10.;
   base*=mix(1.,(quant*quant+.004)/(y+.004),.72);
 }
 vec4 programmable=fateRamp(d);
 vec3 result=base*mix(shadow,vec3(1.04),band);
 if(fateRampEnabled>0.5){ result=base*programmable.rgb; band=programmable.a; }
 float facing=clamp(dot(N,V),0.,1.);
 float fres=pow(1.-facing,2.6);
 float rimMask=smoothstep(.14,.78,dot(N,normalize(-L+vec3(0.,.38,.39))));
 result+=base*nprAmbient*nprFill*(.75-.55*band);
 result+=nprRim*fres*rimMask*nprRimStrength*(nprKind>3.5?.12:1.);
 if(nprKind>2.5 && nprKind<3.5){
   float gl=smoothstep(.75,.95,dot(N,H))*smoothstep(.35,.85,1.-abs(N.y+.17));
   result+=mix(nprAmbient,nprRim,.57)*gl*nprShine*.30;
 }
 if(nprKind>.5 && nprKind<1.5 && nprMode==1.){
   float cheek=pow(clamp(1.-abs(abs(side)-.49)*1.80,0.,1.),3.);
   result=mix(result,result*vec3(1.11,.81,.88)+vec3(.034,.004,.011),cheek*front*.31);
 }
 if(nprKind>1.5 && nprKind<2.5){
   float gl=pow(max(0.,dot(N,H)),22.)*nprShine;
   result=base*(fateRampEnabled>0.5?programmable.rgb:vec3(.94))+gl*.12;
 }
 if(nprKind>3.5 && nprKind<4.5)result=base*(fateRampEnabled>0.5?programmable.rgb:vec3(.9));
 if(nprKind>4.5 || (nprMode==2. && nprKind<.5)){
   float gl=pow(max(0.,dot(N,H)),nprKind>4.5?26.:9.);
   result+=nprRim*gl*nprShine*(nprKind>4.5?.36:.17);
 }
 vec3 pulseOffset=nprPulsePosition-pView;
 float pulseFalloff=1./(1.+dot(pulseOffset,pulseOffset)*9.);
 float facingPulse=clamp(dot(N,normalize(pulseOffset))*.65+.45,0.,1.);
 return max(result + vec3(.13,.53,.60)*nprPulse*pulseFalloff*facingPulse,vec3(0.));
}
