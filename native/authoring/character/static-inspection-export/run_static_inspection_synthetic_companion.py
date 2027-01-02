"""Actual abstract real DCC companion closure; no native verification here."""
import json,stat,sys,struct
from collections import Counter
from pathlib import Path
from static_inspection_request import canonical,sha,need,exclusive,regular
from static_inspection_artist_revision import publish_revision
from static_inspection_face_ownership import derive_ownership,validate_table
from static_inspection_raw_check import raw_check
from static_inspection_face_companion_writer import publish_companion
from run_static_inspection_synthetic import invoke
def inventory(p):return {q.name:sha(q.read_bytes()) for q in p.iterdir()}
def front_source_witness(raw,frame):
    """Actual raw source normal/camera visibility prerequisite, not raster proof."""
    n=struct.unpack_from("<I",raw,12)[0];d=json.loads(raw[20:20+n]);blob=raw[28+n:]
    p=d["meshes"][0]["primitives"][0]
    def stream(attr,fmt):
        a=d["accessors"][p["attributes"][attr]];v=d["bufferViews"][a["bufferView"]]
        return list(struct.iter_unpack(fmt,blob[v["byteOffset"]:v["byteOffset"]+v["byteLength"]]))
    pos=stream("POSITION","<3f");normal=stream("NORMAL","<3f");scalar=stream("_FATE_FACE_OWNERSHIP","<f")
    need(frame["front"]=="+z" and len(pos)==len(normal)==len(scalar),"actual front frame and scalar/geometry streams")
    eye=list(frame["pivot"]);eye[2]+=frame["radius"]
    counts={"core_total":0,"core_front_facing":0,"positive_front_facing":0,"zero_front_facing":0}
    for v,n,(w,) in zip(pos,normal,scalar,strict=True):
        facing=sum(a*(b-c) for a,b,c in zip(n,eye,v))>0 and n[2]>.9
        if w==1:counts["core_total"]+=1;counts["core_front_facing"]+=int(facing)
        if w>0:counts["positive_front_facing"]+=int(facing)
        if w==0:counts["zero_front_facing"]+=int(facing)
    need(counts["core_front_facing"]>=16 and counts["positive_front_facing"]>=16 and counts["zero_front_facing"]>=16,"actual abstract source front-facing core/positive/zero support; no raster claimed")
    return counts

def closed_source_witness(raw,frame,w,mask):
    """Actual selected source shell topology and rear zero; not raster proof."""
    skin=w["surfaces"][0];triangles=skin["triangles"]
    need(skin["role"]=="Skin" and skin["source_triangle_count"]==49152
         and mask["skin_triangles"]==list(range(49152)) and len(triangles)==49152,
         "actual complete six-side selected L2 shell")
    edges=Counter();vertices=set()
    for t in triangles:
        vv=[c["vertex"] for c in t["corners"]];vertices.update(vv)
        edges.update(tuple(sorted((a,b))) for a,b in zip(vv,vv[1:]+vv[:1]))
    need(all(n==2 for n in edges.values()) and len(vertices)-len(edges)+len(triangles)==2,
         "actual closed manifold source-edge incidence and Euler 2")
    n=struct.unpack_from("<I",raw,12)[0];d=json.loads(raw[20:20+n]);blob=raw[28+n:]
    p=d["meshes"][0]["primitives"][0]
    def stream(attr,fmt):
        a=d["accessors"][p["attributes"][attr]];v=d["bufferViews"][a["bufferView"]]
        return list(struct.iter_unpack(fmt,blob[v["byteOffset"]:v["byteOffset"]+v["byteLength"]]))
    pos=stream("POSITION","<3f");normal=stream("NORMAL","<3f");scalar=stream("_FATE_FACE_OWNERSHIP","<f")
    eye=list(frame["pivot"]);eye[2]-=frame["radius"]
    rear=[w for v,n,(w,) in zip(pos,normal,scalar,strict=True)
          if n[2]<-.9 and sum(a*(b-c) for a,b,c in zip(n,eye,v))>0]
    need(len(rear)>=16 and all(w==0 for w in rear),"actual rear-facing source support exact zero")
    return {"source_vertices":len(vertices),"source_edges":len(edges),"source_triangles":len(triangles),
            "source_euler":2,"rear_facing_zero_indexed_vertices":len(rear)}

