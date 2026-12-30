"""One bounded original V03 wrist + relaxed half-grip study, source-only.
The exact already technically tested fullrun remains untouched. No native
motion staging or art admission. Run in Blender background on exact source.
"""
import bpy
import hashlib
import json
import math
from collections import Counter
from pathlib import Path
import sys
from mathutils import Vector,Quaternion
from mathutils.bvhtree import BVHTree

def need(v,why):
    if not v:raise ValueError(why)
def sha(p):return hashlib.sha256(Path(p).read_bytes()).hexdigest()
def canonical(j):return json.dumps(j,sort_keys=True,separators=(",",":"),allow_nan=False).encode()
def q(row):return Quaternion((row[3],*row[:3])).normalized()
def xyzw(v):return [float(v.x),float(v.y),float(v.z),float(v.w)]
def matrix_error(a,b):return max(abs(a[i][j]-b[i][j]) for i in range(4) for j in range(4))
args=sys.argv[sys.argv.index("--")+1:]
need(len(args)==3,"SOURCE_FULLRUN_RECIPE PRIOR_REJECTED_GRIP2_RECIPE OUTPUT_NEW_PRIVATE_DIRECTORY")
source_path,prior_path,out=map(Path,args)
source_sha=sha(bpy.data.filepath)
need(source_sha=="f484f4ea3f904b74776e5eb59e536113170bd47f1910f329c5914e5ec1d22f01" and
     sha(source_path)=="535913a2d79293f495b63f6fe730b3631fe0c4834591ba2a2de2734d1510b89b" and
     sha(prior_path)=="f5ee96a9af5201b3e6b9bb604c50be1b287357e7b18cdf9413b559aacafdd349",
     "exact original fullrun source and prior rejected Grip2 study")
source=json.loads(source_path.read_text());prior=json.loads(prior_path.read_text())
need(prior["source_recipe_sha256"]==sha(source_path) and prior["other_tracks_unchanged"] is True and
     prior["native_admitted"] is False and prior["visual_accepted"] is False,"prior grip source remains unapproved")
need(not out.exists(),"fresh independent private output only")
out.mkdir(parents=True)
sc=next(s for s in bpy.data.scenes if s.get("fate_offline_full_run"));bpy.context.window.scene=sc
rig=sc.objects[sc["fate_keypose_rig"]];body=sc.objects["Fate_OriginalBody_Authoring_v03_UNAPPROVED"]
old_action=rig.animation_data.action
DIGITS={f"Fate_{d}{j}.{s}" for s in ("L","R") for d in ("Thumb","Index","Middle","Ring","Little") for j in (1,2)}
WRISTS={"Fate_Hand.L","Fate_Hand.R"};OWNED=DIGITS|WRISTS
need(set(prior["digit_only_local_rotations_xyzw"])==DIGITS and set(source["new_authored_rotation_keys_xyzw_local"])==set(rig.pose.bones.keys()),
     "exact named local motion ownership")
rest=[[b.name,b.parent.name if b.parent else None,[[float(b.matrix_local[i][j]) for j in range(4)] for i in range(4)]]
      for b in sorted(rig.data.bones,key=lambda a:a.name)]
need(hashlib.sha256(json.dumps(rest,separators=(",",":")).encode()).hexdigest()==source["rig_rest_signature"],"actual original rest rig unchanged")
need(hashlib.sha256(canonical([list(v.co) for v in body.data.vertices])).hexdigest()==source["source_body_v03_stream_sha_reference"],
     "actual original V03 body geometry unchanged")
old=[]
for j in range(17):
    sc.frame_set(j+1);bpy.context.view_layer.update()
    pose={"rot":{b.name:b.rotation_quaternion.copy() for b in rig.pose.bones},
          "loc":{b.name:b.location.copy() for b in rig.pose.bones},"scale":{b.name:b.scale.copy() for b in rig.pose.bones}}
    for n,v in pose["rot"].items():
        authored=source["new_authored_rotation_keys_xyzw_local"][n][j]
        need(max(abs(x-y) for x,y in zip(xyzw(v),authored))<=1e-6,"actual original action key differs "+n)
    need((pose["loc"]["Fate_Root"]-Vector(source["new_visual_root_translation_keys_xyz_local"][j])).length<=1e-6,"root source action differs")
    old.append(pose)
