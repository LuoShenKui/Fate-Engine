#!/usr/bin/env python3
"""Exact actual three reviewed DCC clips; independent mixed-time CPU oracles."""
import copy,json,math,os,shutil,stat,subprocess,sys,tempfile
from pathlib import Path
from native_project_v2_control_bake_fixture import verify_source,world_rows,CLIPS,NEUTRAL_PLAN,GLB_SHA
from native_project_v2_precision_fixture import sha,dump,inventory
from native_project_v2_dcc_precision_fixture import EPS,TIMES,flat,diff

GROUPS=tuple(sorted(CLIPS))
def project(repo,root,asset,source,variant=None):
    root.mkdir();(root/"semantics").mkdir()
    shutil.copyfile(asset,root/"character.glb");shutil.copyfile(source,root/"motion.json")
    for name in ("navigation.asset.json","navigation_ring.glb"):shutil.copyfile(repo/"native/fixtures"/name,root/name)
    plan_path=asset.with_name("plan.json");assert sha(plan_path)==NEUTRAL_PLAN
    p=root/"semantics/rig-plan.json"
    if variant:
        plan=json.loads(plan_path.read_bytes())
        row=next(g for g in plan["semantic_groups"] if g["id"]=="wing-a")
        if variant=="foreign":row["kind"]="alternate-technical-wing"
        elif variant=="overlap":plan["semantic_groups"].append(dict(row,id="duplicate-wing-subtree"))
        else:raise AssertionError("unexpected fixture variant")
        dump(p,plan)
    else:shutil.copyfile(plan_path,p)
    dump(root/"recipe.json",{"version":1,"id":"generic-feature-technical-room","steps":[]})
    dump(root/"lock.json",{"version":1,"packages":[]})
    dump(root/"material.json",{"version":1,"materials":{"GenericTechnical":{"semantic":"Generic"}}})
    dump(root/"actor.asset.json",{"asset":{"id":"fate.technical.generic-feature-composition","type":"CharacterAsset","version":"0.1.0"},
        "runtime":{"format":"glb","entry":"character.glb","sha256":GLB_SHA},"compatibility":{"engine":">=0.1.0","fate_asset_protocol":">=0.1 <0.2"},
        "dependencies":[],"license":{"id":"MIT","redistribution":True},"provenance":{"author":"Fate Engine","source":"actual original Blender technical rig and constrained-to-deform witness"}})
    dump(root/"semantics/rig-semantics.json",{"version":1,"asset_sha256":GLB_SHA,"plan":{"path":"rig-plan.json","sha256":sha(p)}})
    names=["character.glb","navigation.asset.json","navigation_ring.glb","recipe.json","lock.json","actor.asset.json","material.json","motion.json","semantics/rig-semantics.json","semantics/rig-plan.json"]
    deps={n:sha(root/n) for n in names}
    doc={"version":2,"profile":"generic-rig-creator-preview","recipe":"recipe.json","brick_lockfile":"lock.json","asset_manifest":"navigation.asset.json",
         "dependency_sha256":deps,"character":{"asset_manifest":"actor.asset.json","asset_manifest_sha256":deps["actor.asset.json"],"position_meters":[2,0,0],"binding":"scene",
         "material_profile":{"path":"material.json","sha256":deps["material.json"]},"motion":{"path":"motion.json","sha256":deps["motion.json"]},
         "presentation_pose_hz":12,"rig_semantics":{"path":"semantics/rig-semantics.json","sha256":deps["semantics/rig-semantics.json"]}}}
    f=root/"project.json";dump(f,doc);return f,sha(f)

def rotation(keys,t):
    # Independently evaluate original shortest-path normalized linear
    # quaternion sampling, exactly the bounded existing precision policy.
    if t<=keys[0][0]:a=b=keys[0]
    elif t>=keys[-1][0]:a=b=keys[-1]
    else:
        i=next(i for i,k in enumerate(keys) if k[0]>=t);a,b=keys[i-1],keys[i]
    u=0. if a is b else (t-a[0])/(b[0]-a[0])
    sign=-1. if sum(x*y for x,y in zip(a[1:],b[1:]))<0 else 1.
    q=[(1-u)*x+u*sign*y for x,y in zip(a[1:],b[1:])]
    n=math.sqrt(sum(x*x for x in q));return [x/n for x in q]

