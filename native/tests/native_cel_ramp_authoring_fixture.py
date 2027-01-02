"""Private generated real actor material/ordinary v1 Project; no GPU claim."""
import copy,json,os,stat,subprocess,sys,tempfile
from pathlib import Path
from native_environment_revision_test import create_fixture
from native_character_revision_test import glb_variant
from native_saved_project_fork_test import dump,sha
import hashlib

def identity(st):
    return (st.st_dev,st.st_ino,st.st_mode,st.st_uid,st.st_gid,st.st_size,
            st.st_mtime_ns,st.st_ctime_ns,st.st_nlink)

def bounded(path,cap,allow_empty=False):
    before=path.lstat()
    assert path.resolve()==path and stat.S_ISREG(before.st_mode) and before.st_uid==os.getuid()
    assert not before.st_mode&0o022 and before.st_nlink==1 and (0 if allow_empty else 1)<=before.st_size<=cap
    fd=os.open(path,os.O_RDONLY|os.O_NOFOLLOW|os.O_CLOEXEC)
    try:
        current=os.fstat(fd);assert identity(current)==identity(before)
        data=bytearray()
        while len(data)<current.st_size:
            block=os.read(fd,min(65536,current.st_size-len(data)));assert block;data.extend(block)
        assert not os.read(fd,1) and identity(os.fstat(fd))==identity(current)==identity(path.lstat())
    finally:os.close(fd)
    return bytes(data),identity(before)

def snapshot(root):
    rows={};stamps={};total=0
    for path in sorted(root.rglob("*")):
        assert len(rows)<256
        st=path.lstat();key=path.relative_to(root).as_posix()
        assert st.st_uid==os.getuid()
        if stat.S_ISLNK(st.st_mode):
            assert path==root/"candidate-link.asset.json" and path.readlink()==root/"candidate/navigation.asset.json"
            rows[key]=("link",str(path.readlink()));stamps[key]=identity(st)
        elif stat.S_ISDIR(st.st_mode):
            assert path.resolve()==path and not st.st_mode&0o022;rows[key]=("dir",)
        else:
            raw,stamp=bounded(path,8*1024*1024);total+=len(raw);assert total<=32*1024*1024
            rows[key]=("file",hashlib.sha256(raw).hexdigest(),len(raw));stamps[key]=stamp
    return rows,stamps

