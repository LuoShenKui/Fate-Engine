"""Explicit approved technical L04 case and independently rejected scope/digest tampering."""
import copy,hashlib,json,sys,tempfile,subprocess
from pathlib import Path
from types import SimpleNamespace
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/"authoring/character"))
import review_original_hair_l04_composition as R
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def reject(fn,label):
    try:fn()
    except (ValueError,KeyError,OSError,TypeError):print("Rejected",label);return
    raise RuntimeError("Unexpected acceptance: "+label)
def main(body,legacy,study,stage,cli,artist,rig):
    bound=body/"composed"
    args=SimpleNamespace(bound=bound,legacy=legacy,study=study,
        bound_receipt_sha256=sha(bound/"receipt.json"),study_sha256=sha(study/"study-receipt.json"),
        contact_sha256=sha(study/"contact-review.json"),uv_sha256=sha(study/"uv0-correspondence.json"))
    receipt=stage/"composed-stage/receipt.json";cook=stage/"cooked-diagnostic/reviewed-cook-receipt.json"
    paths=[receipt,cook,bound/"character.glb",legacy,study/"candidate.glb",study/"uv0-correspondence.json"]
    before={p:sha(p)for p in paths}
    raw,doc=R.inspect(args);assert raw==receipt.with_name("character.glb").read_bytes() and doc==json.loads(receipt.read_text())
    for k in ("bound_receipt_sha256","study_sha256","contact_sha256","uv_sha256"):
        bad=copy.copy(args);setattr(bad,k,"0"*64);reject(lambda:R.inspect(bad),k)
    with tempfile.TemporaryDirectory(prefix=".fate-l04-negative-",dir=stage.parent)as t:
        root=Path(t);bad=copy.copy(args);bad.command="apply";bad.review_file=receipt;bad.approve_review_sha256="0"*64;bad.output=root/"new"
        reject(lambda:R.run(bad),"wrong approval");assert not bad.output.exists()
        bad.approve_review_sha256=doc["approval_sha256"];bad.output.mkdir();reject(lambda:R.run(bad),"occupied output")
        ar=artist/"motion-authoring-receipt.json";m=artist/"candidate.motion.json"
        common=[str(stage/"cooked-diagnostic/cooked.project.json"),str(m),str(ar),sha(ar),str(rig)]
        def run(mode,rec,co):return subprocess.run([str(cli),mode,*common,str(rec),sha(rec),str(co),sha(co)],capture_output=True,text=True)
        assert run("review-hair-l04-v03",receipt,cook).returncode==0
        for mode in ("review-body","review-body-v03"):
            assert run(mode,receipt,cook).returncode!=0;print("Rejected L04 under",mode)
        for k,v in (("V03_physical_body_collision_region_exact",False),("original_v3_expression_semantics_exact",False),
                    ("old_hair_mesh_owners_retired",False),("visual_accepted",True)):
            badfile=root/(k+".json");r=dict(doc);r[k]=v;badfile.write_bytes(R.enc(r))
            assert run("review-hair-l04-v03",badfile,cook).returncode!=0;print("Rejected altered L04 claim",k)
    assert before=={p:sha(p)for p in paths}
    print("Actual exact L04 composition and separate native motion negative checks pass; original inputs unchanged.")
if __name__=="__main__":main(*[Path(x).resolve()for x in sys.argv[1:]])
