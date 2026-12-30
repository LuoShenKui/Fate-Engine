"""Recover the previously verified original B25 physical project from archives.

No motion/cloth parameters or scene assets are invented. Read only the
exact B25 standard physical actor + N130 scene an existing signed Project
references. Unrelated packaged binaries/characters are never extracted.
Archives are user-owned historical recovery inputs, not redistributed.
"""
import argparse
import hashlib
import json
import shutil
import tarfile
import tempfile
from pathlib import Path, PurePosixPath

B25_SHA="d797756a40cca56f80696a5d449d85f27a79efe88aac53f4e7fac23a05d7b4db"
N130_SHA="7e954b164c9a4b66ebde4e0a587a2be8d52a62c07d8ac7e5a19934b3576d681e"
B25_ROOT="full-original-catalog/physical-template/standard/"
N130_ROOT="native-bundle/project/"
PROJECT="physical-template.project.json"
LIMIT=128*1024*1024


def expect(ok,why):
    if not ok:raise ValueError(why)


def hash_bytes(b):
    return hashlib.sha256(b).hexdigest()


def hash_file(path):
    with path.open("rb") as f:return hashlib.file_digest(f,"sha256").hexdigest()


def relative(path):
    expect(isinstance(path,str),"Dependency path must be text")
    p=PurePosixPath(path)
    expect(p.parts and not p.is_absolute() and
           all(x not in (".","..","") for x in path.split("/")) and "\\" not in path,
           f"Invalid relative path: {path!r}")
    return p.as_posix()


class Archive:
    def __init__(self,path,sha):
        expect(hash_file(path)==sha,"Historical archive SHA-256 mismatch")
        self.tar=tarfile.open(path,"r:gz")
        self.members={}
        for m in self.tar.getmembers():
            self.members.setdefault(m.name,[]).append(m)
    def read(self,name):
        matches=self.members.get(name,[])
        expect(len(matches)==1 and matches[0].isfile() and matches[0].size<=LIMIT,
               f"Missing, duplicate, linked or oversized archive entry: {name}")
        with self.tar.extractfile(matches[0]) as f:
            b=f.read(LIMIT+1)
        expect(len(b)==matches[0].size,"Archive member length changed")
        return b
    def close(self):self.tar.close()


def recover(b25,n130,output):
    expect(not output.exists() and output.parent.is_dir(),"New output directory required")
    a=Archive(b25,B25_SHA);b=Archive(n130,N130_SHA)
    tmp=Path(tempfile.mkdtemp(prefix=".fate-physical-recovery-",dir=output.parent))
    receipt={"schema":1,"b25_archive_sha256":B25_SHA,"n130_archive_sha256":N130_SHA,
             "project":PROJECT,"files":{},"native_loader_verified":False,"visual_accepted":False}
    def copy(archive,prefix,path,expected=None):
        path=relative(path)
        data=archive.read(prefix+path);sha=hash_bytes(data)
        expect(expected is None or sha==expected,f"Signed dependency mismatch: {path}")
        dest=tmp/path
        if dest.exists():expect(dest.read_bytes()==data,f"Dependency collision: {path}")
        else:
            dest.parent.mkdir(parents=True,exist_ok=True);dest.write_bytes(data)
        receipt["files"][path]={"sha256":sha,"bytes":len(data),"origin":"B25" if archive is a else "N130"}
        return data
    def doc(archive,prefix,path,sha=None):return json.loads(copy(archive,prefix,path,sha))
    def asset(archive,prefix,manifest_path,sha=None,original=False):
        m=doc(archive,prefix,manifest_path);runtime=m["runtime"]
        expect(not m.get("dependencies") and runtime["format"]=="glb","Unexpected external asset dependency")
        if original:expect(m["license"]["id"]=="Fate-Internal-Original" and
                           "fate-original" in m["semantic"]["tags"],"Actor must be original internal Fate asset")
        if sha is not None:expect(runtime["sha256"]==sha,"Recipe/asset runtime SHA mismatch")
        path=(PurePosixPath(manifest_path).parent/relative(runtime["entry"])).as_posix()
        copy(archive,prefix,path,runtime["sha256"])
        return runtime["sha256"]
    try:
        project=doc(a,B25_ROOT,PROJECT)
        actor=project["character"]
        expect(project["version"]==1 and actor["binding"]=="player" and
               not project.get("additional_actors") and actor["presentation_pose_hz"]==12,
               "Unexpected historical physical project layout")
        receipt["character_sha256"]=asset(a,B25_ROOT,actor["asset_manifest"],original=True)
        materials=doc(a,B25_ROOT,actor["material_profile"]["path"],actor["material_profile"]["sha256"])
        contact=materials["materials"]["Fate_Original_Pleated_Skirt"]["garment_contact"]
        expect(contact["jolt_cloth"] is True and contact["body_slot"]=="Fate_BaseBody_Neutral",
               "Historical original cloth role missing")
        for value in materials["materials"].values():
            if "face_field" in value:
                face=value["face_field"];path=(PurePosixPath(actor["material_profile"]["path"]).parent/relative(face["png"])).as_posix()
                copy(a,B25_ROOT,path,face["sha256"])
        loc=actor["locomotion"]
        expect("walk_support" in loc and loc["walk_cycle_meters"]>0,"Missing historical walk support")
        for role in ("idle","move","air"):
            ref=loc[role];copy(a,B25_ROOT,ref["path"],ref["sha256"])
        recipe=doc(b,N130_ROOT,project["recipe"])
        doc(b,N130_ROOT,project["brick_lockfile"])
        receipt["scene_sha256"]=asset(b,N130_ROOT,project["asset_manifest"])
        for instance in recipe["static_instances"]:
            asset(b,N130_ROOT,instance["asset_manifest"],instance["runtime_sha256"])
        for ref in project["fidelity"]["presets"]:
            profile=doc(b,N130_ROOT,ref["path"],ref["sha256"])
            ramp=(PurePosixPath(ref["path"]).parent/relative(profile["ramp"])).as_posix()
            copy(b,N130_ROOT,ramp,profile["ramp_sha256"])
        expect(not output.exists(),"Output appeared during recovery")
        (tmp/"recovery-receipt.json").write_text(json.dumps(receipt,indent=2)+"\n")
        tmp.rename(output)
    finally:
        a.close();b.close()
        if tmp.exists():shutil.rmtree(tmp)
    print(json.dumps(receipt,indent=2))


def main():
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument("b25",type=Path);ap.add_argument("n130",type=Path);ap.add_argument("output",type=Path)
    x=ap.parse_args()
    try:recover(x.b25.resolve(),x.n130.resolve(),x.output.resolve())
    except (ValueError,KeyError,OSError,tarfile.TarError) as e:ap.exit(1,f"Original physical recovery rejected: {e}\n")

if __name__=="__main__":main()
