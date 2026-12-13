"""在固定浏览器环境运行原始与迁移版本；逐像素比较固定截图。"""
import json, os, sys, time, threading
from http.server import ThreadingHTTPServer, SimpleHTTPRequestHandler
from functools import partial
from urllib.parse import quote
from pathlib import Path
from playwright.sync_api import sync_playwright
from PIL import Image, ImageChops
ROOT=Path(__file__).resolve().parents[1]
SOURCE=Path(os.environ.get('FATE_SOURCE',str(ROOT.parent)))
NAMES=['Fate-Cel-Lab.html','Fate-NPR-3-Styles.html','Fate-NPR-Shot-Lab.html','Fate-Shot-Track-Editor.html','Fate-Observatory-Scene.html']

def run(browser,path,tag):
    # 每个文件使用独立上下文，隔离 localStorage 和历史状态。
    page=browser.new_page(viewport={'width':960,'height':720},device_scale_factor=1)
    errors=[]; page.on('pageerror',lambda e: errors.append(str(e))); page.on('console',lambda m:errors.append(m.text) if m.type=='error' else None)
    row={'file':path.name,'version':tag,'captures':{},'errors':errors}
    try:
        page.goto((ORIGINAL_URL if tag=='original' else SHARED_URL)+quote(path.name),timeout=30000)
        cel='Cel-Lab' in path.name
        page.wait_for_function('!!window.celLab' if cel else 'window.nprLab?.ready === true',timeout=30000)
        # 固定姿态和主光方向；镜头演出以 1.5 秒附近为测试点。
        for style in (['ink','bloom'] if cel else ((['classic','bishoujo','volume','dusk','prism'] if '3-Styles' in path.name else ['classic','bishoujo','volume','prism']) if tag=='shared' else ['classic','bishoujo','volume'])):
            page.evaluate('''([style,cel])=>{ const lab=cel?window.celLab:window.nprLab; lab.choose(style); if(lab.editor)lab.editor.goto(36); else if(lab.compare)lab.compare(1.5/4.2,{angle:0}); else lab.seek(0.35); }''',[style,cel])
            dest=ROOT/'evidence'/f'{tag}-{path.stem}-{style}.png'
            page.locator('#stage canvas').screenshot(path=str(dest),timeout=20000)
            row['captures'][style]=dest.name
        row['diagnostics']=page.evaluate('window.celLab?celLab.diagnostics():nprLab.details()')
        row['ok']=not errors
    except Exception as e:
        row.update(ok=False,exception=str(e))
    finally: page.close()
    return row

if __name__=='__main__':
    # 标准本地开发 HTTP 服务；只绑定回环地址，不对公网开放。
    servers=[ThreadingHTTPServer(('127.0.0.1',0),partial(SimpleHTTPRequestHandler,directory=str(d))) for d in (SOURCE,ROOT)]
    for server in servers: threading.Thread(target=server.serve_forever,daemon=True).start()
    ORIGINAL_URL,SHARED_URL=[f'http://127.0.0.1:{server.server_port}/' for server in servers]
    with sync_playwright() as p:
        b=p.chromium.launch(executable_path=os.environ.get('CHROMIUM','/usr/bin/chromium'),args=['--no-sandbox','--use-gl=angle','--use-angle=swiftshader','--enable-unsafe-swiftshader','--disable-dev-shm-usage'])
        results=[]
        for n in NAMES:
            for tag,path in [('original',SOURCE/n),('shared',ROOT/n)]:
                if not path.exists():continue
                r=run(b,path,tag);results.append(r);print(n,tag,r['ok'],r.get('exception',''),flush=True)
                (ROOT/'evidence'/'runtime.json').write_text(json.dumps(results,ensure_ascii=False,indent=2))
        b.close()
    comparisons=[]
    for n in NAMES:
        a=next((r for r in results if r['file']==n and r['version']=='original'),None); b=next((r for r in results if r['file']==n and r['version']=='shared'),None)
        if not a or not b:continue
        for style,f in a['captures'].items():
            if style not in b['captures']:continue
            i=Image.open(ROOT/'evidence'/f).convert('RGB'); j=Image.open(ROOT/'evidence'/b['captures'][style]).convert('RGB')
            if i.size!=j.size:comparisons.append({'file':n,'style':style,'sizeMismatch':True});continue
            d=ImageChops.difference(i,j); comparisons.append({'file':n,'style':style,'pixels':i.width*i.height,'differentPixels':sum(v!=(0,0,0) for v in d.getdata()),'maxChannelDelta':max(x[1] for x in d.getextrema())})
    (ROOT/'evidence'/'comparison.json').write_text(json.dumps(comparisons,indent=2))
