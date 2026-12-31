import subprocess,sys,tempfile
from pathlib import Path
def main():
    repo,room,test=map(Path,sys.argv[1:])
    with tempfile.TemporaryDirectory(prefix="fate-trio-mono-") as d:
        out=Path(d)/"fixture"
        subprocess.run([sys.executable,"-B",str(Path(__file__).with_name("make_trio_mono_fixture.py")),str(repo),str(out)],check=True)
        paths=[out/"native/fixtures"/f"trio-{a}-{order}.project.json" for a in "abc" for order in ("rg","gr")]
        for path in paths:subprocess.run([str(room),"--check-project",str(path)],check=True)
        subprocess.run([str(test),*map(str,paths)],check=True)
if __name__=="__main__":main()
