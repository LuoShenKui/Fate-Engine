"""Original artist-owned hand patch semantics and sampled linear-skin witness.
No shape generation, weight guessing, topology transfer, binding or signing.
"""
bl_info={"name":"Fate Hand Retopology","author":"Fate Engine","version":(0,1,0),"blender":(4,3,0),"location":"3D View > Fate Hand","category":"Object"}
import bpy,bmesh,json,hashlib,math
from collections import defaultdict,Counter
from pathlib import Path
from mathutils import Vector
from mathutils.bvhtree import BVHTree
from bpy.props import EnumProperty,PointerProperty,IntProperty,StringProperty

DIGITS=("Thumb","Index","Middle","Ring","Little")
BANDS=("MCP_IN","MCP_OUT","IP_IN","IP_CENTER","IP_OUT")
WEB_PAIRS=(("Thumb","Index"),("Index","Middle"),("Middle","Ring"),("Ring","Little"))
RINGS=("WRIST_JOIN","PALM_SUPPORT")+tuple(f"{d}_{b}"for d in DIGITS for b in BANDS)
PATHS=("DORSAL_KNUCKLE_ARC",)+tuple(f"WEB_{a}_{b}"for a,b in WEB_PAIRS)
LANDMARKS=tuple(f"{d}_{x}"for d in DIGITS for x in ("KNUCKLE","PAD","TIP"))
EDGE_PREFIX="FATE_HAND_EDGE_"; POINT_PREFIX="FATE_HAND_LANDMARK_"
def need(ok,text):
    if not ok:raise ValueError(text)
def digest(doc):return hashlib.sha256(json.dumps(doc,sort_keys=True,separators=(",",":"),allow_nan=False).encode()).hexdigest()
def edge(a,b):return tuple(sorted((int(a),int(b))))
def finite(v):return all(math.isfinite(float(x)) for x in v)
def mat(m):return [[float(x)for x in r]for r in m]
def closemat(a,b,tol=1e-5):return max(abs(a[i][j]-b[i][j])for i in range(4)for j in range(4))<=tol
def ordered(edges,closed):
    need(len(edges)>= (4 if closed else 2),"Cycle needs ≥4 edges; path needs ≥2")
    adj=defaultdict(set)
    for a,b in edges:need(a!=b,"Invalid edge");adj[a].add(b);adj[b].add(a)
    ends=sorted(v for v,nb in adj.items()if len(nb)==1)
    need((not ends and all(len(nb)==2 for nb in adj.values()))if closed else(len(ends)==2 and all(len(nb)in(1,2)for nb in adj.values())),"Selected edges are not one unbranched closed cycle/open path")
    start=min(adj)if closed else ends[0];walk=[start];prev=None;curr=start
    while True:
        choices=sorted(x for x in adj[curr]if x!=prev)
        if not choices:break
        nxt=choices[0]
        if nxt==start:break
        need(nxt not in walk,"Path revisits vertex")
        walk.append(nxt);prev,curr=curr,nxt
    need(len(walk)==len(adj) and len(edges)==len(walk)-(0 if closed else 1),"Disconnected edge semantic")
    return walk
def mesh_semantics(o):
    m=o.data
    paths={}
    for role in RINGS+PATHS:
        a=m.attributes.get(EDGE_PREFIX+role)
        need(a is not None and a.domain=="EDGE"and a.data_type=="INT",f"Missing explicit edge semantic {role}")
        need(all(x.value in (0,1)for x in a.data),f"Invalid edge label {role}")
        es={edge(*e.vertices)for e,x in zip(m.edges,a.data)if x.value==1}
        paths[role]=ordered(es,role in RINGS)
    marks={}
    for role in LANDMARKS:
        a=m.attributes.get(POINT_PREFIX+role)
        need(a is not None and a.domain=="POINT"and a.data_type=="INT",f"Missing explicit landmark {role}")
        need(all(x.value in (0,1)for x in a.data),f"Invalid landmark label {role}")
        ids=[i for i,x in enumerate(a.data)if x.value==1]
        need(len(ids)==1,f"Choose exactly one {role} landmark")
        marks[role]=ids[0]
    need(len(set(marks.values()))==len(marks),"Landmarks must be distinct")
    return paths,marks
