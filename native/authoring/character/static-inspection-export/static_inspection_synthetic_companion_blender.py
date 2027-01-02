"""Actual abstract companion fixture: explicit raw topology declaration only."""
import bpy,sys,json,stat
from pathlib import Path
import numpy as np
sys.path.insert(0,str(Path(__file__).resolve().parent))
from static_inspection_request import SCHEMA,canonical,sha,need,regular,exclusive,validate
from static_inspection_child import measure_request,verify_live_cold,snapshot
from static_inspection_synthetic_blender import cube,mat
from static_inspection_artist_revision import verify_existing_revision
from capture_static_inspection_ownership import measure_ownership
from face_ownership_graph_contract import validate_raw,validate_evaluated
FIELD="AbstractExplicitFaceOwnership";FACESET="AbstractDeclaredFaceSet";N=16
def startup():
    need(bpy.app.background and not bpy.data.filepath and not bpy.context.preferences.filepaths.use_scripts_auto_execute and "--factory-startup" in sys.argv and "--disable-autoexec" in sys.argv,"fresh factory noautoexec")
def fresh(out):
    need(out.is_absolute() and out.resolve()==out and not out.exists(),"fresh canonical fixture output")
    out.mkdir(mode=0o700);need(stat.S_IMODE(out.stat().st_mode)==0o700,"private output")
def read(p,pin,limit=256*1024*1024):
    b=regular(p,limit);need(sha(b)==pin,"exact independently pinned fixture input");return b
def grid(front=False,closed=False):
    need(not closed or front,"closed-shell variant requires front")
    # Existing top fixture stays the default; front is a separate source.
    selected_axis,selected_side=(1,0) if front else (2,N)
    vertices=[];lookup={};faces=[];charts=[];selected=[];owners=[]
    for axis,side,uaxis,vaxis in ((0,0,2,1),(0,N,1,2),(1,0,0,2),(1,N,2,0),(2,0,1,0),(2,N,0,1)):
        for u in range(N):
            for v in range(N):
                corners=[]
                for a,b in ((u,v),(u+1,v),(u+1,v+1),(u,v+1)):
                    q=[0,0,0];q[axis]=side;q[uaxis]=a;q[vaxis]=b;q=tuple(q)
                    if q not in lookup:lookup[q]=len(vertices);vertices.append(q)
                    corners.append(lookup[q])
                if closed or (axis==selected_axis and side==selected_side):selected.append(len(faces))
                if axis==selected_axis and side==selected_side:
                    if 2<=u<14 and 2<=v<14:owners.append(len(faces))
                faces.append(corners);charts.append((axis,side,u,v))
    me=bpy.data.meshes.new("AbstractCompanionGrid.mesh");me.from_pydata([tuple(.35*(x/N-.5) for x in q) for q in vertices],[],faces);me.update()
    ob=bpy.data.objects.new("AbstractCompanionGrid",me);bpy.context.scene.collection.objects.link(ob);uv=me.uv_layers.new(name="UV0")
    for p,(axis,side,u,v) in zip(me.polygons,charts):
        p.use_smooth=True
        for l,(a,b) in zip(p.loop_indices,((u,v),(u+1,v),(u+1,v+1),(u,v+1))):
            U=.1+.35*a/8 if u<8 else .55+.35*(a-8)/8
            uv.data[l].uv=(U,.1+.8*b/N)
    uv.active_render=True
    # Explicit synthetic face ownership, not inferred from actual geometry.
    attr=me.attributes.new(FACESET,"INT","FACE");owner_set=set(owners)
    attr.data.foreach_set("value",np.array([1 if i in owner_set else 2 for i in range(len(faces))],np.int32))
    need(len(vertices)==6*N*N+2 and len(selected)==(6*N*N if closed else N*N) and len(owners)==144,"exact explicit authored lattice topology")
    # Explicit analytic lattice boundary/rings, independent of graph validator.
    ring={d:[] for d in range(7)}
    lattice=lambda x,y:(x,0,y) if front else (x,y,N)
    for x in range(2,15):
        for y in range(2,15):ring[min(x-2,14-x,y-2,14-y)].append(lookup[lattice(x,y)])
    for v in ring.values():v.sort()
    cycle=[lattice(x,2) for x in range(2,14)]+[lattice(14,y) for y in range(2,14)]+[lattice(x,14) for x in range(14,2,-1)]+[lattice(2,y) for y in range(14,2,-1)]
    edges=[sorted((lookup[a],lookup[b])) for a,b in zip(cycle,cycle[1:]+cycle[:1])]
    declaration={"boundary_vertex_ids":ring[0],"zero_guard_rings":[{"distance":1,"vertex_ids":ring[1]},{"distance":2,"vertex_ids":ring[2]}],"transition_rings":[{"distance":3,"weight":.25,"vertex_ids":ring[3]},{"distance":4,"weight":.75,"vertex_ids":ring[4]}],"core_vertex_ids":sorted(ring[5]+ring[6])}
    return ob,selected,owners,edges,declaration
