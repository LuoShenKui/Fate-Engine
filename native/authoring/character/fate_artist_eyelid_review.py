"""Review explicit artist eyelid pairs and actual relative Blink source poses.

No shape generation, inferred pairing, old topology transfer, GLB export or
native/signature admission. Use only a separately authored closed eyeball
collision surface per side and the original retopology witness.
"""
import bpy
import bmesh
import hashlib
import json
import math
import sys
from collections import defaultdict
from pathlib import Path
from bpy.props import EnumProperty, IntProperty
from bpy.types import Operator, Panel
from mathutils.bvhtree import BVHTree

sys.path.insert(0, str(Path(__file__).resolve().parent))
from fate_face_retopology_workbench import audit, canonical, edge, need, connected_cli_context, connected_eval, rehash_connected

PAIR = "FATE_BLINK_PAIR_"
SAMPLES = tuple(i / 8 for i in range(9))
# Ratios use actual neutral canthus distance per eye, in world space.
MIN_NEUTRAL_OPEN = .08
MAX_CLOSED_GAP = .04
MIN_AREA_RATIO = .15
MIN_ORIENTATION_DOT = 0.0
MONOTONIC_EPS = 1e-5
MIN_CLEARANCE_RATIO = 1e-4
MAX_PROXY_CENTER_RATIO = 2.0
MIN_PROXY_DIAMETER_RATIO = .5
MAX_PROXY_DIAMETER_RATIO = 3.0


def file_sha(path):
    with path.open("rb") as fh:
        return hashlib.file_digest(fh, "sha256").hexdigest()


def world_rows(obj, data):
    result = [obj.matrix_world @ v.co for v in data]
    need(all(math.isfinite(x) for v in result for x in v), "Nonfinite source position")
    return result


def eyelid_region(mesh, aperture, support):
    """Require an actual connected annulus from aperture to support ring."""
    def cycle_edges(path):
        return {edge(a, b) for a, b in zip(path, path[1:] + path[:1])}
    ap, sp = cycle_edges(aperture), cycle_edges(support)
    owners = defaultdict(list)
    face_edges = []
    for p in mesh.polygons:
        rows = list(p.vertices)
        es = cycle_edges(rows)
        face_edges.append(es)
        for e in es:
            owners[e].append(p.index)
    need(all(len(owners[e]) == 1 for e in ap) and all(len(owners[e]) == 2 for e in sp),
         "Aperture/support not an actual open/interior edge ring")
    selected = {owners[e][0] for e in ap}
    todo = list(selected)
    while todo:
        f = todo.pop()
        for e in face_edges[f] - sp:
            for n in owners[e]:
                if n not in selected:
                    selected.add(n)
                    todo.append(n)
    boundary = {e for f in selected for e in face_edges[f]
                if sum(n in selected for n in owners[e]) == 1}
    need(boundary == ap | sp, "Orbital support must actually enclose aperture without other openings")
    return selected


def pair_rows(mesh, paths, side):
    attr = mesh.attributes.get(PAIR + side)
    need(attr is not None and attr.domain == "POINT" and attr.data_type == "INT",
         "Missing explicitly marked blink pairs on side " + side)
    data = [int(q.value) for q in attr.data]
    upper, lower = paths["upper"][1:-1], paths["lower"][1:-1]
    need(upper and len(upper) == len(lower), "Review requires explicitly paired equal-count interior eyelid arcs")
    count = len(upper)
    # Each pair has one point per arc, exact inner-to-outer order, no
    # inferred pairing or old source index. No marked canthi or unrelated rows.
    expected = list(range(1, count+1))
    need([data[i] for i in upper] == expected and [data[i] for i in lower] == expected,
         "Blink pairs must explicitly cover both arcs in inner-to-outer order")
    arc_vertices=set(upper+lower)
    need(all(data[i] == 0 for i in range(len(data)) if i not in arc_vertices),
         "Blink pair markers include non-aperture vertex or canthus")
    return list(zip(upper, lower))


