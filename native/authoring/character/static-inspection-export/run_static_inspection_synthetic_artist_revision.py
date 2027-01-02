"""Actual non-foreground marker acceptance: true saved source + cold child."""
import json,stat,sys
from pathlib import Path
from static_inspection_request import canonical,sha,need,exclusive
from static_inspection_artist_revision import publish_revision,MARKER
from run_static_inspection_synthetic import invoke
def inventory(p):return {q.name:sha(q.read_bytes()) for q in p.iterdir()}
def main():
    need(len(sys.argv)==3,"explicit trusted Blender/fresh directory")
    b,o=map(Path,sys.argv[1:]);need(b.is_absolute() and b.resolve()==b and b.is_file() and o.is_absolute() and o.resolve()==o and not o.exists(),"canonical binary/fresh output")
    o.mkdir(mode=0o700);need(stat.S_IMODE(o.stat().st_mode)==0o700,"private actual output")
    h=Path(__file__).resolve().parent;src=o/"source";revision=o/"revision"
    need(invoke(b,h/"static_inspection_synthetic_artist_revision_blender.py",[src],o/"create.log")==0,"actual metric source create")
    source=src/"abstract-metric.blend";request=src/"request.json";r=json.loads((src/"source-receipt.json").read_bytes());si=inventory(src)
    need(si[source.name]==r["source_sha256"] and si[request.name]==r["request_sha256"],"actual original source pins")
    need(invoke(b,h/"static_inspection_child.py",[source,request,revision,r["request_sha256"]],o/"cold.log")==0,"actual independent cold measured export")
    ri=inventory(revision)
    # Real artifact with deliberately invalid frame must not publish a marker.
    bad=dict(r["frame"]);bad["pivot"]=[2,2,2]
    try:publish_revision(source,request,r["request_sha256"],revision,bad)
    except ValueError:pass
    else:raise RuntimeError("invalid actual frame accepted")
    need(not (revision/MARKER).exists() and inventory(revision)==ri,"actual invalid frame leaves exact cold outputs unchanged")
    marker_sha=publish_revision(source,request,r["request_sha256"],revision,r["frame"])
    actual=(revision/MARKER).read_bytes();manifest=json.loads(actual)
    need(sha(actual)==marker_sha and manifest["source"]["sha256"]==r["source_sha256"] and manifest["request"]["sha256"]==r["request_sha256"] and manifest["unsigned"] is True and all(manifest[k] is False for k in ("native_verified","stageable","art_accepted")),"actual marker fields")
    need(inventory(src)==si and {k:v for k,v in inventory(revision).items() if k!=MARKER}==ri and set(inventory(revision))==set(ri)|{MARKER},"actual source and cold inputs unchanged")
    exclusive(o/"actual-summary.json",canonical({"marker_sha256":marker_sha,"cold_files":ri,"source_sha256":r["source_sha256"],"request_sha256":r["request_sha256"],"actual_frame":manifest["frame"],"actual_invalid_frame_refused":True,"source_unchanged":True,"foreground_verified":False,"native_verified":False}))
    print("ACTUAL ABSTRACT METRIC REVIEW MARKER PASS",marker_sha)
if __name__=="__main__":main()