def inventory(skin,source_sha):
    m=skin.data;a=m.attributes.get(FACESET);need(a and a.domain=="FACE" and a.data_type=="INT" and len(a.data)==len(m.polygons),"actual raw declared face-set attribute")
    groups={"owner":{"faces":[]},"excluded":{"faces":[]}}
    for i,v in enumerate(a.data):
        need(v.value in (1,2),"exact actual raw face-set value")
        groups["owner" if v.value==1 else "excluded"]["faces"].append(i)
    return {"source_sha256":source_sha,"raw_vertices_world":[list(skin.matrix_world@v.co) for v in m.vertices],"raw_faces":[list(p.vertices) for p in m.polygons],"raw_face_sets":groups}
def create(out,front=False,closed=False):
    need(out.name=="source" and out.is_absolute() and out.resolve()==out and out.parent.is_dir() and stat.S_IMODE(out.parent.stat().st_mode)==0o700,"explicit fresh synthetic fixture source sibling")
    startup();need(bpy.ops.wm.read_factory_settings(use_empty=True)=={"FINISHED"} and not bpy.data.filepath and not bpy.context.preferences.filepaths.use_scripts_auto_execute and not bpy.context.scene.objects,"actual isolated empty factory")
    fresh(out);skin,selected,owner,edges,decl=grid(front,closed);l=cube("AbstractCompanionLeft",(.112,-.1925,.07),.07);r=cube("AbstractCompanionRight",(-.112,-.1925,.07),.07)
    l.parent=skin;r.parent=skin
    mat(skin,"AbstractCompanionSkinPigment",(110,120,130,255),out);mat(l,"AbstractCompanionLeftPigment",(72,83,94,255),out);mat(r,"AbstractCompanionRightPigment",(105,116,127,255),out)
    bpy.context.view_layer.objects.active=skin;skin.select_set(True);mod=skin.modifiers.new("Abstract companion L2","MULTIRES")
    for _ in range(2):need(bpy.ops.object.multires_subdivide(modifier=mod.name,mode="CATMULL_CLARK")=={"FINISHED"},"actual authored Multires")
    mod.levels=mod.render_levels=2;bpy.context.view_layer.update()
    source=out/"abstract-companion-base.blend";bpy.context.preferences.filepaths.save_version=0;need(bpy.ops.wm.save_as_mainfile(filepath=str(source),compress=True)=={"FINISHED"},"actual saved neutral base")
    sh=sha(source.read_bytes());spec=[{"role":role,"object":o.name,"material":o.data.materials[0].name} for role,o in zip(("Skin","LeftEye","RightEye"),(skin,l,r))]
    rows,_,_,_=measure_request(spec,selected,False);req=validate({"schema":SCHEMA,"source_sha256":sh,"roles":rows,"skin_raw_faces":selected})
    inv=inventory(skin,sh);need(inv["raw_face_sets"]["owner"]["faces"]==owner,"actual authored face-set matches declared square")
    ib=canonical(inv);prop={"source_sha256":sh,"source_inventory_sha256":sha(ib),"reviewed_exterior_facekey_proposal_raw_ids":owner,"actual_exterior_owner_face_count":len(owner),"actual_selected_face_set_histogram":{"owner":len(owner)},"actual_outer_and_inner_boundary_edges":edges,"actual_boundary_component_sizes":[48]}
    pb=canonical(prop);decl.update(schema="fate.static-inspection.artist-raw-topology-rings.v1",source_sha256=sh,inventory_sha256=sha(ib),proposal_sha256=sha(pb));db=canonical(decl)
    for name,data in (("request.json",canonical(req)),("raw-inventory.json",ib),("raw-proposal.json",pb),("declaration.json",db)):exclusive(out/name,data)
    need(sha(source.read_bytes())==sh and skin.data.attributes.get(FIELD) is None,"actual original base unmarked/unchanged")
    exclusive(out/"source-receipt.json",canonical({"source_sha256":sh,"request_sha256":sha(canonical(req)),"inventory_sha256":sha(ib),"proposal_sha256":sha(pb),"declaration_sha256":sha(db),"frame":{"pivot":([0,0,.02625] if closed else [0,.03,.17]) if front else [0,.10,.04],"radius":.9,"front":"+z"}}))