def verify_frames(doc,rig,mapping,sources):
    assert len(doc["frames"])==7 and len(doc["counts"])==3
    neutral=doc["frames"][0];base=rig.world(sources[GROUPS[0]][1],0)
    nodes={g:rig.related(sources[g][4])[0] for g in GROUPS};vertices={g:rig.related(sources[g][4])[1] for g in GROUPS}
    assert len(set.union(*nodes.values()))==sum(map(len,nodes.values()))
    protected=set(range(20))-set.union(*nodes.values());pverts=set(range(54))-set.union(*vertices.values())
    assert protected and pverts
    peaks={"key_source_matrix":0.,"key_baked_matrix":0.,"key_source_skin":0.,"key_baked_skin":0.,"independent_fk":0.,"independent_lbs":0.}
    matrix_checks=skin_checks=actual_key_checks=0
    def check(k,a,b):
        v=diff(a,b);peaks[k]=max(peaks[k],v);assert v<=EPS,(k,v,EPS)
    def row(frame,expected_times,selected,own_zero):
        nonlocal matrix_checks,skin_checks,actual_key_checks
        assert frame["clocks"]==dict(zip(selected,expected_times,strict=True))
        assert own_zero["clocks"]=={g:0. for g in selected}
        assert len(frame["pose"])==20 and len(frame["skin"])==1
        skin=frame["skin"][0];assert skin["stream"]==skin["skin"]==0 and len(skin["positions"])==54
        merged={"tracks":[]};actual_source=copy.deepcopy(base);actual_baked=copy.deepcopy(base)
        key=True
        for g,t in zip(selected,expected_times,strict=True):
            _,clip,bake,_,tracks,_=sources[g];q=t%clip["duration_seconds"]
            for track in clip["tracks"]:
                merged["tracks"].append({"node":track["node"],"rotation_xyzw":[[0.,*rotation(track["rotation_xyzw"],q)]]})
            if q not in TIMES:key=False;continue
            s=next(s for s in bake["samples"] if s["seconds"]==q)
            for i in nodes[g]:
                actual_source[i]=world_rows(rig,clip,s,"source_world_rows")[i]
                actual_baked[i]=world_rows(rig,clip,s,"baked_world_rows")[i]
        fk=rig.world(merged,0.)
        for i,p in enumerate(frame["pose"]):
            check("independent_fk",p,flat(fk[i]));matrix_checks+=1
            if key:
                check("key_source_matrix",p,flat(actual_source[i]));check("key_baked_matrix",p,flat(actual_baked[i]));actual_key_checks+=1
        lbs=rig.skin(fk);ls=rig.skin(actual_source) if key else None;lb=rig.skin(actual_baked) if key else None
        for i,p in enumerate(skin["positions"]):
            check("independent_lbs",p,lbs[i]);skin_checks+=1
            if key:
                check("key_source_skin",p,ls[i]);check("key_baked_skin",p,lb[i])
                # Actual DCC skin positions independently recorded for any
                # vertex belonging exclusively to one selected group.
                gs=[g for g in selected if i in vertices[g]]
                if len(gs)==1:
                    g=gs[0];s=next(s for s in sources[g][2]["samples"] if s["seconds"]==frame["clocks"][g]%1.)
                    check("key_source_skin",p,s["source_skin_rows"][mapping[i]])
                    check("key_baked_skin",p,s["baked_skin_rows"][mapping[i]])
        # Exact unloaded/protected complement and unaffected weighted points.
        selected_nodes=set().union(*(nodes[g] for g in selected))
        selected_vertices=set().union(*(vertices[g] for g in selected))
        for i in set(range(20))-selected_nodes:assert frame["pose"][i]==own_zero["pose"][i]
        for i in set(range(54))-selected_vertices:assert skin["positions"][i]==own_zero["skin"][0]["positions"][i]
    for n,pair in enumerate(doc["counts"],1):
        assert set(pair)=={"zero","sample"}
        zero=pair["zero"]
        # Check actual per-configuration zero itself against all unchanged
        # independent DCC key/FK/LBS oracles before using it as exact witness.
        row(zero,(0.,)*n,GROUPS[:n],zero)
        row(pair["sample"],(.25,.5,.75)[:n],GROUPS[:n],zero)
    assert doc["counts"][-1]["zero"]==neutral
    times=((0.,0.,0.),(.25,.5,.75),(.25,1.5,.75),(.25,1.,.75),(.125,.375,.875),(.0625,.3125,.8125),(1.,2.,3.))
    for frame,t in zip(doc["frames"],times,strict=True):row(frame,t,GROUPS,neutral)
    first,wrap,reset=doc["frames"][1:4]
    assert first["pose"]==wrap["pose"] and first["skin"]==wrap["skin"]
    assert doc["frames"][-1]["pose"]==neutral["pose"] and doc["frames"][-1]["skin"]==neutral["skin"]
    for g in GROUPS:
        assert any(diff(first["pose"][i],neutral["pose"][i])>1e-5 for i in nodes[g])
        assert any(diff(first["skin"][0]["positions"][i],neutral["skin"][0]["positions"][i])>1e-5 for i in vertices[g])
    for i in set(range(20))-nodes["tail"]:assert first["pose"][i]==reset["pose"][i]
    for i in set(range(54))-vertices["tail"]:assert first["skin"][0]["positions"][i]==reset["skin"][0]["positions"][i]
    mixed=[i for i,w in enumerate(rig.weights) if sum(v>0 for v in w)>1]
    positive_mixed=sum(diff(first["skin"][0]["positions"][i],neutral["skin"][0]["positions"][i])>1e-5 for i in mixed)
    assert positive_mixed>0
    assert any(first["pose"][i]!=reset["pose"][i] for i in nodes["tail"])
    assert all(reset["pose"][i]==neutral["pose"][i] for i in nodes["tail"])
    return dict(peaks=peaks,matrix_checks=matrix_checks,skin_checks=skin_checks,actual_key_matrix_checks=actual_key_checks,
                protected_nodes=len(protected),protected_vertices=len(pverts),mixed_vertices=len(mixed),positive_mixed_vertices=positive_mixed,three_simultaneous_positive=True)

