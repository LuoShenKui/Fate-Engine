"""Private V03 negative proof for changed physical topology and distinct native motion mode."""
import copy,hashlib,json,subprocess,sys,tempfile
from pathlib import Path
from types import SimpleNamespace
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/"authoring/character"))
import review_original_body_v02_composition as R

def digest(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def reject(fn,name):
    try:fn()
    except (ValueError,KeyError,OSError,TypeError):print("Rejected",name);return
    raise RuntimeError("Unexpected acceptance "+name)

def main(bound,stage,template,previous,cli,artist,original):
    receipt=stage/"composed/receipt.json";cook=stage/"cooked-diagnostic/reviewed-cook-receipt.json"
    project=stage/"cooked-diagnostic/cooked.project.json"
    ep=stage/"export/body-export-receipt.json";cp=stage/"body-export-correspondence.json"
    args=SimpleNamespace(bound=bound,bound_receipt_sha256=digest(bound/"receipt.json"),export=ep.parent,
        export_receipt_sha256=digest(ep),correspondence=cp,correspondence_sha256=digest(cp),physical_template=template)
    before={p:digest(p) for p in (receipt,cook,project,ep,cp,stage/"composed/character.glb")}
    _,rec=R.inspect(args,"v03");assert rec==json.loads(receipt.read_text())
    reject(lambda:R.inspect(args),"V02 unchanged-region route rejects V03 source")
    bad=copy.copy(args);bad.correspondence_sha256="0"*64
    reject(lambda:R.inspect(bad,"v03"),"wrong V03 source-export digest")
    with tempfile.TemporaryDirectory(prefix=".v03-negative-",dir=stage.parent) as t:
        tmp=Path(t);bad=copy.copy(args);bad.command="apply";bad.review_file=receipt
        bad.approve_review_sha256="0"*64;bad.output=tmp/"absent"
        reject(lambda:R.run(bad,"v03"),"stale explicit V03 approval");assert not bad.output.exists()
        bad.approve_review_sha256=rec["approval_sha256"];bad.output.mkdir()
        reject(lambda:R.run(bad,"v03"),"occupied V03 candidate destination")
        ar=artist/"motion-authoring-receipt.json";move=artist/"candidate.motion.json"
        common=[str(project),str(move),str(ar),digest(ar),str(original)]
        actual=common+[str(receipt),digest(receipt),str(cook),digest(cook)]
        def proc(mode,a):
            return subprocess.run([str(cli),mode,*a],capture_output=True,text=True)
        ok=proc("review-body-v03",actual);assert ok.returncode==0,ok.stderr
        assert json.loads(ok.stdout)["body_compatibility"]["global_skin_admitted"] is False
        assert proc("review-body",actual).returncode!=0;print("Rejected V03 under V02 motion route")
        old=previous/"composed/receipt.json";oldcook=previous/"cooked-diagnostic/reviewed-cook-receipt.json"
        args2=actual[:];args2[0]=str(previous/"cooked-diagnostic/cooked.project.json")
        args2[5:]=[str(old),digest(old),str(oldcook),digest(oldcook)]
        assert proc("review-body-v03",args2).returncode!=0;print("Rejected V02 under V03 motion route")
        for key,value in (("new_body_collision_triangles",1280),("physical_collision_region_reselected_from_new_body",False),
                          ("exact_composed_source_lineage_verified",False)):
            wrong=tmp/f"{key}.json";doc=dict(rec);doc[key]=value;wrong.write_bytes(R.enc(doc))
            a=common+[str(wrong),digest(wrong),str(cook),digest(cook)]
            assert proc("review-body-v03",a).returncode!=0;print("Rejected changed V03 claim",key)
    assert before=={p:digest(p) for p in before}
    print("Actual V03 separate source review and native Move negatives passed, original inputs immutable.")

if __name__=="__main__":main(*[Path(x).resolve() for x in sys.argv[1:]])
