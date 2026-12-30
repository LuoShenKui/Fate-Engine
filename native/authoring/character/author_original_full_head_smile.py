"""Original B05 editable full-head smile keys; no source topology replacement.

Artist-editable diagnostic: a localized corner lift/widen and cheek lift on
the actual existing head skin and its existing mouth-line ribbon. This does
not use the incompatible recovered study, automatically sign or approve art.
Run in Blender against the original B05 editable source.
"""
import hashlib
import json
import math
import sys
from pathlib import Path

import bpy
from mathutils import Vector
from mathutils.bvhtree import BVHTree

ROOT=Path(__file__).resolve().parent
sys.path.insert(0,str(ROOT))
from preflight_original_dcc_glb import GLB,expect


def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()


def compact(t):
    # C2 compact bell, exact zero outside authored support.
    if abs(t)>=1:return 0.
    return (1-t*t)**3


def displacement(p,x0,z0):
    x,y,z=p;side=-1 if x<0 else 1;ax=abs(x)
    front=compact((y+.067)/.032)
    corner=compact((ax-x0)/.024)*compact((z-z0)/.020)*front
    cheek=compact((ax-.038)/.028)*compact((z-z0-.014)/.027)*front
    # Slight broadening + lip corner elevation; both skin and painted ribbon
    # receive the same smooth 3-D transform. No cut or disconnected feature.
    return Vector((side*(.0014*corner+.0004*cheek),-.00055*corner-.0008*cheek,
                   .0040*corner+.0016*cheek))


def local_data(o):
    return [v.co.copy() for v in o.data.vertices]


def surface_clearance(head, mouth, hp, mp):
    head.data.calc_loop_triangles()
    tris=[tuple(t.vertices) for t in head.data.loop_triangles]
    bvh=BVHTree.FromPolygons(hp,tris,all_triangles=True)
    out=[]
    for p in mp:
        nearest,norm,_,dist=bvh.find_nearest(p)
        expect(nearest is not None and norm is not None,"Full-head mouth closest surface unavailable")
        out.append(((p-nearest).dot(norm),dist))
    return out


def same_neutral(source,export):
    a,b=GLB(source),GLB(export)
    def nodes(g):return {n["name"]:n for n in g.doc["nodes"] if "mesh" in n}
    na,nb=nodes(a),nodes(b)
    expect(na.keys()==nb.keys(),"Smile source changed mesh ownership")
    def stream(g,i):
        x=g.doc["accessors"][i]
        return list(g.accessor(i,x["type"],[x["componentType"]],morph="sparse" in x)[2])
    for name,n in na.items():
        x=a.doc["meshes"][n["mesh"]];y=b.doc["meshes"][nb[name]["mesh"]]
        px,py=x["primitives"][0],y["primitives"][0]
        expect(px["attributes"].keys()==py["attributes"].keys() and
               all(stream(a,i)==stream(b,py["attributes"][k]) for k,i in px["attributes"].items()) and
               stream(a,px["indices"])==stream(b,py["indices"]) and
               a.doc["materials"][px["material"]]["name"]==b.doc["materials"][py["material"]]["name"],
               f"{name}: original neutral mesh stream changed")
        names=x.get("extras",{}).get("targetNames",[])
        new=y.get("extras",{}).get("targetNames",[])
        expect(new==names+(["Original_Smile"] if name in ("Fate_Head_Base_v01","Fate_MouthLine") else []),
               f"{name}: original identity catalog changed")
        for t,u in zip(px.get("targets",[]),py.get("targets",[])):
            expect(t.keys()==u.keys() and all(stream(a,i)==stream(b,u[k]) for k,i in t.items()),
                   f"{name}: original identity deltas changed")
    s,t=a.doc["skins"][0],b.doc["skins"][0]
    expect([a.doc["nodes"][i]["name"] for i in s["joints"]]==[b.doc["nodes"][i]["name"] for i in t["joints"]] and
           stream(a,s["inverseBindMatrices"])==stream(b,t["inverseBindMatrices"]),"Original inverse bind palette changed")
    return len(na)


