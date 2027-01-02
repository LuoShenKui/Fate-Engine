"""Standard human partial operator evidence, never a rig plan/admission."""
from standard_neutral_rig_contract import need,keys,SHA,vector,anchor_point,norm,sub,dot
SCHEMA="fate.artist.standard-neutral-partial-landmarks.v1"
ROLES=("pelvis","cervical","shoulder.L","elbow.L","wrist.L","shoulder.R","elbow.R","wrist.R")
def validate(doc,source_sha,witness_sha,evaluated_sha,meshes):
    keys(doc,("schema","source_sha256","source_witness_sha256","evaluated_neutral_sha256","records","missing_roles","stageable"))
    need(doc["schema"]==SCHEMA and doc["source_sha256"]==source_sha and doc["source_witness_sha256"]==witness_sha and
         doc["evaluated_neutral_sha256"]==evaluated_sha and SHA.fullmatch(evaluated_sha) and SHA.fullmatch(source_sha) and SHA.fullmatch(witness_sha) and doc["stageable"] is False,"Exact unreviewed partial source binding")
    records=doc["records"];need(type(records)is list and len(records)<=len(ROLES),"Partial role budget")
    out={}
    for row in records:
        keys(row,("role","position_m","anchor","roll_axis_unit","operator_confirmed"))
        role=row["role"];need(role in ROLES and role not in out and row["operator_confirmed"] is True,"Explicit unique artist-confirmed role")
        p=vector(row["position_m"]);axis=vector(row["roll_axis_unit"],1.)
        need(abs(norm(axis)-1)<=1e-6,"Explicit unit roll axis required")
        domain,point=anchor_point(row["anchor"],meshes)
        need(domain=="body" and norm(sub(p,point))<=.25,"Actual body anchor proximity; anatomy not inferred")
        need(all(norm(sub(p,q[0]))>1e-5 for q in out.values()),"Distinct partial landmark positions")
        out[role]=(p,axis)
    need(doc["missing_roles"]==[r for r in ROLES if r not in out],"Missing roles retained explicitly")
    for side in ("L","R"):
        for a,b in (("shoulder","elbow"),("elbow","wrist")):
            k=a+"."+side;l=b+"."+side
            if k in out and l in out:
                d=sub(out[l][0],out[k][0]);length=norm(d)
                need(length>1e-5 and abs(dot(out[k][1],d)/length)<=1e-5,"Authored outgoing chain roll must be perpendicular")
    return out
