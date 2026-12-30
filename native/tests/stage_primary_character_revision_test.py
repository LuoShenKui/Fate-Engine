"""Stage only an isolated exact private Cooked Project and selected prepared model."""
import copy,hashlib,json,shutil,struct,sys
from pathlib import Path
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def negative_fixture(runtime,new_m,out,old_name,new_name,expression):
    # Private intentionally incompatible but structurally valid model label
    # edit; do not mutate or promote the actual source asset.
    raw=runtime.read_bytes()
    magic,version,total,n,kind=struct.unpack_from("<4s4I",raw)
    if magic!=b"glTF" or version!=2 or total!=len(raw) or kind!=0x4e4f534a:raise ValueError("Unexpected original GLB")
    doc=json.loads(raw[20:20+n]);tail=raw[20+n:]
    matches=[x for x in doc["nodes"]if x.get("name")==old_name]
    if len(matches)!=1:raise ValueError("Expected one original semantic owner")
    matches[0]["name"]=new_name
    if expression:
        found=0
        for rows in doc["extensions"]["FATE_npr_expression"]["expressions"].values():
            for b in rows:
                if b["node"]==old_name:b["node"]=new_name;found+=1
        if found!=1:raise ValueError("Expected one exact original expression owner")
    encoded=json.dumps(doc,separators=(",",":"),allow_nan=False).encode();encoded+=b" "*((-len(encoded))%4)
    result=struct.pack("<4s4I",magic,version,20+len(encoded)+len(tail),len(encoded),kind)+encoded+tail
    out.mkdir();m=copy.deepcopy(new_m);m["asset"]["id"]+=".negative-fixture";m["asset"]["name"]="Private intentionally incompatible test model"
    m["runtime"]["sha256"]=hashlib.sha256(result).hexdigest()
    (out/m["runtime"]["entry"]).write_bytes(result)
    (out/"character.asset.json").write_text(json.dumps(m,indent=2)+"\n")
def main(source,next_source,out):
    if out.exists():raise ValueError("Choose new diagnostic folder.")
    src=source.parent;candidate=next_source.parent
    old=json.loads(source.read_text());new=json.loads(next_source.read_text())
    old_manifest=src/old["character"]["asset_manifest"];new_manifest=candidate/new["character"]["asset_manifest"]
    old_m=json.loads(old_manifest.read_text());new_m=json.loads(new_manifest.read_text())
    if old_m["runtime"]["sha256"]==new_m["runtime"]["sha256"]:raise ValueError("Expected distinct independently cooked original assets.")
    for root in (src,candidate):
        if any(p.is_symlink()for p in root.rglob("*")):raise ValueError("Private test input must not contain symlink.")
    shutil.copytree(src,out)
    folder=out/"reviewed-character-revision";folder.mkdir()
    shutil.copyfile(new_manifest,folder/"character.asset.json")
    runtime=new_manifest.parent/new_m["runtime"]["entry"]
    if sha(runtime)!=new_m["runtime"]["sha256"]:raise ValueError("Actual candidate runtime mismatch")
    shutil.copyfile(runtime,folder/new_m["runtime"]["entry"])
    negative_fixture(runtime,new_m,out/"negative-model-owner","Fate_Original_Bow_Knot","Fate_Original_Bow_Knot_TestOnly",False)
    negative_fixture(runtime,new_m,out/"negative-expression-owner","Fate_MouthLine","Fate_MouthLine_TestOnly",True)
    # Separate prepared peer folders, both genuine original Cooked assets.
    # Mutate only this test-local current peer later to reproduce a
    # hash-consistent external dependency revision with the same Project.
    for dirname,m,man in (("peer-current",old_m,old_manifest),("peer-alternate",new_m,new_manifest)):
        p=out/dirname;p.mkdir()
        shutil.copyfile(man,p/"character.asset.json")
        shutil.copyfile(man.parent/m["runtime"]["entry"],p/m["runtime"]["entry"])

    # Actual original Door Brick default in a separate private Project,
    # plus a hash-consistent external alternative that leaves Project/Recipe
    # descriptor bytes untouched. Never mutate repository source assets.
    repo=Path(__file__).resolve().parents[2]
    p=out/"brick-door";p.mkdir();manifest=repo/"systems/brick/packages/door/manifest.json"
    shutil.copyfile(manifest,p/"manifest.json")
    lock=json.loads((repo/"native/fixtures/navigation.brick.lock.json").read_text())
    lock["packages"][0]["source"]["uri"]="file://brick-door"
    lock["packages"][0]["checksum"]="sha256:"+sha(p/"manifest.json")
    (out/"brick-revision.lock.json").write_text(json.dumps(lock,indent=2)+"\n")
    alternate=json.loads(manifest.read_text());alternate["params"]["locked"]["default"]=True
    (out/"brick-alternate.manifest.json").write_text(json.dumps(alternate,indent=2)+"\n")
    altlock=copy.deepcopy(lock);altlock["packages"][0]["checksum"]="sha256:"+sha(out/"brick-alternate.manifest.json")
    (out/"brick-alternate.lock.json").write_text(json.dumps(altlock,indent=2)+"\n")
    recipe=json.loads((src/old["recipe"]).read_text());recipe["steps"].append({"brick":"fate.door.basic","position_meters":[4.5,0,2.4],"params":{}})
    (out/"brick-revision.recipe.json").write_text(json.dumps(recipe,indent=2)+"\n")
    brickdoc=copy.deepcopy(old);brickdoc["recipe"]="brick-revision.recipe.json";brickdoc["brick_lockfile"]="brick-revision.lock.json"
    (out/"brick-revision.project.json").write_text(json.dumps(brickdoc,indent=2)+"\n")

    # Existing physical policy is signed in material profile, not GLB
    # extras. Stage a separate valid alternate policy and signed descriptor
    # for the stale-open-session rejection, without changing original profile.
    material=src/old["character"]["material_profile"]["path"]
    policy=json.loads(material.read_text());g=policy["materials"]["Fate_Original_Pleated_Skirt"]["garment_contact"]
    g["jolt_vertex_radius_metres"]=.007 if g.get("jolt_vertex_radius_metres",.006)!=.007 else .008
    altmat=out/old["character"]["material_profile"]["path"];altmat=altmat.with_name("material-alternate-policy.json")
    altmat.write_text(json.dumps(policy,indent=2)+"\n")
    alt=copy.deepcopy(old);alt["character"]["material_profile"]={"path":str(altmat.relative_to(out)),"sha256":sha(altmat)}
    (out/"material-alternate.project.json").write_text(json.dumps(alt,indent=2)+"\n")
    print(out/source.name,"reviewed-character-revision/character.asset.json")
if __name__=="__main__":main(*[Path(x).resolve()for x in sys.argv[1:]])
