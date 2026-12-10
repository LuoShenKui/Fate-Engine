"""离屏 Mesa/OpenGL 验收：直接编译生产 GLSL，按像素比较 CPU 参考。
不需要浏览器；不能代替 Three.js/WebGL 集成和角色视觉回归。
"""
import ctypes as c, os, json
from pathlib import Path
from PIL import Image
os.environ.setdefault('EGL_PLATFORM','surfaceless')
os.environ.setdefault('LIBGL_ALWAYS_SOFTWARE','1')
root=Path(__file__).resolve().parents[1]; ev=root/'evidence'
E=c.CDLL('libEGL.so.1'); G=c.CDLL('libGL.so.1'); I=c.c_int; U=c.c_uint; P=c.c_void_p; F=c.c_float; B=c.c_char_p
# 设置 ctypes 签名，避免 64 位句柄被截断。
def bind(lib,name,res,*args):
    f=getattr(lib,name);f.restype=res;f.argtypes=args;return f
get=bind(E,'eglGetDisplay',P,P); init=bind(E,'eglInitialize',U,P,c.POINTER(I),c.POINTER(I)); api=bind(E,'eglBindAPI',U,U);choose=bind(E,'eglChooseConfig',U,P,c.POINTER(I),c.POINTER(P),I,c.POINTER(I));surf=bind(E,'eglCreatePbufferSurface',P,P,P,c.POINTER(I));ctx=bind(E,'eglCreateContext',P,P,P,P,c.POINTER(I));current=bind(E,'eglMakeCurrent',U,P,P,P,P)
d=get(None); a,b=I(),I();assert init(d,c.byref(a),c.byref(b)), 'EGL initialize';assert api(0x30A2),'OpenGL API'
attrs=(I*15)(0x3033,1,0x3040,8,0x3024,8,0x3023,8,0x3022,8,0x3021,8,0x3025,0,0x3038);config=P();n=I();assert choose(d,attrs,c.byref(config),1,c.byref(n)) and n.value,'config'
s=surf(d,config,(I*5)(0x3057,256,0x3056,32,0x3038));k=ctx(d,config,None,(I*1)(0x3038));assert s and k and current(d,s,s,k),'context'
def gl(name,res,*args):return bind(G,'gl'+name,res,*args)
getstr=gl('GetString',B,U); vendor=getstr(0x1F00).decode();renderer=getstr(0x1F01).decode();version=getstr(0x1F02).decode()
create=gl('CreateShader',U,U);source=gl('ShaderSource',None,U,I,c.POINTER(B),c.POINTER(I));compile_=gl('CompileShader',None,U);si=gl('GetShaderiv',None,U,U,c.POINTER(I));sl=gl('GetShaderInfoLog',None,U,I,c.POINTER(I),P);createp=gl('CreateProgram',U);attach=gl('AttachShader',None,U,U);link=gl('LinkProgram',None,U);pi=gl('GetProgramiv',None,U,U,c.POINTER(I));pl=gl('GetProgramInfoLog',None,U,I,c.POINTER(I),P);use=gl('UseProgram',None,U);loc=gl('GetUniformLocation',I,U,B);u1i=gl('Uniform1i',None,I,I);u1f=gl('Uniform1f',None,I,F);u1fv=gl('Uniform1fv',None,I,I,c.POINTER(F));u3fv=gl('Uniform3fv',None,I,I,c.POINTER(F));viewport=gl('Viewport',None,I,I,I,I);draw=gl('DrawArrays',None,U,I,I);read=gl('ReadPixels',None,I,I,I,I,U,U,P);disable=gl('Disable',None,U);error=gl('GetError',U)
def shader(kind,text):
    h=create(kind);p=B(text.encode());source(h,1,c.byref(p),None);compile_(h);ok=I();si(h,0x8B81,c.byref(ok));buf=c.create_string_buffer(8192);sl(h,len(buf),None,buf);assert ok.value,buf.value.decode();return h
vertex='#version 330\nvoid main(){vec2 p=vec2((gl_VertexID==1)?3.:-1.,(gl_VertexID==2)?3.:-1.);gl_Position=vec4(p,0.,1.);}'
def program(fragment):
    p=createp();attach(p,shader(0x8B31,vertex));attach(p,shader(0x8B30,'#version 330\nout vec4 frag;\n'+fragment));link(p);ok=I();pi(p,0x8B82,c.byref(ok));buf=c.create_string_buffer(8192);pl(p,len(buf),None,buf);assert ok.value,buf.value.decode();return p
# 生产 Shader 的三个变体均编译、链接；不使用简化版公式替代。
variants=[]
for v in ['look','shot','observatory']:
    full=(ev/(v+'.glsl')).read_text();arg='' if v=='look' else ',vec3(0.,0.,-1.)';program(full+f'\nvoid main(){{frag=vec4(applyNpr(vec3(.5),normalize(vec3(gl_FragCoord.x/256.,1.,1.)),vec3(0.,0.,1.){arg}),1.);}}');variants.append(v)
