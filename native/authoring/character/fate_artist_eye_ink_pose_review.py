"""Draft-only shape-key pose replay for a separately reviewed neutral EyeInk.
No source mutation, binding generation, new shape key, or runtime admission.
"""
import math
import bpy
from mathutils import Vector
from mathutils.bvhtree import BVHTree
try:
    from . import fate_artist_eye_ink_attachment as ink
except ImportError:
    import fate_artist_eye_ink_attachment as ink
need=ink.need
KIND="fate.artist.eye-ink-pose-review.v1"
SAMPLES=tuple(i/8 for i in range(9))
# Same explicit scope as eyelid review; no certification between samples.
MIN_AREA_RATIO=ink.eyelid.MIN_AREA_RATIO

def tri_rows(mesh):
    mesh.calc_loop_triangles()
    return [{"parent":q.polygon_index,"vertices":list(q.vertices),"loops":list(q.loops)} for q in mesh.loop_triangles]

def uv_rows(mesh):
    return {l.name:{"active_render":bool(l.active_render),"rows":[[float(x) for x in q.uv] for q in l.data]} for l in mesh.uv_layers}

def points(obj,mesh):
    p=[obj.matrix_world@v.co for v in mesh.vertices]
    need(p and all(ink.finite(float(x)) and abs(x)<=10000 for q in p for x in q),"Nonfinite or excessive evaluated geometry")
    return p

def normal_rows(V,T):
    return [(V[b]-V[a]).cross(V[c]-V[a]) for a,b,c in T]

def self_pairs(tree,T):
    return sum(1 for a,b in tree.overlap(tree) if a<b and not set(T[a])&set(T[b]))

