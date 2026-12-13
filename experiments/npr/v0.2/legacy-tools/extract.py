"""从原型抽取共享模型、风格和着色代码，保留历史差异。"""
from pathlib import Path
import re, json, hashlib, os
ROOT=Path(__file__).resolve().parents[1]
SRC=Path(os.environ.get('FATE_SOURCE',str(ROOT.parent)))
files=['Fate-NPR-3-Styles.html','Fate-NPR-Shot-Lab.html','Fate-Shot-Track-Editor.html','Fate-Observatory-Scene.html']
shaders={}; profiles=None; model=None; hashes={}; role=None
for file,variant in zip(files,['look','shot','shot','observatory']):
    s=(SRC/file).read_text(); hashes[file]=hashlib.sha256((SRC/file).read_bytes()).hexdigest()
    # 仅匹配项目自有变量，避免误改压缩库。
    m=re.search(r'var ([\w$]+)=(\{classic:\{.*?\}\});',s); assert m
    assert profiles is None or profiles==m[2]; profiles=m[2]
    s=s[:m.start()]+f'var {m[1]}=window.FateNPR.profiles();'+s[m.end():]
    m=re.search(r'var (\w+)=`(\nuniform vec3 nprKey,.*?\n)`;',s,re.S); assert m
    assert variant not in shaders or shaders[variant]==m[2]; shaders[variant]=m[2]
    s=s[:m.start()]+f'var {m[1]}=window.FateNPR.surface.{variant};'+s[m.end():]
    m=re.search(r'function (\w+)\(s\)\{return/Eye\(White\|Iris\|Extra\|Highlight\).*?\}',s); assert m
    body=m[0][m[0].index('{'):]; assert role is None or role==body; role=body
    s=s[:m.start()]+f'function {m[1]}(s){{return window.FateNPR.classifyVRoid(s)}}'+s[m.end():]
    m=re.search(r'<script>(window.NPR_MODEL="[A-Za-z0-9+/=]+";?)</script>',s); assert m
    assert model is None or model==m[1]; model=m[1]
    s=s[:m.start()]+'<script src="core/model.js"></script>\n<script src="core/npr-core.js"></script>'+s[m.end():]
    # 模式与反壳规则由配置控制，而非风格名称。
    s,n=re.subn(r'nprMode.value=\w+==="classic"\?0:\w+==="bishoujo"\?1:2', 'nprMode.value=s.mode',s); assert n==1
    s,n=re.subn(r'e.visible=\w+==="classic"\|\|\w+==="bishoujo"&&n==="hair"','e.visible=window.FateNPR.outlineVisible(s,n)',s); assert n==1
    if variant=='look':
        s=s.replace('</div><p class="muted" id="mode-notes">','<button data-profile="dusk">D　暮色赛璐璐<small>配置扩展示例</small></button></div><p class="muted" id="mode-notes">',1)
    (ROOT/file).write_text(s)
(ROOT/'core'/'model.js').write_text('// 四份原型共用的原始 gzip/base64 VRM 数据。\n'+model+';\n')
js='''// Fate NPR G1：从原型抽取的兼容核心。\n(() => {\n  'use strict';\n  const original = '''+profiles+''';\n  // 每个页面拿到独立配置副本，避免修改共享状态。\n  function profiles() {\n    const p = structuredClone(original);\n    Object.assign(p.classic, {mode:0, outlinePolicy:'all'});\n    Object.assign(p.bishoujo, {mode:1, outlinePolicy:'hair'});\n    Object.assign(p.volume, {mode:2, outlinePolicy:'none'});\n    // 第四套风格仅覆盖参数，不添加 GLSL 分支。\n    p.dusk = {...structuredClone(p.classic), zh:'暮色赛璐璐', en:'Dusk Cel', note:'配置扩展：冷色阴影与暖色轮廓光', ambient:'#7f90bb', rim:'#ffb37c', shade:0.39, rimStrength:0.10, ink:'#28223e', background:'#333451', focus:'#92799d'};\n    return p;\n  }\n  // 反壳可见性由风格策略控制。\n  function outlineVisible(profile, role) { return profile.outlinePolicy==='all' || (profile.outlinePolicy==='hair' && role==='hair'); }\n  // 兼容 VRoid 命名规则；通用资产仍需显式语义标记。\n  function classifyVRoid(s)'''+role+'''\n  // 保留历史 Shader 差异，避免覆盖 Observatory 的面影调整。\n  const surface = Object.freeze('''+json.dumps(shaders,ensure_ascii=False,indent=2)+''');\n  window.FateNPR = Object.freeze({profiles, surface, classifyVRoid, outlineVisible});\n})();\n'''
(ROOT/'core'/'npr-core.js').write_text(js)
hashes['Fate-Cel-Lab.html']=hashlib.sha256((SRC/'Fate-Cel-Lab.html').read_bytes()).hexdigest();(ROOT/'evidence'/'source-sha256.json').write_text(json.dumps(hashes,indent=2))