def role_edges(row,closed):return {edge(a,b)for a,b in zip(row,row[1:]+([row[0]]if closed else []))}
def exact_rig(o,rig,side):
    need(rig and rig.type=="ARMATURE" and rig!=o and side in("L","R"),"Choose explicit Fate hand armature and side")
    need(closemat(o.matrix_world,rig.matrix_world),"Hand mesh must use exact armature-local object frame")
    need(abs(o.matrix_world.to_3x3().determinant()-1)<1e-5 and all(abs(o.matrix_world.to_3x3().col[i].length-1)<1e-5 for i in range(3)) and all(abs(o.matrix_world.to_3x3().col[i].dot(o.matrix_world.to_3x3().col[j]))<1e-5 for i,j in ((0,1),(1,2),(0,2))),"Positive unit rigid metric source required")
    h=f"Fate_Hand.{side}";f=f"Fate_ForeArm.{side}";names={h,f}|{f"Fate_{d}{i}.{side}"for d in DIGITS for i in (1,2)}
    need(names<=set(rig.data.bones.keys()),"Missing exact two-bone named Fate hand hierarchy")
    need(rig.data.bones[h].parent and rig.data.bones[h].parent.name==f,"Hand must be parented to named ForeArm")
    for d in DIGITS:
        a,b=[rig.data.bones[f"Fate_{d}{i}.{side}"]for i in(1,2)]
        need(a.parent and a.parent.name==h and b.parent==a and (a.tail_local-b.head_local).length<.0005 and a.length>.008 and b.length>.005,f"{d} incorrect actual rest hierarchy/joint")
    need(all(rig.data.bones[n].use_deform for n in names),"Named hand hierarchy must deform")
    modifier=list(o.modifiers)
    need(len(modifier)==1 and modifier[0].type=="ARMATURE" and modifier[0].object==rig and modifier[0].use_vertex_groups and not modifier[0].use_bone_envelopes and not modifier[0].use_deform_preserve_volume,"Exact single linear armature modifier required")
    need(not o.constraints and o.animation_data is None and not o.data.shape_keys and o.parent is None,"Independent neutral hand patch cannot be constrained, parented, animated or have shape keys")
    need(not rig.constraints and not any(p.constraints for p in rig.pose.bones)and not (rig.animation_data and (rig.animation_data.drivers or any(not x.mute for x in rig.animation_data.nla_tracks))),"No hidden rig constraints/drivers/active NLA")
    rest={b.name:{"parent":b.parent.name if b.parent else None,"matrix":mat(b.matrix_local),"head":list(b.head_local),"tail":list(b.tail_local),"deform":b.use_deform}for b in rig.data.bones}
    return h,f,names,digest(rest)
