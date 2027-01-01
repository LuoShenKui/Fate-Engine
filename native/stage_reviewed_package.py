#!/usr/bin/env python3
"""Private reviewed B4 CPU evidence package, NOT normal export or redistribution.

Caller supplies independently trusted executable/kernel and exact reviewed pins.
Trusted quiescent owner-local filesystem only: hashes are not publisher signatures,
a sandbox, or protection from hostile concurrent writes. No OS portability claim.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import tempfile

MIB=1024*1024

def need(ok,message):
    if not ok: raise ValueError(message)

def digest_text(x):
    return isinstance(x,str) and len(x)==64 and all(c in "0123456789abcdef" for c in x)

def portable(s):
    return isinstance(s,str) and 0<len(s)<=1024 and all(ord(c)>=32 and ord(c)!=127 and c not in '\\:"<>|?*' for c in s) and all(x not in ("",".","..") for x in s.split("/"))

def regular(path):
    need(path.is_absolute() and path.resolve(strict=True)==path and path.is_file() and not path.is_symlink() and path.stat().st_nlink==1,"ordinary canonical source file required")
    return path

def strict(raw):
    def unique(pairs):
        result=dict(pairs);need(len(result)==len(pairs),"duplicate JSON member")
        return result
    return json.loads(raw,object_pairs_hook=unique)

def observed(path,expected,limit,keep=False):
    regular(path)
    size=path.stat().st_size;need(0<size<=limit,"source byte budget")
    h=hashlib.sha256();data=bytearray()
    with path.open("rb") as f:
        total=0
        while chunk:=f.read(64*1024):
            total+=len(chunk);need(total<=limit,"source byte budget")
            h.update(chunk)
            if keep:data.extend(chunk)
    need(total==size and h.hexdigest()==expected,"source digest mismatch")
    return total,bytes(data)

def check_asset(data,character):
    # Same private original exception as the existing owner-only V1 stage:
    # explicit and not transferable redistribution authorization.
    license=data["license"];asset=data["asset"];provenance=data.get("provenance",{})
    need(not data["dependencies"] and data["runtime"]["format"]=="glb","unsupported private asset")
    if license.get("redistribution") is False:
        need(character and asset.get("type")=="CharacterAsset" and asset.get("id","").startswith("fate.character.original.cooked.")
            and license.get("id")=="Fate-Internal-Original" and license.get("attribution")=="project-owner"
            and license.get("commercial_use") is True and license.get("derivatives") is True
            and provenance.get("author")=="Fate Engine project, original generated source authored for this project"
            and provenance.get("source","").startswith("Fate native identity cooker; source GLB "),"restricted asset is not owner-only native original")
    else:need(license.get("redistribution") is True,"explicit asset license required")

def verify_private_tree(root,files,marker_sha):
    expected={**files,"reviewed-package.json":marker_sha}
    directories={p.as_posix() for name in expected for p in Path(name).parents if p!=Path(".")}
    actual=set()
    for path in root.rglob("*"):
        name=path.relative_to(root).as_posix()
        need(not path.is_symlink(),"private package linked entry after check")
        if path.is_dir():
            need(path.resolve(strict=True)==path and name in directories,"private package extra directory after check")
        else:
            need(name in expected,"private package extra file after check")
            limit=256*MIB if name.startswith("bin/") else MIB if name=="reviewed-package.json" else 128*MIB
            observed(path,expected[name],limit);actual.add(name)
    need(actual==set(expected),"private package missing entry after check")

def stage(project,reviewed_sha,player,player_sha,kernel,kernel_sha,output,*,owner_internal_original):
    need(owner_internal_original,"explicit private owner-only staging required")
    need(all(digest_text(x) for x in (reviewed_sha,player_sha,kernel_sha)),"externally pinned source, Player and kernel digests required")
    project,player,kernel=(Path(x).absolute() for x in (project,player,kernel))
    output=Path(output).absolute()
    need(not output.exists() and not output.is_symlink() and output.parent.resolve(strict=True)==output.parent and
        not output.is_relative_to(project.parent),"new private destination outside source required")
    _,raw=observed(project,reviewed_sha,MIB,True);doc=strict(raw)
    need(type(doc.get("version")) is int and doc["version"]==2 and doc.get("profile")=="humanoid-routed-physical","reviewed B4 physical profile only")
    need(portable(project.name),"nonportable Project name")
    deps=doc["dependency_sha256"]
    need(isinstance(deps,dict) and 0<len(deps)<=512 and project.name not in deps and
         all(portable(k) and digest_text(v) for k,v in deps.items()),"invalid reviewed closure")
    # Only externally reviewed descriptor-declared paths. Verify every source
    # member before any copying; native subsequently proves all are consumed.
    total=0
    for name,sha in deps.items():
        size,_=observed(project.parent/name,sha,128*MIB);total+=size
        need(total<=512*MIB,"reviewed closure byte budget")
    def declared_json(name):
        need(name in deps,"undeclared manifest reference")
        _,data=observed(project.parent/name,deps[name],MIB,True)
        return strict(data)
    recipe=declared_json(doc["recipe"])
    check_asset(declared_json(doc["asset_manifest"]),False)
    for entry in recipe.get("static_instances",[]):check_asset(declared_json(entry["asset_manifest"]),False)
    for actor in [doc["character"]]+[row["character"] for row in doc["additional_actors"]]:
        check_asset(declared_json(actor["asset_manifest"]),True)
    observed(player,player_sha,256*MIB);observed(kernel,kernel_sha,256*MIB)
    files={"project/"+project.name:reviewed_sha,**{"project/"+k:v for k,v in deps.items()},
           "bin/fate_native_player":player_sha,"bin/fate_world_kernel":kernel_sha}
    manifest={"version":1,"purpose":"private-owner-reviewed-v2-not-for-redistribution",
        "project":"project/"+project.name,"project_sha256":reviewed_sha,"files":files}
    with tempfile.TemporaryDirectory(prefix=".fate-private-reviewed-",dir=output.parent) as name:
        tmp=Path(name)
        # Fresh private root; files are not made world-readable by this tool.
        os.chmod(tmp,0o700)
        for relative,sha in files.items():
            source=player if relative=="bin/fate_native_player" else kernel if relative=="bin/fate_world_kernel" else project.parent/relative.removeprefix("project/")
            target=tmp/relative;target.parent.mkdir(parents=True,exist_ok=True)
            shutil.copyfile(regular(source),target)
            target.chmod(0o700 if relative.startswith("bin/") else 0o600)
            observed(target,sha,256*MIB if relative.startswith("bin/") else MIB if relative==manifest["project"] else 128*MIB)
        marker=tmp/"reviewed-package.json"
        mraw=(json.dumps(manifest,sort_keys=True,indent=2)+"\n").encode("utf-8")
        marker.write_bytes(mraw);marker.chmod(0o600);msha=hashlib.sha256(mraw).hexdigest()
        env=os.environ.copy()
        for key in ("DISPLAY","WAYLAND_DISPLAY","SDL_VIDEODRIVER"):env.pop(key,None)
        proc=subprocess.run([str(tmp/"bin/fate_native_player"),"--check-reviewed-package",msha,reviewed_sha],
                            cwd=tmp,env=env,capture_output=True,text=True,timeout=120)
        need(proc.returncode==0,"native relocated reviewed package refused: "+proc.stderr)
        receipt=json.loads(proc.stdout.splitlines()[-1])
        need(receipt["kind"]=="fate.reviewed.package.cpu-check" and receipt["manifest_sha256"]==msha and
             receipt["project_sha256"]==reviewed_sha and receipt["purpose"]==manifest["purpose"] and
             receipt["files"]==len(files) and receipt["consumed_project_files"]==len(deps)+1 and
             receipt["production_admitted"] is False and receipt["render_executed"] is False and receipt["render_admitted"] is False and
             receipt["actual_tick"]==1 and receipt["actors"]==3 and receipt["selected_fidelity"]=="classic-cel" and
             receipt["preset_sha256"]=="a0adb9316d4c21aba81da38e289e1cc88968531e5dbb396dc33aaf01cb63af44" and
             receipt["ramp_sha256"]=="05e072195d2aa222169f11073986995c8dafb342871ec421b4dfd0e35f019489" and
             receipt["source_requested_2x"] is True and receipt["source_requested_samples"]==1,"native private package check receipt mismatch")
        # Even trusted actual runtime may accidentally write; recheck all
        # copied files and exact marker after subprocess, before publication.
        verify_private_tree(tmp,files,msha)
        # Exclusive publication, marker last. No overwrite or public bundle.
        output.mkdir(mode=0o700,exist_ok=False)
        for entry in ("project","bin","reviewed-package.json"):(tmp/entry).rename(output/entry)
    return msha

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    for key in ("project","player","kernel","output"):parser.add_argument("--"+key,type=Path,required=True)
    for key in ("reviewed-project-sha256","player-sha256","kernel-sha256"):parser.add_argument("--"+key,required=True)
    parser.add_argument("--owner-internal-original",action="store_true")
    a=parser.parse_args()
    try:
        sha=stage(a.project,a.reviewed_project_sha256,a.player,a.player_sha256,a.kernel,a.kernel_sha256,a.output,owner_internal_original=a.owner_internal_original)
    except (OSError,ValueError,KeyError,TypeError,subprocess.TimeoutExpired) as e:parser.exit(1,str(e)+"\n")
    print(sha)

if __name__=="__main__":main()
