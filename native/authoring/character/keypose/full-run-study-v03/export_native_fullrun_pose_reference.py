"""Private actual Blender 17-key + 16-midpoint pose oracle; no Project writes.
Run on exact authored original V03 source, not native matrices.
"""
import argparse
import math
from pathlib import Path
import sys
import bpy
from mathutils import Matrix, Vector

sys.path.insert(0, str(Path(__file__).resolve().parent))
from review_native_full_run import (need, sha, read, document, canonical, glb, local,
                                    rig_proof, convert, matrix_error, unit)

def column_major(m):
    return [float(m[r][c]) for c in range(4) for r in range(4)]

def main():
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--source", type=Path, required=True)
    ap.add_argument("--contact-receipt", type=Path, required=True)
    ap.add_argument("--review", type=Path, required=True)
    ap.add_argument("--project", type=Path, required=True)
    ap.add_argument("--output", type=Path, required=True)
    a=ap.parse_args(sys.argv[sys.argv.index("--")+1:])
    source, source_sha=document(a.source)
    contacts, contact_sha=document(a.contact_receipt)
    review, review_sha=document(a.review)
    project, project_sha=document(a.project)
    need(review["schema"]=="fate.original-full-run-review.v1" and review["status"]=="unsigned_review_only"
         and review["native_admitted"] is False and review["source_sha256"]==source_sha
         and review["offline_contact_sha256"]==contact_sha and review["old_project_sha256"]==project_sha,
         "exact unsigned review provenance")
    need(contacts["source_private_body_sha256"]==sha(read(bpy.data.filepath)) and
         contacts["rig_rest_signature"]==source["rig_rest_signature"] and
         contacts["sample_48hz_count"]==33 and contacts["skin_pass"] is True and
         contacts["skinned_garment_contact_pass"] is True, "exact offline source proof")
    root=a.project.resolve().parent; c=project["character"]
    manifest_path=local(root,c["asset_manifest"])
    manifest, manifest_sha=document(manifest_path)
    model=read(local(manifest_path.parent,manifest["runtime"]["entry"]))
    old, old_sha=document(local(root,c["locomotion"]["move"]["path"]))
    need(sha(model)==manifest["runtime"]["sha256"]==review["runtime_sha256"] and
         manifest_sha==review["asset_manifest_sha256"] and old_sha==review["old_move_sha256"]==
         c["locomotion"]["move"]["sha256"], "signed original exact rig/Move unchanged")
    scenes=[s for s in bpy.data.scenes if s.get("fate_offline_body_v03")]
    need(len(scenes)==1,"exact source scene")
    scene=scenes[0];bpy.context.window.scene=scene
    rig=scene.objects[scene["fate_keypose_rig"]]
    body=scene.objects["Fate_OriginalBody_Authoring_v03_UNAPPROVED"]
    need(sha(canonical([list(v.co) for v in body.data.vertices]))==source["source_body_v03_stream_sha_reference"],
         "actual source positions changed")
    bpy.context.view_layer.update()
    rests,proof=rig_proof(source,rig,glb(model))
    draft,x,y=convert(source,old,rests)
    need(sha(canonical(draft))==review["rotation_draft_canonical_sha256"] and
         draft==review["native_rotation_draft"] and x==review["move_visual_root_x_curve_review_only"] and
         y==review["move_visual_root_y_curve"],"exact unsigned review conversion differs")
    # Use actual Blender FK with original DCC pose corrections. Do not
    # compute expected animated matrices using the native decoded rotation keys.
    rig.animation_data.action=None
    g=Matrix(((1,0,0,0),(0,0,1,0),(0,-1,0,0),(0,0,0,1)))
    authored=source["new_authored_rotation_keys_xyzw_local"]
    root_keys=source["new_visual_root_translation_keys_xyz_local"]
    clock=source["native_old_key_clock_seconds"]
    mats=[];max_translation_error=0.
    for sample in range(33):
        i=sample//2; midpoint=bool(sample%2)
        time=(clock[i]+clock[i+1])*.5 if midpoint else clock[i]
        root_pos=Vector(root_keys[i]).lerp(Vector(root_keys[i+1]),.5) if midpoint else Vector(root_keys[i])
        for bone in rig.pose.bones:
            q=unit(authored[bone.name][i])
            if midpoint:q=q.slerp(unit(authored[bone.name][i+1]),.5)
            bone.rotation_mode="QUATERNION";bone.rotation_quaternion=q
            bone.location=(0,0,0);bone.scale=(1,1,1)
        bpy.context.view_layer.update()
        base={b.name:g@b.matrix for b in rig.pose.bones}
        rig.pose.bones["Fate_Root"].location=root_pos
        bpy.context.view_layer.update()
        visual={b.name:g@b.matrix for b in rig.pose.bones}
        delta=Matrix.Translation(root_pos)
        for name,m in base.items():
            err=matrix_error(delta@m,visual[name]);max_translation_error=max(max_translation_error,err)
            need(err<=2e-6,"actual source visual root not a whole-model offset")
        # Existing actual source receipt independently logged joint heads
        # including root. Reproduce those exact Blender samples, not merely
        # a matrix computation consistent with itself.
        recorded=contacts["results"]["fullrun"][sample]
        for side in ("L","R"):
            for role,bone in (("arm_hand_head","Hand"),("elbow_head","ForeArm"),
                              ("knee_head","Shin"),("hip_head","Thigh"),("ankle_head","Foot")):
                p=rig.pose.bones["Fate_"+bone+"."+side].head
                need((p-Vector(recorded["feet"][side][role])).length<=3e-6,
                     "actual source receipt joint head differs")
        mats.append({"sample":sample,"phase":sample/32,"time_seconds":time,
                     "root_model_offset_m":list(root_pos),
                     "base_model_matrices":{n:column_major(v) for n,v in base.items()},
                     "visual_model_matrices":{n:column_major(v) for n,v in visual.items()}})
    need(all(matrix_error(Matrix([mats[0]["visual_model_matrices"][name][j*4:j*4+4] for j in range(4)]),
                          Matrix([mats[-1]["visual_model_matrices"][name][j*4:j*4+4] for j in range(4)]))<=2e-6
             for name in rests),"original source loop endpoints differ")
    result={"schema":"fate.original-full-run-blender-pose-reference.v1","scope":"private actual evaluated Blender original 33 poses, no native acceptance",
            "source_sha256":source_sha,"review_sha256":review_sha,"offline_contact_sha256":contact_sha,
            "old_project_sha256":project_sha,"old_move_sha256":old_sha,"runtime_sha256":sha(model),
            "rotation_draft_canonical_sha256":review["rotation_draft_canonical_sha256"],"rig":proof,
            "actual_source_head_receipt_pairs_verified":33*10,"whole_pose_visual_root_max_error":max_translation_error,
            "samples":mats}
    need(not a.output.exists() and not a.output.resolve().is_relative_to(root),"new external private reference only")
    a.output.write_bytes(canonical(result)+b"\n")
    print("Actual private source reference",sha(a.output.read_bytes()),"38 named joints ×33; 330 source head pairs; whole-model root max error",max_translation_error)

if __name__=="__main__":
    main()
