"""Recover original acceptance runner: private copied fixture, never mutate source."""
import argparse,json,shutil,subprocess,tempfile
from pathlib import Path
p=argparse.ArgumentParser();p.add_argument("proof",type=Path);p.add_argument("source",type=Path);p.add_argument("mode",choices=("base","hair","skin","body","body-reject","eyelids","height","height-reject"));a=p.parse_args()
src=a.source.resolve(strict=True);proof=a.proof.resolve(strict=True)
with tempfile.TemporaryDirectory(prefix="fate-original-creator-") as tmp:
    root=Path(tmp)/"project";shutil.copytree(src.parent,root,ignore=shutil.ignore_patterns("cooked-characters",".fate-cook-pending","*.fate-write"))
    j=json.loads((root/src.name).read_text())
    if a.mode in ("hair","skin","body","body-reject","height","height-reject"):j["character"].pop("original_hair_palette",None)
    j["character"].pop("original_skin_palette",None)
    if a.mode=="skin":j["character"]["original_hair_palette"]={"hue":"honey","weight":1}
    d=root/"creator-regression.project.json";d.write_text(json.dumps(j,indent=2)+"\n")
    args=["reject"] if a.mode=="body-reject" else ["all","discard-test-output"] if a.mode=="eyelids" else []
    raise SystemExit(subprocess.run([str(proof),str(d),*args]).returncode)
