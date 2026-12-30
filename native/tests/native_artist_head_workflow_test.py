"""Real Blender/Project/Cook workflow using already staged original mock."""
import hashlib
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

ROOT=Path(__file__).resolve().parents[1]
WORKFLOW=ROOT/"authoring/character/fate_artist_head_workflow.py"


def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()


def command(*args,negative=False):
    r=subprocess.run([sys.executable,"-B",str(WORKFLOW),*map(str,args)],capture_output=True,text=True)
    if (r.returncode!=0)!=negative:
        raise RuntimeError(f"Unexpected workflow exit {r.returncode}\n{r.stdout}\n{r.stderr}")
    return r.stderr if negative else json.loads(r.stdout)


def main(blender,template_blend,art_source,mapping,source_project,physical_template,native_cli):
    template_blend,art_source,mapping,source_project,physical_template=map(lambda v:Path(v).resolve(),
          (template_blend,art_source,mapping,source_project,physical_template))
    inputs={p:sha(p) for p in (template_blend,art_source,mapping,source_project,physical_template)}
    with tempfile.TemporaryDirectory() as tmp:
        d=Path(tmp);bound=d/"bound"
        bind_args=("bind","--blender",blender,"--template-blend",template_blend,"--source",art_source,
                   "--mapping",mapping,"--output",bound)
        info=command(*bind_args)
        assert info["native_loader_verified"] is False and info["signed_project_created"] is False
        assert {p.name for p in bound.iterdir()}=={"character.blend","character.glb","receipt.json","workflow.json"}
        before=sha(bound/"character.glb")
        command(*bind_args,negative=True)
        assert sha(bound/"character.glb")==before

        # Studio option exercises explicit geometry-only receipt matching.
        studio=d/"studio";studio.mkdir()
        shutil.copyfile(art_source,studio/"source.blend");shutil.copyfile(mapping,studio/"mapping.json")
        studio_receipt={"geometry_only":True,"private_reference_in_export":False,
                        "target_template_sha256":"0"*64}
        (studio/"studio-receipt.json").write_text(json.dumps(studio_receipt))
        studio_bound=d/"studio-bound"
        studio_args=("bind","--blender",blender,"--template-blend",template_blend,
                     "--studio-export",studio,"--output",studio_bound)
        command(*studio_args,negative=True);assert not studio_bound.exists()
        studio_receipt["target_template_sha256"]=sha(template_blend)
        (studio/"studio-receipt.json").write_text(json.dumps(studio_receipt))
        assert command(*studio_args)["bound_glb_sha256"]==before

        def review_args(artifact,src,tpl,receipt):
            return ("review","--native-cli",native_cli,"--bound",artifact,"--source-project",src,
                    "--physical-template",tpl,"--receipt",receipt)
        def cook_args(artifact,src,tpl,receipt,digest,out):
            return ("cook","--native-cli",native_cli,"--bound",artifact,"--source-project",src,
                    "--physical-template",tpl,"--review-receipt",receipt,
                    "--approve-review-sha256",digest,"--output",out)

        reviewed=d/"review.json"
        r=command(*review_args(bound,source_project,physical_template,reviewed))
        digest=r["approval_sha256"]
        assert r["automatic_signing"] is False and r["native_review"]["native_cook_verified"] is False
        review_bytes=reviewed.read_bytes()
        command(*review_args(bound,source_project,physical_template,reviewed),negative=True)
        assert reviewed.read_bytes()==review_bytes
        bad=d/"unapproved"
        command(*cook_args(bound,source_project,physical_template,reviewed,"0"*64,bad),negative=True)
        assert not bad.exists()
        bad_review=d/"bad-review.json"
        wrong=json.loads(review_bytes);wrong["native_review"]["source_file_count"]+=1
        bad_review.write_text(json.dumps(wrong))
        command(*cook_args(bound,source_project,physical_template,bad_review,digest,bad),negative=True)
        assert not bad.exists()

        tampered=d/"tampered-bound";shutil.copytree(bound,tampered)
        g=tampered/"character.glb";raw=bytearray(g.read_bytes());raw[-1]^=1;g.write_bytes(raw)
        command(*review_args(tampered,source_project,physical_template,d/"tampered-receipt.json"),negative=True)
        assert not (d/"tampered-receipt.json").exists()

        # Pin the entire closure, not merely the unchanged Project descriptor:
        # a semantically harmless provenance change in a consumed manifest
        # must invalidate a previously approved token.
        src_copy=d/"source-copy";tpl_copy=d/"template-copy"
        shutil.copytree(source_project.parent,src_copy);shutil.copytree(physical_template.parent,tpl_copy)
        src=src_copy/source_project.name;tpl=tpl_copy/physical_template.name
        rcopy=d/"copy-review.json";fresh=command(*review_args(bound,src,tpl,rcopy))
        assert fresh["native_review"]["review_sha256"]==r["native_review"]["review_sha256"]
        for project in (src,tpl):
            p=project.parent/json.loads(project.read_text())["character"]["asset_manifest"]
            original=p.read_bytes();m=json.loads(original)
            m["provenance"]["source"]+=" (changed after review)";p.write_text(json.dumps(m))
            error=command(*cook_args(bound,src,tpl,rcopy,fresh["approval_sha256"],bad),negative=True)
            assert "closure changed" in error and not bad.exists()
            p.write_bytes(original)
        src_manifest=src.parent/json.loads(src.read_text())["character"]["asset_manifest"]
        m=json.loads(src_manifest.read_text());m["license"]["redistribution"]=True
        src_manifest.write_text(json.dumps(m))
        error=command(*review_args(bound,src,tpl,d/"not-private-receipt.json"),negative=True)
        assert "private owner-original" in error and not (d/"not-private-receipt.json").exists()

        cooked=d/"reviewed-cooked"
        result=command(*cook_args(bound,source_project,physical_template,reviewed,digest,cooked))
        assert result["native_cook_verified"] and not result["visual_accepted"] and not result["physical_simulation_verified"]
        assert result["cooked_glb_sha256"]==sha(cooked/"cooked-character/character.glb")
        saved=sha(cooked/"cooked-character/character.glb")
        command(*cook_args(bound,source_project,physical_template,reviewed,digest,cooked),negative=True)
        assert sha(cooked/"cooked-character/character.glb")==saved
        assert all(sha(p)==expected for p,expected in inputs.items())
        print("Real explicit and Studio geometry binds, reviewed source/template closures, approved native Cook:",
              result["cooked_glb_sha256"],"closure files",result["cooked_file_count"])
        print("Ten non-overwrite/review/provenance/tamper negatives rejected, original inputs unchanged.")
        print("No signing or art/physical simulation acceptance implied.")

if __name__=="__main__":main(*sys.argv[1:])