def closed_proxy(obj):
    need(obj and obj.type == "MESH" and not obj.modifiers and not obj.data.shape_keys
         and not obj.library and not obj.data.library and obj.mode == "OBJECT",
         "Choose explicit editable static closed eyeball collision mesh")
    need(obj.matrix_world.to_3x3().determinant() > 0, "Invalid eyeball transform orientation")
    m = obj.data
    points = world_rows(obj, m.vertices)
    m.calc_loop_triangles()
    tris = [tuple(q.vertices) for q in m.loop_triangles]
    need(points and tris and len(set(v for q in tris for v in q)) == len(points), "Loose eyeball geometry")
    owners = defaultdict(list)
    graph = defaultdict(set)
    fans = defaultdict(lambda:defaultdict(set))
    seen_tris=set()
    signed_volume = 0.
    origin = points[0]
    for a, b, c in tris:
        t=tuple(sorted((a,b,c)))
        need(t not in seen_tris,"Duplicate eyeball triangle");seen_tris.add(t)
        for v,u,w in ((a,b,c),(b,c,a),(c,a,b)):
            fans[v][u].add(w);fans[v][w].add(u)
        need((points[b]-points[a]).cross(points[c]-points[a]).length > 1e-12,
             "Degenerate eyeball triangle")
        signed_volume += (points[a]-origin).dot((points[b]-origin).cross(points[c]-origin))/6
        for u, v in ((a,b),(b,c),(c,a)):
            owners[edge(u,v)].append((u,v));graph[u].add(v);graph[v].add(u)
    need(all(len(v)==2 and v[0]==v[1][::-1] for v in owners.values()) and signed_volume > 1e-12,
         "Eyeball proxy must be closed and outward-oriented")
    seen={0};todo=[0]
    while todo:
        for n in graph[todo.pop()]:
            if n not in seen:
                seen.add(n);todo.append(n)
    need(len(seen)==len(points), "Disconnected eyeball proxy")
    for fan in fans.values():
        need(all(len(adj)==2 for adj in fan.values()),"Nonmanifold eyeball vertex")
        seed=next(iter(fan));visited={seed};queue=[seed]
        while queue:
            for n in fan[queue.pop()]:
                if n not in visited:visited.add(n);queue.append(n)
        need(len(visited)==len(fan),"Disconnected eyeball vertex fan")
    lo=[min(v[k] for v in points) for k in range(3)]
    hi=[max(v[k] for v in points) for k in range(3)]
    center=(points[0].copy())
    for k in range(3):center[k]=(lo[k]+hi[k])*.5
    return (BVHTree.FromPolygons(points, tris, all_triangles=True),center,
            {"object":obj.name,"world_aabb":[lo,hi],"diameter_m":max(b-a for a,b in zip(lo,hi)),"vertices":len(points),"triangles":len(tris),
             "world_geometry_sha256":canonical({"positions":[tuple(v) for v in points],"triangles":tris})})


def connected_static_proxy(obj):
    # New opt-in only: actual collision proxy cannot depend on shape/rig
    # evaluation, constraints, animation/drivers or parent transforms.
    need(obj and obj.type=='MESH' and obj.mode=='OBJECT' and not obj.library and not obj.data.library and obj.parent is None and not obj.constraints and not obj.animation_data and not obj.data.animation_data and not obj.modifiers and not obj.data.shape_keys,'Connected Blink requires independent static eye collision proxy (no parent, constraints, drivers, animation, modifiers or shape keys)')
    bpy.context.view_layer.update();dep=bpy.context.evaluated_depsgraph_get();ev=obj.evaluated_get(dep);m=ev.to_mesh(preserve_all_data_layers=True,depsgraph=dep)
    try:
        raw=obj.data;raw.calc_loop_triangles();m.calc_loop_triangles()
        raw_pts=[tuple(obj.matrix_world@v.co)for v in raw.vertices];eval_pts=[tuple(ev.matrix_world@v.co)for v in m.vertices]
        raw_tri=[tuple(t.vertices)for t in raw.loop_triangles];eval_tri=[tuple(t.vertices)for t in m.loop_triangles]
        raw_matrix=[tuple(r)for r in obj.matrix_world];eval_matrix=[tuple(r)for r in ev.matrix_world]
        need(raw_pts and all(math.isfinite(float(x))for row in eval_pts for x in row) and raw_pts==eval_pts and raw_tri==eval_tri and raw_matrix==eval_matrix,'Actual connected static eye proxy evaluated geometry/transform differs from raw proxy')
        return {'object':obj.name,'matrix_world_sha256':canonical(eval_matrix),'world_geometry_sha256':canonical({'positions':eval_pts,'triangles':eval_tri})}
    finally:ev.to_mesh_clear()


