"""Read actual existing A, create separate real B; no native/foreground claim."""
import copy,json,struct,stat,sys
from pathlib import Path
from static_inspection_request import canonical,sha,need,exclusive,regular,read_request
from static_inspection_artist_revision import publish_revision,MARKER,FILES,LIMITS
from run_static_inspection_synthetic import invoke
A_MARKER="d3d18c5a69364e60c9dcb9e5df2b71167cf6bc2a9faf8dcf4eb2fb725c9cd356"
A_GLB="29ee213d7437b473996242322854ae4754445639d97cbaa06c3669fb1bb18ed3"
def inventory(p):return {q.name:sha(q.read_bytes()) for q in p.iterdir()}
def parts(raw):
    n=struct.unpack_from("<I",raw,12)[0];d=json.loads(raw[20:20+n]);b=memoryview(raw)[28+n:]
    return d,[bytes(b[v["byteOffset"]:v["byteOffset"]+v["byteLength"]]) for v in d["bufferViews"]]
def compare(a,b):
    wa=json.loads(a["measured.json"]);wb=json.loads(b["measured.json"]);ma=json.loads(a["selection.json"]);mb=json.loads(b["selection.json"])
    need(ma["source_sha256"]!=mb["source_sha256"] and ma["evaluated_l2_sha256"]==mb["evaluated_l2_sha256"] and ma["skin_triangles"]==mb["skin_triangles"],"exact selected triangle source footprint")
    need(wa["source_sha256"]!=wb["source_sha256"] and wa["evaluated_l2_sha256"]==wb["evaluated_l2_sha256"] and wa["surfaces"][1:]==wb["surfaces"][1:],"actual untouched complete eye rows")
    old=copy.deepcopy(wa["surfaces"][0]);new=copy.deepcopy(wb["surfaces"][0]);need(old.pop("image_sha256")!=new.pop("image_sha256") and old==new,"actual same Skin measured geometry/normal/UV/index, different pigment")
    da,va=parts(a["inspection.glb"]);db,vb=parts(b["inspection.glb"])
    skin=da["images"][0]["bufferView"];need(db["images"][0]["bufferView"]==skin and len(va)==len(vb) and va[skin]!=vb[skin] and all(x==y for i,(x,y) in enumerate(zip(va,vb)) if i!=skin),"all actual GLB payloads except Skin PNG byte-identical")
    # Only buffer offsets/length differ if new PNG byte size differs.
    for d in (da,db):
        d.pop("buffers")
        for v in d["bufferViews"]:v.pop("byteOffset");v.pop("byteLength")
    need(da==db,"all actual GLB JSON semantics unchanged")
def main():
    need(len(sys.argv)==5,"explicit Blender binary, real A marker, independent marker SHA, fresh B root")
    b,ap,o=map(Path,(sys.argv[1],sys.argv[2],sys.argv[4]));pin=sys.argv[3]
    need(b.is_absolute() and b.resolve()==b and b.is_file() and ap.name==MARKER and o.is_absolute() and o.resolve()==o and not o.exists(),"canonical binary/marker/fresh output")
    need(pin==A_MARKER,"only exact previously actual abstract marker A")
    ab=regular(ap,65536);need(sha(ab)==pin and canonical(json.loads(ab))==ab,"exact A marker pin")
    a=json.loads(ab);need(a["schema"]=="fate.static-inspection.artist-revision.v1" and a["unsigned"] is True and all(a[k] is False for k in ("native_verified","stageable","art_accepted")),"actual A local review policy")
    need(a["files"]["inspection.glb"]["sha256"]==A_GLB,"exact existing abstract A GLB")
    source=Path(a["source"]["path"]);request=Path(a["request"]["path"]);ar=read_request(source,request,a["request"]["sha256"]);need(ar["source_sha256"]==a["source"]["sha256"] and ar["roles"]==a["roles"],"actual A source/request pins")
    need(set(p.name for p in ap.parent.iterdir())==set(FILES)|{MARKER},"exact actual A closure inventory")
    ac={n:regular(ap.parent/n,LIMITS[n]) for n in FILES}
    for n,p in ac.items():need(a["files"][n]=={"sha256":sha(p),"size_bytes":len(p)},"exact A closure member")
    need(all(not o.is_relative_to(p) for p in (ap.parent,source.parent,request.parent)),"separate output no original source writes")
    o.mkdir(mode=0o700);need(stat.S_IMODE(o.stat().st_mode)==0o700,"private actual B output")
    h=Path(__file__).resolve().parent;src=o/"source";revision=o/"revision"
    need(invoke(b,h/"static_inspection_synthetic_artist_revision_b_blender.py",[source,request,a["request"]["sha256"],src],o/"create-b.log")==0,"actual separate B save/live")
    br=json.loads((src/"source-receipt.json").read_bytes());bs=src/"abstract-metric-B.blend";bq=src/"request.json";bi=inventory(src)
    need(bi[bs.name]==br["source_sha256"] and bi[bq.name]==br["request_sha256"] and br["original_source_sha256"]==a["source"]["sha256"],"actual B receipt pins")
    need(invoke(b,h/"static_inspection_child.py",[bs,bq,revision,br["request_sha256"]],o/"cold-b.log")==0,"actual independent B cold export")
    bc={n:regular(revision/n,LIMITS[n]) for n in FILES};compare(ac,bc)
    bp=publish_revision(bs,bq,br["request_sha256"],revision,a["frame"])
    bm=json.loads((revision/MARKER).read_bytes());need(bm["frame"]==a["frame"] and all(x["role"]==y["role"] and x["object"]==y["object"] and x["material"]==y["material"] for x,y in zip(a["roles"],bm["roles"])) and bm["files"]["inspection.glb"]["sha256"]!=a["files"]["inspection.glb"]["sha256"],"actual paired frame/roles exact distinct GLB")
    need(regular(ap,65536)==ab and read_request(source,request,a["request"]["sha256"])==ar and all(regular(ap.parent/n,LIMITS[n])==p for n,p in ac.items()) and inventory(src)==bi and all(regular(revision/n,LIMITS[n])==p for n,p in bc.items()),"actual original A and B source/closure bytes unchanged")
    exclusive(o/"actual-summary.json",canonical({"a_marker_sha256":pin,"b_marker_sha256":bp,"a_glb_sha256":a["files"]["inspection.glb"]["sha256"],"b_glb_sha256":bm["files"]["inspection.glb"]["sha256"],"frame":bm["frame"],"actual_original_geometry_uv_eyes_exact":True,"only_skin_png_changed":True,"source_unchanged":True,"foreground_verified":False,"native_verified":False}))
    print("ACTUAL ABSTRACT REVIEW PAIR B PASS",bp)
if __name__=="__main__":main()