rig.animation_data.action=None

def assign(pose):
    for b in rig.pose.bones:
        b.rotation_mode="QUATERNION";b.rotation_quaternion=pose["rot"][b.name];b.location=pose["loc"][b.name];b.scale=pose["scale"][b.name]
    bpy.context.view_layer.update()

# Actual front reach source palm flex normal is local +Z, already nearly
# inward horizontal. The thumb edge is upward. Do not force a 90 degree flip.
# A restrained medial/down roll plus partial previously-authored finger/thumb
# curls is one independent candidate. Full Grip2 failed source right thumb IP;
# use only 45% shortest-arc interpolation, not its rejected full endpoint.
PARTIAL_GRIP=.45;ROLL_FRACTION=.60;ROLL_CAP_DEG=16.
new=[];wrist_stats=[]
for i,original in enumerate(old):
    assign(original)
    for s,sgn in (("L",1),("R",-1)):
        name="Fate_Hand."+s;h=rig.pose.bones[name]
        world=h.matrix.to_quaternion().normalized()
        axis=(world@Vector((0,1,0))).normalized();palm=(world@Vector((0,0,1))).normalized()
        # DCC +Z is up. Aim slightly downward and toward the torso.
        desired=Vector((-sgn,0,-.25));desired=(desired-axis*desired.dot(axis)).normalized()
        needed=math.degrees(math.atan2(axis.dot(palm.cross(desired)),palm.dot(desired)))
        roll=max(-ROLL_CAP_DEG,min(ROLL_CAP_DEG,needed*ROLL_FRACTION))
        origin=h.head.copy()
        h.rotation_quaternion=(original["rot"][name]@Quaternion((0,1,0),math.radians(roll))).normalized()
        bpy.context.view_layer.update()
        after=h.matrix.to_quaternion().normalized();after_axis=(after@Vector((0,1,0))).normalized()
        after_palm=(after@Vector((0,0,1))).normalized()
        need((h.head-origin).length<=1e-6 and (after_axis-axis).length<=2e-6,
             "wrist pronation must preserve hand head and longitudinal axis")
        need(after_palm.dot(desired)>palm.dot(desired),"wrist roll must improve explicit desired palm normal")
        wrist_stats.append({"sample":i,"side":s,"applied_roll_degrees":roll,
                            "target_alignment_before":palm.dot(desired),"target_alignment_after":after_palm.dot(desired),
                            "palm_dcc_up_before":palm.z,"palm_dcc_up_after":after_palm.z,
                            "longitudinal_axis_delta":(after_axis-axis).length})
    for n in DIGITS:
        rig.pose.bones[n].rotation_quaternion=original["rot"][n].normalized().slerp(q(prior["digit_only_local_rotations_xyzw"][n][i]),PARTIAL_GRIP)
    bpy.context.view_layer.update()
    new.append({"rot":{b.name:b.rotation_quaternion.copy() for b in rig.pose.bones},
                "loc":{b.name:b.location.copy() for b in rig.pose.bones},"scale":{b.name:b.scale.copy() for b in rig.pose.bones}})
need(all(tuple(a["rot"][n])==tuple(b["rot"][n]) for a,b in zip(old,new) for n in a["rot"] if n not in OWNED),
     "non-hand source local rotation changed")
need(all(tuple(a[k][n])==tuple(b[k][n]) for a,b in zip(old,new) for k in ("loc","scale") for n in a["rot"]),
     "any local translation or scale changed")
need(all(max(abs(x-y) for x,y in zip(xyzw(new[0]["rot"][n]),xyzw(new[-1]["rot"][n])))<=1e-6 for n in OWNED),"candidate loop must close")
# Exact original strict 33-sample source body/garment methodology, not a
# lower-area threshold or an exemption for hand triangles.
mesh=body.data;mesh.calc_loop_triangles();tri=[tuple(x.vertices) for x in mesh.loop_triangles]
verts=[v.co.copy() for v in mesh.vertices];groups={g.index:g.name for g in body.vertex_groups}
weights=[{groups[x.group]:float(x.weight) for x in v.groups if groups[x.group] in rig.data.bones} for v in mesh.vertices]
normals=[];areas=[];regions=[]
for a,b,c in tri:
    u=(verts[b]-verts[a]).cross(verts[c]-verts[a]);areas.append(u.length*.5);normals.append(u.normalized())
    ag=Counter()
    for i in (a,b,c):ag.update(weights[i])
    regions.append(ag.most_common(1)[0][0])
