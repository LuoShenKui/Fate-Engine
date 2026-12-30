"""Unsigned wrist derivative native-draft review and independent private
Blender pose oracle. No Project mutation, no native signing or admission.
Uses same v1 read-only review protocol for actual existing Ozz probe.
"""
import argparse
import copy
import hashlib
import json
from pathlib import Path
import sys
import bpy
from mathutils import Matrix,Vector
sys.path.insert(0,str(Path(__file__).resolve().parent.parent/"full-run-study-v03"))
from review_native_full_run import need,sha,read,document,canonical,glb,local,rig_proof,convert,matrix_error,unit

BASE_REVIEW="f1578bac59b5889c4ebf52552b29494a176ebe0fd43b39f67be0747a6803be6f"
BASE_ORACLE="1c5a9a0af2c089acc1e66fa007528de3a9731a283afe81fe2724aef5c58ac2ca"
BASE_SOURCE="535913a2d79293f495b63f6fe730b3631fe0c4834591ba2a2de2734d1510b89b"
WRIST="d1953dee4c4cf0d43cf3132e661a252fb91ef51c29e40c52b69ca7658c8dc5d8"
GEOMETRY="a147d28db046afced91ba29134df149e5d9ffca85d81d3dc2828e8e0c0577478"
RENDER="8b392cf36e4cf235a0ac1d8e73c2ded5420f7006e0b0adb5317f71c011c91714"
def checked(path,expected):
    j,h=document(path);need(h==expected,"exact wrist review provenance");return j
def cm(m):return [float(m[r][c]) for c in range(4) for r in range(4)]
def delta(a,b):return max(abs(x-y) for x,y in zip(a,b))

