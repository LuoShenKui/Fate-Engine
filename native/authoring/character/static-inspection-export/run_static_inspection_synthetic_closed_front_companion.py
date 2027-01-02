"""Separate actual closed-shell front fixture; no native/GPU."""

import sys
from static_inspection_request import need
from run_static_inspection_synthetic_companion import run

if __name__=="__main__":
    need(len(sys.argv)==3,"explicit trusted Blender binary and fresh closed-front fixture root")
    run(*sys.argv[1:],front=True,closed=True)