def review(obj, witness, blink_name, eye_l, eye_r, connected=None):
    need((connected is None)==('connected_skin_neutral' not in witness),'Explicit connected neutral review context required for connected witness')
    need(audit(obj,connected) == witness, "Current source retopology witness mismatch")
    mesh=obj.data;keys=mesh.shape_keys
    need(keys and keys.use_relative and keys.animation_data is None,
         "Explicit relative Blink key on undriven source required")
    basis=keys.reference_key
    blink=keys.key_blocks.get(blink_name)
    need(blink and blink!=basis and blink.relative_key==basis and not blink.vertex_group
         and not blink.mute and blink.slider_min<=0.<=1.<=blink.slider_max,
         "Choose direct unmasked Blink shape relative to Basis supporting 0..1")
    need(all(k.value==0. for k in keys.key_blocks if k!=basis),
         "All shape keys must be at neutral before review")
    need(all(tuple(a.co)==tuple(b.co) for a,b in zip(mesh.vertices,basis.data)),
         "Raw source vertices and Basis mismatch")
    need(eye_l and eye_r and eye_l!=eye_r and obj not in (eye_l,eye_r),
         "Choose distinct left/right eyeball collision owners")
    rest=world_rows(obj,basis.data);target=world_rows(obj,blink.data)
    mesh.calc_loop_triangles()
    all_tris=[tuple(q.vertices) for q in mesh.loop_triangles]
    data={}
    regions={}
    for side,eyeball in (("L",eye_l),("R",eye_r)):
        ap=witness["explicit_cycles"]["eye_aperture_"+side]["ordered_local_vertex_rows"]
        sp=witness["explicit_cycles"]["orbital_support_"+side]["ordered_local_vertex_rows"]
        paths=witness["eyelid_arcs"][side]
        faces=eyelid_region(mesh,ap,sp)
        regions[side]=faces
        tri=[tuple(q.vertices) for q in mesh.loop_triangles if q.polygon_index in faces]
        pairs=pair_rows(mesh,paths,side)
        canthi=(paths["upper"][0],paths["upper"][-1])
        width=(rest[canthi[0]]-rest[canthi[1]]).length
        need(width>1e-5,"Invalid neutral eye canthus width")
        needs=[(rest[a]-rest[b]).length/width for a,b in pairs]
        need(min(needs)>=MIN_NEUTRAL_OPEN, "Neutral aperture pair is already nearly closed")
        proxy_state=connected_static_proxy(eyeball) if connected is not None else None
        tree,proxy_center,proxy=closed_proxy(eyeball)
        if proxy_state is not None:
            need(proxy_state['world_geometry_sha256']==proxy['world_geometry_sha256'],'Actual connected static proxy differs from collision BVH owner')
        aperture_center=(rest[canthi[0]]+rest[canthi[1]])*.5
        other_side="R" if side=="L" else "L"
        other_path=witness["eyelid_arcs"][other_side]["upper"]
        other_center=(rest[other_path[0]]+rest[other_path[-1]])*.5
        center_distance=(proxy_center-aperture_center).length
        need(center_distance <= width*MAX_PROXY_CENTER_RATIO and
             center_distance < (proxy_center-other_center).length and
             MIN_PROXY_DIAMETER_RATIO <= proxy["diameter_m"]/width <= MAX_PROXY_DIAMETER_RATIO,
             "Declared eyeball proxy is swapped, far, or inconsistent in size with its aperture")
        proxy["center_distance_over_canthus_width"]=center_distance/width
        data[side]={"pairs":pairs,"tri":tri,"vertices":sorted(set(v for t in tri for v in t)),
                    "width":width,"previous":needs,"neutral":needs,"proxy":proxy,"tree":tree,
                    "frames":[]}
        if proxy_state is not None:data[side]['connected_proxy_object']=eyeball;data[side]['connected_proxy_state']=proxy_state
    need(not regions["L"] & regions["R"],"Orbital support regions overlap")
    # Blink-only target must not modify unrelated outside orbital patch.
    allowed=set(data["L"]["vertices"]+data["R"]["vertices"])
    need(all((a-b).length==0. for i,(a,b) in enumerate(zip(rest,target)) if i not in allowed),
         "Blink changes unrelated outside-orbital source geometry")
    need(any((a-b).length>1e-6 for a,b in zip(rest,target)), "Blink key has no actual motion")
    neutral_norm=[]
    for a,b,c in all_tris:
        n=(rest[b]-rest[a]).cross(rest[c]-rest[a])
        need(n.length>1e-12,"Degenerate neutral source triangulation")
        neutral_norm.append(n)
    shape_samples=[]
    for val in SAMPLES:
        pts=[a.lerp(b,val) for a,b in zip(rest,target)]
        min_area=float("inf");min_dot=1.
        for (a,b,c),normal in zip(all_tris,neutral_norm):
            n=(pts[b]-pts[a]).cross(pts[c]-pts[a])
            ratio=n.length/normal.length
            orient=n.normalized().dot(normal.normalized()) if n.length else -1.
            min_area=min(min_area,ratio);min_dot=min(min_dot,orient)
        need(min_area>=MIN_AREA_RATIO and min_dot>MIN_ORIENTATION_DOT,
             f"Blink source triangle compression/reversal at {val}")
        sample={"blink":val,"minimum_area_ratio":min_area,"minimum_orientation_dot":min_dot}
        if connected is not None:
            # Actual connected Shape Key + neutral Armature depsgraph sample,
            # not a guessed detached head or hidden modifier. Restore even on refusal.
            try:
                blink.value=val
                sample['actual_neutral_lbs_max_position_error_m']=connected_eval(obj,pts)
                for side,eye in data.items():
                    need(connected_static_proxy(eye['connected_proxy_object'])==eye['connected_proxy_state'],f'Actual connected eye proxy world transform/geometry changed at sample {val}, side {side}')
            finally:
                blink.value=0.;bpy.context.view_layer.update()
        shape_samples.append(sample)
        for side,s in data.items():
            width=s["width"];gaps=[(pts[a]-pts[b]).length/width for a,b in s["pairs"]]
            need(all(g<=p+MONOTONIC_EPS for g,p in zip(gaps,s["previous"])),
                 f"Blink pair reopens during closure, side {side}, sample {val}")
            if val==1.:
                need(max(gaps)<=MAX_CLOSED_GAP, f"Blink pairs fail to close, side {side}")
            s["previous"]=gaps
            eyelid=BVHTree.FromPolygons(pts,s["tri"],all_triangles=True)
            need(not eyelid.overlap(s["tree"]), f"Actual eyelid/eyeball triangle crossing, side {side}, sample {val}")
            clearance=float("inf")
            for index in s["vertices"]:
                near,normal,_,distance=s["tree"].find_nearest(pts[index])
                need(near is not None and normal is not None and distance is not None,
                     "No nearest eyeball proxy triangle")
                signed=(pts[index]-near).dot(normal)
                need(signed>=width*MIN_CLEARANCE_RATIO and distance>=width*MIN_CLEARANCE_RATIO,
                     f"Eyeball proxy signed clearance failed, side {side}, sample {val}")
                clearance=min(clearance,signed)
            s["frames"].append({"blink":val,"pair_gaps_over_canthus_width":gaps,
                                "minimum_signed_clearance_m":clearance,
                                "eyelid_eyeball_crossings":0})
    sides={}
    for side,s in data.items():
        sides[side]={"explicit_upper_lower_pairs":s["pairs"],"actual_orbital_triangle_count":len(s["tri"]),
                     "neutral_canthus_width_m":s["width"],"eye_collision_proxy":s["proxy"],"samples":s["frames"]}
    result={"schema":"fate.original.artist-eyelid-source-review.v1",
            "retopology_witness_sha256":canonical(witness),"source_mesh":obj.name,
            "authored_blink_shape_key":blink_name,"source_blink_shape_rows_sha256":
              witness["shape_key_rows_sha256"][blink_name],
            "sample_count":len(SAMPLES),"sides":sides,"triangle_shape_samples":shape_samples,
            "thresholds":{"min_neutral_gap_ratio":MIN_NEUTRAL_OPEN,"max_closed_gap_ratio":MAX_CLOSED_GAP,
                          "min_area_ratio":MIN_AREA_RATIO,"min_orientation_dot_exclusive":MIN_ORIENTATION_DOT,
                          "min_clearance_ratio":MIN_CLEARANCE_RATIO,"monotonic_eps":MONOTONIC_EPS,
                          "max_proxy_center_ratio":MAX_PROXY_CENTER_RATIO,
                          "min_proxy_diameter_ratio":MIN_PROXY_DIAMETER_RATIO,
                          "max_proxy_diameter_ratio":MAX_PROXY_DIAMETER_RATIO},
            "source_sampled_geometry_pass":True,"projected_iris_lid_coverage_verified":False,
            "continuous_animation_clearance_verified":False,"artist_acceptance":False,
            "rig_binding_verified":False,"native_export_created":False,"signed_project_created":False}
    if connected is not None:
        need(blink.value==0. and audit(obj,connected)==witness,'Connected neutral source state changed after sample review')
        for side,eye in data.items():need(connected_static_proxy(eye['connected_proxy_object'])==eye['connected_proxy_state'],'Actual connected eye proxy changed after sample review')
        result['connected_skin_neutral']={**witness['connected_skin_neutral'],'actual_evaluated_sample_count':len(shape_samples),'actual_evaluated_max_position_error_m':max(x['actual_neutral_lbs_max_position_error_m']for x in shape_samples),'actual_static_proxy_world_witness':{side:eye['connected_proxy_state']for side,eye in data.items()},'actual_static_proxy_sample_count':len(shape_samples),'native_pose_motion_verified':False}
    return result


