"""Independently verify exact artist Body-v02 topology map, export diagnostic.

No implicit old signed identity/cloth rebind. Original B05 source, the
private artist candidate and all previous runtime assets remain unchanged.
The source receipt explicitly retains inherited nonarm orientation defects;
this candidate is therefore diagnostic only even after successful export.
"""
import hashlib
import json
import math
from pathlib import Path
import sys
import tempfile
from collections import Counter

import bpy
from mathutils import Matrix,Vector
ROOT=Path(__file__).resolve().parent
sys.path.insert(0,str(ROOT))
from preflight_original_dcc_glb import expect

def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def canon(d):return hashlib.sha256(json.dumps(d,sort_keys=True,separators=(",",":"),allow_nan=False).encode()).hexdigest()
def rest(rig):
    d=[[b.name,b.parent.name if b.parent else None,[[float(b.matrix_local[i][j]) for j in range(4)] for i in range(4)]]
       for b in sorted(rig.data.bones,key=lambda a:a.name)]
    return hashlib.sha256(json.dumps(d,separators=(",",":")).encode()).hexdigest()

def content(o,rig):
    z=o.data;gm={g.index:g.name for g in o.vertex_groups}
    p=[list(v.co) for v in z.vertices];f=[list(p.vertices) for p in z.polygons]
    uv={l.name:[[list(l.data[i].uv) for i in p.loop_indices] for p in z.polygons] for l in z.uv_layers}
    k={q.name:[list(v.co) for v in q.data] for q in z.shape_keys.key_blocks}
    w=[{gm[g.group]:float(g.weight) for g in v.groups if g.weight>0} for v in z.vertices]
    return {"positions_sha256":canon(p),"faces_sha256":canon(f),"uv_corner_sha256":canon(uv),
            "shape_key_positions_sha256":canon(k),"all_weight_rows_sha256":canon(w),"rig_rest_signature":rest(rig)},w