def run(b,o,*,front=False,closed=False):
    need(not closed or front,"closed-shell variant requires front")
    b,o=map(Path,(b,o));need(b.is_absolute() and b.resolve()==b and b.is_file() and o.is_absolute() and o.resolve()==o and not o.exists(),"canonical binary/fresh root")
    o.mkdir(mode=0o700);need(stat.S_IMODE(o.stat().st_mode)==0o700,"private actual fixture")
    h=Path(__file__).resolve().parent;script=h/"static_inspection_synthetic_companion_blender.py";src=o/"source";base=o/"base";author=o/"author";cold=o/"cold";der=o/"derivative";comp=o/"companion"
    need(invoke(b,script,["create-closed-front" if closed else ("create-front" if front else "create"),src],o/"create.log")==0,"actual abstract neutral source")
    sr=json.loads((src/"source-receipt.json").read_bytes());si=inventory(src);srp=si["source-receipt.json"];s=src/"abstract-companion-base.blend";q=src/"request.json"
    need(si[s.name]==sr["source_sha256"] and si[q.name]==sr["request_sha256"],"actual source receipt pins")
    need(invoke(b,h/"static_inspection_child.py",[s,q,base,sr["request_sha256"]],o/"base-cold.log")==0,"actual base cold export")
    marker=base/"artist-revision.json";mp=publish_revision(s,q,sr["request_sha256"],base,sr["frame"]);bi=inventory(base)
    bm=json.loads(marker.read_bytes());receipt=json.loads((base/"receipt.json").read_bytes())
    need(invoke(b,script,["author-closed" if closed else "author",marker,mp,srp,author],o/"author.log")==0,"actual separate authored POINT source")
    ap=author/"authored-companion.blend";ar=json.loads((author/"capture-receipt.json").read_bytes());ai=inventory(author)
    need(ai[ap.name]==ar["authored_source_sha256"],"actual authored source exact pin")
    need(invoke(b,script,["cold-closed" if closed else "cold",marker,mp,srp,cold,ap,ar["authored_source_sha256"]],o/"cold-field.log")==0,"actual independent authored cold field")
    ci=inventory(cold);cr=json.loads((cold/"capture-receipt.json").read_bytes())
    need(ar["mode"]=="author" and cr["mode"]=="cold" and ar["cold_verified"] is False and cr["cold_verified"] is True and {k:v for k,v in ar.items() if k not in ("mode","cold_verified")}=={k:v for k,v in cr.items() if k not in ("mode","cold_verified")},"actual independent author/cold receipts exact")
    for n in ("raw-point.json","evaluated-values.json","evaluated-parent-rows.json"):need((author/n).read_bytes()==(cold/n).read_bytes(),"actual independent author/cold full source arrays byte-identical")
    w=json.loads((base/"measured.json").read_bytes());mask=json.loads((base/"selection.json").read_bytes());original=(base/"inspection.glb").read_bytes();table=json.loads((cold/"selected-table.json").read_bytes())
    images={r:(src/(name+".png")).read_bytes() for r,name in (("Skin","AbstractCompanionSkinPigment"),("LeftEye","AbstractCompanionLeftPigment"),("RightEye","AbstractCompanionRightPigment"))}
    wh=bm["files"]["measured.json"]["sha256"];mh=bm["files"]["selection.json"]["sha256"];th=ci["selected-table.json"]
    raw,dr=derive_ownership(original,w,mask,images,table,bm["files"]["inspection.glb"]["sha256"],wh,mh,th)
    der.mkdir(mode=0o700);marked=der/"marked.glb";exclusive(marked,raw);actual=marked.read_bytes()
    need(actual==raw and sha(actual)==dr["derived_glb_sha256"],"actual marked disk bytes")
    proof=raw_check(actual,w,images,skin_ownership=validate_table(table,w,mask,th,wh,mh));need(proof==dr["actual_raw_proof"],"actual independent raw scalar closure")
    g=cr["graph_policy"];counts={k:g[k] for k in ("selected_vertices","zero_vertices","core_vertices","transition_vertices","excluded_zero_corners")}
    splits=proof["Skin"]["actual_unique_vertices"]-proof["Skin"]["ownership_source_vertices"]
    need(splits>0 and counts["excluded_zero_corners"]>0,"positive actual split and protected full-source exclusion")
    dp=der/"derivative-receipt.json";exclusive(dp,canonical({"kind":"actual private technical reference scalar derivative, not artist model","author_receipt_sha256":ai["capture-receipt.json"],"cold_receipt_sha256":ci["capture-receipt.json"],"actual_full_field_sha256":ci["evaluated-values.json"],"actual_full_parent_sha256":ci["evaluated-parent-rows.json"],"independent_selected_counts":counts,"actual_skin_split_vertices":splits,"derivative":dr,"source_unchanged":True,"native_verified":False,"stageable":False,"art_accepted":False}))
    di=inventory(der);comp.mkdir(mode=0o700)
    paths={"authored_source":ap,"raw_inventory":src/"raw-inventory.json","raw_proposal":src/"raw-proposal.json","declaration":src/"declaration.json","raw_point":cold/"raw-point.json","evaluated_values":cold/"evaluated-values.json","evaluated_parent_rows":cold/"evaluated-parent-rows.json","author_receipt":author/"capture-receipt.json","cold_receipt":cold/"capture-receipt.json","selected_table":cold/"selected-table.json","derivative_receipt":dp,"marked_glb":marked}
    cp=publish_companion(marker,mp,paths,comp,light=None);cm=json.loads((comp/"artist-face-companion.json").read_bytes())
    need(cm["face_light_profile"] is None and cm["base"]["marker_sha256"]==mp and cm["scalar_dependencies"]["marked_glb"]["sha256"]==dr["derived_glb_sha256"] and all(cm[k] is False for k in ("native_verified","stageable","art_accepted")) and cm["unsigned"] is True,"actual separate companion marker")
    need(inventory(src)==si and inventory(base)==bi and inventory(author)==ai and inventory(cold)==ci and inventory(der)==di,"all actual base/authored/capture/derivative inventories unchanged")
    exclusive(o/"actual-summary.json",canonical({"base_marker_sha256":mp,"companion_marker_sha256":cp,"authored_source_sha256":ar["authored_source_sha256"],"marked_glb_sha256":dr["derived_glb_sha256"],"geometry_mask_sha256":cm["geometry_mask_sha256"],"actual_counts":counts,"actual_skin_split_vertices":splits,"source_inventories_unchanged":True,"foreground_verified":False,"native_verified":False}))
    print("ACTUAL ABSTRACT COMPANION PASS",cp,json.dumps(counts,sort_keys=True),"split",splits)
    if front:
        # Separate actual explicit technical +Z key for newly authored front
        # source, never change original no-light marker or geometry.
        source_facing=front_source_witness(actual,bm["frame"])
        if closed:source_facing.update(closed_source_witness(actual,bm["frame"],w,mask))
        profile_dir=o/"light-profile";light_comp=o/"light-companion"
        profile_dir.mkdir(mode=0o700);light_comp.mkdir(mode=0o700)
        profile={"schema":"fate.static-inspection.face-light.v1","asset_sha256":dr["derived_glb_sha256"],"geometry_mask_sha256":cm["geometry_mask_sha256"],"skin_material":cm["skin_material"],"ramp_policy":"existing_skin_ramp","key_space":"actor","direction":[0,0,1],"tint_linear":[.70,1,.80]}
        p=profile_dir/"face-light-profile.json";pb=canonical(profile);exclusive(p,pb);ph=sha(pb)
        prior=(comp/"artist-face-companion.json").read_bytes()
        lp=publish_companion(marker,mp,paths,light_comp,light=(p,ph))
        actual=(light_comp/"artist-face-companion.json").read_bytes();expected=dict(cm,face_light_profile={"path":str(p),"sha256":ph,"size_bytes":len(pb)})
        need(sha(actual)==lp and json.loads(actual)==expected and p.read_bytes()==pb and (comp/"artist-face-companion.json").read_bytes()==prior,"actual explicit front light variant only profile changed")
        need(inventory(src)==si and inventory(base)==bi and inventory(author)==ai and inventory(cold)==ci and inventory(der)==di,"all original front no-light source/field/derivative unchanged")
        exclusive(o/"actual-front-light-summary.json",canonical({"base_marker_sha256":mp,"no_light_companion_sha256":cp,"light_companion_sha256":lp,"profile_sha256":ph,"marked_glb_sha256":dr["derived_glb_sha256"],"geometry_mask_sha256":cm["geometry_mask_sha256"],"front_fixture":True,"actual_front_source_facing":source_facing,"only_profile_reference_changed":True,"source_inventories_unchanged":True,"native_verified":False,"stageable":False,"art_accepted":False}))
        print("ACTUAL ABSTRACT FRONT OPTIONAL FACE LIGHT",lp,ph,flush=True)
def main():
    need(len(sys.argv)==3,"explicit trusted Blender binary/fresh root")
    run(*sys.argv[1:])
if __name__=="__main__":main()
