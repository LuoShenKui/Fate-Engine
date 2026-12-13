// 编辑器：JSON 是完整配置而非截图，支持各材质独立 Ramp；无外部依赖。
(() => {
  'use strict';
  const parent=document.querySelector('aside')??document.querySelector('.inspector');
  if(!parent)return;
  const section=document.createElement('details');section.style.cssText='margin-top:14px;padding:10px;border:1px solid #695b7b;border-radius:8px;min-width:0';
  const heading=document.createElement('summary');heading.textContent='可编程 Ramp 编辑器';section.append(heading);
  const hint=document.createElement('p');hint.textContent='每阶线性 RGB 倍率；独立阈值、过渡宽度和材质覆盖。应用后切换到五阶自定义。';section.append(hint);
  const input=document.createElement('textarea');input.setAttribute('aria-label','Ramp JSON');input.spellcheck=false;input.style.cssText='box-sizing:border-box;width:100%;height:230px;background:#171321;color:#eee;font:12px monospace;resize:vertical';input.value=JSON.stringify(window.FateRamp.example(),null,2);section.append(input);
  const status=document.createElement('p');status.setAttribute('role','status');
  for(const [label,action] of [['应用配置',()=>{if(!window.nprLab?.ready)throw Error('角色尚未加载');window.nprLab.setRamp(JSON.parse(input.value));return '配置已应用';}],['恢复示例',()=>{input.value=JSON.stringify(window.FateRamp.example(),null,2);return '已恢复编辑内容，点击应用生效';}],['导出 JSON',()=>{const cfg=window.FateRamp.validateConfig(JSON.parse(input.value));const url=URL.createObjectURL(new Blob([JSON.stringify(cfg,null,2)],{type:'application/json'}));const a=document.createElement('a');a.href=url;a.download='fate-ramp.json';a.click();setTimeout(()=>URL.revokeObjectURL(url),1000);return '已导出';}]]){
    const b=document.createElement('button');b.textContent=label;b.type='button';b.onclick=()=>{try{status.textContent=action();}catch(e){status.textContent='未应用：'+e.message;}};section.append(b);
  }
  section.append(status);parent.append(section);
})();