def same(a,b):
    need(a[1]==b[1] and all(np.array_equal(x,y) for x,y in zip(a[0],b[0])),"actual same full evaluated topology/positions/UV/normals")
def point(mesh):
    a=mesh.attributes.get(FIELD);need(a and a.domain=="POINT" and a.data_type=="FLOAT" and len(a.data)==len(mesh.vertices),"actual complete FLOAT POINT")
    x=np.empty(len(a.data),np.float32);a.data.foreach_get("value",x);need(np.all(np.isfinite(x)) and np.all((x>=0)&(x<=1)),"actual finite [0,1] field");return x
def eval_point(skin):
    dg=bpy.context.evaluated_depsgraph_get();e=skin.evaluated_get(dg);m=e.to_mesh(preserve_all_data_layers=True,depsgraph=dg)
    try:return point(m)
    finally:e.to_mesh_clear()
def capture(mode,marker,marker_sha,srsha,out,authored_path=None,authored_pin=None,*,closed=False):
    startup()
    root=marker.parent.parent
    need(root.is_absolute() and root.resolve()==root and root.is_dir() and stat.S_IMODE(root.stat().st_mode)==0o700 and marker==root/"base/artist-revision.json" and out==root/mode and out.resolve()==out,"only exact private synthetic fixture sibling paths")
    if mode=="cold":need(authored_path==root/"author/authored-companion.blend" and authored_path.resolve()==authored_path,"exact separately authored synthetic sibling")
    # Inspect only the bounded explicitly selected marker before reading any
    # external source/request path. No repointed marker may trigger other reads.
    meta=json.loads(read(marker,marker_sha,65536));source=Path(meta["source"]["path"]);request=Path(meta["request"]["path"]);src=source.parent
    expected_roles=[("Skin","AbstractCompanionGrid","AbstractCompanionSkinPigment"),("LeftEye","AbstractCompanionLeft","AbstractCompanionLeftPigment"),("RightEye","AbstractCompanionRight","AbstractCompanionRightPigment")]
    need(source==root/"source/abstract-companion-base.blend" and request==root/"source/request.json" and source.resolve()==source and request.resolve()==request,"only exact synthetic fixture source/request")
    need([(r["role"],r["object"],r["material"]) for r in meta["roles"]]==expected_roles and meta["roles"][0]["raw_face_count"]==1536,"exact synthetic marker role identity")
    base=verify_existing_revision(marker,marker_sha);need(base==meta,"exact prechecked synthetic marker")
    req=json.loads(read(request,base["request"]["sha256"]))
    need([(r["role"],r["object"],r["material"]) for r in req["roles"]]==expected_roles and req["roles"][0]["raw_face_count"]==1536 and len(req["skin_raw_faces"])==(1536 if closed else 256) and (not closed or req["skin_raw_faces"]==list(range(1536))),"exact synthetic role/source selection")
    sr=json.loads(read(src/"source-receipt.json",srsha));need(sr["source_sha256"]==base["source"]["sha256"] and sr["request_sha256"]==base["request"]["sha256"],"actual exact source receipt")
    ib=read(src/"raw-inventory.json",sr["inventory_sha256"]);pb=read(src/"raw-proposal.json",sr["proposal_sha256"]);db=read(src/"declaration.json",sr["declaration_sha256"]);decl=json.loads(db)
    wb=read(marker.parent/"measured.json",base["files"]["measured.json"]["sha256"]);mb=read(marker.parent/"selection.json",base["files"]["selection.json"]["sha256"]);w=json.loads(wb);mask=json.loads(mb)
    need(out.is_absolute() and out.resolve()==out and not out.exists() and not out.is_relative_to(src) and not out.is_relative_to(marker.parent),"separate fresh author/cold output")
    fresh(out);target=source if mode=="author" else authored_path
    if mode=="cold":read(target,authored_pin)
    need(bpy.ops.wm.open_mainfile(filepath=str(target),use_scripts=False)=={"FINISHED"} and not bpy.data.use_autopack and not bpy.context.preferences.filepaths.use_scripts_auto_execute,"actual independent source cold open")
    rows,_,_,_=measure_request(req["roles"],req["skin_raw_faces"],False);verify_live_cold(req,rows)
    skin=bpy.context.scene.objects[req["roles"][0]["object"]];mesh=skin.data
    inv=inventory(skin,sr["source_sha256"])
    need(len(mesh.vertices)==1538 and len(mesh.polygons)==1536 and len(inv["raw_face_sets"]["owner"]["faces"])==144 and canonical(inv)==ib,"actual exact synthetic raw topology/declared face-set")
    neutral=snapshot(skin);raw_expected=np.zeros(len(mesh.vertices),np.float32)
    for v in decl["core_vertex_ids"]:raw_expected[v]=1
    for row in decl["transition_rings"]:
        for v in row["vertex_ids"]:raw_expected[v]=row["weight"]
    if mode=="author":
        need(mesh.attributes.get(FIELD) is None,"no overwrite existing authored field")
        a=mesh.attributes.new(FIELD,"FLOAT","POINT");a.data.foreach_set("value",raw_expected);mesh.update();bpy.context.view_layer.update()
    actual=point(mesh);need(np.array_equal(actual,raw_expected),"actual authored raw POINT equals explicit declaration")
    rb=canonical({"schema":"fate.static-inspection.measured-raw-point-ownership.v1","source_sha256":sr["source_sha256"],"declaration_sha256":sr["declaration_sha256"],"values":actual.tolist()})
    rawargs=dict(inventory_bytes=ib,proposal_bytes=pb,declaration_bytes=db,actual_raw_values_bytes=rb,inventory_sha256=sr["inventory_sha256"],proposal_sha256=sr["proposal_sha256"],declaration_sha256=sr["declaration_sha256"],actual_raw_values_sha256=sha(rb))
    rawproof=validate_raw(**rawargs);same(neutral,snapshot(skin));ev=eval_point(skin)
    tagname="AbstractTemporaryRawParent";need(mesh.attributes.get(tagname) is None,"fresh temporary parent tag");tag=mesh.attributes.new(tagname,"INT","FACE")
    try:
        tag.data.foreach_set("value",np.arange(1,len(mesh.polygons)+1,dtype=np.int32));mesh.update();bpy.context.view_layer.update()
        tagged=snapshot(skin,tagname);same(neutral,tagged);need(np.array_equal(ev,eval_point(skin)),"temporary tag did not alter actual POINT")
        pp,tt,tp=tagged[2],tagged[0][4],tagged[0][6]
        need(pp is not None and len(tt)<=500000,"actual full parent rows")
        pr=[[int(pp[p]),[int(x) for x in t]] for p,t in zip(tp,tt,strict=True)]
    finally:mesh.attributes.remove(tag);mesh.update();bpy.context.view_layer.update()
    same(neutral,snapshot(skin));need(np.array_equal(ev,eval_point(skin)),"actual restored untagged POINT exact")
    after,_,_,_=measure_request(req["roles"],req["skin_raw_faces"],False);verify_live_cold(req,after)
    eb=canonical(ev.tolist());pbrows=canonical(pr)
    graph=validate_evaluated(**rawargs,actual_triangle_rows=pr,actual_values=ev.tolist(),actual_evaluated_values_sha256=sha(eb),full_eval_before_sha256=rows[0]["evaluated_sha256"],full_eval_after_sha256=after[0]["evaluated_sha256"],independently_pinned_eval_sha256=base["roles"][0]["evaluated_sha256"],selection_bytes=mb,selection_sha256=sha(mb))
    if mode=="author":
        authored_path=out/"authored-companion.blend";bpy.context.preferences.filepaths.save_version=0
        need(bpy.ops.wm.save_as_mainfile(filepath=str(authored_path),compress=True)=={"FINISHED"},"actual separately authored file")
        authored_pin=sha(authored_path.read_bytes())
    need(sha(source.read_bytes())==sr["source_sha256"] and sha(authored_path.read_bytes())==authored_pin,"exact original and authored saved sources")
    for name,data in (("raw-point.json",rb),("evaluated-values.json",eb),("evaluated-parent-rows.json",pbrows)):exclusive(out/name,data)
    if mode=="cold":
        table=measure_ownership(skin,bpy.context.evaluated_depsgraph_get(),FIELD,authored_pin,w,mask)
        need(all(v==float(ev[i]) for i,v in table["rows"]),"actual cold selected POINT table matches actual full array")
        exclusive(out/"selected-table.json",canonical(table))
    receipt={"kind":"actual guarded technical reference POINT field, no art","mode":mode,"original_source_sha256":sr["source_sha256"],"authored_source_sha256":authored_pin,"declaration_sha256":sr["declaration_sha256"],"actual_raw_point_sha256":sha(rb),"actual_l2_values_sha256":sha(eb),"actual_l2_parent_rows_sha256":sha(pbrows),"original_full_l2_sha256":base["roles"][0]["evaluated_sha256"],"raw":rawproof,"graph_policy":graph,"actual_same_source_capture_no_clipping":True,"cold_verified":mode=="cold","stageable":False,"art_accepted":False}
    exclusive(out/"capture-receipt.json",canonical(receipt));print("ACTUAL ABSTRACT COMPANION FIELD",mode,json.dumps(graph,sort_keys=True),flush=True)
def main():
    args=sys.argv[sys.argv.index("--")+1:];mode=args[0]
    if mode in ("create","create-front","create-closed-front"):need(len(args)==2,"create arguments");create(Path(args[1]),front=mode!="create",closed=mode=="create-closed-front")
    elif mode in ("author","author-closed"):need(len(args)==5,"author arguments");capture("author",Path(args[1]),args[2],args[3],Path(args[4]),closed=mode=="author-closed")
    elif mode in ("cold","cold-closed"):need(len(args)==7,"cold arguments");capture("cold",Path(args[1]),args[2],args[3],Path(args[4]),Path(args[5]),args[6],closed=mode=="cold-closed")
    else:raise ValueError("explicit fixture mode")
if __name__=="__main__":main()
