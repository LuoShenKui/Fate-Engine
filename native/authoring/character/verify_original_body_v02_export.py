"""Recheck actual source-to-export body corners, authored weights/normals/keys.

Runs inside Blender against the saved private diagnostic source, using source
mesh loop triangles, not legacy numeric GLB vertex identities.
"""
import hashlib,json,math
from collections import defaultdict
from pathlib import Path
import sys
import bpy
import numpy as np
from io_scene_gltf2.io.com.constants import ROUNDING_DIGIT
ROOT=Path(__file__).resolve().parent;sys.path.insert(0,str(ROOT))
from preflight_original_dcc_glb import GLB,expect
from prove_original_dcc_uv0 import xyz_uv,cyclic_key
from export_reviewed_original_body_v02 import content

def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()

def main(export,artist_map,receipt,out,version="v02"):
    r=json.loads(receipt.read_text());m=json.loads(artist_map.read_text())
    glb=export/f"body-{version}.glb";expect(sha(glb)==r["body_glb_sha256"] and sha(artist_map)==r["artist_map_sha256"],"Exact exported body/map digest mismatch")
    o=bpy.data.objects["Fate_BaseBody_v01"];rig=o.parent;actual,weights=content(o,rig)
    expect(actual==m["candidate_stream_digests"],"Saved actual body source differs from reviewed artist stream")
    g=GLB(glb.read_bytes());d=g.doc
    n=next(i for i in d["nodes"] if i.get("name")=="Fate_BaseBody_v01")
    mesh=d["meshes"][n["mesh"]];p=mesh["primitives"][0]
    expect(len(mesh["primitives"])==1 and d["materials"][p["material"]]["name"]=="Fate_BaseBody_Neutral","Exact original body role missing")
    def rows(i):
        a=d["accessors"][i]
        return list(g.accessor(i,a["type"],[a["componentType"]],morph="sparse" in a)[2])
    a=p["attributes"];pos=rows(a["POSITION"]);uv=rows(a["TEXCOORD_0"]);norm=rows(a["NORMAL"])
    joints=rows(a["JOINTS_0"]);w=rows(a["WEIGHTS_0"]);indices=[i[0] for i in rows(p["indices"])]
    expect(len(pos)==len(uv)==len(norm)==len(joints)==len(w) and len(indices)%3==0,"Exported body stream count mismatch")
    skin=d["skins"][n["skin"]];bone_names=[d["nodes"][i]["name"] for i in skin["joints"]]
    expect(set(bone_names)==set(rig.data.bones.keys()),"Exported body deform palette differs from original")
    src=o.data;src.calc_loop_triangles();layer=src.uv_layers[0]
    sk=src.shape_keys.key_blocks
    names=mesh["extras"]["targetNames"];expect(names==list(sk.keys())[1:],"Exported identity target set differs")
    targets=[rows(t["POSITION"]) for t in p["targets"]]
    # Source triangle position/UV tuples; use actual per-corner values and
    # oriented triangle ownership, including glTF seam/flat-normal splits.
    triangles=defaultdict(list)
    for t in src.loop_triangles:
        loops=tuple(t.loops)
        corners=[xyz_uv(src.vertices[src.loops[l].vertex_index].co,layer.data[l].uv) for l in loops]
        triangles[cyclic_key(corners)].append((loops,corners))
    expected_count=len(src.loop_triangles)
    expect(len(indices)//3==expected_count,"Exported triangle count differs from actual source")
    max_weight=0.;max_normal=0.;max_raw_normal_encoding=0.;max_shape=0.;source_to_export=defaultdict(set)
    # Blender's actual glTF exporter rounds loop normals to ROUNDING_DIGIT,
    # normalizes, applies the armature/object transform and normalizes again.
    # The verified source has identity rig/body bind matrices. Compare the
    # exact expected exporter value, not an arbitrary loosened raw-normal gate.
    expected_normals=np.array([tuple(x.vector) for x in src.corner_normals],dtype=np.float32)
    expected_normals=np.round(expected_normals,ROUNDING_DIGIT)
    for _ in range(2):
        length=np.linalg.norm(expected_normals,axis=1,keepdims=True)
        expect((length>0).all(),"Degenerate source loop normal")
        np.divide(expected_normals,length,out=expected_normals)
    expected_normals=expected_normals[:,[0,2,1]]
    expected_normals[:,2]*=-1
    for start in range(0,len(indices),3):
        ix=indices[start:start+3];corners=[tuple(pos[i])+tuple(uv[i]) for i in ix];key=cyclic_key(corners)
        eligible=triangles.get(key,[])
        expect(len(eligible)==1,"Missing/ambiguous exact source body triangle corner mapping")
        loops,src_corners=eligible.pop()
        for loop,corner in zip(loops,src_corners):
            i=ix[corners.index(corner)];v=src.loops[loop].vertex_index;source_to_export[v].add(i)
            authored={n0:weight for n0,weight in weights[v].items() if n0 in bone_names and weight>0}
            actualw={bone_names[j]:weight for j,weight in zip(joints[i],w[i]) if weight>0}
            expect(authored.keys()==actualw.keys() and len(actualw)<=4 and abs(sum(actualw.values())-1.)<=1e-5,
                   "Exported semantic deform weights changed")
            max_weight=max(max_weight,max(abs(actualw[k]-v0) for k,v0 in authored.items()))
            n0=src.corner_normals[loop].vector
            max_raw_normal_encoding=max(max_raw_normal_encoding,math.dist((n0.x,n0.z,-n0.y),norm[i]))
            max_normal=max(max_normal,math.dist(expected_normals[loop],norm[i]))
            for keyname,delta in zip(names,targets):
                q=sk[keyname].data[v].co-sk[0].data[v].co
                max_shape=max(max_shape,math.dist((q.x,q.z,-q.y),delta[i]))
    expect(not any(triangles.values()) and len(source_to_export)==len(src.vertices),"Source body triangle/vertex omitted during export")
    expect(max_weight<=2e-6 and max_normal<=2e-5 and max_shape<=2e-7,
           f"Exported source weight/normal/identity endpoint tolerance exceeded: {max_weight}, {max_normal}, {max_shape}")
    result={"schema":1,"kind":f"body_{version}_actual_source_to_export_correspondence","body_glb_sha256":sha(glb),
            "artist_map_sha256":sha(artist_map),"source_vertices":len(src.vertices),"export_vertices":len(pos),
            "triangles":expected_count,"split_source_vertices":sum(len(x)>1 for x in source_to_export.values()),
            "max_semantic_weight_error":max_weight,"max_normal_vector_error_after_exporter_rounding":max_normal,"exporter_normal_rounding_digits":ROUNDING_DIGIT,
            "max_raw_normal_encoding_delta":max_raw_normal_encoding,
            "max_identity_endpoint_delta_error_m":max_shape,"exact_source_position_uv_triangles":True,
            "native_admitted":False,"visual_accepted":False}
    with out.open("x") as f:json.dump(result,f,indent=2);f.write("\n")
    print(json.dumps(result,indent=2))

if __name__=="__main__":main(*[Path(x).resolve() for x in sys.argv[sys.argv.index("--")+1:]])
