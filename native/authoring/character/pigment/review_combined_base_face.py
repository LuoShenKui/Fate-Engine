#!/usr/bin/env python3
"""Compose reviewed original base-color and signed Face candidate privately.

Review regenerates the unsigned GLB from the original clean pigment manifest
and binder. Apply requires exact combined approval, then the existing native
verified Project descriptor transaction publishes a new private asset revision.
No source writes, automatic signing, or visual/art approval.
"""
import argparse
import json
from pathlib import Path
import subprocess
import tempfile

import assemble_pigment_bundle as A
import review_base_color_revision as B
from review_face_field_binding import native

need=A.need


def inspect(args):
    need(args.base_candidate.is_dir() and not args.base_candidate.is_symlink() and
         args.face_project.is_file() and not args.face_project.is_symlink(),
         "Choose ordinary private base candidate directory and saved Face Project")
    base_review,expected_glb=B.inspect(args)
    old_review=B.document(B.exact(args.base_review_file,args.base_review_sha256,4*1024*1024))
    need(old_review==base_review,"Previously approved base-color review differs from replayed original inputs")
    base=B.document(B.exact(args.base_candidate/"base-color-revision-receipt.json",args.base_receipt_sha256,4*1024*1024))
    want={**base_review,"kind":"unsigned_artist_base_color_geometry_candidate",
          "approved_review_sha256":base_review["approval_sha256"]}
    need(base==want and base["signed_runtime_materials"] is False and base["requires_new_project_signing"] is True,
         "Base-color candidate receipt differs from original explicit review")
    glb=args.base_candidate/"character.glb"
    need(B.exact(glb,base["candidate_glb_sha256"],64*1024*1024)==expected_glb,
         "Actual approved base-color candidate differs from independent replay")
    face_root=args.face_project.parent
    face=B.document(B.exact(face_root/"artist-face-field-binding-receipt.json",args.face_receipt_sha256,4*1024*1024))
    n=face["native_candidate"]
    need(face["kind"]=="signed_artist_face_field_candidate" and face["signed_runtime_materials"] is True and
         face["native_loader_verified"] is True and face["uv0_verified"] is True and face["visual_accepted"] is False and
         n["signed_profile_revision_verified"] is True and n["asset_sha256"]==base["parent_bound_glb_sha256"] and
         face["binder_receipt_sha256"]==args.binder_sha256 and n["slot"]=="Fate_Head_Skin" and
         n["project_filename"]==args.face_project.name,
         "Previously signed Face candidate does not bind the same verified original source and UV0")
    need(B.document(A.read_regular(face_root/"native-face-field-receipt.json",4*1024*1024))==n,
         "Signed Face candidate/native receipt mismatch")
    need(A.sha(A.read_regular(args.face_project,4*1024*1024))==n["candidate_project_sha256"],
         "Signed Face candidate Project changed")
    native_args=(args.face_project,glb,base["parent_bound_glb_sha256"],base["candidate_glb_sha256"],
                 base["mutation"]["image_sha256"],n["resource_sha256"],n["candidate_closure_sha256"])
    proof=native(args.native_cli,"review",*native_args)
    need(proof["project_sha256"]==n["candidate_project_sha256"] and proof["material_profile_sha256"]==n["candidate_profile_sha256"] and
         proof["face_closure_sha256"]==n["candidate_closure_sha256"] and proof["new_asset_sha256"]==base["candidate_glb_sha256"] and
         proof["base_png_sha256"]==base["mutation"]["image_sha256"] and proof["face_field_sha256"]==n["resource_sha256"] and
         proof["native_loader_verified"] is True and proof["automatic_signing"] is False,
         "Native review did not identify exactly reviewed combined assets")
    result={"version":1,"kind":"combined_original_base_face_review","base_review_file_sha256":args.base_review_sha256,
            "base_receipt_sha256":args.base_receipt_sha256,"face_receipt_sha256":args.face_receipt_sha256,
            "base_approval_sha256":base_review["approval_sha256"],"face_approval_sha256":face["approved_review_sha256"],
            "binder_receipt_sha256":args.binder_sha256,"native_review":proof,"explicit_approval_required":True,
            "private_only":True,"automatic_signing":False,"visual_accepted":False}
    result["approval_sha256"]=A.sha(A.json_bytes(result))
    return result,native_args


