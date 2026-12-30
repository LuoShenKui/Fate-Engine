"""Actual V03 loop-corner correspondence; unchanged V02 exporter checks."""
from pathlib import Path
import sys
sys.path.insert(0,str(Path(__file__).resolve().parent))
from verify_original_body_v02_export import main
if __name__=="__main__":
    main(*[Path(x).resolve() for x in sys.argv[sys.argv.index("--")+1:]],version="v03")