def topology(o,paths):
    m=o.data;v=[x.co.copy()for x in m.vertices];ef=defaultdict(list);adj=defaultdict(set)
    need(40<=len(v)<=20000 and all(finite(x) for x in v),"Metric hand patch outside bounded finite source inventory")
    seen=set()
    for p in m.polygons:
        q=tuple(p.vertices)
        need(len(q)in(3,4)and len(set(q))==len(q),"Only nondegenerate triangle/quad hand topology")
        for a,b in zip(q,q[1:]+q[:1]):ef[edge(a,b)].append((a,b));adj[a].add(b);adj[b].add(a)
    need(len(adj)==len(v),"Unused vertices")
    todo=[0]
    while todo:
        a=todo.pop()
        if a in seen:continue
        seen.add(a);todo+=list(adj[a]-seen)
    need(len(seen)==len(v),"Hand patch must be connected")
    need(all(len(x)in(1,2)and(len(x)==1 or x[0]==x[1][::-1])for x in ef.values()),"Nonmanifold or inconsistent winding")
    boundary={e for e,r in ef.items()if len(r)==1};wrist=role_edges(paths["WRIST_JOIN"],True)
    need(boundary==wrist,"The explicit wrist join must be the ONLY open boundary")
    need(all(e.use_seam for e in m.edges if edge(*e.vertices)in wrist),"Mark actual wrist join edges as UV seams")
    need(len(v)-len(ef)+len(m.polygons)==1,"Hand patch must be genus-zero with one wrist opening")
    pts=defaultdict(list)
    for i,p in enumerate(v):
        q=tuple(math.floor(x/1e-6)for x in p)
        for a in (-1,0,1):
            for b in (-1,0,1):
                for c in (-1,0,1):
                    need(all((p-v[j]).length>1e-6 for j in pts.get((q[0]+a,q[1]+b,q[2]+c),())),"Duplicated/coincident rest vertices")
        pts[q].append(i)
    ring_sets=[set(paths[r])for r in RINGS]
    need(all(not a&b for i,a in enumerate(ring_sets)for b in ring_sets[i+1:]),"Independent support rings must not share vertices")
    need(len(m.materials)==1 and m.materials[0] is not None and m.materials[0].get("FateHandRole")=="HandSkin"and all(p.material_index==0 for p in m.polygons),"Use one explicit HandSkin source role material")
    uv=m.uv_layers.active;need(uv is not None and len(m.uv_layers)==1,"Explicit single artist paint UV required")
    for p in m.polygons:
        a=[uv.data[i].uv for i in p.loop_indices]
        need(all(finite(q)and all(-1e-6<=x<=1+1e-6 for x in q)for q in a)and abs(sum(x.x*y.y-y.x*x.y for x,y in zip(a,a[1:]+a[:1]))*.5)>1e-10,"Invalid/degenerate hand UV polygon")
    # Actual Blender triangulation fixed for every pose.
    m.calc_loop_triangles();tri=[tuple(t.vertices)for t in m.loop_triangles]
    normals=[(v[b]-v[a]).cross(v[c]-v[a])for a,b,c in tri]
    need(all(n.length>1e-10 for n in normals),"Degenerate neutral source triangle")
    return v,tri,normals,wrist
def weights_and_anatomy(o,rig,side,paths,marks,h,f,names,v):
    groups={x.index:x.name for x in o.vertex_groups};allbones=set(rig.data.bones.keys());weights=[]
    for vi in o.data.vertices:
        w={groups[x.group]:float(x.weight)for x in vi.groups if x.weight>1e-8 and groups[x.group]in allbones}
        need(1<=len(w)<=4 and set(w)<=names and abs(sum(w.values())-1)<=1e-5,f"Vertex {vi.index}: invalid normalized named hand weights")
        weights.append(w)
    def avg(row,name):return sum(weights[i].get(name,0)for i in row)/len(row)
    def coord(row,b):return sum((v[i]-b.head_local).dot((b.tail_local-b.head_local).normalized())for i in row)/len(row)
    need(all(set(weights[i])<={h,f}for i in paths["WRIST_JOIN"]),"Wrist seam contains finger weight")
    hb=rig.data.bones[h];need(abs(coord(paths["WRIST_JOIN"],hb))<.015,"Wrist seam not near actual hand root")
    need(all(set(weights[i])<={h,f}for i in paths["PALM_SUPPORT"]),"Palm support ring contains finger weights")
    need(coord(paths["PALM_SUPPORT"],hb)>coord(paths["WRIST_JOIN"],hb)+.003 and avg(paths["PALM_SUPPORT"],h)>.65,"Palm support not distal and Hand supported")
    result={}
    for d in DIGITS:
        d1,d2=(f"Fate_{d}{i}.{side}"for i in(1,2));b=rig.data.bones[d1];b2=rig.data.bones[d2]
        rows=[paths[f"{d}_{k}"]for k in BANDS]
        s=[coord(row,b)/b.length for row in rows]
        need(-.20<=s[0]<=.25 and .05<=s[1]<=.65 and .5<=s[2]<1.0 and .82<=s[3]<=1.18 and 1.0<s[4]<=1.8 and all(z-a>.025 for a,z in zip(s,s[1:])),f"{d} rings do not bracket actual named MCP/IP rest joints in order")
        need(all(set(weights[i])<={h,d1} for row in rows[:2]for i in row) and all(set(weights[i])<={h,d1,d2}for row in rows[2:]for i in row),f"{d} support ring uses unrelated digit/bone")
        # Both transition directions, no guessed/skipped ring and no rigid all-Hand finger.
        a=[avg(row,h)for row in rows];b1=[avg(row,d1)for row in rows];b2w=[avg(row,d2)for row in rows]
        need(a[0]>.12 and a[1]<a[0]-.05 and b1[1]>b1[0]+.05 and all(z<=x+.05 for x,z in zip(a,a[1:]))and b2w[0]<1e-6 and b2w[1]<1e-6 and b2w[2]<b2w[3]-.03 and .15<=b2w[3]<=.85 and b2w[4]>b2w[3]+.03 and all(z>=x-.05 for x,z in zip(b2w,b2w[1:])) and all(abs(z-x)<=.75 for band in(a,b1,b2w)for x,z in zip(band,band[1:])),f"{d} named skin influence progression invalid")
        k,p,t=[marks[f"{d}_{x}"]for x in("KNUCKLE","PAD","TIP")]
        need(k in set(rows[0]+rows[1]),f"{d} knuckle landmark not on proximal support")
        axis=(b2.tail_local-b2.head_local).normalized()
        need((v[p]-b2.head_local).dot(axis)>.1*b2.length and weights[p].get(d2,0)>.3 and (v[t]-b2.head_local).dot(axis)>.75*b2.length and weights[t].get(d2,0)>.8,f"{d} pad/tip not genuinely distal")
        result[d]={"rings":[{"role":f"{d}_{k}","vertices":row,"axial_over_digit1":s[i],"mean_named_weights":{h:a[i],d1:b1[i],d2:b2w[i]}}for i,(k,row)in enumerate(zip(BANDS,rows))],"bones":[d1,d2]}
    used=set()
    for a,b in WEB_PAIRS:
        row=paths[f"WEB_{a}_{b}"];r1=set(paths[f"{a}_MCP_IN"]);r2=set(paths[f"{b}_MCP_IN"])
        need((row[0]in r1 and row[-1]in r2)or(row[-1]in r1 and row[0]in r2),f"Web {a}/{b} must join actual named MCP_IN rings")
        need(not set(row[1:-1])&used and all(weights[i].get(h,0)>.35 for i in row[1:-1]),f"Web {a}/{b} internal paths overlap or miss palm skin")
        used.update(row[1:-1])
    need(all(weights[i].get(h,0)>.5 for i in paths["DORSAL_KNUCKLE_ARC"]),"Dorsal knuckle arc must follow actual palm-owned edges")
    return weights,result
