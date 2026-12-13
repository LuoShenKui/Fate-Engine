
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