SOLE_IDS=(1026,1038,1010,1427,1455,1443)
protected={n for n in rig.pose.bones.keys() if n not in OWNED}
protected_actual={};max_protected=0.;max_sole=0.
def at(rows,j):
    i=j//2;f=(j%2)*.5;a=rows[i];b=rows[min(16,i+1)]
    p={"rot":{},"loc":{},"scale":{}}
    for n in a["rot"]:
        p["rot"][n]=a["rot"][n] if not f else a["rot"][n].slerp(b["rot"][n],f)
        p["loc"][n]=a["loc"][n] if not f else a["loc"][n].lerp(b["loc"][n],f)
        p["scale"][n]=a["scale"][n] if not f else a["scale"][n].lerp(b["scale"][n],f)
    assign(p)
def measure(rows,j,tag):
    global max_protected,max_sole
    at(rows,j);dg=bpy.context.evaluated_depsgraph_get()
    e=body.evaluated_get(dg);em=e.to_mesh();pos=[v.co.copy() for v in em.vertices];e.to_mesh_clear()
    current={n:rig.pose.bones[n].matrix.copy() for n in protected}
    if tag=="old":protected_actual[j]=(current,[pos[i].copy() for i in SOLE_IDS])
    else:
        prior_pose,prior_sole=protected_actual[j]
        max_protected=max(max_protected,max(matrix_error(current[n],prior_pose[n]) for n in protected))
        max_sole=max(max_sole,max((pos[i]-p).length for i,p in zip(SOLE_IDS,prior_sole)))
    tree=BVHTree.FromPolygons(pos,tri,all_triangles=True,epsilon=0)
    pairs=sorted((a,b) for a,b in tree.overlap(tree) if a<b and not set(tri[a])&set(tri[b]))
    mats={b.name:(b.matrix@b.bone.matrix_local.inverted()).to_3x3() for b in rig.pose.bones}
    dots=[];ratios=[];bad=[];low=[];degenerate=0
    for i,(a,b,c) in enumerate(tri):
        v=(pos[b]-pos[a]).cross(pos[c]-pos[a]);area=v.length*.5;degenerate+=area<1e-10
        if areas[i]>1e-10:
            ratio=area/areas[i];ratios.append(ratio)
            if ratio<.1:low.append({"triangle":i,"dominant":regions[i],"ratio":ratio})
        exp=Vector()
        for x in (a,b,c):
            for n,w in weights[x].items():exp+=(mats[n]@normals[i])*w
        if v.length>1e-9 and exp.length>1e-9:
            d=v.normalized().dot(exp.normalized());dots.append(d)
            if d<=0:bad.append({"triangle":i,"dominant":regions[i],"dot":d})
    garment={}
    for o in sc.objects:
        if o.type=="MESH" and ("Pleated_Skirt" in o.name or "Tailored_Vest" in o.name):
            eg=o.evaluated_get(dg);gm=eg.to_mesh();gm.calc_loop_triangles()
            gp=[body.matrix_world.inverted()@o.matrix_world@v.co for v in gm.vertices];gt=[tuple(q.vertices) for q in gm.loop_triangles]
            eg.to_mesh_clear();garment[o.name]=len(set(tree.overlap(BVHTree.FromPolygons(gp,gt,all_triangles=True,epsilon=0))))
    need(len(garment)>=2,"actual source skirt and vest both measured")
    hands={}
    for side,sgn in (("L",1),("R",-1)):
        h=rig.pose.bones["Fate_Hand."+side];H=h.matrix.inverted();world=h.matrix.to_quaternion().normalized()
        palm=world@Vector((0,0,1))
        tips={d:list(H@rig.pose.bones[f"Fate_{d}2.{side}"].tail) for d in ("Thumb","Index","Middle","Ring","Little")}
        hands[side]={"thumb_abs_lateral_extent_m":abs(tips["Thumb"][0]),
                     "longest_digit_forward_m":max(p[1] for n,p in tips.items() if n!="Thumb"),
                     "thumb_dorsal_outward_z_m":tips["Thumb"][2],"actual_palm_dcc_up":palm.z}
    return {"sample":j,"self_pairs":len(pairs),"self_regions":dict(Counter("/".join(sorted((regions[a],regions[b]))) for a,b in pairs)),
            "degenerate":int(degenerate),"min_area_ratio":min(ratios),"low_area":len(low),"low_faces":low,
            "all_inverse":len(bad),"min_orientation":min(dots),"inverse_faces":bad,"body_garment_pairs":garment,"hands":hands}