def main(original_glb,out):
    expect(not out.exists() and out.parent.is_dir(),"Choose new private smile output")
    original_blend=Path(bpy.data.filepath);source_sha=sha(original_blend);glb_sha=sha(original_glb)
    head=bpy.data.objects["Fate_Head_Base_v01"];mouth=bpy.data.objects["Fate_MouthLine"]
    expect(all(o.type=="MESH" and o.parent and o.parent.name=="Fate_HeadRig_v01" for o in (head,mouth)),
           "Expected actual original rigged B05 head and mouth selection")
    hp,mp=local_data(head),local_data(mouth)
    expect(len(hp)>2000 and len(mp)==50,"Expected full original authored topology, not mock")
    corner=[p for p in mp if abs(p.x)>.017]
    x0=sum(abs(p.x) for p in corner)/len(corner);z0=sum(p.z for p in corner)/len(corner)
    dh=[displacement(p,x0,z0) for p in hp];dm=[displacement(p,x0,z0) for p in mp]
    moved={"head":sum(d.length>1e-7 for d in dh),"mouth":sum(d.length>1e-7 for d in dm)}
    expect(moved["head"]>25 and moved["mouth"]>10,"Smile did not affect actual head/mouth topology")
    before=surface_clearance(head,mouth,hp,mp);checks=[]
    for w in (0.,.25,.5,.75,1.):
        pairs=surface_clearance(head,mouth,[p+w*d for p,d in zip(hp,dh)],[p+w*d for p,d in zip(mp,dm)])
        # Existing ribbon may be slightly intersecting at neutral due to
        # original topology; no newly introduced crossing from positive
        # clearance, and no increased nearest-surface separation >1 mm.
        crossings=sum(a[0]>1e-5 and b[0]<-1e-5 for a,b in zip(before,pairs))
        growth=max(b[1]-a[1] for a,b in zip(before,pairs))
        expect(crossings==0 and growth<=.001,"Smile added mouth-ribbon penetration/detachment")
        checks.append({"weight":w,"new_crossings":crossings,"max_distance_growth_m":growth,
                       "min_signed_clearance_m":min(x[0] for x in pairs),"max_surface_distance_m":max(x[1] for x in pairs)})
    for o,base,deltas in ((head,hp,dh),(mouth,mp,dm)):
        if not o.data.shape_keys:o.shape_key_add(name="Basis",from_mix=False)
        expect(all(k.value==0. for k in o.data.shape_keys.key_blocks),"Begin from exact original neutral identity")
        k=o.shape_key_add(name="Original_Smile",from_mix=False)
        for i,(p,d) in enumerate(zip(base,deltas)):k.data[i].co=p+d
        k.value=0.
        o["Fate_ExpressionAuthoring"]="Actual B05 smile spatial mouth/cheek transform v1; editable key, not accepted art"
    out.mkdir()
    bpy.ops.wm.save_as_mainfile(filepath=str(out/"smile-source.blend"),compress=True)
    rig=bpy.data.objects["Fate_HeadRig_v01"]
    bpy.ops.object.select_all(action="DESELECT")
    for o in bpy.context.scene.objects:
        if o==rig or (o.type=="MESH" and o.parent==rig):o.select_set(True)
    bpy.context.view_layer.objects.active=rig
    bpy.ops.export_scene.gltf(filepath=str(out/"smile-source.glb"),use_selection=True,export_format="GLB",
        export_skins=True,export_morph=True,export_morph_normal=False,export_animations=False,export_apply=False)
    base_count=same_neutral(original_glb.read_bytes(),(out/"smile-source.glb").read_bytes())
    expect(sha(original_blend)==source_sha and sha(original_glb)==glb_sha,"Original art changed")
    receipt={"schema":1,"kind":"original_full_head_editable_smile_diagnostic","source_blend_sha256":source_sha,
        "source_glb_sha256":glb_sha,"smile_glb_sha256":sha(out/"smile-source.glb"),"neutral_streams_exact":base_count,
        "head_vertices":len(hp),"mouth_vertices":len(mp),"moved_vertices":moved,"mouth_contact_checks":checks,
        "max_displacement_m":max(d.length for d in dh+dm),"corner_landmark_m":[x0,z0],
        "art_accepted":False,"native_loader_verified":False}
    (out/"smile-authoring-receipt.json").write_text(json.dumps(receipt,indent=2)+"\n")
    print(json.dumps(receipt,indent=2))

if __name__=="__main__":
    main(*[Path(p).resolve() for p in sys.argv[sys.argv.index("--")+1:]])