def main():
    ap=argparse.ArgumentParser(description=__doc__)
    for name in ("base-source","base-review","base-oracle","wrist-recipe","wrist-geometry","wrist-render",
                 "base-contact","project","output-review","output-private-oracle"):
        ap.add_argument("--"+name,type=Path,required=True)
    a=ap.parse_args(sys.argv[sys.argv.index("--")+1:])
    source=checked(a.base_source,BASE_SOURCE);base=checked(a.base_review,BASE_REVIEW);old_ref=checked(a.base_oracle,BASE_ORACLE)
    wrist=checked(a.wrist_recipe,WRIST);geometry=checked(a.wrist_geometry,GEOMETRY);render=checked(a.wrist_render,RENDER)
    contacts,contacts_sha=document(a.base_contact);project,project_sha=document(a.project)
    need(sha(read(bpy.data.filepath))=="d1959d3a71f2232fad553767671d5c5c86b4f3b213f366b1ff0c6901052302cf" and
         base["source_sha256"]==BASE_SOURCE and old_ref["source_sha256"]==BASE_SOURCE and
         wrist["source_recipe_sha256"]==BASE_SOURCE and geometry["source_fullrun_recipe_sha256"]==BASE_SOURCE and
         contacts_sha==base["offline_contact_sha256"] and project_sha==base["old_project_sha256"],
         "exact original source/rig and prior actual Blender reference")
    need(wrist["strict_source_geometry_pass"] is True and geometry["strict_skin_and_garment_pass"] is True and
         geometry["max_protected_actual_pose_matrix_delta"]==geometry["max_actual_rigid_source_sole_marker_delta_m"]==0 and
         render["candidate_recipe_sha256"]==WRIST and render["source_geometry_receipt_sha256"]==GEOMETRY and
         len(render["actual_rendered_images_sha256"])==12 and wrist["native_admitted"] is False and
         wrist["visual_accepted"] is False and render["native_admitted"] is False and render["visual_accepted"] is False,
         "actual source geometry and matched visual evidence, not approval")
    root=a.project.resolve().parent;c=project["character"];m=c["locomotion"]
    old,old_sha=document(local(root,m["move"]["path"]))
    manifest_path=local(root,c["asset_manifest"]);manifest,manifest_sha=document(manifest_path)
    model=read(local(manifest_path.parent,manifest["runtime"]["entry"]))
    need(old_sha==m["move"]["sha256"]==base["old_move_sha256"] and sha(model)==base["runtime_sha256"]==
         manifest["runtime"]["sha256"] and manifest_sha==base["asset_manifest_sha256"],"actual exact signed original source rig")
    sc=next(s for s in bpy.data.scenes if s.get("fate_offline_wrist_halfgrip_study"));bpy.context.window.scene=sc
    rig=sc.objects[sc["fate_keypose_rig"]];body=sc.objects["Fate_OriginalBody_Authoring_v03_UNAPPROVED"]
    need(sha(canonical([list(v.co) for v in body.data.vertices]))==source["source_body_v03_stream_sha_reference"],"actual body source unchanged")
    bpy.context.view_layer.update()
    rests,proof=rig_proof(source,rig,glb(model))
    owned={"Fate_Hand.L","Fate_Hand.R"}|{f"Fate_{d}{i}.{s}" for s in ("L","R") for d in ("Thumb","Index","Middle","Ring","Little") for i in (1,2)}
    need(set(wrist["owned_local_rotations_xyzw"])==owned and len(owned)==22 and all(len(v)==17 for v in wrist["owned_local_rotations_xyzw"].values()),
         "exact 22 owned wrist/digit tracks and original 17-key clock")
    derivative=copy.deepcopy(source)
    derivative["new_authored_rotation_keys_xyzw_local"].update(wrist["owned_local_rotations_xyzw"])
    draft,x,y=convert(derivative,old,rests)
    old_draft=base["native_rotation_draft"]
    previous={t["node"]:t for t in old_draft["tracks"]};new={t["node"]:t for t in draft["tracks"]}
    protected=set(previous)-owned
    need(len(protected)==16 and previous.keys()==new.keys() and all(previous[n]==new[n] for n in protected) and
         draft["duration_seconds"]==old_draft["duration_seconds"] and x==base["move_visual_root_x_curve_review_only"] and
         y==base["move_visual_root_y_curve"],"exact 16 protected native track values and X/Y source clock")
    review={"schema":"fate.original-full-run-review.v1","review_variant":"wrist_halfgrip_candidate","status":"unsigned_review_only",
            "source_sha256":sha(canonical(derivative)),"base_source_sha256":BASE_SOURCE,"base_fullrun_review_sha256":BASE_REVIEW,
            "base_native_rotation_draft_sha256":base["rotation_draft_canonical_sha256"],"wrist_source_recipe_sha256":WRIST,
            "wrist_geometry_receipt_sha256":GEOMETRY,"wrist_actual_source_render_receipt_sha256":RENDER,
            "base_offline_contact_sha256":contacts_sha,"old_project_sha256":project_sha,"old_move_sha256":old_sha,
            "asset_manifest_sha256":manifest_sha,"runtime_sha256":sha(model),"rig":proof,
            "native_rotation_draft":draft,"rotation_draft_canonical_sha256":sha(canonical(draft)),
            "exact_protected_native_track_count":len(protected),"owned_wrist_digit_track_count":len(owned),
            "move_visual_root_y_curve":y,"move_visual_root_x_curve_review_only":x,
            "preserved_original_root_translation_local":source["new_visual_root_translation_keys_xyz_local"],
            "native_admitted":False,"physical_or_visual_accepted":False,
            "limitations":["local wrist/finger/thumb modest source improvement; palm/knuckle topology still rough",
                           "no new technical Project or Motion file, no native hand/garment or physical gate for this derivative"]}
    review_bytes=canonical(review)+b"\n";review_sha=sha(review_bytes)
    # Independently evaluate actual source Blender FK of the modified local
    # corrections, not the native absolute draft; compare protected matrices
    # directly to the prior actual Blender oracle.
    rig.animation_data.action=None
    g=Matrix(((1,0,0,0),(0,0,1,0),(0,-1,0,0),(0,0,0,1)))
    authored=derivative["new_authored_rotation_keys_xyzw_local"];root_keys=source["new_visual_root_translation_keys_xyz_local"]
    clock=source["native_old_key_clock_seconds"];samples=[];max_protected=0.;max_root_offset=0.
    for sample in range(33):
        i=sample//2;mid=bool(sample%2)
        time=(clock[i]+clock[i+1])*.5 if mid else clock[i]
        root_pos=Vector(root_keys[i]).lerp(Vector(root_keys[i+1]),.5) if mid else Vector(root_keys[i])
        for b in rig.pose.bones:
            rotation=unit(authored[b.name][i])
            if mid:rotation=rotation.slerp(unit(authored[b.name][i+1]),.5)
            b.rotation_mode="QUATERNION";b.rotation_quaternion=rotation;b.location=(0,0,0);b.scale=(1,1,1)
        bpy.context.view_layer.update()
        direct={b.name:g@b.matrix for b in rig.pose.bones}
        rig.pose.bones["Fate_Root"].location=root_pos
        bpy.context.view_layer.update()
        visual={b.name:g@b.matrix for b in rig.pose.bones}
        for n in rests:max_root_offset=max(max_root_offset,matrix_error(Matrix.Translation(root_pos)@direct[n],visual[n]))
        for n in protected:
            max_protected=max(max_protected,delta(cm(direct[n]),old_ref["samples"][sample]["base_model_matrices"][n]),
                              delta(cm(visual[n]),old_ref["samples"][sample]["visual_model_matrices"][n]))
        recorded=contacts["results"]["fullrun"][sample]
        for side in ("L","R"):
            for role,bone in (("arm_hand_head","Hand"),("elbow_head","ForeArm"),("knee_head","Shin"),("hip_head","Thigh"),("ankle_head","Foot")):
                h=rig.pose.bones["Fate_"+bone+"."+side].head
                need((h-Vector(recorded["feet"][side][role])).length<=3e-6,"actual source head receipt differs")
        samples.append({"sample":sample,"phase":sample/32,"time_seconds":time,"root_model_offset_m":list(root_pos),
                        "base_model_matrices":{n:cm(v) for n,v in direct.items()},
                        "visual_model_matrices":{n:cm(v) for n,v in visual.items()}})
    need(max_protected<=1e-6 and max_root_offset<=2e-6,"actual wrist source protected/root matrix discrepancy")
    oracle={"schema":"fate.original-full-run-blender-pose-reference.v1","scope":"private actual V03 wrist derivative source 33 poses, no native admission",
            "review_variant":"wrist_halfgrip_candidate","source_sha256":review["source_sha256"],"review_sha256":review_sha,
            "base_oracle_sha256":BASE_ORACLE,"old_project_sha256":project_sha,"old_move_sha256":old_sha,"runtime_sha256":sha(model),
            "rotation_draft_canonical_sha256":review["rotation_draft_canonical_sha256"],"rig":proof,
            "actual_source_head_receipt_pairs_verified":330,"whole_pose_visual_root_max_error":max_root_offset,
            "actual_16_protected_source_matrix_max_delta":max_protected,"samples":samples}
    for p in (a.output_review,a.output_private_oracle):
        need(not p.exists() and not p.resolve().is_relative_to(root),"new private source review/oracle outputs only")
    a.output_review.write_bytes(review_bytes)
    a.output_private_oracle.write_bytes(canonical(oracle)+b"\n")
    print(json.dumps({"review_sha256":sha(read(a.output_review)),"unsigned_rotation_draft_sha256":review["rotation_draft_canonical_sha256"],
                      "private_oracle_sha256":sha(read(a.output_private_oracle)),"actual_protected_source_max_delta":max_protected,
                      "actual_root_offset_max_error":max_root_offset,"actual_source_head_pairs_verified":330,
                      "protected_native_track_count":len(protected),"native_admitted":False,"visual_accepted":False},indent=2))
if __name__=="__main__":main()