class FATE_OT_eyelid_pair(Operator):
    bl_idname="fate_eyelid.mark_pair"
    bl_label="Mark explicit upper/lower closure pair"
    bl_options={"REGISTER","UNDO"}
    def execute(self,ctx):
        try:
            obj=ctx.active_object
            need(obj and obj.type=="MESH" and obj.mode=="EDIT"
                 and tuple(ctx.tool_settings.mesh_select_mode)==(True,False,False),
                 "Choose exactly two actual vertices in Vertex Select mode")
            bm=bmesh.from_edit_mesh(obj.data);bm.verts.index_update()
            chosen={v.index for v in bm.verts if v.select and not v.hide}
            need(len(chosen)==2,"Select exactly two closure pair vertices")
            name=PAIR+ctx.scene.fate_eyelid_side;ordinal=ctx.scene.fate_eyelid_ordinal
            layer=bm.verts.layers.int.get(name)
            if layer is not None:
                need(all(v[layer] in (0,ordinal) for v in bm.verts if v.index in chosen),
                     "Selected vertex already belongs to another explicit pair")
            else:layer=bm.verts.layers.int.new(name)
            for v in bm.verts:
                if v.index in chosen:v[layer]=ordinal
                elif v[layer]==ordinal:v[layer]=0
            bmesh.update_edit_mesh(obj.data,loop_triangles=False,destructive=False)
            return {"FINISHED"}
        except Exception as exc:
            self.report({"ERROR"},str(exc));return {"CANCELLED"}


