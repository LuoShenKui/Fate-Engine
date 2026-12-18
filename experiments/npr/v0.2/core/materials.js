// Three.js 适配层：依赖由各原型传入，因此不绑定打包器生成的类名。
(() => {
  'use strict';
  const core=window.FateNPR, ramp=window.FateRamp;
  const kind={cloth:0,face:1,eye:2,hair:3,line:4,accent:5};
  // 语义优先级：mesh 显式标记 > material 显式标记 > 旧 VRoid 名称。
  function resolveRole(mesh,material){
    const explicit=mesh?.userData?.fateRole??material?.userData?.fateRole;
    if(explicit!==undefined){if(!Object.hasOwn(kind,explicit))throw Error('未知 fateRole: '+explicit);return explicit;}
    return core.classifyVRoid(material?.name??'');
  }
  function replaceOnce(source,marker,replacement){if(source.split(marker).length!==2)throw Error('Shader chunk 不唯一: '+marker);return source.replace(marker,replacement);}
  function surfaceFactory({Material,vec,color,variant,registry},source,role){
    if(!Object.hasOwn(kind,role))throw Error('未知材质语义: '+role);
    const mat=new Material({name:source.name,color:source.color.clone(),map:source.map,side:source.side,opacity:source.opacity,transparent:source.transparent,alphaTest:source.alphaTest,depthWrite:source.depthWrite,roughness:1,metalness:0,vertexColors:source.vertexColors});
    // 保留原始头发 cutout 策略；不声称支持通用透明排序。
    if(role==='hair'&&source.transparent){mat.transparent=false;mat.alphaTest=Math.max(mat.alphaTest,.43);mat.depthWrite=true;}
    const U=value=>({value});
    const u={nprKey:U(vec(0,1,1)),nprRim:U(color('#ffffff')),nprAmbient:U(color('#ffffff')),nprFront:U(vec(0,0,1)),nprSide:U(vec(1,0,0)),nprKind:U(kind[role]),nprBands:U(2),nprA:U(.53),nprB:U(.78),nprSoft:U(0),nprShade:U(.5),nprFill:U(0),nprRimStrength:U(0),nprShine:U(0),nprMask:U(0),nprMode:U(0),...ramp.uniforms()};
    if(variant!=='look'){u.nprPulse=U(0);u.nprPulsePosition=U(vec(0,0,0));}
    const shader=ramp.inject(core.surface[variant]);
    mat.onBeforeCompile=s=>{Object.assign(s.uniforms,u);s.fragmentShader=shader+'\n'+replaceOnce(s.fragmentShader,'#include <opaque_fragment>',`outgoingLight=applyNpr(diffuseColor.rgb,normalize(normal),normalize(vViewPosition)${variant==='look'?'':',-vViewPosition'});\n#include <opaque_fragment>`);};
    // Uniform 值不参与缓存键；结构及历史变体必须参与。
    mat.customProgramCacheKey=()=>`Fate-NPR-Surface-2-${variant}`;
    registry.push({m:mat,u,role});return mat;
  }
  function outlineFactory({Material,BackSide,color,registry},mesh,source,role){
    if(['line','eye','accent'].includes(role))return null;
    const mat=new Material({side:BackSide,map:source.map,color:16777215,alphaTest:source.transparent?.5:source.alphaTest,roughness:1});
    const u={width:{value:.003},inkColor:{value:color('#15172c')}};
    mat.onBeforeCompile=s=>{Object.assign(s.uniforms,u);s.vertexShader='uniform float width;\n'+replaceOnce(s.vertexShader,'#include <skinning_vertex>','#include <skinning_vertex>\ntransformed += normalize(objectNormal)*width;');s.fragmentShader='uniform vec3 inkColor;\n'+replaceOnce(s.fragmentShader,'#include <opaque_fragment>','outgoingLight=inkColor;\n#include <opaque_fragment>');};
    mat.customProgramCacheKey=()=> 'Fate-NPR-Outline-1';
    const edge=mesh.clone(false);edge.material=mat;edge.name='FateInk_'+mesh.name;edge.renderOrder=-1;edge.frustumCulled=false;mesh.parent.add(edge);registry.push({edge,u,role,part:mesh});return edge;
  }
  // 每次风格切换同时更新旧参数与 Ramp；配置错误在任何 uniform 修改前抛出。
  function updateSurface(registry,p){
    const cfg=p.ramp?ramp.validateConfig(p.ramp):null;
    for(const {u,role} of registry){u.nprRim.value.set(p.rim);u.nprAmbient.value.set(p.ambient);u.nprBands.value=p.bands;u.nprA.value=p.cut[0];u.nprB.value=p.cut[1];u.nprSoft.value=p.soft;u.nprShade.value=role==='accent'?Math.min(p.shade+.27,.92):p.shade;u.nprFill.value=p.fill;u.nprRimStrength.value=p.rimStrength;u.nprShine.value=p.shine;u.nprMask.value=p.face;u.nprMode.value=p.mode;ramp.apply(u,cfg?(cfg.byRole[role]??cfg.default):null);}
  }
  function updateOutlines(registry,p){for(const {edge,u,role} of registry){edge.visible=core.outlineVisible(p,role);u.width.value=p.outline*(role==='face'?.66:1);u.inkColor.value.set(p.ink);}}
  function profiles(){const p=core.profiles();p.prism={...structuredClone(p.classic),zh:'五阶自定义',en:'Programmable Cel',note:'五阶色带 / 脸部与头发独立色带',ramp:ramp.example()};return p;}
  window.FateMaterials=Object.freeze({resolveRole,surfaceFactory,outlineFactory,updateSurface,updateOutlines,profiles});
})();
