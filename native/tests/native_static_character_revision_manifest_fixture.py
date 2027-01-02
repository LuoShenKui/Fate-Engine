"""Native parser/decoder CPU fixture, portable abstract source proof only.

Use the actual writer and serializer/raw checker; the source file in this
fixture is a synthetic opaque token, NOT an actual Blender workfile or art.
Actual saved Blender sources require a separate operator/cold fixture.
"""
import copy
import json
from pathlib import Path
import subprocess
import sys
import tempfile

def run(repo,exe):
    module=repo/"native/authoring/character/static-inspection-export"
    sys.path.insert(0,str(module))
    from test_static_inspection_artist_revision import setup
    from static_inspection_artist_revision import publish_revision, MARKER
    from static_inspection_request import canonical, sha

    def invoke(marker,mode="verify",ok=True,expected=None,pin=None):
        result=subprocess.run([str(exe),mode,str(marker),pin if pin is not None else sha(marker.read_bytes())],
                              capture_output=True,text=True,timeout=30)
        if ok:
            assert result.returncode==0,(result.returncode,result.stdout,result.stderr)
            assert result.stdout.startswith("METADATA_ONLY_OK" if mode=="metadata" else "NATIVE_STATIC_REVISION_CLOSURE_OK ")
        else:
            assert result.returncode in (2,4),(result.returncode,result.stdout,result.stderr)
            if expected is not None:assert expected in result.stderr,(expected,result.stderr)
        return result.stdout

    with tempfile.TemporaryDirectory(prefix="fate-native-static-revision-") as directory:
        root=Path(directory).resolve()
        def fresh():
            folder=Path(tempfile.mkdtemp(prefix="case-",dir=root))
            source,request,pin,out,frame=setup(folder)
            digest=publish_revision(source,request,pin,out,frame)
            marker=out/MARKER
            assert sha(marker.read_bytes())==digest
            return source,request,out,marker,json.loads(marker.read_bytes())
        def write_marker(marker,doc):
            marker.write_bytes(canonical(doc))
        def update_file(out,doc,name,body):
            path=out/name;path.write_bytes(body)
            doc["files"][name]={"sha256":sha(body),"size_bytes":len(body)}
        def inventory(folder):
            return {str(p.relative_to(folder)):(sha(p.read_bytes()),p.stat().st_mtime_ns)
                    for p in folder.rglob("*") if p.is_file() and not p.is_symlink()}

        source,request,out,marker,doc=fresh()
        initial=inventory(out.parent)
        invoke(marker,"metadata");assert invoke(marker).strip().endswith(doc["files"]["inspection.glb"]["sha256"])
        assert inventory(out.parent)==initial
        invoke(marker,"metadata",False,"marker digest mismatch",pin="0"*64)
        cases=[]
        def metadata_bad(label,edit,expected):
            s,q,o,m,d=fresh();edit(d);write_marker(m,d);invoke(m,"metadata",False,expected);cases.append(label)
        metadata_bad("unknown schema",lambda d:d.update(schema="unsupported"),"Unsupported artist revision schema")
        metadata_bad("unknown key",lambda d:d.update(extra=True),"Unexpected or missing")
        metadata_bad("stageable claim",lambda d:d.update(stageable=True),"must remain")
        metadata_bad("unknown role",lambda d:d["roles"][0].update(role="Head"),"Exact ordered role")
        metadata_bad("duplicate material",lambda d:d["roles"][2].update(material=d["roles"][1]["material"]),"distinct material")
        metadata_bad("bad expected pin",lambda d:d["source"].update(sha256="X"*64),"Invalid exact lowercase")
        metadata_bad("relative path",lambda d:d["source"].update(path="relative.blend"),"explicit absolute")
        metadata_bad("traversal",lambda d:d["source"].update(path="/tmp/../source.blend"),"explicit absolute")
        metadata_bad("unknown file",lambda d:d["files"].update(other={"sha256":"a"*64,"size_bytes":1}),"Unexpected or missing")
        metadata_bad("oversized declared witness",lambda d:d["files"]["measured.json"].update(size_bytes=256*1024*1024+1),"byte budget")
        metadata_bad("boolean metric",lambda d:d["frame"].update(radius=True),"numeric metric")
        metadata_bad("radius outside range",lambda d:d["frame"].update(radius=3),"Metric frame value")
        metadata_bad("unknown front",lambda d:d["frame"].update(front="+x"),"Unsupported metric front")
        metadata_bad("unknown profile",lambda d:d["provenance"].update(geometry="derived-atlas"),"Unsupported artist revision provenance")
        s,q,o,m,d=fresh();raw=m.read_bytes();m.write_bytes(raw[:-1]+b',"unsigned":true}')
        invoke(m,"metadata",False,"Duplicate JSON");cases.append("duplicate key")

        # Metadata must not read/probe nonexistent external inputs. Verify
        # explicitly rejects only afterward, rather than silently repinning.
        s,q,o,m,d=fresh();d["source"]["path"]=str(s.with_name("not-present.blend"));write_marker(m,d)
        invoke(m,"metadata");invoke(m,"verify",False,"canonical regular single-link");cases.append("metadata-only missing external")
        s,q,o,m,d=fresh();s.write_bytes(b"x"*s.stat().st_size)
        invoke(m,"metadata");invoke(m,"verify",False,"Stale saved Blender source");cases.append("stale same-size source")
        s,q,o,m,d=fresh();q.write_bytes(b"x"*q.stat().st_size)
        invoke(m,"verify",False,"Stale explicit source request");cases.append("stale same-size request")
        for name in ("inspection.glb","measured.json","receipt.json","selection.json"):
            s,q,o,m,d=fresh();p=o/name;body=p.read_bytes();p.write_bytes(bytes([body[0]^1])+body[1:])
            invoke(m,"verify",False,"output dependency digest mismatch");cases.append("stale "+name)
        s,q,o,m,d=fresh();(o/"extra").write_bytes(b"not in revision")
        invoke(m,"verify",False,"Unexpected or duplicate output");cases.append("unconsumed output")
        s,q,o,m,d=fresh();p=o/"inspection.glb";other=o.parent/"foreign.glb";other.write_bytes(p.read_bytes());p.unlink();p.symlink_to(other)
        invoke(m,"verify",False,"canonical regular single-link");cases.append("same-byte symlink")
        s,q,o,m,d=fresh();p=o/"inspection.glb";(o.parent/"linked.glb").hardlink_to(p)
        invoke(m,"verify",False,"canonical regular single-link");cases.append("same-byte hardlink")
        s,q,o,m,d=fresh();p=o/"measured.json"
        with p.open("r+b") as stream:stream.truncate(256*1024*1024+1) # sparse; never read/hash
        invoke(m,"verify",False,"bounded byte budget");cases.append("oversize actual file pre-read")
        s,q,o,m,d=fresh();d["roles"][0]["material"]="foreign";write_marker(m,d)
        invoke(m,"verify",False,"request source/role provenance mismatch");cases.append("role differs from pinned request")
        s,q,o,m,d=fresh();d["frame"]["pivot"]=[2,0,0];write_marker(m,d)
        invoke(m,"verify",False,"head-only source");cases.append("actual GLB outside metric frame")
        s,q,o,m,d=fresh();r=json.loads((o/"receipt.json").read_bytes());r["witness_sha256"]="0"*64
        update_file(o,d,"receipt.json",canonical(r));write_marker(m,d)
        invoke(m,"verify",False,"receipt source/request/selection/witness links mismatch");cases.append("rehashed receipt foreign witness")
        s,q,o,m,d=fresh();r=json.loads((o/"receipt.json").read_bytes());r["serializer"]["role_counts"]["Skin"]["export_vertices"]+=1
        update_file(o,d,"receipt.json",canonical(r));write_marker(m,d)
        invoke(m,"verify",False,"vertex or index count mismatch");cases.append("rehashed receipt wrong actual count")
        s,q,o,m,d=fresh();r=json.loads((o/"receipt.json").read_bytes());r["actual_raw_proof"]["Skin"]["indices_exact"]=False
        update_file(o,d,"receipt.json",canonical(r));write_marker(m,d)
        invoke(m,"verify",False,"required true evidence flag");cases.append("rehashed receipt false raw proof")
        # Even a coherently rehashed marker/request/receipt cannot relabel
        # actual GLB geometry/material ownership without actual decoder proof.
        s,q,o,m,d=fresh();req=json.loads(q.read_bytes());req["roles"][0]["material"]="foreign"
        q.write_bytes(canonical(req));d["roles"]=copy.deepcopy(req["roles"]);d["request"]["sha256"]=sha(q.read_bytes())
        r=json.loads((o/"receipt.json").read_bytes());r["request_sha256"]=d["request"]["sha256"]
        update_file(o,d,"receipt.json",canonical(r));write_marker(m,d)
        invoke(m,"verify",False,"unexpected material name");cases.append("rehash foreign actual GLB material")
        s,q,o,m,d=fresh();req=json.loads(q.read_bytes());req["roles"][0]["png_sha256"]="0"*64
        q.write_bytes(canonical(req));d["roles"]=copy.deepcopy(req["roles"]);d["request"]["sha256"]=sha(q.read_bytes())
        r=json.loads((o/"receipt.json").read_bytes());r["request_sha256"]=d["request"]["sha256"]
        r["serializer"]["role_counts"]["Skin"]["png_sha256"]="0"*64
        update_file(o,d,"receipt.json",canonical(r));write_marker(m,d)
        invoke(m,"verify",False,"embedded role pigment digest mismatch");cases.append("rehash foreign actual GLB pigment")
        print(json.dumps({"native_decoder_and_explicit_hash_closure":True,"metadata_only":True,"abstract_source_token_only":True,
                          "blender_execution":False,"art_accepted":False,"stageable":False,"negative_cases":cases},sort_keys=True))

if __name__=="__main__":
    assert len(sys.argv)==3
    run(*(Path(p).resolve() for p in sys.argv[1:]))
