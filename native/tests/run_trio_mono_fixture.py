import subprocess,sys,tempfile
from pathlib import Path
def main():
    bounded=sys.argv[4:]==["--bounded-tagged"]
    if len(sys.argv)!=4 and not bounded:raise ValueError("expected repo room test [--bounded-tagged]")
    repo,room,test=map(Path,sys.argv[1:4])
    with tempfile.TemporaryDirectory(prefix="fate-trio-mono-") as d:
        out=Path(d)/"fixture"
        subprocess.run([sys.executable,"-B",str(Path(__file__).with_name("make_trio_mono_fixture.py")),str(repo),str(out),*(["--bounded-tagged"] if bounded else [])],check=True)
        paths=[out/"native/fixtures"/f"trio-{a}-{order}.project.json" for a in ("abcd" if bounded else "abc") for order in ("rg","gr")]
        for path in paths:subprocess.run([str(room),"--check-project",str(path)],check=True)
        subprocess.run([str(test),*map(str,paths)],check=True)
if __name__=="__main__":main()
