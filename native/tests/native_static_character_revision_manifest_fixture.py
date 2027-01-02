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
        # Companion is separately selected metadata only: no dependency
        # exists, and even the explicitly selected BASE external source may
        # be missing. Old v1 Verify must still fail on that missing source.
        # The new parser must never read any of these declared external refs.
        s,q,o,m,d=fresh();companion_root=o.parent/"companion";companion_root.mkdir();external=o.parent/"future-artifacts" # intentionally absent
        marker2=companion_root/"artist-face-companion.json"
        keys=("authored_source","raw_inventory","raw_proposal","declaration","raw_point","evaluated_values","evaluated_parent_rows","author_receipt","cold_receipt","selected_table","derivative_receipt","marked_glb")
        deps={k:{"path":str(external/(k+(".blend" if k=="authored_source" else ".glb" if k=="marked_glb" else ".json"))),"sha256":sha(k.encode()),"size_bytes":1} for k in keys}
        base={"marker_sha256":sha(m.read_bytes()),"source_sha256":d["source"]["sha256"],"selection_sha256":d["files"]["selection.json"]["sha256"],"measured_witness_sha256":d["files"]["measured.json"]["sha256"],"glb_sha256":d["files"]["inspection.glb"]["sha256"],"evaluated_skin_sha256":d["roles"][0]["evaluated_sha256"]}
        valid={"schema":"fate.static-inspection.artist-face-companion.v1","base":base,"skin_material":d["roles"][0]["material"],"geometry_mask_sha256":sha(b"opaque absent indexed mask pin"),"scalar_dependencies":deps,"face_light_profile":None,"unsigned":True,"native_verified":False,"stageable":False,"art_accepted":False}
        def companion_invoke(path,doc=None,ok=True,expected=None,pin=None):
            if doc is not None:path.write_bytes(canonical(doc))
            r=subprocess.run([str(exe),"companion-metadata",str(m),sha(m.read_bytes()),str(path),pin or sha(path.read_bytes())],capture_output=True,text=True,timeout=30)
            if ok:assert r.returncode==0 and r.stdout.strip()==("COMPANION_METADATA_ONLY_OK explicit-light" if doc and doc["face_light_profile"] else "COMPANION_METADATA_ONLY_OK no-light"),(r.returncode,r.stdout,r.stderr)
            else:
                assert r.returncode==6,(r.returncode,r.stdout,r.stderr)
                if expected:assert expected in r.stderr,(expected,r.stderr)
        initial_base=inventory(o.parent);companion_invoke(marker2,valid);assert not external.exists();assert inventory(o)=={k[len("output/"):]:v for k,v in initial_base.items() if k.startswith("output/")}
        with_light=copy.deepcopy(valid);with_light["face_light_profile"]={"path":str(external/"light.json"),"sha256":sha(b"separate artist light"),"size_bytes":1};companion_invoke(marker2,with_light);assert not external.exists()
        s.unlink();companion_invoke(marker2,valid);invoke(m,"verify",False,"canonical regular single-link");cases.append("companion metadata-only all external refs absent")
        def companion_bad(label,change,expected):
            doc2=copy.deepcopy(valid);change(doc2);companion_invoke(marker2,doc2,False,expected);cases.append("companion "+label)
        companion_bad("wrong base marker",lambda v:v["base"].update(marker_sha256="0"*64),"differs from exact")
        companion_bad("wrong base source",lambda v:v["base"].update(source_sha256="0"*64),"differs from exact")
        companion_bad("wrong selection",lambda v:v["base"].update(selection_sha256="0"*64),"differs from exact")
        companion_bad("wrong witness",lambda v:v["base"].update(measured_witness_sha256="0"*64),"differs from exact")
        companion_bad("wrong exact unmarked GLB",lambda v:v["base"].update(glb_sha256="0"*64),"differs from exact")
        companion_bad("wrong evaluated Skin",lambda v:v["base"].update(evaluated_skin_sha256="0"*64),"differs from exact")
        companion_bad("wrong Skin name",lambda v:v.update(skin_material="foreign"),"differs from exact selected base Skin")
        companion_bad("bad indexed mask digest",lambda v:v.update(geometry_mask_sha256="bad"),"lowercase companion digest")
        companion_bad("unknown schema",lambda v:v.update(schema="face-atlas"),"Unsupported artist-face")
        companion_bad("extra atlas field",lambda v:v.update(atlas=True),"Unexpected or missing")
        companion_bad("fake reviewed",lambda v:v.update(native_verified=True),"must remain unsigned")
        companion_bad("missing scalar role",lambda v:v["scalar_dependencies"].pop("cold_receipt"),"role inventory")
        companion_bad("same original source bytes",lambda v:v["scalar_dependencies"]["authored_source"].update(sha256=base["source_sha256"]),"distinct derivative")
        companion_bad("same unmarked GLB bytes",lambda v:v["scalar_dependencies"]["marked_glb"].update(sha256=base["glb_sha256"]),"must differ")
        companion_bad("same author/cold receipt",lambda v:v["scalar_dependencies"]["cold_receipt"].update(sha256=v["scalar_dependencies"]["author_receipt"]["sha256"]),"must be distinct")
        companion_bad("relative dep path",lambda v:v["scalar_dependencies"]["raw_point"].update(path="raw.json"),"canonical-form")
        companion_bad("non-normal dep path",lambda v:v["scalar_dependencies"]["raw_point"].update(path=str(external)+"/../raw.json"),"canonical-form")
        companion_bad("duplicate dep alias",lambda v:v["scalar_dependencies"]["raw_point"].update(path=v["scalar_dependencies"]["declaration"]["path"]),"aliases another path")
        companion_bad("base inventory alias",lambda v:v["scalar_dependencies"]["marked_glb"].update(path=str(o/"inspection.glb")),"aliases another path")
        companion_bad("declared oversize",lambda v:v["scalar_dependencies"]["raw_point"].update(size_bytes=16*1024*1024+1),"byte budget")
        companion_bad("invalid profile extension",lambda v:v.update(face_light_profile=dict(with_light["face_light_profile"],path=str(external/"light.blend"))),"canonical-form")
        companion_bad("profile alias",lambda v:v.update(face_light_profile=dict(with_light["face_light_profile"],path=v["scalar_dependencies"]["raw_point"]["path"])),"profile alias")
        companion_bad("profile size",lambda v:v.update(face_light_profile=dict(with_light["face_light_profile"],size_bytes=16385)),"byte budget")
        companion_invoke(marker2,valid,False,"marker digest mismatch",pin="0"*64);cases.append("companion wrong marker pin")
        raw=canonical(valid);marker2.write_bytes(raw[:-1]+b',"unsigned":true}');companion_invoke(marker2,None,False,"Duplicate companion JSON");cases.append("companion duplicate member")
        # Explicit companion cannot live inside the strict base inventory.
        within=o/"artist-face-companion.json";companion_invoke(within,valid,False,"outside exact unmarked base");within.unlink();cases.append("companion v1 inventory insertion refused")
        # A successful metadata check has never loaded/created dependency data.
        assert not external.exists();companion_invoke(marker2,valid)
        print(json.dumps({"native_decoder_and_explicit_hash_closure":True,"metadata_only":True,"abstract_source_token_only":True,
                          "blender_execution":False,"art_accepted":False,"stageable":False,"negative_cases":cases},sort_keys=True))

if __name__=="__main__":
    assert len(sys.argv)==3
    run(*(Path(p).resolve() for p in sys.argv[1:]))