def audit(o,rig,side):
    need(o and o.type=="MESH","Select original artist hand mesh")
    paths,marks=mesh_semantics(o)
    h,f,names,rest=exact_rig(o,rig,side)
    v,tri,normals,wrist=topology(o,paths)
    w,digits=weights_and_anatomy(o,rig,side,paths,marks,h,f,names,v)
    m=o.data
    doc={"kind":"fate.original.artist_hand_topology_source.v1","mesh":o.name,"rig":rig.name,"side":side,"rig_rest_sha256":rest,
         "vertices":len(v),"quads":sum(len(p.vertices)==4 for p in m.polygons),"triangles":len(tri),"wrist_boundary_edges":len(wrist),
         "paths":paths,"landmarks":marks,"digits":digits,"explicit_role":"HandSkin",
         "geometry_weights_uv_sha256":digest({"v":[list(p)for p in v],"faces":[list(p.vertices)for p in m.polygons],"w":w,"uv":[list(x.uv)for x in m.uv_layers.active.data],"seams":[list(e.vertices)for e in m.edges if e.use_seam],"matrix":mat(o.matrix_world),"material":m.materials[0].name}),
         "source_topology_pass":True,"wrist_body_mapping_verified":False,"native_binding_verified":False,"artist_acceptance":False,"signed_project_created":False}
    return doc
def action_sha(action):
    need(action and action.fcurves,"Choose a real active artist pose action")
    curves=[]
    for fc in action.fcurves:
        need(not fc.modifiers and fc.keyframe_points,"No hidden action curve modifiers")
        curves.append({"path":fc.data_path,"index":fc.array_index,"extrapolation":fc.extrapolation,"mute":fc.mute,"keys":[[list(x.co),list(x.handle_left),list(x.handle_right),x.interpolation,x.handle_left_type,x.handle_right_type,x.easing,x.amplitude,x.back,x.period]for x in fc.keyframe_points]})
    return digest({"name":action.name,"curves":curves})
