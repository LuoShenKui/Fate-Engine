"""Use isolated copy of signed original action fixtures."""
import argparse,shutil,subprocess,tempfile
from pathlib import Path
p=argparse.ArgumentParser();p.add_argument("proof",type=Path);p.add_argument("mode",choices=("positive","negative"));p.add_argument("source",type=Path,nargs="+");a=p.parse_args()
proof=a.proof.resolve(strict=True);sources=[x.resolve(strict=True) for x in a.source]
assert len(sources)==(1 if a.mode=="positive" else 4) and len({x.parent for x in sources})==1
with tempfile.TemporaryDirectory(prefix="fate-original-motion-") as tmp:
 root=Path(tmp)/"project";shutil.copytree(sources[0].parent,root,ignore=shutil.ignore_patterns("cooked-characters",".fate-cook-pending","*.fate-write"))
 raise SystemExit(subprocess.run([str(proof),*[str(root/x.name) for x in sources]]).returncode)
