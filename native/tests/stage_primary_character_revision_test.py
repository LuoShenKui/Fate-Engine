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
    print(out/source.name,"reviewed-character-revision/character.asset.json")
if __name__=="__main__":main(*[Path(x).resolve()for x in sys.argv[1:]])