def main(repo,exe):
    asset,rig,mapping,sources=verify_source(repo)
    # Retain generated inputs and raw actual evidence, even if subprocess or
    # independent oracle fails. No deletion and evidence outside closure.
    root=Path(tempfile.mkdtemp(prefix="fate-feature-composition-")).resolve()
    assert root.stat().st_uid==os.geteuid() and stat.S_IMODE(root.stat().st_mode)==0o700
    print("Retained private feature composition fixture:",root,flush=True)
    inputs=root/"inputs";inputs.mkdir(mode=0o700)
    evidence=root/"evidence";evidence.mkdir(mode=0o700)
    def write(name,data):
        with os.fdopen(os.open(evidence/name,os.O_WRONLY|os.O_CREAT|os.O_EXCL|os.O_NOFOLLOW,0o600),"wb") as f:f.write(data)
    def record(name,value):write(name,(json.dumps(value,sort_keys=True,allow_nan=False)+"\n").encode())
    rows=[project(repo,inputs/g,asset,sources[g][0]) for g in GROUPS]
    foreign=project(repo,inputs/"foreign",asset,sources["wing-a"][0],"foreign")
    overlap=project(repo,inputs/"overlap",asset,sources["wing-a"][0],"overlap")
    before=inventory(inputs);record("input-before.json",before)
    args=[str(exe),*[str(a) for row in [*rows,foreign,overlap] for a in row]]
    stdout=stderr=b"";status={}
    try:
        x=subprocess.run(args,capture_output=True,timeout=120)
        stdout,stderr=x.stdout,x.stderr
        status={"kind":"exit","returncode":x.returncode}
    except subprocess.TimeoutExpired as e:
        stdout=e.stdout or b"";stderr=e.stderr or b""
        status={"kind":"timeout","timeout_seconds":120}
    except OSError as e:
        status={"kind":"launch_error","errno":e.errno,"diagnostic":str(e)}
    finally:
        write("native.stdout",stdout);write("native.stderr",stderr)
        record("native-result.json",status)
        after=inventory(inputs);record("input-after.json",after)
        assert after==before,"reviewed actual source closure mutated"
        # Reverify independently pinned original DCC source inputs too.
        verify_source(repo)
    assert status=={"kind":"exit","returncode":0},(status,stdout,stderr)
    d=json.loads(stdout);assert d["exact_reorder_and_retained_front"] is True and d["exact_active_inspection_source_matching"] is True and d["production_admitted"] is False
    assert d["sources"]==[{"group":g,"project_sha256":pin,"motion_sha256":CLIPS[g][0],"duration_seconds":1.} for g,(_,pin) in zip(GROUPS,rows,strict=True)]
    assert len(d["refusals"])==15 and len(set(d["refusals"]))==15
    result=verify_frames(d,rig,mapping,sources)
    record("oracle-result.json",result)
    print(json.dumps(result,sort_keys=True))
if __name__=="__main__":main(Path(sys.argv[1]).resolve(),Path(sys.argv[2]).resolve())