def poses(skin,strip,record,key_name,scene,eye_proxies=None):
    """Evaluate 9 exact isolated actual Blender shape-key samples.
    Open retopo requires existing bilateral closure+proxy review; closed rim
    remains generic pose-only draft and is never a verified blink."""
    need(scene==bpy.context.scene and skin.name in scene.objects and strip.name in scene.objects,
         "Explicit source owners must be in current review scene")
    base=(ink.snapshot(skin),ink.snapshot(strip,True))
    _,neutral=ink.require_review(skin,strip,record)
    m=skin.data;ks=m.shape_keys
    need(ks and ks.use_relative and not ks.animation_data and all(len(p.vertices)==3 for p in m.polygons),
         "Stage2 requires exact triangulated neutral skin with explicit relative keys")
    basis=ks.reference_key;k=ks.key_blocks.get(key_name)
    need(k and k!=basis and k.relative_key==basis and not k.vertex_group and not k.mute and k.slider_min<=0<=1<=k.slider_max,
         "Choose one direct unmasked unmuted Basis-relative 0..1 authored pose key")
    need(all(tuple(a.co)==tuple(b.co) for a,b in zip(m.vertices,basis.data)),"Raw skin and Basis mismatch")
    need(all(abs(q.value)<1e-9 for q in ks.key_blocks),"All source keys must be neutral")
    need(any((a.co-b.co).length>1e-7 for a,b in zip(basis.data,k.data)),"Pose key has no actual displacement")
    scope=record["band"]["mode"]; blink=None
    if scope=="OPEN_RETOPO_DRAFT":
        need(isinstance(eye_proxies,(list,tuple)) and len(eye_proxies)==2,"Open draft requires explicit bilateral existing blink proxy review")
        wit=ink.retopo.audit(skin)
        need(ink.canonical(wit)==record["band"]["open_retopo_witness_sha256"],"Open retopology witness stale")
        blink=ink.eyelid.review(skin,wit,key_name,*eye_proxies)
    else:
        need(scope=="CLOSED_RIM_DRAFT" and eye_proxies is None,"Closed rim is generic pose-only draft; no open blink eligibility")
    skin_rows=tri_rows(m); skin_uv=uv_rows(m); T=[tuple(x["vertices"]) for x in skin_rows]
    rest=points(skin,m);target=[skin.matrix_world@v.co for v in k.data]
    N0=normal_rows(rest,T)
    need(all(n.length>1e-12 for n in N0),"Neutral skin triangle degenerate")
    anchors=record["attachments"];strip0=[Vector(x["reconstructed_world"]) for x in anchors]
    strip_rows=tri_rows(strip.data);strip_T=[tuple(x["vertices"]) for x in strip_rows]
    # Only fixed strip triangles; no arbitrary posed quad diagonal changes.
    need(all(len(p.vertices)==3 for p in strip.data.polygons),"Stage2 requires an explicit triangulated artist strip; do not silently rebind a quad")
    sn0=normal_rows(strip0,strip_T);need(all(n.length>1e-12 for n in sn0),"Neutral strip degenerate")
    tmp=skin.copy();tmp.data=m.copy();tmp.name="Fate EyeInk Pose Review Transient"
    md=tmp.data;keycopy=md.shape_keys
    try:
        need(keycopy and keycopy!=ks and keycopy.key_blocks.get(key_name),"No independent pose key datablock copy")
        scene.collection.objects.link(tmp)
        # The clone may share materials, but only its independent key values are changed.
        samples=[]
        for val in SAMPLES:
            keycopy.key_blocks[key_name].value=val
            bpy.context.view_layer.update()
            ev=tmp.evaluated_get(bpy.context.evaluated_depsgraph_get());em=ev.to_mesh()
            try:
                V=points(ev,em)
                need(tri_rows(em)==skin_rows and uv_rows(em)==skin_uv and len(V)==len(rest),"Actual evaluated skin topology/UV differs from neutral fixed witness")
                delta=max((a-b.lerp(c,val)).length for a,b,c in zip(V,rest,target))
                need(delta<=1e-6,"Actual shape-key sample differs from direct authored interpolation")
                ns=normal_rows(V,T)
                ratios=[n.length/a.length for n,a in zip(ns,N0)]
                dots=[n.normalized().dot(a.normalized()) if n.length>1e-12 else -1 for n,a in zip(ns,N0)]
                posed_skin=BVHTree.FromPolygons(V,T,all_triangles=True)
                skin_self=self_pairs(posed_skin,T)
                Q=[]; normals=[]; anchor_fail=[]
                for a in anchors:
                    tr=a["triangle"];ids=tr["ordered_vertices"];p,b,c=[V[i] for i in ids]
                    n=(b-p).cross(c-p)
                    if n.length<=1e-12:
                        anchor_fail.append(a["strip_vertex"]);continue
                    n.normalize();h=a["positive_normal_lift_m"]
                    if a["kind"]=="SKIN":
                        x,y,z=a["barycentric"];q=p*x+b*y+c*z
                    else:
                        i,j=a["margin_edge"];A,B=V[i],V[j];e=B-A;over=a["margin_overhang_m"]
                        if e.length<=1e-7 or over>min(ink.MARGIN_MAX,e.length*.5):
                            anchor_fail.append(a["strip_vertex"]);continue
                        q=A+e*a["margin_edge_t"];t=e.normalized()
                        third=next(u for u in ids if u not in (i,j));m0=V[third]-q
                        outward=m0-t*m0.dot(t)-n*m0.dot(n)
                        if outward.length<=1e-7:
                            anchor_fail.append(a["strip_vertex"]);continue
                        q=q-outward.normalized()*over
                    Q.append(q+n*h);normals.append(n)
                row={"sample":val,"actual_skin_world_rows_sha256":ink.canonical(ink.frows(V)),
                     "actual_interpolation_max_error_m":float(delta),"skin_min_area_ratio":float(min(ratios)),
                     "skin_min_orientation_dot":float(min(dots)),"skin_nonadjacent_self_pairs":skin_self,
                     "degenerate_or_invalid_anchor_vertices":anchor_fail,"rebuilt_posed_strip":None}
                if not anchor_fail:
                    pm=ink.reconstructed_mesh(strip,Q)
                    try:
                        W=points(strip,pm);rows=tri_rows(pm);need(rows==strip_rows and uv_rows(pm)==uv_rows(strip.data),"Rebuilt strip topology/UV stale")
                        n1=normal_rows(W,strip_T);ds=[];ar=[];UV=[];uv=pm.uv_layers.active
                        for t,n,a,lt in zip(strip_T,n1,sn0,pm.loop_triangles):
                            N=sum((normals[i] for i in t),Vector())
                            ds.append(n.normalized().dot(N.normalized()) if n.length>1e-12 and N.length>1e-8 else -1.)
                            ar.append(n.length/a.length)
                            u=[tuple(uv.data[i].uv) for i in lt.loops]
                            need(ink.ep.signed_area(u)>1e-10,"Posed strip UV reversed");UV.append(u)
                        ink.ep.nonoverlap(UV,1e-10,"Posed artist strip UV")
                        tree=BVHTree.FromPolygons(W,strip_T,all_triangles=True)
                        pairs=len(tree.overlap(posed_skin));ss=self_pairs(tree,strip_T)
                        residual=max((a-b).length for a,b in zip(Q,W))
                        row["rebuilt_posed_strip"]={"actual_world_rows_sha256":ink.canonical(ink.frows(W)),
                            "min_area_m2":float(min(n.length*.5 for n in n1)),"min_area_ratio":float(min(ar)),
                            "min_support_orientation_dot":float(min(ds)),"full_posed_skin_contact_pairs":pairs,
                            "nonadjacent_strip_self_pairs":ss,"storage_residual_m":float(residual)}
                        row["strip_pass"]=min(ar)>=MIN_AREA_RATIO and min(n.length*.5 for n in n1)>1e-12 and min(ds)>0 and pairs==0 and ss==0 and residual<=ink.RECON
                    finally:bpy.data.meshes.remove(pm)
                else:row["strip_pass"]=False
                row["pose_geometry_pass"]=min(ratios)>=MIN_AREA_RATIO and min(dots)>0 and skin_self==0 and row["strip_pass"]
                samples.append(row)
            finally:ev.to_mesh_clear()
        return {"schema":KIND,"neutral_attachment_sha256":ink.canonical(record),"exact_neutral_dual_geometry_review":neutral,
                "explicit_skin_key":key_name,"skin_pose_metadata_sha256":base[0]["pose_metadata_sha256"],
                "scope":scope,"source_only_closed_rim_pose":scope=="CLOSED_RIM_DRAFT",
                "existing_open_blink_proxy_review":blink,"actual_samples":samples,
                "sampled_pose_geometry_pass":all(s["pose_geometry_pass"] for s in samples),
                "continuous_motion_reviewed":False,"posed_raw_artist_strip_reviewed":False,
                "posed_rebuilt_strip_only":True,"material_alpha_coverage_reviewed":False,
                "rig_verified":False,"art_accepted":False,"native_signed":False}
    finally:
        bpy.data.objects.remove(tmp,do_unlink=True)
        if md.users==0:bpy.data.meshes.remove(md)
        bpy.context.view_layer.update()
        need((ink.snapshot(skin),ink.snapshot(strip,True))==base,"Source changed during isolated actual pose replay")

def require_review(*args,**kwargs):
    result=poses(*args,**kwargs)
    need(result["sampled_pose_geometry_pass"],"Actual sampled posed EyeInk/skin strict geometry failed")
    return result