def pose_review(scene,o,rig,side,start,end,collider=None):
    a=audit(o,rig,side);paths,marks=mesh_semantics(o);h,f,names,_=exact_rig(o,rig,side);v,tri,normal,wrist=topology(o,paths);weights,_=weights_and_anatomy(o,rig,side,paths,marks,h,f,names,v)
    act=rig.animation_data.action if rig.animation_data else None;ad=action_sha(act)
    need(type(start)is int and type(end)is int and 1<=end-start<=32 and start>=act.frame_range[0]-1e-6 and end<=act.frame_range[1]+1e-6,"Choose bounded explicit action frame interval")
    need(collider is None or(collider.type=="MESH"and collider not in(o,rig)),"Choose separate explicit body/garment collision mesh")
    # Include every actual key across active action channels in the explicit
    # interval; do not silently miss fractional authored keys.
    times=sorted({float(start),float(end)}|{float(k.co.x)for fc in act.fcurves for k in fc.keyframe_points if start<=k.co.x<=end})
    need(2<=len(times)<=33 and all(math.isfinite(t)for t in times),"Too many/nonfinite explicit action key times")
    sample_times=sorted(set(times)|{(x+y)*.5 for x,y in zip(times,times[1:])})
    oldframe,oldsub=scene.frame_current,scene.frame_subframe;oldpose=rig.data.pose_position
    receipt=[];restinv={n:rig.data.bones[n].matrix_local.inverted()for n in names}
    try:
        for sample in [None]+sample_times:
            rig.data.pose_position="REST"if sample is None else"POSE"
            if sample is not None:scene.frame_set(int(sample),subframe=sample-int(sample))
            bpy.context.view_layer.update()
            dg=bpy.context.evaluated_depsgraph_get();ev=o.evaluated_get(dg);me=ev.to_mesh()
            pts=[p.co.copy()for p in me.vertices];ev.to_mesh_clear()
            need(len(pts)==len(v),"Pose vertex count changed")
            mats={n:(rig.pose.bones[n].matrix@restinv[n])if sample is not None else rig.data.bones[n].matrix_local@restinv[n]for n in names}
            for n,M in mats.items():
                b=M.to_3x3()
                need(abs(b.determinant()-1)<1e-4 and all(abs(b.col[i].length-1)<1e-4 for i in range(3))and all(abs(b.col[i].dot(b.col[j]))<1e-4 for i,j in((0,1),(1,2),(0,2))),f"Nonrigid pose scale/shear in {n}")
            pred=[sum((mats[n]@x*w for n,w in ws.items()),Vector())for x,ws in zip(v,weights)]
            error=max((p-q).length for p,q in zip(pts,pred))
            need(error<.00005,"Actual Blender evaluated pose differs from explicit linear skin")
            tree=BVHTree.FromPolygons(pts,tri,all_triangles=True);self_pairs={(i,j)for i,j in tree.overlap(tree)if i<j and not(set(tri[i])&set(tri[j]))}
            need(not self_pairs,f"Actual nonadjacent hand triangle overlap at {sample}")
            min_area=1.;min_dot=1.
            for ids,n in zip(tri,normal):
                i,j,k=ids;n2=(pts[j]-pts[i]).cross(pts[k]-pts[i]);area=n2.length/n.length
                expected=sum((mats[b].to_3x3()@n*w/3 for ii in ids for b,w in weights[ii].items()),Vector())
                dot=n2.normalized().dot(expected.normalized())if n2.length and expected.length else -1
                min_area=min(min_area,area);min_dot=min(min_dot,dot)
            need(min_area>=.1 and min_dot>0,f"Hand triangle compression/reversal at {sample}: {min_area}/{min_dot}")
            contacts=0;collider_sha=None
            if collider:
                cev=collider.evaluated_get(dg);cm=cev.to_mesh();cm.calc_loop_triangles();world=o.matrix_world.inverted()@cev.matrix_world
                cv=[world@x.co for x in cm.vertices];ct=[tuple(x.vertices)for x in cm.loop_triangles];cev.to_mesh_clear()
                need(ct and all(finite(x)for x in cv),"Collider has no finite triangles")
                collider_sha=digest({"evaluated_vertices":[list(x)for x in cv],"triangles":ct})
                contacts=len(tree.overlap(BVHTree.FromPolygons(cv,ct,all_triangles=True)))
                need(contacts==0,f"Actual explicit collider triangle contact at {sample}")
            receipt.append({"frame":sample,"linear_skin_max_error_m":error,"min_area_ratio":min_area,"min_transported_orientation_dot":min_dot,"nonadjacent_self_pairs":len(self_pairs),"collider_pairs":contacts if collider else None,"evaluated_collider_sha256":collider_sha})
    finally:
        rig.data.pose_position=oldpose;scene.frame_set(oldframe,subframe=oldsub);bpy.context.view_layer.update()
    need(audit(o,rig,side)==a and action_sha(act)==ad,"Source topology/weights/rest/action changed during explicit pose review")
    return {"kind":"fate.original.artist_hand_pose_source.v1","source":a,"action":act.name,"action_sha256":ad,"explicit_key_times":times,"samples":receipt,"sampled_source_pose_pass":True,"collider":collider.name if collider else None,"whole_body_clearance_verified":False,"continuous_motion_verified":False,"native_binding_verified":False,"artist_acceptance":False}
