"""Send XTest physical mouse/key events only to our isolated Xorg Blender.
No source mesh writes; refuse if exact expected window size/name differs."""
import ctypes as C, json,sys,time
from pathlib import Path
L=C.CDLL("libX11.so.6");T=C.CDLL("libXtst.so.6");P=C.c_void_p;W=C.c_ulong;I=C.c_int
def f(lib,name,args,ret):
    q=getattr(lib,name);q.argtypes=args;q.restype=ret;return q
op=f(L,"XOpenDisplay",[C.c_char_p],P);rootfn=f(L,"XDefaultRootWindow",[P],W)
query=f(L,"XQueryTree",[P,W,C.POINTER(W),C.POINTER(W),C.POINTER(C.POINTER(W)),C.POINTER(C.c_uint)],I)
namefn=f(L,"XFetchName",[P,W,C.POINTER(C.c_char_p)],I)
free=f(L,"XFree",[P],I);geom=f(L,"XGetGeometry",[P,W,C.POINTER(W),C.POINTER(I),C.POINTER(I),C.POINTER(C.c_uint),C.POINTER(C.c_uint),C.POINTER(C.c_uint),C.POINTER(C.c_uint)],I)
translate=f(L,"XTranslateCoordinates",[P,W,W,I,I,C.POINTER(I),C.POINTER(I),C.POINTER(W)],I)
focus=f(L,"XSetInputFocus",[P,W,I,W],I);sync=f(L,"XSync",[P,I],I)
motion=f(T,"XTestFakeMotionEvent",[P,I,I,I,W],I)
button=f(T,"XTestFakeButtonEvent",[P,C.c_uint,I,W],I)
key=f(T,"XTestFakeKeyEvent",[P,C.c_uint,I,W],I)
ks=f(L,"XStringToKeysym",[C.c_char_p],W);kc=f(L,"XKeysymToKeycode",[P,W],C.c_ubyte)
D=Path(sys.argv[1]);action=sys.argv[2];r=json.loads((D/"ready.json").read_text());d=op(None);assert d,"XOpenDisplay failed"
root=rootfn(d)
def windows(w,depth=0):
    if depth>3:return
    a,b=W(),W();p=C.POINTER(W)();n=C.c_uint()
    if query(d,w,C.byref(a),C.byref(b),C.byref(p),C.byref(n)):
        children=[p[i] for i in range(n.value)]
        if p:free(p)
        for c in children:
            v=C.c_char_p();title=""
            if namefn(d,c,C.byref(v)) and v:
                title=v.value.decode(errors="replace");free(v)
            if title:yield c,title
            yield from windows(c,depth+1)
def wh(w):
    a=W();x,y=I(),I();u,v,b,z=(C.c_uint() for _ in range(4))
    assert geom(d,w,C.byref(a),C.byref(x),C.byref(y),C.byref(u),C.byref(v),C.byref(b),C.byref(z))
    return u.value,v.value
matches=[(w,n) for w,n in windows(root) if "Blender" in n and wh(w)==(r["window_width"],r["window_height"])]
assert len(matches)==1,("Unexpected Blender GUI candidates",matches,list(windows(root)))
w,title=matches[0];x,y=I(),I();child=W();assert translate(d,w,root,0,0,C.byref(x),C.byref(y),C.byref(child))
focus(d,w,2,0);sync(d,0);time.sleep(.3)
def go(xx,yy):
    assert motion(d,-1,int(x.value+xx),int(y.value+yy),0);sync(d,0)
def send(k,down):
    code=kc(d,ks(k.encode()));assert code and key(d,code,down,0)
if action=="stroke":
    path=r["local_top_left_path"];go(*path[0]);time.sleep(.3);assert button(d,1,1,0);sync(d,0)
    for a,b in zip(path,path[1:]):
        for j in range(1,9):
            t=j/8;go(a[0]*(1-t)+b[0]*t,a[1]*(1-t)+b[1]*t);time.sleep(.045)
    assert button(d,1,0,0);sync(d,0)
elif action in ("undo","redo"):
    go(*r["local_top_left_path"][2]);time.sleep(.1)
    send("Control_L",1)
    if action=="redo":send("Shift_L",1)
    send("z",1);send("z",0)
    if action=="redo":send("Shift_L",0)
    send("Control_L",0);sync(d,0)
else:raise RuntimeError(action)
print(json.dumps({"action":action,"actual_window_title":title,"window_root_offset":[x.value,y.value],"display_path":r["local_top_left_path"]}))