prod=(ev/'ramp.glsl').read_text();p=program(prod+'\nvoid main(){frag=vec4(fateRamp(gl_FragCoord.x/256.).rgb,1.);}')
use(p);viewport(0,0,256,32);disable(0x0BD0) # 关闭 dithering，确保 8 bit 像素比较可重复。
def pos(name):return loc(p,name.encode())
rows=[];preview=Image.new('RGB',(256,32*10));fixtures=json.loads((ev/'pixel-fixtures.json').read_text())
for i,case in enumerate(fixtures):
    r=case['r'];count=len(r['colors']);u1i(pos('fateRampCount'),count);u1f(pos('fateRampAA'),float(r.get('antialias',True)))
    for name,vals,length,upload in [('fateRampEdges[0]',r['thresholds'],7,u1fv),('fateRampSoft[0]',r['softness'],7,u1fv),('fateRampColors[0]',sum(r['colors'],[]),24,u3fv)]:
        padded=vals+[0]*(length-len(vals));upload(pos(name),8 if length==24 else 7,(F*length)(*padded))
    draw(4,0,3);buf=(c.c_ubyte*(256*32*4))();read(0,0,256,32,0x1908,0x1401,buf);assert error()==0,'OpenGL error'
    im=Image.frombytes('RGBA',(256,32),bytes(buf)).convert('RGB');preview.paste(im,(0,i*32));expected=case['expected'];delta=max(abs(im.getpixel((x,y))[j]-round(255*max(0,min(1,expected[x][j])))) for x in range(256) for y in range(32) for j in range(3));rows.append({'case':i+1,'bands':count,'max_channel_error_8bit':delta,'pass':delta<=1})
preview.save(ev/'ramp-pixels.png');report={'vendor':vendor,'renderer':renderer,'version':version,'compiled_variants':variants,'pixel_cases':rows,'scope':'OpenGL 离屏，非 WebGL/Three.js 集成测试'};(ev/'gl-pixels.json').write_text(json.dumps(report,ensure_ascii=False,indent=2));print(json.dumps(report,ensure_ascii=False,indent=2));assert all(row['pass'] for row in rows)
# 比较完整旧 GLSL 和新 GLSL 的兼容分支；每个角色材质使用相同输入。
# 这仍是独立表面夹具，不含 Three.js 的贴图、骨骼、描边或后处理。
def uniforms_for(p,role,bands,mode,enabled=0):
    def setf(name,x):u1f(loc(p,name.encode()),x)
    def setv(name,values):u3fv(loc(p,name.encode()),1,(F*3)(*values))
    for name,value in {'nprKind':role,'nprBands':bands,'nprA':.4,'nprB':.72,'nprSoft':.04,'nprShade':.48,'nprFill':.09,'nprRimStrength':.14,'nprShine':.6,'nprMask':.91,'nprMode':mode,'nprPulse':.3,'fateRampEnabled':enabled,'fateRampAA':1}.items():setf(name,value)
    for name,value in {'nprKey':[-.4,.6,1],'nprRim':[1,.6,.4],'nprAmbient':[.5,.6,.9],'nprFront':[0,0,1],'nprSide':[1,0,0],'nprPulsePosition':[.2,.3,-.8]}.items():setv(name,value)
    u1i(loc(p,b'fateRampCount'),1)

def capture(p,w,h):
    viewport(0,0,w,h);draw(4,0,3);buf=(c.c_ubyte*(w*h*4))();read(0,0,w,h,0x1908,0x1401,buf);assert error()==0;return Image.frombytes('RGBA',(w,h),bytes(buf)).convert('RGB')
compat=[]
for v in variants:
    arg='' if v=='look' else ',vec3(x,0.,-1.)'
    main=f'\nvoid main(){{float x=gl_FragCoord.x/128.-1.;vec3 N=normalize(vec3(x,0.2,1.-abs(x)));frag=vec4(applyNpr(vec3(.6,.4,.3),N,vec3(0.,0.,1.){arg}),1.);}}'
    old=program((ev/(v+'-legacy.glsl')).read_text()+main);new=program((ev/(v+'.glsl')).read_text()+main)
    for role in range(6):
        for mode in range(3):
            use(old);uniforms_for(old,role,mode+2,mode);a=capture(old,256,1)
            use(new);uniforms_for(new,role,mode+2,mode);b=capture(new,256,1)
            delta=max(abs(x-y) for x,y in zip(a.tobytes(),b.tobytes()));compat.append({'variant':v,'role':role,'mode':mode,'max_channel_error_8bit':delta,'pass':delta<=1})
report['legacy_surface_cases']=compat;(ev/'gl-pixels.json').write_text(json.dumps(report,ensure_ascii=False,indent=2));print('Legacy surface',sum(x['pass'] for x in compat),'/',len(compat),'max delta',max(x['max_channel_error_8bit'] for x in compat));assert all(x['pass'] for x in compat)
