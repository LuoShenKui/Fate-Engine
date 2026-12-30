"""Artist Studio -> explicit rigid-head binding -> reviewed original Cook.

No automatic material/signature authoring: review and Cook require an
already prepared owner-original signed editable Project and a physical
template. Technical admission is not visual/physics/product acceptance.
"""
import argparse
import hashlib
import json
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

from preflight_original_dcc_glb import report

BRIDGE=Path(__file__).resolve().with_name("bind_original_dcc_head.py")


def need(ok,why):
    if not ok:raise ValueError(why)


def sha(path):
    with path.open("rb") as f:return hashlib.file_digest(f,"sha256").hexdigest()


def canonical_sha(doc):
    return hashlib.sha256(json.dumps(doc,sort_keys=True,separators=(",",":"),ensure_ascii=False,allow_nan=False).encode()).hexdigest()


def read_json(path):
    return json.loads(path.read_text(encoding="utf-8"))


def write_new(path,doc):
    # Exclusive open; never delete another file if opening failed.
    created=False
    try:
        with path.open("x",encoding="utf-8") as f:
            created=True
            json.dump(doc,f,indent=2,ensure_ascii=False,allow_nan=False);f.write("\n")
    except BaseException:
        if created:path.unlink(missing_ok=True)
        raise


def new_path(path):
    path=path.absolute()
    need(path.parent.is_dir() and not path.exists() and not path.is_symlink(),"Choose new destination with existing parent")
    return path


def invoke(*args):
    result=subprocess.run([str(x) for x in args],capture_output=True,text=True,encoding="utf-8",errors="replace")
    if result.returncode:
        raise ValueError(f"Stage failed (exit {result.returncode}):\n"+(result.stderr+result.stdout)[-5000:])
    return result.stdout


def bind_geometry(args):
    template=args.template_blend.resolve()
    studio=None
    if args.studio_export:
        need(not args.source and not args.mapping,"Choose Studio export or explicit source/mapping, not both")
        studio=args.studio_export.resolve()
        source=studio/"source.blend";mapping=studio/"mapping.json"
        sidecar=studio/"studio-receipt.json";metadata=read_json(sidecar)
        need(metadata.get("geometry_only") is True and metadata.get("private_reference_in_export") is False
             and metadata.get("target_template_sha256")==sha(template),"Studio geometry-only receipt or chosen original template digest mismatched")
        studio_digest=sha(sidecar)
    else:
        need(args.source and args.mapping,"Explicit source .blend and mapping JSON required")
        source=args.source.resolve();mapping=args.mapping.resolve()
        studio_digest=None
    need(source.is_file() and mapping.is_file() and template.is_file() and source!=template,
         "Choose existing separate original rig template, source and mapping")
    output=new_path(args.output)
    hashes={name:sha(path) for name,path in (("source_sha256",source),("mapping_sha256",mapping),("template_sha256",template))}
    tmp=Path(tempfile.mkdtemp(prefix=".fate-artist-workflow-",dir=output.parent))
    try:
        bound=tmp/"bound"
        # No source .blend auto-execution; only the repository's explicit
        # binder is run on the selected original template/art source.
        invoke(args.blender,"-b","--disable-autoexec","-t",str(args.threads),
               "--python-exit-code","2","--python",BRIDGE,"--",template,source,mapping,bound)
        receipt=read_json(bound/"receipt.json")
        need(all(receipt[k]==v for k,v in hashes.items()) and
             receipt["rig_rest_preserved"] and receipt["preflight"]["checks_pass"],
             "Binder receipt does not match selected input revision")
        glb_sha=sha(bound/"character.glb");blend_sha=sha(bound/"character.blend")
        need(glb_sha==receipt["glb_sha256"] and blend_sha==receipt["blend_sha256"] and
             report((bound/"character.glb").read_bytes())["checks_pass"],"Bound artifact digest/preflight mismatch")
        need(all(sha(path)==hashes[name] for name,path in
                 (("source_sha256",source),("mapping_sha256",mapping),("template_sha256",template))),
             "Source/template/mapping changed while binding")
        if studio:need(sha(studio/"studio-receipt.json")==studio_digest,"Studio receipt changed while binding")
        workflow={"schema":1,"stage":"bound_geometry",**hashes,"studio_receipt_sha256":studio_digest,
          "bound_glb_sha256":glb_sha,"bound_blend_sha256":blend_sha,"bridge_receipt_sha256":sha(bound/"receipt.json"),
          "native_loader_verified":False,"native_cook_verified":False,"visual_accepted":False,
          "signed_project_created":False,"redistribution":False}
        write_new(bound/"workflow.json",workflow)
        need(not output.exists() and not output.is_symlink(),"Binding destination appeared during staging")
        bound.rename(output)
        return workflow
    finally:shutil.rmtree(tmp)


