"""Opt-in actual native body skin acceptance driver using existing Blender BVH."""
import argparse
from pathlib import Path
import subprocess
import tempfile
import sys


def main():
    p=argparse.ArgumentParser(description=__doc__)
    for key in ("dump","blender","audit","baseline","v1","v2"):
        p.add_argument(key,type=Path)
    p.add_argument("--output",type=Path,help="new private persistent evidence directory; otherwise temporary")
    p.add_argument("--diagnostic-only",action="store_true",help="report actual defects without treating result as acceptance")
    p.add_argument("--known-rejected-v1-v2",action="store_true",help="exact known rejected diagnostic revisions only")
    a=p.parse_args()
    temporary=tempfile.TemporaryDirectory(prefix="fate-native-skin-guard-") if not a.output else None
    out=a.output.resolve() if a.output else Path(temporary.name)/"proof"
    out.mkdir()
    for key in ("baseline","v1","v2"):
        subprocess.run([str(a.dump.resolve(strict=True)),str(getattr(a,key).resolve(strict=True)),str(out/(key+".json"))],
                       check=True,timeout=90)
    cmd=[str(a.blender.resolve(strict=True)),"-b","--factory-startup","-noaudio","--python-exit-code","2",
         "--python",str(a.audit.resolve(strict=True)),"--",str(out/"baseline.json"),str(out/"v1.json"),str(out/"v2.json"),str(out/"receipt.json")]
    subprocess.run(cmd,check=True,timeout=240)
    if not a.diagnostic_only:
        check=a.audit.resolve(strict=True).with_name("check_native_skin_acceptance.py")
        mode=["--known-rejected-v1-v2"] if a.known_rejected_v1_v2 else []
        subprocess.run([sys.executable,str(check),str(out/"receipt.json"),*mode],check=True,timeout=15)


if __name__=="__main__":
    main()