def main(exe,source,ui=False):
    root,project,original,recipe=create_fixture(source)
    for binding,name,semantic,region in (
        (original["character"],"AuthoredFace","Skin","Face"),
        (original["additional_actors"][0]["character"],"AuthoredHair","Hair","")):
        manifest=root/binding["asset_manifest"]
        data=json.loads(manifest.read_bytes());glb=manifest.parent/data["runtime"]["entry"]
        def assign(j):
            pigment=([.9,0,.8,1] if semantic=="Skin" else [0,.42,.95,1]) if ui else [.8,.4,.2,1]
            j["materials"]=[{"name":name,"pbrMetallicRoughness":{"baseColorFactor":pigment,"metallicFactor":0,"roughnessFactor":1}}]
            for mesh in j["meshes"]:
                for primitive in mesh["primitives"]:primitive["material"]=0
        glb.write_bytes(glb_variant(glb.read_bytes(),assign));data["runtime"]["sha256"]=sha(glb);dump(manifest,data)
        material=manifest.parent/(name+".material.json")
        dump(material,{"version":1,"materials":{name:{"semantic":semantic,"region":region}}})
        binding["material_profile"]={"path":material.relative_to(root).as_posix(),"sha256":sha(material)}
        if ui:binding["position_meters"][1]=.12
    if ui:
        world_manifest=root/original["asset_manifest"];data=json.loads(world_manifest.read_bytes())
        world_glb=world_manifest.parent/data["runtime"]["entry"]
        def world_paint(j):
            j["materials"]=[{"pbrMetallicRoughness":{"baseColorFactor":[.05,.82,.47,1]}}]
            for mesh in j["meshes"]:
                for primitive in mesh["primitives"]:primitive["material"]=0
        world_glb.write_bytes(glb_variant(world_glb.read_bytes(),world_paint));data["runtime"]["sha256"]=sha(world_glb);dump(world_manifest,data)
    # Genuine predeclared exact artist override in this separate disposable
    # fixture. No change to repository stock preset or other existing tests.
    ramp=root/"fidelity/classic-cel.ramp.json";r=json.loads(ramp.read_bytes())
    r["materialOverrides"]=[{"semantic":"Skin","region":"Face","ramp":copy.deepcopy(r["defaultRamp"])},
        {"semantic":"Eye","region":"","ramp":copy.deepcopy(r["defaultRamp"])}]
    dump(ramp,r)
    preset=root/"fidelity/classic-cel.json";p=json.loads(preset.read_bytes());p["ramp_sha256"]=sha(ramp);dump(preset,p)
    original["fidelity"]["presets"][0]["sha256"]=sha(preset);dump(project,original)
    occupied=root/"fidelity/cel-occupied";occupied.mkdir();(occupied/"keep.txt").write_bytes(b"unrelated existing file")
    before,stamps=snapshot(root)
    rows=[];linked=False
    for file in sorted(root.rglob("*")):
        st=file.lstat();assert st.st_uid==os.getuid()
        if stat.S_ISLNK(st.st_mode):
            assert file==root/"candidate-link.asset.json" and file.readlink()==root/"candidate/navigation.asset.json";linked=True;continue
        assert file.resolve()==file
        if stat.S_ISDIR(st.st_mode):continue
        assert stat.S_ISREG(st.st_mode) and st.st_nlink==1 and 0<st.st_size<=8*1024*1024
        key=file.relative_to(root).as_posix();assert before[key][0]=="file"
        rows.append({"path":key,"bytes":before[key][2],"sha256":before[key][1]})
    assert len(rows)<=256 and sum(x["bytes"] for x in rows)<=32*1024*1024
    marker=root/".environment-review-inventory.json"
    with marker.open("x") as f:json.dump({"schema":"fate.environment-review-fixture.v1","files":rows,"candidate_symlink":linked},f,sort_keys=True)
    evidence=Path(tempfile.mkdtemp(prefix="fate-cel-ramp-authoring-evidence-")).resolve()
    print("Retained actual Cel Ramp CPU fixture/evidence",root,evidence,flush=True)
    result={"status":"launch_failed","inventory_sha256":hashlib.sha256(bounded(marker,128*1024)[0]).hexdigest()}
    try:
        with (evidence/"stdout.bin").open("xb") as out,(evidence/"stderr.bin").open("xb") as err:
            q=subprocess.run([str(exe),str(project),result["inventory_sha256"]]+(["--cel-ramp-ui"] if ui else []),stdout=out,stderr=err,timeout=180 if ui else 120)
        result.update(status="exited",exit=q.returncode)
    except subprocess.TimeoutExpired:
        result.update(status="timeout");raise
    finally:
        # Even an abnormal child exit/timeout must retain raw bounded logs
        # and independently check original source bytes and inode stamps.
        log_errors=[]
        for name in ("stdout.bin","stderr.bin"):
            try:
                raw,stamp=bounded(evidence/name,4*1024*1024,allow_empty=True)
                result[name]={"bytes":len(raw),"sha256":hashlib.sha256(raw).hexdigest(),"stamp":stamp}
                print(raw.decode(errors="replace"),end="",flush=True)
            except Exception as e:log_errors.append((name,repr(e)))
        result["log_errors"]=log_errors
        try:
            final,final_stamps=snapshot(root)
            changed_original=[k for k in before if k!=project.name and
                (before[k]!=final.get(k) or (k in stamps and stamps[k]!=final_stamps.get(k)))]
            result["original_unchanged"]=not changed_original
            result["changed_original"]=changed_original
            result["final_inventory"]=final
            result["final_stamps"]=final_stamps
            result["descriptor_changed"]=before[project.name]!=final.get(project.name)
            assert not changed_original and not log_errors
        except Exception as e:
            result["final_verification_error"]=repr(e);raise
        finally:
            with (evidence/"result.json").open("x") as f:json.dump(result,f,sort_keys=True)
    assert q.returncode==0
    stdout,_=bounded(evidence/"stdout.bin",4*1024*1024,allow_empty=True)
    if ui:assert b"Actual Native Cel Ramp authoring SDL/Vulkan" in stdout
    else:assert b"Actual Native Cel Ramp authoring CPU" in stdout and b"Actual late candidate refusal" in stdout
    new_preset=root/"fidelity/cel-local-test/preset.json";new_ramp=new_preset.with_name("ramp.json")
    expected=copy.deepcopy(original);expected["fidelity"]["presets"].append({"path":new_preset.relative_to(root).as_posix(),"sha256":sha(new_preset)})
    expected["fidelity"]["default"]="local-test";assert json.loads(project.read_bytes())==expected
    p.update(id="local-test",label="Local test palette",ramp="ramp.json",ramp_sha256=sha(new_ramp))
    assert json.loads(new_preset.read_bytes())==p
    actual=json.loads(new_ramp.read_bytes());r["id"]="fate.anime.local.local-test"
    changed=actual["materialOverrides"][0]["ramp"]
    def close(a,b):return abs(a-b)<1e-6
    if ui:
        expected_ramp=copy.deepcopy(r["materialOverrides"][0]["ramp"])
        for color in expected_ramp["colors"]:color["r"]=.2
        assert len(changed["colors"])==2 and changed["antialias"] is expected_ramp["antialias"]
        for a,b in zip(changed["colors"],expected_ramp["colors"],strict=True):assert all(close(a[c],b[c]) for c in "rgb")
        for key in ("thresholds","softness"):assert all(close(a,b) for a,b in zip(changed[key],expected_ramp[key],strict=True))
    else:
        assert changed["antialias"] is False and len(changed["colors"])==3
        assert all(close(changed["colors"][i][c],v) for i,col in enumerate(((.12,.22,.31),(.47,.56,.67),(.8,.9,1.1))) for c,v in zip("rgb",col,strict=True))
        assert all(close(a,b) for a,b in zip(changed["thresholds"],(.32,.71),strict=True))
        assert all(close(a,b) for a,b in zip(changed["softness"],(.04,.08),strict=True))
    r["materialOverrides"][0]["ramp"]=changed;assert actual==r
    after,after_stamps=snapshot(root)
    assert set(after)-set(before)=={marker.name,new_preset.parent.relative_to(root).as_posix(),new_preset.relative_to(root).as_posix(),new_ramp.relative_to(root).as_posix()}
    assert set(before)<=set(after) and {k for k in before if before[k]!=after[k]}=={project.name}
    for key,st in stamps.items():
        if key!=project.name:assert after_stamps[key]==st
    assert stat.S_IMODE(new_preset.parent.stat().st_mode)==0o700 and all(stat.S_IMODE(x.stat().st_mode)==0o600 for x in (new_preset,new_ramp))
if __name__=="__main__":
    main(Path(sys.argv[1]),Path(sys.argv[2]),len(sys.argv)==4 and sys.argv[3]=="--ui")