class FATEHAND_OT_mark_edge(bpy.types.Operator):
    bl_idname="fate_hand.mark_edge";bl_label="Mark selected hand cycle/path";bl_options={"REGISTER","UNDO"}
    def execute(self,ctx):
        try:
            o=ctx.object;role=ctx.scene.fate_hand_edge
            need(o and o.type=="MESH"and o.mode=="EDIT"and tuple(ctx.tool_settings.mesh_select_mode)==(False,True,False),"Choose actual edges in Edit Edge Select mode")
            bm=bmesh.from_edit_mesh(o.data);bm.verts.index_update()
            selected={edge(*(v.index for v in e.verts))for e in bm.edges if e.select and not e.hide};ordered(selected,role in RINGS)
            layer=bm.edges.layers.int.get(EDGE_PREFIX+role)or bm.edges.layers.int.new(EDGE_PREFIX+role)
            for e in bm.edges:e[layer]=int(edge(*(v.index for v in e.verts))in selected)
            bmesh.update_edit_mesh(o.data,loop_triangles=False,destructive=False);return {"FINISHED"}
        except ValueError as e:self.report({"ERROR"},str(e));return {"CANCELLED"}
class FATEHAND_OT_select_edge(bpy.types.Operator):
    bl_idname="fate_hand.select_edge";bl_label="Recall marked cycle/path";bl_options={"REGISTER","UNDO"}
    def execute(self,ctx):
        try:
            o=ctx.object;role=ctx.scene.fate_hand_edge
            need(o and o.type=="MESH"and o.mode=="EDIT"and tuple(ctx.tool_settings.mesh_select_mode)==(False,True,False),"Edit Edge Select mode required")
            bm=bmesh.from_edit_mesh(o.data);layer=bm.edges.layers.int.get(EDGE_PREFIX+role);need(layer is not None,"No recorded edge cycle/path")
            bpy.ops.mesh.select_all(action="DESELECT")
            for e in bm.edges:
                if e[layer]==1:e.select_set(True)
            bmesh.update_edit_mesh(o.data,loop_triangles=False,destructive=False);return {"FINISHED"}
        except ValueError as e:self.report({"ERROR"},str(e));return {"CANCELLED"}
class FATEHAND_OT_mark_landmark(bpy.types.Operator):
    bl_idname="fate_hand.mark_landmark";bl_label="Mark hand landmark";bl_options={"REGISTER","UNDO"}
    def execute(self,ctx):
        try:
            o=ctx.object;role=ctx.scene.fate_hand_landmark
            need(o and o.type=="MESH"and o.mode=="EDIT"and tuple(ctx.tool_settings.mesh_select_mode)==(True,False,False),"Edit Vertex Select mode required")
            bm=bmesh.from_edit_mesh(o.data);bm.verts.index_update();selected=[v.index for v in bm.verts if v.select and not v.hide]
            need(len(selected)==1,"Choose exactly one actual landmark vertex")
            layer=bm.verts.layers.int.get(POINT_PREFIX+role)or bm.verts.layers.int.new(POINT_PREFIX+role)
            for v in bm.verts:v[layer]=int(v.index==selected[0])
            bmesh.update_edit_mesh(o.data,loop_triangles=False,destructive=False);return {"FINISHED"}
        except ValueError as e:self.report({"ERROR"},str(e));return {"CANCELLED"}
