"""Optional actual Blender→review→unsigned GLB and native reload/Cook proof."""
import copy
import hashlib
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
from types import SimpleNamespace

ROOT=Path(__file__).resolve().parents[1]
PIGMENT=ROOT/"authoring/character/pigment"
sys.path.insert(0,str(PIGMENT))
import review_base_color_revision as R

def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()


def main(blender,template,native):
    template=Path(template).resolve()
    with tempfile.TemporaryDirectory() as folder:
        d=Path(folder);src=d/"mock";bound=d/"bound";draft=d/"draft";out=d/"candidate"
        def blender_run(script,*args,source=None):
            cmd=[blender,"-b"]+([str(source)] if source else [])+["-t","1","--python-exit-code","2","--python",str(script),"--",*map(str,args)]
            subprocess.run(cmd,check=True,capture_output=True,text=True)
        blender_run(ROOT/"tests/make_original_dcc_head_fixture.py",src,"--uv-seam")
        blender_run(ROOT/"authoring/character/bind_original_dcc_head.py",template,src/"source.blend",src/"mapping.json",bound)
        blender_run(PIGMENT/"test_reviewed_base_blender.py",draft,source=src/"source.blend")
        man=draft/"pigment-manifest.json";rec=bound/"receipt.json";raw=bound/"character.glb"
        args=SimpleNamespace(command="review",draft=draft,bound=bound,node="Fate_Head_Base_v01",
            draft_sha256=sha(man),binder_sha256=sha(rec),review_file=d/"review.json",output=out,approve_review_sha256=None)
        before={p:sha(p) for p in (template,src/"source.blend",src/"mapping.json",man,rec,raw)}
        review=R.run(args);args.command="apply";args.approve_review_sha256=review["approval_sha256"]
        done=R.run(args);candidate=out/"character.glb";png=next((draft/"maps").iterdir())
        before[png]=sha(png)
        assert done["candidate_glb_sha256"]==sha(candidate) and done["candidate_glb_sha256"]!=sha(raw)
        assert done["verified_source_uv0"]["split_source_vertex_count"]==2
        assert done["signed_runtime_materials"] is False and done["requires_new_project_signing"] and not done["visual_accepted"]
        subprocess.run([native,str(raw),str(candidate),str(png)],check=True)
        output_sha=sha(candidate)
        def rejects(label,mutate,occupied=False):
            altered=copy.copy(args);altered.output=out if occupied else d/label
            mutate(altered)
            try:R.run(altered)
            except (ValueError,OSError,KeyError):pass
            else:raise AssertionError(label+" accepted")
            assert sha(candidate)==output_sha and (occupied or not altered.output.exists())
            print("Rejected",label)
        rejects("wrong-draft-sha",lambda a:setattr(a,"draft_sha256","0"*64))
        rejects("wrong-binder-sha",lambda a:setattr(a,"binder_sha256","0"*64))
        rejects("wrong-approval",lambda a:setattr(a,"approve_review_sha256","0"*64))
        rejects("wrong-node",lambda a:setattr(a,"node","Fate_NotSource"))
        rejects("occupied-output",lambda a:None,True)
        # Mutations with correctly recomputed outer manifest digest must still
        # fail against independently authored binder correspondence.
        for name,key,value in (("wrong-uv","uv_topology_sha256","0"*64),
                                ("wrong-role","material_role","HairBase"),
                                ("wrong-neutral","reviewed_neutral_geometry_sha256","0"*64)):
            bad=d/(name+"-draft");shutil.copytree(draft,bad)
            path=bad/"pigment-manifest.json";m=json.loads(path.read_text());m["maps"][0][key]=value
            path.write_text(json.dumps(m))
            def mutate(a):
                a.draft=bad;a.draft_sha256=sha(path)
            rejects(name,mutate)
        # Exact receipt can be rehashed but actual stream bytes remain pinned.
        bad=d/"bad-bound";shutil.copytree(bound,bad)
        path=bad/"receipt.json";r=json.loads(path.read_text())
        r["uv0_correspondence"]["meshes"][0]["export_stream_sha256"]="0"*64;path.write_text(json.dumps(r))
        def mutate(a):a.bound=bad;a.binder_sha256=sha(path)
        rejects("wrong-runtime-stream",mutate)
        # Changed reviewed PNG payload with stale manifest.
        tamper=d/"tampered-draft";shutil.copytree(draft,tamper);f=next((tamper/"maps").iterdir());f.write_bytes(f.read_bytes()+b"x")
        rejects("tampered-pixels",lambda a:setattr(a,"draft",tamper))
        assert all(sha(p)==h for p,h in before.items())
    print("Actual Blender reviewed original base-color candidate, native load/Cook/reload, seam verification, and ten non-destructive negatives passed.")

if __name__=="__main__":main(*sys.argv[1:])
