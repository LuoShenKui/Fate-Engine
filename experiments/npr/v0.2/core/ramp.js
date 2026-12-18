// 可编程色阶：颜色使用线性 RGB 倍率（允许 HDR），阈值使用 [0,1] 光照域。
(() => {
  'use strict';
  const MAX = 8;
  const roles = ['cloth','face','eye','hair','line','accent'];
  const finite = (x,min,max) => typeof x === 'number' && Number.isFinite(x) && x >= min && x <= max;
  // 严格校验，而不是静默修复无效配置；返回独立副本。
  function validate(r) {
    if (!r || !Array.isArray(r.colors) || r.colors.length < 1 || r.colors.length > MAX) throw Error('色阶数量必须为 1–8');
    const n = r.colors.length-1;
    if (!r.colors.every(c=>Array.isArray(c)&&c.length===3&&c.every(v=>finite(v,0,4)))) throw Error('每阶颜色必须为三个 0–4 线性 RGB 值');
    if (!Array.isArray(r.thresholds)||r.thresholds.length!==n||!r.thresholds.every((v,i)=>finite(v,0,1)&&v>0&&v<1&&(i===0||v>r.thresholds[i-1]))) throw Error('阈值必须严格递增且位于 (0,1)');
    if (!Array.isArray(r.softness)||r.softness.length!==n||!r.softness.every(v=>finite(v,0,0.5))) throw Error('每个阈值必须设置 0–0.5 的半过渡宽度');
    if (r.antialias!==undefined&&typeof r.antialias!=='boolean') throw Error('antialias 必须为布尔值');
    return {colors:r.colors.map(c=>c.slice()),thresholds:r.thresholds.slice(),softness:r.softness.slice(),antialias:r.antialias??true};
  }
  // 每个角色材质可以独立覆盖整条色带；未知语义标签直接报错。
  function validateConfig(c) {
    if(!c||c.version!==1) throw Error('不支持的 Ramp 配置版本');
    if(c.byRole!==undefined&&(!c.byRole||typeof c.byRole!=='object'||Array.isArray(c.byRole)))throw Error('byRole 必须为对象');
    const byRole={};
    for(const [role,r] of Object.entries(c.byRole??{})){if(!roles.includes(role))throw Error('未知材质语义: '+role);byRole[role]=validate(r);}
    return {version:1,default:validate(c.default),byRole};
  }
  const mix=(a,b,t)=>a+(b-a)*t;
  // CPU 参考实现用于可重复验收；像素导数由测试者显式传入。
  function sample(r,x,derivative=0){
    r=validate(r);if(!finite(x,0,1)||!finite(derivative,0,1))throw Error('非法采样输入');
    let rgb=r.colors[0].slice(),progress=0;
    for(let i=0;i<r.thresholds.length;i++){
      const e=r.thresholds[i],w=Math.max(r.softness[i],r.antialias?derivative*.75:0);
      let t=w===0?Number(x>=e):Math.max(0,Math.min(1,(x-e+w)/(2*w)));if(w>0)t=t*t*(3-2*t);
      rgb=rgb.map((v,j)=>mix(v,r.colors[i+1][j],t));progress=mix(progress,(i+1)/r.thresholds.length,t);
    }return {rgb,progress};
  }
  // 固定数组长度避免每增加一个色阶就重新编译 Shader；uniform 在每个材质中独立。
  function uniforms(){return {fateRampEnabled:{value:0},fateRampCount:{value:1},fateRampEdges:{value:new Float32Array(7)},fateRampSoft:{value:new Float32Array(7)},fateRampColors:{value:new Float32Array(24)},fateRampAA:{value:1}};}
  function apply(u,r){
    if(!r){u.fateRampEnabled.value=0;return;}
    r=validate(r);u.fateRampCount.value=r.colors.length;u.fateRampEdges.value.fill(0);u.fateRampSoft.value.fill(0);u.fateRampColors.value.fill(0);
    u.fateRampEdges.value.set(r.thresholds);u.fateRampSoft.value.set(r.softness);u.fateRampColors.value.set(r.colors.flat());u.fateRampAA.value=Number(r.antialias);u.fateRampEnabled.value=1;
  }
  const glsl=`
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
`;
  // 在历史面影、材质专用高光与脉冲染光之前/之后保持原有运算顺序；仅替换色阶底色。
  function inject(source){
    const marker='vec3 result=base*mix(shadow,vec3(1.04),band);';
    if(source.split(marker).length!==2)throw Error('历史 Shader 注入点不唯一');
    // 眼睛和线材质的历史覆盖必须在可编程模式下保留用户颜色；旧模式数值不变。
    return glsl+source.replace(marker,`vec4 programmable=fateRamp(d);\n vec3 result=base*mix(shadow,vec3(1.04),band);\n if(fateRampEnabled>0.5){ result=base*programmable.rgb; band=programmable.a; }`)
      .replace('result=base*.94+gl*.12;', 'result=base*(fateRampEnabled>0.5?programmable.rgb:vec3(.94))+gl*.12;')
      .replace('result=base*.9;', 'result=base*(fateRampEnabled>0.5?programmable.rgb:vec3(.9));');
  }
  const example={version:1,default:{colors:[[.20,.24,.40],[.42,.40,.57],[.65,.58,.68],[.86,.78,.82],[1.04,1.02,1]],thresholds:[.25,.43,.62,.82],softness:[.008,.012,.02,.015]},byRole:{face:{colors:[[.65,.47,.52],[.92,.78,.79],[1.04,1.01,1]],thresholds:[.39,.72],softness:[.025,.035]},hair:{colors:[[.22,.24,.40],[.50,.48,.65],[.82,.78,.92],[1.15,1.08,1.05]],thresholds:[.28,.57,.81],softness:[.015,.02,.012]}}};
  window.FateRamp=Object.freeze({MAX,roles:Object.freeze(roles),validate,validateConfig,sample,uniforms,apply,glsl,inject,example:()=>validateConfig(example)});
})();