def run(args):
    # This is an additional approval; prior base and Face receipts alone do
    # not permit a new signed asset manifest or Project revision.
    review,native_args=inspect(args)
    roots=(args.bound,args.draft,args.base_candidate,args.face_project.parent)
    B.outside(args.review_file,roots)
    if args.command=="review":
        with args.review_file.open("xb") as f:f.write(A.json_bytes(review))
        return review
    need(A.digest(args.approve_review_sha256) and
         B.document(A.read_regular(args.review_file,4*1024*1024))==review and
         review["approval_sha256"]==args.approve_review_sha256,
         "Combined approval missing/stale; no signed asset revision authorized")
    out=args.output.absolute();B.outside(out,roots)
    need(out.parent.is_dir() and not out.parent.is_symlink() and not out.exists() and not out.is_symlink(),
         "Choose fresh private output directory")
    with tempfile.TemporaryDirectory(prefix=".fate-combined-review-",dir=out.parent) as stage:
        private=Path(stage)/"candidate"
        done=native(args.native_cli,"apply",*native_args,review["native_review"]["review_sha256"],private)
        need(done["private_signed_asset_revision"] is True and done["automatic_signing"] is False and
             done["native_loader_verified"] is True and done["protected_rig_geometry_expressions_preserved"] is True and
             done["non_target_dependencies_exact"] is True and done["visual_accepted"] is False and
             done["base_png_sha256"]==review["native_review"]["base_png_sha256"] and
             done["face_field_sha256"]==review["native_review"]["face_field_sha256"] and
             done["material_profile_sha256"]==review["native_review"]["material_profile_sha256"] and
             done["new_asset_sha256"]==review["native_review"]["new_asset_sha256"],
             "Native combined candidate receipt mismatch")
        again,_=inspect(args);need(again==review,"Previously reviewed inputs changed during composition")
        result={"version":1,"kind":"explicit_private_combined_base_face_candidate",
                "approved_combined_review_sha256":args.approve_review_sha256,
                "base_receipt_sha256":args.base_receipt_sha256,"face_receipt_sha256":args.face_receipt_sha256,
                "native_candidate":done,"native_loader_verified":True,"automatic_signing":False,
                "private_only":True,"visual_accepted":False,"native_cook_verified":False,"gpu_verified":False}
        with (private/"artist-combined-base-face-receipt.json").open("xb") as f:f.write(A.json_bytes(result))
        out.mkdir();moved=[]
        try:
            for src in sorted(private.iterdir(),key=lambda p:(p.name=="artist-combined-base-face-receipt.json",p.name)):
                dest=out/src.name;need(not dest.exists() and not dest.is_symlink(),"Combined output changed")
                src.rename(dest);moved.append(dest)
        except BaseException:
            for dest in reversed(moved):dest.rename(private/dest.name)
            try:out.rmdir()
            except OSError:pass
            raise
        return result


def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument("command",choices=("review","apply"))
    for name in ("draft","bound","base-review-file","base-candidate","face-project","review-file","native-cli"):
        p.add_argument("--"+name,type=Path,required=True)
    for name in ("draft-sha256","binder-sha256","base-review-sha256","base-receipt-sha256","face-receipt-sha256","node"):
        p.add_argument("--"+name,required=True)
    p.add_argument("--approve-review-sha256");p.add_argument("--output",type=Path)
    a=p.parse_args()
    try:
        need(a.command!="apply" or a.output is not None,"Apply requires fresh output")
        print(json.dumps(run(a),indent=2,ensure_ascii=False));return 0
    except (OSError,ValueError,TypeError,KeyError,IndexError,subprocess.SubprocessError) as e:
        print("Combined revision rejected:",e);return 1

if __name__=="__main__":raise SystemExit(main())
