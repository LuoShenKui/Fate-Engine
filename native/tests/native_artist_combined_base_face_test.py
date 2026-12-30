"""Opt-in actual synthetic original B05 two independent pigment reviews, composition and negatives."""
import copy
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
from types import SimpleNamespace

P=Path(__file__).resolve().parents[1]/"authoring/character/pigment"
sys.path.insert(0,str(P))
import assemble_pigment_bundle as A
import review_base_color_revision as B
import review_face_field_binding as F
import review_combined_base_face as C

def sha(p):return A.sha(p.read_bytes())

def test(d,blender,source,bound,project,face_cli,combined_cli,reviewed_cook_cli=None,physical_template=None):
    def draft(script,out):
        subprocess.run([blender,"-b",str(source),"--disable-autoexec","-t","2","--python-exit-code","2",
                        "--python",str(P/script),"--",str(out)],check=True,capture_output=True,text=True,timeout=90)
    base_draft=d/"base-draft";face_draft=d/"face-draft";draft("test_reviewed_base_blender.py",base_draft);draft("test_reviewed_face_blender.py",face_draft)
    common={"bound":bound,"binder_sha256":sha(bound/"receipt.json")}
    b=SimpleNamespace(command="review",draft=base_draft,draft_sha256=sha(base_draft/"pigment-manifest.json"),
        node="Fate_Head_Base_v01",review_file=d/"base-review.json",output=d/"base-candidate",approve_review_sha256=None,**common)
    review=B.run(b);b.command="apply";b.approve_review_sha256=review["approval_sha256"];B.run(b)
    fd=sha(face_draft/"pigment-manifest.json");resources=d/"face-resources";A.run(face_draft,resources,fd)
    f=SimpleNamespace(command="review",draft=face_draft,draft_sha256=fd,resources=resources,
        resource_sha256=sha(resources/"material-resource-manifest.json"),project=project,native_cli=face_cli,
        review_file=d/"face-review.json",output=d/"face-candidate",approve_review_sha256=None,**common)
    f_review=F.run(f);f.command="apply";f.approve_review_sha256=f_review["approval_sha256"];face=F.run(f)
    a=SimpleNamespace(command="review",draft=base_draft,draft_sha256=b.draft_sha256,node=b.node,
        base_review_file=b.review_file,base_review_sha256=sha(b.review_file),base_candidate=b.output,
        base_receipt_sha256=sha(b.output/"base-color-revision-receipt.json"),face_project=f.output/face["native_candidate"]["project_filename"],
        face_receipt_sha256=sha(f.output/"artist-face-field-binding-receipt.json"),native_cli=combined_cli,
        review_file=d/"combined-review.json",output=d/"combined",approve_review_sha256=None,**common)
    inputs={p:sha(p) for p in (source,project,bound/"character.glb",bound/"receipt.json",b.review_file,
              b.output/"base-color-revision-receipt.json",b.output/"character.glb",a.face_project,
              f.output/"artist-face-field-binding-receipt.json",base_draft/"pigment-manifest.json",face_draft/"pigment-manifest.json")}
    r=C.run(a);a.command="apply";a.approve_review_sha256=r["approval_sha256"]
    result=C.run(a);n=result["native_candidate"]
    assert n["private_signed_asset_revision"] and n["protected_rig_geometry_expressions_preserved"] and n["non_target_dependencies_exact"]
    assert not n["automatic_signing"] and not n["visual_accepted"]
    combined=a.output/n["project_filename"];assert sha(combined)==n["candidate_project_sha256"]
    before=json.loads(a.face_project.read_text());after=json.loads(combined.read_text())
    new_manifest=a.output/after["character"]["asset_manifest"]
    new_asset=new_manifest.parent/json.loads(new_manifest.read_text())["runtime"]["entry"]
    assert sha(new_asset)==n["new_asset_sha256"]==sha(b.output/"character.glb")
    assert sha(a.output/after["character"]["material_profile"]["path"])==sha(a.face_project.parent/before["character"]["material_profile"]["path"])
    after["character"]["asset_manifest"]=before["character"]["asset_manifest"];assert after==before
    def reject(label,mutate,occupied=False):
        x=copy.copy(a);x.output=a.output if occupied else d/label;mutate(x)
        try:C.run(x)
        except (ValueError,OSError,KeyError):pass
        else:raise AssertionError(label+" accepted")
        assert sha(combined)==n["candidate_project_sha256"] and (occupied or not x.output.exists())
        print("Rejected",label)
    reject("wrong-combined-approval",lambda x:setattr(x,"approve_review_sha256","0"*64))
    reject("wrong-base-receipt",lambda x:setattr(x,"base_receipt_sha256","0"*64))
    reject("wrong-face-receipt",lambda x:setattr(x,"face_receipt_sha256","0"*64))
    reject("occupied-output",lambda x:None,True)
    bad_base=d/"bad-base";shutil.copytree(b.output,bad_base)
    raw=bad_base/"character.glb";raw.write_bytes(raw.read_bytes()[:-1]+bytes([raw.read_bytes()[-1]^1]))
    reject("changed-base-glb",lambda x:setattr(x,"base_candidate",bad_base))
    bad_face=d/"bad-face";shutil.copytree(f.output,bad_face)
    # Change consumed original manifest provenance while keeping same runtime,
    # signed profile, Project descriptor and historical Face receipts.
    old_manifest=bad_face/before["character"]["asset_manifest"]
    j=json.loads(old_manifest.read_text());j["provenance"]["author"]="Different synthetic provenance";old_manifest.write_text(json.dumps(j))
    reject("changed-face-consumed-closure",lambda x:setattr(x,"face_project",bad_face/a.face_project.name))
    # Direct native review with altered original GLB binary prefix and a
    # recomputed candidate GLB hash must still fail independently of Python.
    raw=bytearray(new_asset.read_bytes());g=B.GLB(bytes(raw));off=len(raw)-len(g.buf);raw[off]^=1
    tamper=d/"tampered-native.glb";tamper.write_bytes(raw)
    p=subprocess.run([str(combined_cli),"review",str(a.face_project),str(tamper),r["native_review"]["prior_asset_sha256"],
                      sha(tamper),r["native_review"]["base_png_sha256"],r["native_review"]["face_field_sha256"],
                      r["native_review"]["face_closure_sha256"]],capture_output=True,text=True)
    assert p.returncode!=0 and "binary streams" in p.stderr
    print("Rejected native independent binary delta")
    if reviewed_cook_cli and physical_template:
        # Separate explicit existing reviewed physical Cook. No hidden signed
        # asset rewrite: the exact combined source runtime hash is reviewed,
        # then the original physical template is applied in a new folder.
        cook_out=d/"combined-physical"
        args=(str(combined),str(physical_template),n["new_asset_sha256"])
        def cook_cli(*parts):
            q=subprocess.run([str(reviewed_cook_cli),*parts],capture_output=True,text=True,check=True,timeout=180)
            return json.loads(q.stdout)
        cook_review=cook_cli("review",*args)
        cooked=cook_cli("cook",*args,cook_review["review_sha256"],str(cook_out))
        assert cooked["native_cook_verified"] and cooked["native_loader_verified"]
        assert not cooked["physical_simulation_verified"] and not cooked["visual_accepted"]
        physical_doc=json.loads((cook_out/"cooked.project.json").read_text())
        actor=physical_doc["character"]
        manifest=cook_out/actor["asset_manifest"]
        runtime=json.loads(manifest.read_text())["runtime"]
        cooked_glb=manifest.parent/runtime["entry"]
        g=B.GLB(cooked_glb.read_bytes())
        mat=next(i for i in g.doc["materials"] if i.get("name")=="Fate_Head_Skin")
        ti=mat["pbrMetallicRoughness"]["baseColorTexture"]["index"]
        image=g.doc["images"][g.doc["textures"][ti]["source"]]
        _,off,count=g.view(image["bufferView"])
        assert A.sha(g.buf[off:off+count])==n["base_png_sha256"]
        material_profile=cook_out/actor["material_profile"]["path"]
        field=json.loads(material_profile.read_text())["materials"]["Fate_Head_Skin"]["face_field"]
        assert sha(material_profile.parent/field["png"])==field["sha256"]==n["face_field_sha256"]
        ex=g.doc["extensions"]["FATE_npr_expression"]["expressions"]
        assert set(ex)=={"blink","smile"} and all(len(ex[k])==1 and ex[k][0]["node"]=="Fate_Head_Base_v01" for k in ex)
        assert sha(cooked_glb)==cooked["cooked_glb_sha256"]
        print("Combined original physical Cook/cold load exact HeadSkin Base PNG and Face field SHA, v3 blink/smile retained:",
              cooked["cooked_glb_sha256"],cooked["cooked_project_sha256"],cooked["cooked_closure_sha256"])
    assert all(sha(p)==h for p,h in inputs.items())
    print("Combined original synthetic Base + signed Face candidate verified through original native transaction; seven negatives non-destructive.")

if __name__=="__main__":
    with tempfile.TemporaryDirectory(prefix="fate-combined-base-face-") as folder:
        test(Path(folder),sys.argv[1],*map(lambda p:Path(p).resolve(strict=True),sys.argv[2:]))