class FATE_PT_eyelid(Panel):
    bl_label="Fate Authored Eyelid Review"
    bl_idname="FATE_PT_eyelid_review"
    bl_space_type="VIEW_3D";bl_region_type="UI";bl_category="Fate Retopo"
    def draw(self,ctx):
        l=self.layout;l.label(text="Pair from inner to outer; no automatic transfer")
        l.prop(ctx.scene,"fate_eyelid_side");l.prop(ctx.scene,"fate_eyelid_ordinal")
        l.operator(FATE_OT_eyelid_pair.bl_idname)
        l.label(text="Cold source review uses authored Blink + eye proxies")


CLASSES=(FATE_OT_eyelid_pair,FATE_PT_eyelid)
def register():
    for c in CLASSES:bpy.utils.register_class(c)
    bpy.types.Scene.fate_eyelid_side=EnumProperty(name="Eye",items=[("L","Left",""),("R","Right","")])
    bpy.types.Scene.fate_eyelid_ordinal=IntProperty(name="Pair ordinal",min=1,max=999,default=1)
def unregister():
    del bpy.types.Scene.fate_eyelid_side;del bpy.types.Scene.fate_eyelid_ordinal
    for c in reversed(CLASSES):bpy.utils.unregister_class(c)


def main():
    args=sys.argv[sys.argv.index("--")+1:] if "--" in sys.argv else []
    if not args:register();return
    if args[0]=='connected':
        need(len(args)==13,'Use -- connected SOURCE SHA RETOPO_WITNESS SHA BLINK EYE_L EYE_R MAPPING SHA CONNECTED_SOURCE_WITNESS SHA NEW_RECEIPT')
        _,source,source_sha,retopo,retopo_sha,blink,left,right,mapping,mapping_sha,source_witness,source_witness_sha,output=args
        ctx=connected_cli_context(__file__,source,source_sha,mapping,mapping_sha,source_witness,source_witness_sha)
        from export_connected_skin_handoff import path
        from verify_connected_skin_split import read,exact,document
        retopo=path(retopo,True);raw=read(retopo,128*1024*1024);exact(raw,retopo_sha);witness=document(raw)
        need(witness.pop('source_blend_sha256')==source_sha and witness.get('mesh_object')==ctx['obj'].name and 'connected_skin_neutral' in witness,'Exact connected retopo witness required')
        result=review(ctx['obj'],witness,blink,bpy.data.objects.get(left),bpy.data.objects.get(right),ctx)
        rehash_connected(ctx);exact(read(retopo,128*1024*1024),retopo_sha);result['source_blend_sha256']=source_sha;result['exact_witness_file_sha256']=retopo_sha
        out=path(output,False)
        with out.open('x',encoding='utf-8')as f:json.dump(result,f,indent=2,allow_nan=False);f.write('\n')
        return
    need(len(args)==6,"Use -- WITNESS_JSON EXACT_SHA BLINK_KEY EYE_L EYE_R NEW_RECEIPT")
    wit_path=Path(args[0]).resolve()
    need(file_sha(wit_path)==args[1],"Expected explicit exact witness digest")
    witness=json.loads(wit_path.read_text(encoding="utf-8"))
    source_digest=witness.pop("source_blend_sha256")
    source=Path(bpy.data.filepath).resolve()
    need(bpy.app.background and source.is_file() and file_sha(source)==source_digest,
         "Exact separately saved artist source digest required")
    bpy.ops.wm.open_mainfile(filepath=str(source),load_ui=False,use_scripts=False)
    obj=bpy.data.objects.get(witness["mesh_object"])
    result=review(obj,witness,args[2],bpy.data.objects.get(args[3]),bpy.data.objects.get(args[4]))
    need(file_sha(source)==source_digest and file_sha(wit_path)==args[1],"Source/witness changed during review")
    result["source_blend_sha256"]=source_digest;result["exact_witness_file_sha256"]=args[1]
    output=Path(args[5])
    need(output.parent.is_dir() and not output.exists() and not output.is_symlink(),"Choose new receipt")
    with output.open("x",encoding="utf-8") as f:
        json.dump(result,f,indent=2,allow_nan=False);f.write("\n")


if __name__=="__main__":main()