def verify_bound(bound):
    bound=bound.resolve()
    w=read_json(bound/"workflow.json");r=read_json(bound/"receipt.json")
    need(w.get("schema")==1 and w.get("stage")=="bound_geometry" and w.get("signed_project_created") is False
         and w.get("redistribution") is False and w.get("visual_accepted") is False,
         "Expected owner-private unaccepted geometry workflow")
    need(w["bridge_receipt_sha256"]==sha(bound/"receipt.json") and
         w["bound_glb_sha256"]==r["glb_sha256"]==sha(bound/"character.glb") and
         w["bound_blend_sha256"]==r["blend_sha256"]==sha(bound/"character.blend") and
         all(w[k]==r[k] for k in ("source_sha256","mapping_sha256","template_sha256")),
         "Bound workflow artifact or receipt has changed")
    need(r["rig_rest_preserved"] and report((bound/"character.glb").read_bytes())["checks_pass"],
         "Bound geometry no longer passes structural preflight")
    return w,sha(bound/"workflow.json")


def review(args):
    w,digest=verify_bound(args.bound)
    receipt_path=new_path(args.receipt)
    native=read_native_review(args,w)
    result={"schema":1,"stage":"review","bound_workflow_sha256":digest,"native_review":native,
            "automatic_signing":False,"visual_accepted":False,"redistribution":False}
    result["approval_sha256"]=canonical_sha(result)
    write_new(receipt_path,result)
    return result


def read_native_review(args,w):
    native=json.loads(invoke(args.native_cli,"review",args.source_project.resolve(),args.physical_template.resolve(),
                             w["bound_glb_sha256"]))
    need(native["stage"]=="review" and native["bound_glb_sha256"]==w["bound_glb_sha256"] and
         native["native_loader_verified"] and native["physical_prerequisites_verified"] and
         native["native_cook_verified"] is False and native["visual_accepted"] is False and native["redistribution"] is False,
         "Unexpected native review result")
    return native


def cook(args):
    w,digest=verify_bound(args.bound)
    receipt=read_json(args.review_receipt.resolve())
    approval=receipt.pop("approval_sha256")
    need(receipt.get("schema")==1 and receipt.get("stage")=="review" and
         receipt["bound_workflow_sha256"]==digest and receipt["automatic_signing"] is False and
         approval==canonical_sha(receipt)==args.approve_review_sha256,
         "Exact explicit approval digest missing or reviewed bound receipt changed")
    output=new_path(args.output)
    # Native CLI reruns closure review immediately before real Cook; the
    # token must still be valid. It owns failure rollback and final publish.
    proof=json.loads(invoke(args.native_cli,"cook",args.source_project.resolve(),args.physical_template.resolve(),
                           w["bound_glb_sha256"],receipt["native_review"]["review_sha256"],output))
    need(proof["stage"]=="cooked" and proof["bound_glb_sha256"]==w["bound_glb_sha256"] and
         proof["approved_review_sha256"]==receipt["native_review"]["review_sha256"] and
         proof["native_loader_verified"] and proof["native_cook_verified"] and
         proof["visual_accepted"] is False and proof["physical_simulation_verified"] is False and
         proof["redistribution"] is False and read_json(output/"reviewed-cook-receipt.json")==proof,
         "Unexpected reviewed Cook result")
    return proof


def main():
    ap=argparse.ArgumentParser(description=__doc__)
    sub=ap.add_subparsers(dest="command",required=True)
    b=sub.add_parser("bind",help="Create bound geometry only, no signed Project")
    b.add_argument("--blender",default="blender");b.add_argument("--threads",type=int,default=2,choices=range(1,9))
    b.add_argument("--template-blend",type=Path,required=True);b.add_argument("--studio-export",type=Path)
    b.add_argument("--source",type=Path);b.add_argument("--mapping",type=Path);b.add_argument("--output",type=Path,required=True)
    r=sub.add_parser("review",help="Review an existing signed editable Project against exact bound geometry and physical template")
    c=sub.add_parser("cook",help="Explicitly approve a reviewed digest and invoke the existing native Cook transaction")
    for p in (r,c):
        p.add_argument("--native-cli",required=True);p.add_argument("--bound",type=Path,required=True)
        p.add_argument("--source-project",type=Path,required=True);p.add_argument("--physical-template",type=Path,required=True)
    r.add_argument("--receipt",type=Path,required=True)
    c.add_argument("--review-receipt",type=Path,required=True)
    c.add_argument("--approve-review-sha256",required=True);c.add_argument("--output",type=Path,required=True)
    args=ap.parse_args()
    try:
        value={"bind":bind_geometry,"review":review,"cook":cook}[args.command](args)
    except (OSError,ValueError,TypeError,IndexError,KeyError) as e:
        ap.exit(1,"Artist workflow rejected: "+str(e)+"\n")
    print(json.dumps(value,indent=2,ensure_ascii=False))


if __name__=="__main__":main()
