"""Explicit artist-evaluated Skin POINT scalar derivative. No inferred mask."""
import copy,json,math,struct
from static_inspection_request import canonical,need,pin,sha,ROLES,label
from static_inspection_export import encode
from static_inspection_raw_check import raw_check
SCHEMA="fate.static-inspection.skin-ownership.v1"
ATTRIBUTE="_FATE_FACE_OWNERSHIP"
def f32(x):return struct.unpack("<f",struct.pack("<f",x))[0]
def validate_table(table,w,mask,expected_table_sha,expected_witness_sha,expected_mask_sha):
    need(type(table)is dict and set(table)=={"schema","source_sha256","authored_source_sha256","evaluated_l2_sha256","mask_sha256","witness_sha256","attribute","authored_attribute","rows"},"exact ownership table schema")
    need(all(pin(p) for p in (expected_table_sha,expected_witness_sha,expected_mask_sha,table["authored_source_sha256"])) and sha(canonical(table))==expected_table_sha and sha(canonical(w))==expected_witness_sha and sha(canonical(mask))==expected_mask_sha,"exact independent ownership/source pins")
    need(table["schema"]==SCHEMA and table["attribute"]==ATTRIBUTE and label(table["authored_attribute"]) and table["source_sha256"]==w["source_sha256"]==mask["source_sha256"] and table["evaluated_l2_sha256"]==w["evaluated_l2_sha256"]==mask["evaluated_l2_sha256"] and table["mask_sha256"]==w["mask_sha256"]==expected_mask_sha and table["witness_sha256"]==expected_witness_sha,"exact measured geometry/selection and authored source binding")
    need([s["role"] for s in w["surfaces"]]==list(ROLES) and [t["triangle"] for t in w["surfaces"][0]["triangles"]]==mask["skin_triangles"] and all([t["triangle"] for t in s["triangles"]]==list(range(s["source_triangle_count"])) for s in w["surfaces"][1:]),"exact skin selection/complete eyes")
    expected={c["vertex"] for t in w["surfaces"][0]["triangles"] for c in t["corners"]}
    rows=table["rows"];need(type(rows)is list and 0<len(rows)==len(expected)<=500000,"exact complete referenced Skin source vertex count")
    values={};last=-1
    for row in rows:
        need(type(row)is list and len(row)==2,"source POINT scalar row")
        i,v=row
        need(type(i)is int and i>last and i in expected and type(v) in (int,float) and math.isfinite(v) and 0<=v<=1 and f32(v)==v,"sorted exact finite authored FLOAT POINT value")
        values[i]=v;last=i
    need(set(values)==expected,"no missing or unused source vertex scalar")
    need(0 in values.values() and 1 in values.values() and any(.05<=v<=.95 for v in values.values()),"explicit authored zero/full/interior ownership controls")
    return values
def derive_ownership(original,w,mask,images,table,expected_original_sha,expected_witness_sha,expected_mask_sha,expected_table_sha):
    need(type(original)is bytes and 28<=len(original)<=128*1024*1024 and pin(expected_original_sha) and sha(original)==expected_original_sha,"exact original raw GLB pin")
    values=validate_table(table,w,mask,expected_table_sha,expected_witness_sha,expected_mask_sha)
    raw_check(original,w,images) # default refuses any already marked GLB
    jlen=struct.unpack_from("<I",original,12)[0];d=json.loads(original[20:20+jlen]);blob=original[28+jlen:]
    need("samplers" not in d,"ownership currently only unmodified original, not derived atlas")
    face=d["meshes"][0]["primitives"][0]
    def view(i):
        a=d["accessors"][i];v=d["bufferViews"][a["bufferView"]]
        return blob[v["byteOffset"]:v["byteOffset"]+v["byteLength"]]
    index=[q[0] for q in struct.iter_unpack("<I",view(face["indices"]))]
    count=d["accessors"][face["attributes"]["POSITION"]]["count"]
    assigned={};at=0
    for t in w["surfaces"][0]["triangles"]:
        for k in ((0,2,1) if w["surfaces"][0]["mirrored"] else (0,1,2)):
            j=index[at];at+=1;v=values[t["corners"][k]["vertex"]]
            need(assigned.setdefault(j,v)==v,"same actual indexed vertex must have same authored source scalar")
    need(at==len(index) and set(assigned)==set(range(count)),"full original indexed Skin vertices")
    ordered=[assigned[i] for i in range(count)]
    doc=copy.deepcopy(d);b=bytearray(blob);need(len(b)%4==0,"original padded BIN")
    new_view=len(doc["bufferViews"]);new_accessor=len(doc["accessors"])
    stream=b"".join(struct.pack("<f",x) for x in ordered)
    doc["bufferViews"].append({"buffer":0,"byteOffset":len(b),"byteLength":len(stream),"target":34962})
    doc["accessors"].append({"bufferView":new_view,"componentType":5126,"count":count,"type":"SCALAR","min":[min(ordered)],"max":[max(ordered)]})
    doc["meshes"][0]["primitives"][0]["attributes"][ATTRIBUTE]=new_accessor;b.extend(stream);doc["buffers"]=[{"byteLength":len(b)}]
    derived=encode(doc,b);need(len(derived)<=128*1024*1024,"derived GLB native budget")
    n=struct.unpack_from("<I",derived,12)[0];actual=json.loads(derived[20:20+n]);actual_bin=derived[28+n:]
    need(actual_bin[:len(blob)]==blob and actual_bin[len(blob):]==stream,"original complete BIN unchanged; appended scalar stream only")
    stripped=copy.deepcopy(actual);stripped["bufferViews"].pop();stripped["accessors"].pop();stripped["meshes"][0]["primitives"][0]["attributes"].pop(ATTRIBUTE);stripped["buffers"]=d["buffers"]
    need(stripped==d,"original exact JSON except scalar attribute/accessor/view")
    proof=raw_check(derived,w,images,skin_ownership=values)
    return derived,{"schema":"fate.static-inspection.skin-ownership-derivative.v1","original_glb_sha256":expected_original_sha,"measured_witness_sha256":expected_witness_sha,"mask_sha256":expected_mask_sha,"authored_table_sha256":expected_table_sha,"authored_source_sha256":table["authored_source_sha256"],"derived_glb_sha256":sha(derived),"original_bin_exact":True,"actual_raw_proof":proof,"native_verified":False,"stageable":False,"art_accepted":False}
