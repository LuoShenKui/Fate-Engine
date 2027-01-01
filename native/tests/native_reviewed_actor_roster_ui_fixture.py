"""Actual ordinary clone + external reviewed roster GUI fixture (no OS window)."""
from pathlib import Path
import hashlib,json,shutil,subprocess,sys,tempfile
FILES=('native/fixtures/navigation.project.json','native/fixtures/navigation.recipe.json',
       'native/fixtures/navigation.brick.lock.json','native/fixtures/navigation.asset.json',
       'native/fixtures/navigation_ring.glb','systems/brick/packages/door/manifest.json',
       'style/profiles/anime/programmable-cel-v1.json')
def inventory(root):
    return {p.relative_to(root).as_posix():(hashlib.sha256(p.read_bytes()).hexdigest(),p.stat().st_mtime_ns)
            for p in root.rglob('*') if p.is_file()}
PIN_GLB="b7dadcf02a7a91860bc2f12f80352b33201560869dbb77fa572037c4cc40b4a4"
PIN_MATERIAL="6b393dac930d3b86cbc80b54ac0e4a3c2286cdc0ecea2f3c0425751ad30f760f"
def expected_rows(project,digest):
    raw=project.read_bytes();assert hashlib.sha256(raw).hexdigest()==digest
    doc=json.loads(raw);assert doc["profile"]=="humanoid-routed-physical-cpu-bounded"
    vector=lambda v:", ".join(f"{float(n):.3f}" for n in v)
    rows=[]
    actors=[("primary",doc["character"])]+[(p["id"],p["character"]) for p in sorted(doc["additional_actors"],key=lambda p:p["id"])]
    for name,actor in actors:
        manifest=project.parent/actor["asset_manifest"]
        assert hashlib.sha256(manifest.read_bytes()).hexdigest()==actor["asset_manifest_sha256"]
        assert json.loads(manifest.read_bytes())["runtime"]["sha256"]==PIN_GLB
        assert actor["material_profile"]["sha256"]==PIN_MATERIAL
        primary=name=="primary";placement=actor["placement"]
        lines=[f"{name} ({'player' if primary else 'routed peer'})",
               "World start: "+vector(placement["world_spawn_meters" if primary else "start_meters"]),
               ("Model offset: "+vector(placement["model_offset_meters"])) if primary else ("Route goal: "+vector(placement["goal_meters"])),
               "GLB SHA256: "+PIN_GLB,"Material SHA256: "+PIN_MATERIAL]
        rows.append(chr(10).join(lines))
    return chr(31).join(rows)
def run_ui(repo,exe,candidates=(),dependency=None,fidelity=None):
    with tempfile.TemporaryDirectory(prefix='fate-roster-ordinary-') as d:
        root=Path(d)
        for name in FILES:
            dst=root/name;dst.parent.mkdir(parents=True,exist_ok=True);shutil.copyfile(repo/name,dst)
        before=inventory(root)
        args=[str(exe),str(root/FILES[0]),str(root/FILES[1]),'--review' if candidates else '--absent']
        if candidates:
            assert len(candidates)==4 and dependency and fidelity
            args.extend([str(dependency),fidelity])
            for project,digest in candidates:args.extend([str(project),digest,expected_rows(project,digest)])
        result=subprocess.run(args,capture_output=True,text=True,timeout=420)
        print(result.stdout+result.stderr,end='')
        assert inventory(root)==before,'Actual roster UI mutated ordinary clone'
        assert result.returncode==0,result.returncode
if __name__=='__main__':
    assert len(sys.argv)==3
    run_ui(Path(sys.argv[1]).resolve(strict=True),Path(sys.argv[2]).resolve(strict=True))
