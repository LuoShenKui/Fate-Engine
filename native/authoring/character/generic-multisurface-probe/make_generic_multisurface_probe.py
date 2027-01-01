"""Original abstract three-surface GLB, no human coordinates or art data."""
import json
import struct
import sys
from pathlib import Path

def make(shared=False):
    # Explicitly permuted scene graph. Torso/branch/eyes are synthetic generic
    # joints; root is a structural ancestor deliberately absent from palettes.
    nodes=[
        {"name":"surface:right","translation":[1,0,0],"mesh":2,"skin":2},
        {"name":"joint:right","translation":[1,0,0]},
        {"name":"structural:root","children":[5]},
        {"name":"surface:body","translation":[2,0,0],"mesh":0,"skin":0,"children":[6,0]},
        {"name":"joint:left","translation":[-1,0,0]},
        {"name":"joint:trunk","translation":[0,1,0],"children":[7,4,1]},
        {"name":"surface:left","translation":[-1,0,0],"mesh":1,"skin":1},
        {"name":"joint:branch","translation":[0,1,0]},
        {"name":"rig","children":[2,3]}]
    # Node/world translations: mesh worlds 2,1,3 on X; joints have Y=1/2.
    world={1:(1,1,0),4:(-1,1,0),5:(0,1,0),7:(0,2,0)}
    origins=[(2,0,0),(1,0,0),(3,0,0)]
    palettes=[[7,5],[4],[1]]
    if shared:
        # A second legal layout uses one common palette, same world mesh
        # frame, but still independently positively weighted surfaces.
        palettes=[[1,7,4,5]]
        nodes[3]["translation"]=[0,0,0]
        nodes[6]["translation"]=[0,0,0]
        nodes[0]["translation"]=[0,0,0]
        nodes[6]["skin"]=nodes[0]["skin"]=0
        origins=[(0,0,0)]*3
    binary=bytearray();views=[];accessors=[]
    def acc(kind,component,fmt,rows):
        while len(binary)%4:binary.append(0)
        offset=len(binary)
        for row in rows:binary.extend(struct.pack("<"+fmt,*row))
        views.append({"buffer":0,"byteOffset":offset,"byteLength":len(binary)-offset})
        a={"bufferView":len(views)-1,"componentType":component,"count":len(rows),"type":kind}
        if kind=="VEC3":
            a.update(min=[min(v[j] for v in rows) for j in range(3)],max=[max(v[j] for v in rows) for j in range(3)])
        accessors.append(a);return len(accessors)-1
    skins=[]
    for i,palette in enumerate(palettes):
        o=origins[i]
        inv=[]
        for j in palette:
            t=[o[k]-world[j][k] for k in range(3)]
            inv.append((1,0,0,0,0,1,0,0,0,0,1,0,*t,1))
        skins.append({"joints":palette,"skeleton":2,"inverseBindMatrices":acc("MAT4",5126,"16f",inv)})
    meshes=[]
    for i in range(3):
        pos=acc("VEC3",5126,"3f",[(0,0,0),(.25,0,0),(0,.25,0)])
        normal=acc("VEC3",5126,"3f",[(0,0,1)]*3)
        uv=acc("VEC2",5126,"2f",[(0,0),(1,0),(0,1)])
        if shared:slots=[(3,),(2,),(0,)][i]
        else:slots=[(1,),(0,),(0,)][i]
        js=[(slots[0],0,0,0)]*3
        ws=[(1,0,0,0)]*3
        if i==0:
            js[1]=(3,1,0,0) if shared else (1,0,0,0)
            ws[1]=(.5,.5,0,0)
        jp=acc("VEC4",5123,"4H",js);wp=acc("VEC4",5126,"4f",ws)
        ix=acc("SCALAR",5123,"H",[(0,),(1,),(2,)])
        meshes.append({"primitives":[{"attributes":{"POSITION":pos,"NORMAL":normal,"TEXCOORD_0":uv,"JOINTS_0":jp,"WEIGHTS_0":wp},"indices":ix,"material":i}]})
    while len(binary)%4:binary.append(0)
    d={"asset":{"version":"2.0"},"scene":0,"scenes":[{"nodes":[8]}],"nodes":nodes,
       "skins":skins,"meshes":meshes,"materials":[{"name":n} for n in ("body","left","right")],
       "buffers":[{"byteLength":len(binary)}],"bufferViews":views,"accessors":accessors}
    raw=json.dumps(d,separators=(",",":"),allow_nan=False).encode()
    raw+=b" "*((-len(raw))%4)
    return struct.pack("<III",0x46546c67,2,12+8+len(raw)+8+len(binary))+struct.pack("<II",len(raw),0x4e4f534a)+raw+struct.pack("<II",len(binary),0x004e4942)+binary

if __name__=="__main__":
    if len(sys.argv)!=3 or sys.argv[1] not in ("separate","shared"):raise ValueError("separate|shared FRESH.glb")
    with Path(sys.argv[2]).open("xb") as f:f.write(make(sys.argv[1]=="shared"))