def verify_map(old,new,rig,newrig,m,r):
    a,aw=content(old,rig);b,bw=content(new,newrig)
    expect(a==m["old_source_stream_digests"]==r["old_source_stream_digests"] and
           b==m["candidate_stream_digests"]==r["candidate_stream_digests"],
           "Actual original/artist body source canonical stream digests mismatch")
    expect(rest(rig)==rest(newrig)==m["rig_rest_signature"]==r["rig_rest_signature"],"Original named skeletal rest signature changed")
    expect(r["strict_zero_skin_and_garment_contact_pass"] is True and r["global_all_body_orientation_pass"] is False and
           r["native_admitted"] is False and r["visual_accepted"] is False and m["native_admitted"] is False,
           "Require scoped artist diagnostic with explicit inherited global defect")
    count=len(old.data.vertices);total=len(new.data.vertices)
    interp={int(i):v for i,v in m["new_vertex_interpolation"].items()}
    expect(count==m["old_vertices_exact"]==r["old_vertices"]==2484 and total==r["new_vertices"]==2708 and
           set(interp)==set(range(count,total)),"Explicit complete new vertex interpolation map required")
    expect(len(old.data.uv_layers)==len(new.data.uv_layers)==1 and
           old.data.uv_layers[0].name==new.data.uv_layers[0].name=="Fate_Original_Body_Paint_UV","Body UV chart changed")
    oldkeys=old.data.shape_keys.key_blocks;newkeys=new.data.shape_keys.key_blocks
    expect(list(oldkeys.keys())==list(newkeys.keys())==["Basis","FATE_ID_BodyWaist","FATE_ID_BodyShoulder","FATE_ID_BodyLegBuild"],
           "Original body identity keys changed")
    max_interp=0.
    for key in oldkeys:
        dst=newkeys[key.name]
        expect(key.value==dst.value==0. and all(key.data[i].co==dst.data[i].co for i in range(count)),
               f"{key.name}: original source vertex/identity endpoint changed")
        for i,(a0,b0,t) in interp.items():
            expect(type(a0) is int and type(b0) is int and 0<=a0<count and 0<=b0<count and a0!=b0 and t==.5,
                   "Invalid authorized midpoint map")
            max_interp=max(max_interp,(key.data[a0].co.lerp(key.data[b0].co,t)-dst.data[i].co).length)
    expect(max_interp==0.,"Actual new original neutral/identity midpoint differs")
    rows={int(i):w for i,w in m["generated_candidate_weight_rows_for_changed_old_and_new_vertices"].items()}
    actual={i:w for i,w in enumerate(bw) if i>=count or w!=aw[i]}
    expect(actual==rows and len(rows)==480,"Explicit artist old/new weight delta differs from actual source")
    bones=set(rig.data.bones.keys())
    for i,w in enumerate(bw):
        if i<count:expect(all(w.get(n,0.)==v for n,v in aw[i].items() if n not in bones),"Old semantic support weights changed")
        defw={n:v for n,v in w.items() if n in bones and v>0}
        expect(len(defw)<=4 and abs(sum(defw.values())-1.)<1e-5,"Body deform weights not normalized/max4")
    mapping=m["new_face_source_indices"]
    expect(len(mapping)==len(new.data.polygons)==2808 and set(mapping)==set(range(len(old.data.polygons))),"Explicit complete original polygon ownership required")
    owners=Counter(mapping);affected_faces={i for i,c in owners.items() if c>1}
    expect(len(affected_faces)==224 and all(v in (1,2) for v in owners.values()),"Unexpected support strip subdivision")
    affected_vertices={v for fi in affected_faces for v in old.data.polygons[fi].vertices}
    olduv=old.data.uv_layers[0];newuv=new.data.uv_layers[0];unchanged_normal=0;reviewed_normal=0;normal_max=0.
    for np0,fi in zip(new.data.polygons,mapping):
        p=old.data.polygons[fi]
        expect(np0.use_smooth==p.use_smooth and np0.material_index==p.material_index,"Unexpected shading/material role change")
        corner={old.data.loops[i].vertex_index:olduv.data[i].uv.copy() for i in p.loop_indices}
        for i in np0.loop_indices:
            v=new.data.loops[i].vertex_index
            if v<count:expect(v in corner,"New face no longer belongs to original source face");uv=corner[v]
            else:
                a0,b0,t=interp[v];expect(a0 in corner and b0 in corner,"New midpoint outside designated original face")
                uv=corner[a0].lerp(corner[b0],t)
            expect((newuv.data[i].uv-uv).length<1e-7,"Actual per-corner UV interpolation differs")
        if fi not in affected_faces:
            expect(tuple(np0.vertices)==tuple(p.vertices),"Unsplit original face topology changed")
            for li,lj in zip(p.loop_indices,np0.loop_indices):
                x=old.data.corner_normals[li].vector;y=new.data.corner_normals[lj].vector
                diff=(x-y).length
                if not any(v in affected_vertices for v in p.vertices):
                    expect(diff<=2e-6,"Unexpected normal change outside authored support-loop neighborhood")
                    unchanged_normal+=1
                else:reviewed_normal+=1;normal_max=max(normal_max,diff)
    return {"old_and_new_identity_midpoints_exact":True,"old_vertex_count":count,"new_vertex_count":total,
            "explicit_weight_rows_exact":len(rows),"explicit_split_face_owners":len(affected_faces),
            "unaffected_normal_corners_verified":unchanged_normal,"support_adjacent_normal_corners_reviewed":reviewed_normal,
            "maximum_support_adjacent_normal_vector_delta":normal_max,"global_body_orientation_accepted":False}

