"""Explicit separate cold neutral/posed static comparison path."""
import sys
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parent))
from static_inspection_request import need
from static_inspection_sculpt_child import capture_pair
from static_inspection_sculpt_comparison import frame_read,publish_pair
def main():
    args=sys.argv[sys.argv.index("--")+1:];need(len(args)==6,"explicit source/request/fresh output/request pin/frame input/frame pin")
    source,request,out=map(Path,args[:3]);rp=args[3];frame=Path(args[4]);fp=args[5]
    need(not out.is_relative_to(frame.parent) and not frame.is_relative_to(out) and len({source,request,frame})==3,"separate explicit frame input and output")
    f,fb=frame_read(frame,fp)
    r,n,p,proof=capture_pair(source,request,out,rp)
    need(frame_read(frame,fp)==(f,fb),"exact frame input unchanged during measurement")
    marker=publish_pair(source,request,rp,frame,fp,out,r,n,p,proof)
    print("ACTUAL SCULPT COMPARISON MARKER",marker,flush=True)
if __name__=="__main__":main()
