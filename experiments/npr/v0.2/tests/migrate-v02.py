"""从 v0.1 原型生成 v0.2 接入层；使用唯一匹配，避免误改内嵌第三方库。"""
from pathlib import Path
import re, sys
root=Path(__file__).resolve().parents[1]
src=Path(sys.argv[1]) if len(sys.argv)>1 else root.parent/'fate-npr-g1'
for path in sorted(src.glob('*.html')):
    s=path.read_text()
    # 先定位自研工厂，提取各打包文件的 Three.js 类名与 registry。
    pat=r'function (\w+)\(s\)\{return window.FateNPR.classifyVRoid\(s\)\}var (\w+)=window.FateNPR.surface\.(\w+);function (\w+)\(s,e\)\{let t=new (\w+)\(\{name:s.name,.*?nprKey:(\w+)\((\w+)\(0,1,1\)\),nprRim:\6\((\w+)\("#ffffff"\)\).*?,(\w+)\.push\(\{m:t,u:n,role:e\}\),t\}function (\w+)\(s,e,t\)\{.*?let n=new \5\(\{side:(\w+),.*?,(\w+)\.push\(\{edge:r,u:i,role:t,part:s\}\),r\}'
    m=re.search(pat,s,re.S);assert m, path
    classify,shader,variant,surface,mat,uniform,vec,color,registry,outline,back,edges=m.groups()
    replacement=f'function {classify}(s,e){{return window.FateMaterials.resolveRole(s,e)}}function {surface}(s,e){{return window.FateMaterials.surfaceFactory({{Material:{mat},vec:{vec},color:{color},variant:"{variant}",registry:{registry}}},s,e)}}function {outline}(s,e,t){{return window.FateMaterials.outlineFactory({{Material:{mat},BackSide:{back},color:{color},registry:{edges}}},s,e,t)}}'
    s=s[:m.start()]+replacement+s[m.end():]
    old=f'let o={classify}(r.name);';assert s.count(old)==1;s=s.replace(old,f'let o={classify}(i,r);')
    # 保留风格相关场景逻辑，仅将材质参数写入委托给共享工厂。
    p=rf'for\(let\{{u:e,role:t\}}of {registry}\)e\.nprRim\.value\.set\(s\.rim\),.*?e\.nprMode\.value=s\.mode;for\(let\{{edge:e,u:t,role:n\}}of {edges}\)e\.visible=.*?t\.inkColor\.value\.set\(s\.ink\);'
    s,n=re.subn(p,f'window.FateMaterials.updateSurface({registry},s);window.FateMaterials.updateOutlines({edges},s);',s,flags=re.S);assert n==1
    s=s.replace('window.FateNPR.profiles()','window.FateMaterials.profiles()')
    s=s.replace('<script src="core/npr-core.js"></script>','<script src="core/npr-core.js"></script><script src="core/ramp.js"></script><script src="core/materials.js"></script>')
    # 在所有原型加入第五配置按钮，不改变默认画风。
    anchor=re.search(r'<button data-profile="volume"[^>]*>.*?</button>',s,re.S);assert anchor
    s=s[:anchor.end()]+'<button data-profile="prism">五阶自定义</button>'+s[anchor.end():]
    # 暴露运行时编辑入口，配置校验成功后再切换并重绘。
    pm=re.search(r'([\w$]+)=window.FateMaterials.profiles\(\)',s);assert pm
    prof=pm[1]; choose=re.search(r'window.nprLab=\{choose:(\w+)',s)[1]
    s=s.replace('window.nprLab={',f'window.nprLab={{setRamp(config){{{prof}.prism.ramp=window.FateRamp.validateConfig(config);{choose}("prism")}},getRamp(){{return structuredClone({prof}.prism.ramp)}},',1)
    s=s.replace('</body>','<script src="core/ramp-panel.js"></script></body>')
    (root/path.name).write_text(s)
    print(path.name,variant,registry,edges,prof,choose)
