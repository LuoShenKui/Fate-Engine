"""Actual SDL editor test with independent local synthetic asset closure."""
import subprocess,sys,tempfile
from pathlib import Path
from run_edit_eye_overlay_order_fixture import stage_local

def main():
    if len(sys.argv)!=3:raise SystemExit("usage: runner repo native_ui_test")
    repo,test=map(Path,sys.argv[1:])
    with tempfile.TemporaryDirectory(prefix="fate-eye-overlay-ui-") as tmp:
        _,source,_=stage_local(repo,Path(tmp)/"fixture")
        subprocess.run([str(test),str(source)],check=True)
if __name__=="__main__":main()
