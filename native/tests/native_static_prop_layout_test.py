"""Real private source A to independent local B static prop layout, no asset import."""
import copy
import json
import os
from pathlib import Path
import shutil
import stat
import subprocess
import sys
from native_static_prop_group_test import prepare
from native_saved_project_fork_test import dump, inventory, sha
from native_environment_revision_test import create_fixture


def pin(root):
    marker=root/".environment-review-inventory.json"
    rows=[]
    linked=False
    for file in sorted(root.rglob("*")):
        st=file.lstat()
        assert st.st_uid==os.getuid()
        if stat.S_ISLNK(st.st_mode):
            assert file==root/"candidate-link.asset.json" and file.readlink()==root/"candidate/navigation.asset.json" and not linked
            linked=True
            continue
        assert file.resolve()==file
        if stat.S_ISDIR(st.st_mode):continue
        assert stat.S_ISREG(st.st_mode) and st.st_nlink==1 and 0<st.st_size<=8*1024*1024
        rows.append({"path":file.relative_to(root).as_posix(),"bytes":st.st_size,"sha256":sha(file)})
    assert 0<len(rows)<=256 and sum(r["bytes"] for r in rows)<=32*1024*1024
    with marker.open("x") as f:
        json.dump({"schema":"fate.environment-review-fixture.v1","files":rows,"candidate_symlink":linked},f,sort_keys=True)
    return marker,sha(marker),marker.lstat()


def identity_fields(st):
    return (st.st_dev,st.st_ino,st.st_mode,st.st_uid,st.st_gid,st.st_nlink,
            st.st_size,st.st_mtime_ns,st.st_ctime_ns)


def capture(prefix,timeout,*args):
    # Generated fixture, exact marker and raw child streams retained on
    # timeout/nonzero/assertion; no recursive cleanup of unknown files.
    def preserve(out,err):
        with Path(str(prefix)+".stdout").open("xb") as f:f.write(out or b"")
        with Path(str(prefix)+".stderr").open("xb") as f:f.write(err or b"")
    try:
        run=subprocess.run(args,capture_output=True,timeout=timeout)
    except subprocess.TimeoutExpired as e:
        preserve(e.stdout,e.stderr)
        raise
    preserve(run.stdout,run.stderr)
    return run


def main(exe,source):
    a,ap,ar,adoc=prepare(source,"")
    b,bp,_,br=create_fixture(source)
    target=json.loads(br.read_bytes())
    target.pop("static_instances")
    dump(br,target)
    # Fixture-installed exact cooked assets at distinct relative paths.
    # The production layout tool itself never copies or imports any bytes.
    shutil.copytree(a/"props",b/"installed/alpha")
    shutil.copytree(a/"candidate",b/"installed/beta")
    print(f"Retained private layout fixtures {a} and {b}",flush=True)
    before_a,before_b=inventory(a),inventory(b)
    am,ah,astat=pin(a);bm,bh,bstat=pin(b)
    r=capture(a.parent/(a.name+"-native"),160,str(exe),str(ap),ah,str(bp),bh)
    print((r.stdout+r.stderr).decode(errors="replace"),end="");assert r.returncode==0,r.returncode
    for marker,digest,identity in ((am,ah,astat),(bm,bh,bstat)):
        now=marker.lstat()
        assert marker.resolve()==marker and stat.S_ISREG(now.st_mode) and now.st_uid==os.getuid() and now.st_nlink==1
        assert identity_fields(now)==identity_fields(identity) and sha(marker)==digest
        assert identity_fields(marker.lstat())==identity_fields(identity)
        marker.unlink()
    assert inventory(a)==before_a
    after_b=inventory(b)
    assert before_b.keys()==after_b.keys() and {k for k in before_b if before_b[k]!=after_b[k]}=={br.name}
    expected=copy.deepcopy(target);rows=[]
    for i,source_row in enumerate(adoc["static_instances"][:2]):
        row=copy.deepcopy(source_row)
        row.update(id=f"static-{i+1}",asset_manifest=f"installed/{('alpha','beta')[i]}/navigation.asset.json",
            position_meters=[v-av+anchor for v,av,anchor in zip(source_row["position_meters"],adoc["static_instances"][0]["position_meters"],(1,2,3))])
        if row.get("collision_mode")=="mesh":row.pop("collision_mode")
        if row.get("casts_scene_shadow") is True:row.pop("casts_scene_shadow")
        rows.append(row)
    expected["static_instances"]=rows
    assert json.loads(br.read_bytes())==expected
    marker=a.parent/(a.name+".fate-prop-layout.json")
    data=json.loads(marker.read_bytes())
    assert data["schema"]=="fate.local.static-prop-layout.v1" and data["unsigned"] and not data["stageable"]
    assert len(data["rows"])==2 and len(data["asset_slots"])==2
    assert data["rows"][0]["offset_meters"]==[0,0,0] and data["rows"][1]["offset_meters"]==[20,1,0]
    assert str(a) not in marker.read_text() and str(b) not in marker.read_text()
    # Actual exact-hash malformed marker refusals: not just stale SHA.
    cases=[]
    for fn in (lambda j:j.update(stageable=True),
               lambda j:j.update(unknown=True),
               lambda j:j["rows"][1].update(slot=8),
               lambda j:j["rows"][0].update(offset_meters=[1,0,0]),
               lambda j:j["asset_slots"].append(copy.deepcopy(j["asset_slots"][0])),
               lambda j:j["rows"][1].update(offset_meters=[1001,0,0]),
               lambda j:j["asset_slots"][0].update(manifest_bytes=-1)):
        bad=copy.deepcopy(data);fn(bad);cases.append(json.dumps(bad,indent=2)+"\n")
    cases.append(marker.read_text().replace('"unsigned": true','"unsigned": true, "unsigned": true',1))
    for i,text in enumerate(cases):
        invalid=a.parent/(a.name+f"-invalid-{i}.fate-prop-layout.json")
        with invalid.open("x") as f:f.write(text)
        run=capture(a.parent/(a.name+f"-invalid-{i}-native"),20,str(exe),"--read-refuse",str(invalid),sha(invalid))
        print((run.stdout+run.stderr).decode(errors="replace"),end="");assert run.returncode==0
    # Exact owner-local marker custody negatives, using independent generated
    # copies/links and never changing the actual accepted marker's identity.
    writable=a.parent/(a.name+"-group-writable.fate-prop-layout.json")
    with writable.open("xb") as f:f.write(marker.read_bytes())
    writable.chmod(0o660)
    linked_source=a.parent/(a.name+"-linked-source.fate-prop-layout.json")
    with linked_source.open("xb") as f:f.write(marker.read_bytes())
    hard=a.parent/(a.name+"-hardlink.fate-prop-layout.json")
    os.link(linked_source,hard)
    sym=a.parent/(a.name+"-symlink.fate-prop-layout.json")
    sym.symlink_to(marker)
    for i,invalid in enumerate((writable,hard,linked_source,sym)):
        run=capture(a.parent/(a.name+f"-custody-{i}-native"),20,str(exe),"--read-refuse",str(invalid),sha(marker))
        print((run.stdout+run.stderr).decode(errors="replace"),end="");assert run.returncode==0
    print("Exact source/target/private unsigned marker inventory and malformed cases verified.")