class FATEHAND_OT_audit(bpy.types.Operator):
    bl_idname="fate_hand.audit";bl_label="Audit hand source"
    def execute(self,ctx):
        try:
            need(ctx.mode=="OBJECT","Object mode required");a=audit(ctx.object,ctx.scene.fate_hand_rig,ctx.scene.fate_hand_side)
            self.report({"INFO"},f'{a["vertices"]} vertices; source topology only, no art/rig admission');return {"FINISHED"}
        except ValueError as e:self.report({"ERROR"},str(e));return {"CANCELLED"}
class FATEHAND_OT_review(bpy.types.Operator):
    bl_idname="fate_hand.review";bl_label="Sample explicit action / export source receipt"
    filepath:StringProperty(subtype="FILE_PATH")
    def invoke(self,ctx,event):ctx.window_manager.fileselect_add(self);return {"RUNNING_MODAL"}
    def execute(self,ctx):
        try:
            need(ctx.mode=="OBJECT","Object mode required");s=ctx.scene;p=Path(bpy.path.abspath(self.filepath))
            need(p.suffix==".json"and p.parent.is_dir()and not p.exists()and not p.is_symlink(),"Select new review JSON path")
            a=pose_review(s,ctx.object,s.fate_hand_rig,s.fate_hand_side,s.fate_hand_start,s.fate_hand_end,s.fate_hand_collider)
            with p.open("x")as fw:json.dump(a,fw,indent=2,allow_nan=False)
            self.report({"INFO"},"Sampled source pose receipt only; no art/native acceptance");return {"FINISHED"}
        except (ValueError,OSError)as e:self.report({"ERROR"},str(e));return {"CANCELLED"}
class FATEHAND_PT_panel(bpy.types.Panel):
    bl_idname="FATEHAND_PT_panel";bl_label="Artist hand retopo & pose witness";bl_space_type="VIEW_3D";bl_region_type="UI";bl_category="Fate Hand"
    def draw(self,ctx):
        l=self.layout;s=ctx.scene
        l.label(text="Author continuous palm, web, 2-bone digits.")
        l.prop(s,"fate_hand_rig");l.prop(s,"fate_hand_side");l.prop(s,"fate_hand_edge")
        l.operator("fate_hand.mark_edge");l.operator("fate_hand.select_edge")
        l.prop(s,"fate_hand_landmark");l.operator("fate_hand.mark_landmark")
        l.operator("fate_hand.audit");l.prop(s,"fate_hand_collider")
        l.prop(s,"fate_hand_start");l.prop(s,"fate_hand_end");l.operator("fate_hand.review")
        l.label(text="Source-only; wrist/body and native not approved.")
CLASSES=(FATEHAND_OT_mark_edge,FATEHAND_OT_select_edge,FATEHAND_OT_mark_landmark,FATEHAND_OT_audit,FATEHAND_OT_review,FATEHAND_PT_panel)
PROPS={"fate_hand_rig":lambda:PointerProperty(type=bpy.types.Object,poll=lambda s,o:o.type=="ARMATURE"),"fate_hand_side":lambda:EnumProperty(items=(("L","Left",""),("R","Right",""))),"fate_hand_edge":lambda:EnumProperty(items=tuple((x,x,"")for x in RINGS+PATHS)),"fate_hand_landmark":lambda:EnumProperty(items=tuple((x,x,"")for x in LANDMARKS)),"fate_hand_collider":lambda:PointerProperty(type=bpy.types.Object,poll=lambda s,o:o.type=="MESH"),"fate_hand_start":lambda:IntProperty(default=1,min=1),"fate_hand_end":lambda:IntProperty(default=3,min=2)}
def register():
    need(not any(hasattr(bpy.types.Scene,p)for p in PROPS)and not any(hasattr(bpy.types,c.__name__)for c in CLASSES),"Hand retopo already registered")
    for c in CLASSES:bpy.utils.register_class(c)
    for p,fn in PROPS.items():setattr(bpy.types.Scene,p,fn())
def unregister():
    for p in PROPS:delattr(bpy.types.Scene,p)
    for c in reversed(CLASSES):bpy.utils.unregister_class(c)