def main(study,map_path,receipt_path,study_sha,map_sha,receipt_sha,out,*,version="v02",verify=verify_map):
    need=expect
    need(not out.exists() and out.parent.is_dir(),"Choose fresh diagnostic export directory")
    need(sha(study)==study_sha and sha(map_path)==map_sha and sha(receipt_path)==receipt_sha,"Explicit reviewed artist inputs digest mismatch")
    source=Path(bpy.data.filepath);source_sha=sha(source)
    rig=bpy.data.objects["Fate_HeadRig_v01"];old=bpy.data.objects["Fate_BaseBody_v01"]
    m=json.loads(map_path.read_text());r=json.loads(receipt_path.read_text())
    name=f"Fate_OriginalBody_Authoring_{version}_UNAPPROVED"
    with bpy.data.libraries.load(str(study),link=False) as (a,b):
        need(name in a.objects,"Actual independent reviewed source body missing")
        b.objects=[name]
    new=b.objects[0];need(new and new.type=="MESH","Independent body load failed")
    mods=[x for x in new.modifiers if x.type=="ARMATURE"];need(len(mods)==1 and len(new.modifiers)==1,"Unexpected independent modifier stack")
    newrig=mods[0].object;need(newrig and newrig.type=="ARMATURE","Artist source original rig missing")
    proof=verify(old,new,rig,newrig,m,r)
    need(len(old.data.materials)==1 and old.data.materials[0].name=="Fate_BaseBody_Neutral" and
         len(new.data.materials)==1,"Expected exact existing body role and one temporary artist material")
    # Explicit material transfer from original owner source, never import the
    # private clay graph into the runtime. Rebind reviewed same-rig weights.
    mat=old.data.materials[0];new.data.materials.clear();new.data.materials.append(mat)
    old.name="Fate_BaseBody_v01_PRIVATE_BASELINE";new.name="Fate_BaseBody_v01";new.data.name=f"Fate_BaseBody_{version}_DIAGNOSTIC"
    new.parent=rig;new.matrix_parent_inverse=Matrix.Identity(4);new.matrix_basis=Matrix.Identity(4);mods[0].object=rig
    bpy.context.scene.collection.objects.link(new)
    if rig.animation_data:rig.animation_data_clear()
    for bone in rig.pose.bones:bone.matrix_basis=Matrix.Identity(4)
    old.hide_render=True;old.hide_set(True)
    bpy.context.view_layer.update()
    bpy.ops.object.select_all(action="DESELECT");new.select_set(True);rig.select_set(True);bpy.context.view_layer.objects.active=rig
    with tempfile.TemporaryDirectory(prefix=".fate-body-export-",dir=out.parent) as folder:
        stage=Path(folder)
        bpy.ops.wm.save_as_mainfile(filepath=str(stage/f"body-{version}-export-source.blend"),compress=True)
        bpy.ops.export_scene.gltf(filepath=str(stage/f"body-{version}.glb"),use_selection=True,export_format="GLB",export_skins=True,
            export_morph=True,export_morph_normal=False,export_animations=False,export_apply=False)
        need(sha(source)==source_sha and sha(study)==study_sha and sha(map_path)==map_sha and sha(receipt_path)==receipt_sha,
             "Original source or reviewed artist inputs changed")
        out.mkdir()
        doc={"schema":1,"kind":f"explicit_original_body_{version}_diagnostic_export","source_blend_sha256":source_sha,
             "artist_study_sha256":study_sha,"artist_map_sha256":map_sha,"artist_receipt_sha256":receipt_sha,
             "body_glb_sha256":sha(stage/f"body-{version}.glb"),"proof":proof,"rig_rest_preserved":True,
             "explicit_original_body_material_role":"Fate_BaseBody_Neutral","native_admitted":False,"visual_accepted":False}
        (stage/"body-export-receipt.json").write_text(json.dumps(doc,indent=2)+"\n")
        for f in stage.iterdir():f.rename(out/f.name)
    print(json.dumps(doc,indent=2))

if __name__=="__main__":
    a=sys.argv[sys.argv.index("--")+1:]
    expect(len(a)==7,"study map receipt study-sha map-sha receipt-sha output")
    main(Path(a[0]),Path(a[1]),Path(a[2]),*a[3:6],Path(a[6]))