def main_ui(exe,source):
    a,ap,ar,adoc=prepare(source,"--group-ui")
    b,bp,_,br=create_fixture(source)
    target=json.loads(br.read_bytes())
    # Independent target already has its own unselected, higher ordinary
    # visual prop. Both mapped placements stay within prior native bounds.
    existing=target["static_instances"][0]
    existing.update(position_meters=[8,1.25,0],uniform_scale=.25)
    dump(br,target)
    shutil.copytree(a/"props",b/"installed/alpha")
    shutil.copytree(a/"candidate",b/"installed/beta")
    holder=a.parent/(a.name+".layout-files")
    print(f"Retained private layout UI fixtures {a}, {b}, and {holder}",flush=True)
    before_a,before_b=inventory(a),inventory(b)
    am,ah,astat=pin(a);bm,bh,bstat=pin(b)
    r=capture(a.parent/(a.name+"-layout-ui-native"),180,str(exe),str(ap),ah,str(bp),bh,"--layout-ui")
    print((r.stdout+r.stderr).decode(errors="replace"),end="");assert r.returncode==0,r.returncode
    for marker,digest,identity in ((am,ah,astat),(bm,bh,bstat)):
        now=marker.lstat()
        assert marker.resolve()==marker and stat.S_ISREG(now.st_mode) and now.st_uid==os.getuid() and now.st_nlink==1
        assert identity_fields(now)==identity_fields(identity) and sha(marker)==digest
        assert identity_fields(marker.lstat())==identity_fields(identity)
        marker.unlink()
    assert inventory(a)==before_a
    after_b=inventory(b)
    assert before_b.keys()==after_b.keys() and {k for k in before_b if before_b[k]!=after_b[k]}=={br.name}
    expected=copy.deepcopy(target)
    for i,source_row in enumerate(adoc["static_instances"][:2]):
        row=copy.deepcopy(source_row)
        row.update(id=f"static-{i+1}",asset_manifest=f"installed/{('alpha','beta')[i]}/navigation.asset.json",
            position_meters=[v-av+anchor for v,av,anchor in zip(source_row["position_meters"],adoc["static_instances"][0]["position_meters"],(1,.75,4))])
        if row.get("collision_mode")=="mesh":row.pop("collision_mode")
        if row.get("casts_scene_shadow") is True:row.pop("casts_scene_shadow")
        if row.get("yaw_degrees")==0:row.pop("yaw_degrees")
        expected["static_instances"].append(row)
    assert json.loads(br.read_bytes())==expected
    marker=holder/"arrangement.fate-prop-layout.json"
    assert list(holder.iterdir())==[marker] and marker.stat().st_nlink==1
    data=json.loads(marker.read_bytes())
    assert data["schema"]=="fate.local.static-prop-layout.v1" and data["unsigned"] and not data["stageable"]
    assert len(data["rows"])==2 and len(data["asset_slots"])==2
    assert data["rows"][0]["offset_meters"]==[0,0,0] and data["rows"][1]["offset_meters"]==[4,0,0]
    assert all(data["asset_slots"][i]["runtime_sha256"]==adoc["static_instances"][i]["runtime_sha256"] for i in range(2))
    assert str(a) not in marker.read_text() and str(b) not in marker.read_text()
    print("Actual layout UI source and exact target Recipe inventory verified.")


if __name__=="__main__":
    assert len(sys.argv)==3 or (len(sys.argv)==4 and sys.argv[3]=="--ui")
    (main_ui if len(sys.argv)==4 else main)(*(Path(x).resolve(strict=True) for x in sys.argv[1:3]))
