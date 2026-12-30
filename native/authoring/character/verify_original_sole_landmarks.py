"""Independent exact DCC sole landmark→actual native V03 body split vertex mapping.
Read-only source/export/Cook check; no support or gait admission.
"""
import bpy,sys,json,hashlib,struct
from pathlib import Path
from mathutils import Vector,Matrix
sys.path.insert(0,str(Path(__file__).resolve().parent))
from export_reviewed_original_body_v02 import content
from migrate_original_full_head_expressions import GLB,primitive,stream
from preflight_original_dcc_glb import expect

def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def data(g):
    _,node,m,p=primitive(g,"Fate_BaseBody_v01")
    d=g.doc;skin=d["skins"][node["skin"]]
    palette=[d["nodes"][i]["name"]for i in skin["joints"]]
    ib=stream(g,skin["inverseBindMatrices"])[2]
    attrs={k:stream(g,i)[2]for k,i in p["attributes"].items()}
    owned={i[0]for i in stream(g,p["indices"])[2]}
    return attrs,palette,ib,owned,d["materials"][p["material"]]["name"]
def mat(row):return Matrix([[row[c*4+r]for c in range(4)]for r in range(4)])
def f32(x):return struct.unpack(">f",struct.pack(">f",x))[0]
def map_one(geometry,pos,bone):
    attrs,palette,ib,owned,material=geometry;j=palette.index(bone)
    ids=[i for i in owned if tuple(attrs["POSITION"][i])==pos and all((w==1 and k==j) or w==0 for k,w in zip(attrs["JOINTS_0"][i],attrs["WEIGHTS_0"][i]))]
    expect(ids and material=="Fate_BaseBody_Neutral","Exact rigid native position and material")
    return {"vertex_indices":sorted(ids),"native_model_xyz_m":pos,"native_ankle_local_xyz_m":list(mat(ib[j])@Vector(pos)),
            "joint_palette_index":j,"rigid_weight":1.0,"material":material}

def main(landmarks,export,cooked,landmark_sha,export_sha,cooked_sha,out):
    expect(not out.exists() and sha(landmarks)==landmark_sha and sha(export)==export_sha and sha(cooked)==cooked_sha,
           "Fresh receipt and exact reviewed owner inputs required")
    a=json.loads(landmarks.read_text());o=bpy.data.objects["Fate_BaseBody_v01"];r=o.parent
    p,_=content(o,r)
    expect(p["positions_sha256"]==a["body_v03_positions_sha256"] and p["all_weight_rows_sha256"]==a["body_v03_weights_sha256"] and
           p["rig_rest_signature"]==a["rig_rest_signature"] and a["native_admitted"] is False,"Actual exact V03 source body/rig and draft required")
    src=data(GLB(export.read_bytes()));runtime=data(GLB(cooked.read_bytes()))
    mapped={}
    expect(set(a["landmarks"])=={"L","R"},"Both exact source feet required")
    for side,rows in a["landmarks"].items():
        expect(set(rows)=={"heel","flat","toe"},"Explicit source three pivots required")
        mapped[side]={}
        for name,v in rows.items():
            x=o.data.vertices[v["source_vertex_id"]].co;pos=tuple(f32(t)for t in (x.x,x.z,-x.y));b=v["bone_name"]
            expect(b=="Fate_Foot."+side and v["deform_weights"]=={b:1.},"Source landmark must be exact ankle-rigid")
            s=map_one(src,pos,b);c=map_one(runtime,pos,b)
            expect(s["native_ankle_local_xyz_m"]==c["native_ankle_local_xyz_m"]==v["ankle_rest_bone_local_xyz_m"],
                   "Actual exported/cooked ankle inverse bind differs from artist landmark")
            mapped[side][name]={"source_vertex_id":v["source_vertex_id"],"bone_name":b,"export":s,"cooked":c}
        expect(mapped[side]["heel"]["cooked"]["native_model_xyz_m"][2]<mapped[side]["flat"]["cooked"]["native_model_xyz_m"][2]<mapped[side]["toe"]["cooked"]["native_model_xyz_m"][2],"Model +Z forward order")
    doc={"scope":"Actual exact native V03 source position, rigid weight and inverse bind mapping; no gait admission","landmarks":mapped,
         "landmark_draft_sha256":landmark_sha,"export_glb_sha256":export_sha,"cooked_glb_sha256":cooked_sha,"forward_model_direction":"+Z","native_admitted":False}
    with out.open("x")as f:json.dump(doc,f,indent=2);f.write("\n")
    print(json.dumps(doc,indent=2))
if __name__=="__main__":
    a=sys.argv[sys.argv.index("--")+1:]
    expect(len(a)==7,"LANDMARKS.json BODY_EXPORT.glb COOKED.glb LANDMARK_SHA EXPORT_SHA COOKED_SHA NEW_RECEIPT.json")
    main(Path(a[0]),Path(a[1]),Path(a[2]),*a[3:6],Path(a[6]))
