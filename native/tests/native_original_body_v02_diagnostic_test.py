"""Opt-in exact private Body-v02 diagnostic composition / same-rest negatives."""
import copy
import hashlib
import json
from pathlib import Path
import shutil
import struct
import subprocess
import sys
import tempfile
from types import SimpleNamespace

AUTH=Path(__file__).resolve().parents[1]/"authoring/character"
sys.path.insert(0,str(AUTH))
import review_original_body_v02_composition as R
from preflight_original_dcc_glb import GLB
from migrate_original_full_head_expressions import primitive

def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()

def test(bound,export,correspondence,template,diagnostic,body_receipt,old_rig,artist,cli):
    with tempfile.TemporaryDirectory(prefix="fate-body-v02-diagnostic-test-") as folder:
        d=Path(folder)
        a=SimpleNamespace(command="review",bound=bound,bound_receipt_sha256=sha(bound/"receipt.json"),export=export,
            export_receipt_sha256=sha(export/"body-export-receipt.json"),correspondence=correspondence,
            correspondence_sha256=sha(correspondence),physical_template=template,review_file=d/"review.json",
            output=d/"candidate",approve_review_sha256=None)
        before={p:sha(p) for p in (bound/"character.glb",bound/"receipt.json",export/"body-v02.glb",
                    export/"body-export-receipt.json",correspondence,body_receipt,artist/"candidate.motion.json",
                    artist/"motion-authoring-receipt.json")}
        r=R.run(a);assert r["diagnostic_only"] and not r["artwork_skin_guard_admitted"]
        a.command="apply";a.approve_review_sha256=r["approval_sha256"];R.run(a)
        candidate=a.output/"character.glb";h=sha(candidate)
        def reject(label,mutate,occupied=False):
            x=copy.copy(a);x.output=a.output if occupied else d/label;mutate(x)
            try:R.run(x)
            except (ValueError,OSError,KeyError):pass
            else:raise AssertionError(label+" accepted")
            assert sha(candidate)==h and (occupied or not x.output.exists())
            print("Rejected",label)
        reject("wrong-bound-digest",lambda x:setattr(x,"bound_receipt_sha256","0"*64))
        reject("wrong-export-digest",lambda x:setattr(x,"export_receipt_sha256","0"*64))
        reject("wrong-correspondence-digest",lambda x:setattr(x,"correspondence_sha256","0"*64))
        reject("wrong-body-approval",lambda x:setattr(x,"approve_review_sha256","0"*64))
        reject("occupied-body-output",lambda x:None,True)
        # Change an actual lower-body collision position, then rehash the
        # outer source and correspondence receipts. The independent actual
        # semantic corner proof must still reject changed collision geometry.
        bad=d/"altered-export";bad.mkdir()
        raw=bytearray((export/"body-v02.glb").read_bytes());g=GLB(raw)
        _,_,_,p=primitive(g,R.BODY);acc=g.doc["accessors"][p["attributes"]["POSITION"]]
        n,_,verts=g.accessor(p["attributes"]["POSITION"],"VEC3",[5126]);v=next(i for i,x in enumerate(verts) if .5<x[1]<.9 and abs(x[0])<.1)
        bv,off,_=g.view(acc["bufferView"]);off+=28+struct.unpack_from("<I",raw,12)[0]+acc.get("byteOffset",0)+v*bv.get("byteStride",12)
        struct.pack_into("<f",raw,off,struct.unpack_from("<f",raw,off)[0]+.0002)
        (bad/"body-v02.glb").write_bytes(raw);er=json.loads((export/"body-export-receipt.json").read_text())
        er["body_glb_sha256"]=sha(bad/"body-v02.glb")
        f=bad/"body-export-receipt.json";f.write_text(json.dumps(er))
        cr=json.loads(correspondence.read_text());cr["body_glb_sha256"]=er["body_glb_sha256"];cp=bad/"body-export-correspondence.json";cp.write_text(json.dumps(cr))
        def mutate(x):x.export=bad;x.export_receipt_sha256=sha(f);x.correspondence=cp;x.correspondence_sha256=sha(cp)
        reject("changed-collision-corner",mutate)
        project=diagnostic/"cooked.project.json";cook=diagnostic/"reviewed-cook-receipt.json"
        original=(project,artist/"candidate.motion.json",artist/"motion-authoring-receipt.json",sha(artist/"motion-authoring-receipt.json"))
        route=(*original,old_rig,body_receipt,sha(body_receipt),cook,sha(cook))
        def cli_run(mode,*args):
            p=subprocess.run([str(cli),mode,*map(str,args)],capture_output=True,text=True,timeout=180)
            return p
        assert cli_run("review",*original).returncode!=0,"Exact old-body route must not auto-admit changed body"
        p=cli_run("review-body",*route);assert p.returncode==0,p.stdout+p.stderr
        review=json.loads(p.stdout);assert review["body_compatibility"]["native_named_rest_palette_exact"] and not review["body_compatibility"]["global_skin_admitted"]
        badroute=list(route);badroute[6]="0"*64
        assert cli_run("review-body",*badroute).returncode!=0,"Wrong body receipt"
        badroute=list(route);badroute[8]="0"*64
        assert cli_run("review-body",*badroute).returncode!=0,"Wrong Cook receipt"
        badroute=list(route);badroute[4]=candidate
        assert cli_run("review-body",*badroute).returncode!=0,"Wrong original artist rig"
        assert cli_run("apply-body",*route,"0"*64,d/"bad-motion").returncode!=0 and not (d/"bad-motion").exists()
        assert all(sha(p)==h0 for p,h0 in before.items())
        print("Actual diagnostic same-rest review accepted; exact old route, bad body/Cook/original-rig digests and stale approval rejected. Inputs unchanged.")

if __name__=="__main__":test(*map(lambda p:Path(p).resolve(strict=True),sys.argv[1:]))