reports={tag:[measure(rows,j,tag) for j in range(33)] for tag,rows in (("old",old),("candidate",new))}
def strict(rows):return all(r["self_pairs"]==0 and r["all_inverse"]==0 and r["degenerate"]==0 and r["low_area"]==0
                            and max(r["body_garment_pairs"].values())==0 for r in rows)
need(strict(reports["old"]),"original source baseline changed before hand study")
passed=strict(reports["candidate"]) and max_protected<=1e-6 and max_sole<=1e-6
receipt={"scope":"actual V03 independent 17-key wrist and relaxed half-grip art study; 33 source samples and original unchanged baseline; no native or visual acceptance",
         "source_private_fullrun_sha256":source_sha,"source_fullrun_recipe_sha256":sha(source_path),
         "prior_rejected_grip2_recipe_sha256":sha(prior_path),"owned_hand_and_digit_bones":sorted(OWNED),
         "wrist_roll_fraction":ROLL_FRACTION,"wrist_roll_cap_degrees":ROLL_CAP_DEG,"partial_rejected_grip2_fraction":PARTIAL_GRIP,
         "non_owned_local_rotations_exact":True,"all_local_translation_and_scale_exact":True,
         "max_protected_actual_pose_matrix_delta":max_protected,"max_actual_rigid_source_sole_marker_delta_m":max_sole,
         "wrist_metrics":wrist_stats,"actual_reports":reports,"strict_skin_and_garment_pass":passed,
         "native_admitted":False,"visual_accepted":False}
(out/"wrist-halfgrip-receipt.json").write_text(json.dumps(receipt,indent=2)+"\n")
recipe={"kind":"offline_wrist_and_relaxed_halfgrip_candidate_on_exact_unapproved_fullrun",
        "source_recipe_sha256":sha(source_path),"prior_rejected_grip2_recipe_sha256":sha(prior_path),
        "owned_local_rotations_xyzw":{n:[xyzw(p["rot"][n]) for p in new] for n in sorted(OWNED)},
        "other_tracks_unchanged":True,"strict_source_geometry_pass":passed,"native_admitted":False,"visual_accepted":False}
(out/"wrist-halfgrip-source-recipe.json").write_text(json.dumps(recipe,indent=2)+"\n")
# Keep a private editable candidate plus actual original action for side-by-side
# independent source review. Never overwrite original or stage a native Move.
rig.animation_data.action=None
for j,p in enumerate(new):
    sc.frame_set(j+1);assign(p)
    for b in rig.pose.bones:b.keyframe_insert(data_path="rotation_quaternion",frame=j+1)
    rig.pose.bones["Fate_Root"].keyframe_insert(data_path="location",frame=j+1)
for f in rig.animation_data.action.fcurves:
    for k in f.keyframe_points:k.interpolation="LINEAR"
rig.animation_data.action.name="UNAPPROVED V03 wrist halfgrip study";old_action.use_fake_user=True
sc.frame_set(1);sc["fate_offline_wrist_halfgrip_study"]=True;sc["source_fullrun_action_name"]=old_action.name
bpy.data.libraries.write(str(out/"private-editable-wrist-halfgrip-study.blend"),{sc,old_action},compress=True,fake_user=True)
need(sha(bpy.data.filepath)==source_sha,"original source file must remain exact")
print("Actual wrist halfgrip strict pass",passed,"protected matrix delta",max_protected,"sole marker delta",max_sole,
      "recipe SHA",sha(out/"wrist-halfgrip-source-recipe.json"))
