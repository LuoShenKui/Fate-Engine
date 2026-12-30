"""Actual Blender original synthetic structural hand patch fixture, not art."""
import bpy,bmesh,sys,json,math,hashlib
from pathlib import Path
from collections import defaultdict
from mathutils import Vector,Quaternion
sys.path.insert(0,str(Path(__file__).parent));import fate_hand_retopology as h
mode,out,*args=sys.argv[sys.argv.index("--")+1:];out=Path(out);out.mkdir(exist_ok=True,parents=True)
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
h.register()
def refuse(name,fn,part,neg):
    try:fn()
    except ValueError as e:assert part.lower()in str(e).lower(),(name,str(e));neg[name]=str(e);return
    raise AssertionError(name+" unexpectedly accepted")
if mode=="original":
    before=sha(Path(bpy.data.filepath));sc=next(s for s in bpy.data.scenes if s.get("fate_offline_body_v03"));bpy.context.window.scene=sc
    o=sc.objects["Fate_OriginalBody_Authoring_v03_UNAPPROVED"];r=sc.objects[sc["fate_keypose_rig"]];neg={}
    refuse("unlabeled_original_v03",lambda:h.audit(o,r,"L"),"Missing explicit edge semantic WRIST_JOIN",neg)
    assert sha(Path(bpy.data.filepath))==before
    (out/"original-unlabeled-refusal.json").write_text(json.dumps({"scope":"original V03 missing explicit patch semantic labels, not art verdict","source_sha256":before,"source_unchanged":True,"negatives":neg},indent=2))
elif mode=="build":
    bpy.ops.wm.read_factory_settings(use_empty=True);scene=bpy.context.scene
    # Entirely independently constructed connected structural palm lattice
    # with four separate top holes and one side thumb hole. This is a
    # test witness, NOT professional human hand artwork or copied CC0 geometry.
    nx,nz,ny=13,4,4
    xx=[(i-nx*.5)*.0055 for i in range(nx+1)];zz=[(i-nz*.5)*.0045 for i in range(nz+1)];yy=[i*.012 for i in range(ny+1)]
    coords=[];faces=[];weights=[];grid={}
    hand="Fate_Hand.L";fore="Fate_ForeArm.L"
    def add(p,w):coords.append(Vector(p));weights.append(dict(w));return len(coords)-1
    def g(x,y,z):
        key=(x,y,z)
        if key not in grid:grid[key]=add((xx[x],yy[y],zz[z]),{hand:.5,fore:.5} if y==0 else {hand:1.})
        return grid[key]
    def rect(a,b,c,d):
        return [(x,b)for x in range(a,c)]+[(c,y)for y in range(b,d)]+[(x,d)for x in range(c,a,-1)]+[(a,y)for y in range(d,b,-1)]
    boundary=rect(0,0,nx,nz)
    holes={"Index":1,"Middle":4,"Ring":7,"Little":10}
    for y in range(ny):
        for (x,z),(u,w) in zip(boundary,boundary[1:]+boundary[:1]):
            # Thumb actual side hole: x=0, y indices 1..3, z indices1..3.
            if x==u==0 and y in(1,2)and min(z,w)in(1,2):continue
            faces.append((g(x,y,z),g(u,y,w),g(u,y+1,w),g(x,y+1,z)))
    for x in range(nx):
        for z in range(nz):
            if z in(1,2)and any(a<=x<a+2 for a in holes.values()):continue
            faces.append((g(x,ny,z),g(x+1,ny,z),g(x+1,ny,z+1),g(x,ny,z+1)))
    paths={"WRIST_JOIN":[g(x,0,z)for x,z in boundary],"PALM_SUPPORT":[g(x,1,z)for x,z in boundary],
           "DORSAL_KNUCKLE_ARC":[g(x,ny,nz)for x in range(nx+1)]}
    marks={};bones={fore:(Vector((0,-.04,0)),Vector((0,0,0)),None),hand:(Vector((0,0,0)),Vector((0,.048,0)),fore)}
    root_indices={};first_indices={}
    for d in h.DIGITS:
        if d=="Thumb":
            root=[g(0,y,z)for y,z in rect(1,1,3,3)];axis=Vector((-1,0,0))
        else:
            a=holes[d];root=[g(x,ny,z)for x,z in rect(a,1,a+2,3)];axis=Vector((0,1,0))
        ctr=sum((coords[i]for i in root),Vector())/len(root);d1=f"Fate_{d}1.L";d2=f"Fate_{d}2.L"
        short=0.024;long=0.020
        bones[d1]=(ctr,ctr+axis*short,hand);bones[d2]=(ctr+axis*short,ctr+axis*(short+long),d1)
        root_indices[d]=root;last=root
        levels=[(.003,.95,{hand:.45,d1:.55}),(.010,.90,{hand:.15,d1:.85}),(.019,.83,{d1:.85,d2:.15}),(.024,.80,{d1:.5,d2:.5}),(.030,.76,{d1:.15,d2:.85}),(.039,.55,{d2:1.})]
        for j,(dist,radius,w)in enumerate(levels):
            nxt=[add(ctr+axis*dist+(coords[i]-ctr)*radius,w)for i in root]
            for a,b,c,e in zip(last,last[1:]+last[:1],nxt[1:]+nxt[:1],nxt):faces.append((a,b,c,e))
            if j<5:paths[f"{d}_{h.BANDS[j]}"]=nxt
            if j==0:first_indices[d]=dict(zip(root,nxt));marks[f"{d}_KNUCKLE"]=nxt[0]
            if j==5:marks[f"{d}_PAD"]=nxt[0]
            last=nxt
        tip=add(ctr+axis*.044,{d2:1.});marks[f"{d}_TIP"]=tip
        for a,b in zip(last,last[1:]+last[:1]):faces.append((a,b,tip))
    # Explicit actual path endpoints on MCP_IN; web runs through the independent
    # root hole boundaries and real connecting palm edges, not inferred pairing.
    for a,b in h.WEB_PAIRS:
        if a=="Thumb":
            mid=[g(0,3,2),g(0,4,2),g(1,4,2)]
        else:
            mid=[g(holes[a]+2,4,2),g(holes[b],4,2)]
        paths[f"WEB_{a}_{b}"]=[first_indices[a][mid[0]]]+mid+[first_indices[b][mid[-1]]]
    used=sorted({i for f in faces for i in f});remap={x:i for i,x in enumerate(used)}
    coords=[coords[i]for i in used];weights=[weights[i]for i in used];faces=[tuple(remap[i]for i in x)for x in faces];paths={k:[remap[i]for i in v]for k,v in paths.items()};marks={k:remap[v]for k,v in marks.items()}
    mesh=bpy.data.meshes.new("Synthetic independent hand structural patch");mesh.from_pydata(coords,[],faces);mesh.update()
    # Actual consistently oriented connected patch.
    bm=bmesh.new();bm.from_mesh(mesh);bmesh.ops.recalc_face_normals(bm,faces=list(bm.faces));bm.to_mesh(mesh);bm.free();mesh.update()
    o=bpy.data.objects.new("Synthetic_hand_patch",mesh);scene.collection.objects.link(o)
    material=bpy.data.materials.new("Synthetic_HandSkin");material["FateHandRole"]="HandSkin";mesh.materials.append(material)
    uv=mesh.uv_layers.new(name="Synthetic_explicit_UV")
    dim=math.ceil(math.sqrt(len(mesh.polygons)))
    for p in mesh.polygons:
        origin=Vector(((p.index%dim+.13)/dim,(p.index//dim+.13)/dim))
        corners=[(0,0),(.72,0),(.72,.72),(0,.72)]if len(p.vertices)==4 else[(0,0),(.72,0),(.36,.72)]
        for i,q in zip(p.loop_indices,corners):uv.data[i].uv=origin+Vector(q)/dim
    seam=h.role_edges(paths["WRIST_JOIN"],True)
    for e in mesh.edges:e.use_seam=h.edge(*e.vertices)in seam
    rig=bpy.data.objects.new("Synthetic_Fate_two_bone_hand",bpy.data.armatures.new("Synthetic_hand_rig"));scene.collection.objects.link(rig)
    bpy.context.view_layer.objects.active=rig;rig.select_set(True);bpy.ops.object.mode_set(mode="EDIT")
    for name,(start,end,parent)in bones.items():
        b=rig.data.edit_bones.new(name);b.head=start;b.tail=end
        if parent:b.parent=rig.data.edit_bones[parent]
    bpy.ops.object.mode_set(mode="OBJECT")
    for name in bones:
        group=o.vertex_groups.new(name=name)
        for i,w in enumerate(weights):
            if name in w:group.add([i],w[name],"REPLACE")
    mod=o.modifiers.new("ExactLinear","ARMATURE");mod.object=rig;mod.use_deform_preserve_volume=False;mod.use_bone_envelopes=False
    scene.fate_hand_rig=rig;scene.fate_hand_side="L"
    for x in bpy.context.selected_objects:x.select_set(False)
    o.select_set(True);bpy.context.view_layer.objects.active=o
    # Actual Edit mode semantic mark/recall for every real cycle and web path.
    bpy.ops.object.mode_set(mode="EDIT");bpy.context.tool_settings.mesh_select_mode=(False,True,False)
    for role,row in paths.items():
        expected=h.role_edges(row,role in h.RINGS);bpy.ops.mesh.select_all(action="DESELECT")
        bm=bmesh.from_edit_mesh(o.data);bm.verts.index_update()
        for e in bm.edges:
            if h.edge(*(v.index for v in e.verts))in expected:e.select_set(True)
        bmesh.update_edit_mesh(o.data,loop_triangles=False,destructive=False)
        scene.fate_hand_edge=role;assert bpy.ops.fate_hand.mark_edge()=={"FINISHED"}
        bpy.ops.mesh.select_all(action="DESELECT");assert bpy.ops.fate_hand.select_edge()=={"FINISHED"}
        bm=bmesh.from_edit_mesh(o.data);bm.verts.index_update();assert {h.edge(*(v.index for v in e.verts))for e in bm.edges if e.select}==expected
    bpy.context.tool_settings.mesh_select_mode=(True,False,False)
    for role,idx in marks.items():
        bpy.ops.mesh.select_all(action="DESELECT");bm=bmesh.from_edit_mesh(o.data);bm.verts.ensure_lookup_table();bm.verts[idx].select_set(True)
        bmesh.update_edit_mesh(o.data,loop_triangles=False,destructive=False);scene.fate_hand_landmark=role;assert bpy.ops.fate_hand.mark_landmark()=={"FINISHED"}
    bpy.ops.object.mode_set(mode="OBJECT");bpy.context.view_layer.update()
    a=h.audit(o,rig,"L");assert a["source_topology_pass"] and len(a["paths"])==len(h.RINGS+h.PATHS)
    assert bpy.ops.fate_hand.audit()=={"FINISHED"}
    for frame,angle in ((1,0),(1.25,5),(2,12),(3,0)):
        scene.frame_set(int(frame),subframe=frame-int(frame))
        for d in h.DIGITS:
            for i in(1,2):
                p=rig.pose.bones[f"Fate_{d}{i}.L"];p.rotation_mode="QUATERNION";p.rotation_quaternion=Quaternion((1,0,0),math.radians(angle*(.5 if d=="Thumb"else 1)*(1 if i==1 else .6)));p.keyframe_insert(data_path="rotation_quaternion",frame=frame)
    bpy.ops.mesh.primitive_uv_sphere_add(segments=12,ring_count=6,radius=.009,location=(.20,.20,0))
    collider=bpy.context.object;collider.name="Synthetic_collision_witness";scene.fate_hand_collider=collider;scene.fate_hand_start=1;scene.fate_hand_end=3
    bpy.context.view_layer.update();source_frame=scene.frame_current
    r=h.pose_review(scene,o,rig,"L",1,3,collider);assert r["sampled_source_pose_pass"]and len(r["samples"])==8 and r["explicit_key_times"]==[1.,1.25,2.,3.] and scene.frame_current==source_frame
    neg={}
    refuse("duplicate_registration",h.register,"already registered",neg)
    attr=mesh.attributes[h.EDGE_PREFIX+"Index_IP_CENTER"];i=next(i for i,v in enumerate(attr.data)if v.value);attr.data[i].value=0
    refuse("broken_cycle",lambda:h.audit(o,rig,"L"),"unbranched",neg);attr.data[i].value=1
    # Change actual IP labels, not a fake metadata flag.
    a1=mesh.attributes[h.EDGE_PREFIX+"Index_IP_IN"];a2=mesh.attributes[h.EDGE_PREFIX+"Index_IP_OUT"];v1=[x.value for x in a1.data];v2=[x.value for x in a2.data]
    for x,y,z,w in zip(a1.data,a2.data,v1,v2):x.value=w;y.value=z
    refuse("reversed_actual_ip_rings",lambda:h.audit(o,rig,"L"),"bracket",neg)
    for x,y,z,w in zip(a1.data,a2.data,v1,v2):x.value=z;y.value=w
    # Explicit unrelated digit influence.
    i=paths["Index_MCP_OUT"][0];g=o.vertex_groups["Fate_Ring1.L"];g.add([i],.1,"REPLACE")
    refuse("unnormalized_weight",lambda:h.audit(o,rig,"L"),"normalized",neg);g.remove([i])
    # Weight remains normalized, but role-local influence is wrong.
    ux=o.vertex_groups["Fate_Index1.L"];old=ux.weight(i);ux.add([i],old-.2,"REPLACE");g.add([i],.2,"REPLACE")
    refuse("wrong_named_digit",lambda:h.audit(o,rig,"L"),"unrelated",neg);g.remove([i]);ux.add([i],old,"REPLACE")
    e=next(e for e in mesh.edges if e.use_seam);e.use_seam=False
    refuse("unmarked_wrist_seam",lambda:h.audit(o,rig,"L"),"UV seams",neg);e.use_seam=True
    old=collider.location.copy();collider.location=(.034,.024,0);bpy.context.view_layer.update()
    refuse("actual_collider_penetration",lambda:h.pose_review(scene,o,rig,"L",1,3,collider),"collider triangle contact",neg);collider.location=old;bpy.context.view_layer.update()
    # True dynamic-only collider failure: clear neutral at frame3, but intersect
    # the actual articulated source during an independently evaluated action key.
    for frame,loc in ((1,old),(2,Vector((.034,.024,0))),(3,old)):
        scene.frame_set(frame);collider.location=loc;collider.keyframe_insert(data_path="location",frame=frame)
    scene.frame_set(3);bpy.context.view_layer.update()
    refuse("dynamic_collider_penetration",lambda:h.pose_review(scene,o,rig,"L",1,3,collider),"collider triangle contact at 2.0",neg)
    collider.animation_data_clear();collider.location=old;bpy.context.view_layer.update()
    # Actual alternate action drives a deliberate extreme local twist; source
    # rig/action restored exactly and every original key remains untouched.
    orig_action=rig.animation_data.action;bad=orig_action.copy()
    rig.animation_data.action=bad;scene.frame_set(2)
    b=rig.pose.bones["Fate_Index2.L"];b.rotation_quaternion=Quaternion((0,1,0),math.pi);b.keyframe_insert(data_path="rotation_quaternion",frame=2)
    try:h.pose_review(scene,o,rig,"L",1,3,collider)
    except ValueError as err:
        assert "compression/reversal" in str(err) or "hand triangle overlap" in str(err),str(err)
        neg["actual_bad_twist_action"]=str(err)
    else:raise AssertionError("Actual severe dynamic twist accepted")
    rig.animation_data.action=orig_action;scene.frame_set(source_frame);bpy.context.view_layer.update()
    bpy.data.actions.remove(bad)
    refuse("out_of_action_range",lambda:h.pose_review(scene,o,rig,"L",1,4,collider),"frame interval",neg)
    mod.use_deform_preserve_volume=True;refuse("dual_quaternion_instead_linear",lambda:h.audit(o,rig,"L"),"linear armature",neg);mod.use_deform_preserve_volume=False
    assert h.pose_review(scene,o,rig,"L",1,3,collider)==r
    for v in bpy.context.selected_objects:v.select_set(False)
    o.select_set(True);bpy.context.view_layer.objects.active=o
    path=out/"exported-source-review.json";assert bpy.ops.fate_hand.review(filepath=str(path))=={"FINISHED"}
    assert json.loads(path.read_text())==json.loads(json.dumps(r))
    try:bpy.ops.fate_hand.review(filepath=str(path))
    except RuntimeError:pass
    assert json.loads(path.read_text())==json.loads(json.dumps(r));neg["occupied_export"]="prior file unchanged"
    h.unregister();assert not hasattr(bpy.types.Scene,"fate_hand_rig");h.register()
    assert h.pose_review(scene,o,rig,"L",1,3,collider)==r
    p=out/"Fate-hand-synthetic-structural.blend";bpy.ops.wm.save_as_mainfile(filepath=str(p),compress=True)
    (out/"receipt.json").write_text(json.dumps({"source_sha256":sha(p),"review":r,"negative":neg,"lifecycle":True,"synthetic_not_art":True},indent=2))
elif mode=="reopen":
    source=out/"Fate-hand-synthetic-structural.blend";before=sha(source);old=json.loads((out/"receipt.json").read_text());assert old["source_sha256"]==before
    bpy.ops.wm.open_mainfile(filepath=str(source),use_scripts=False)
    s=bpy.context.scene;o=s.objects["Synthetic_hand_patch"];rig=s.objects["Synthetic_Fate_two_bone_hand"];c=s.objects["Synthetic_collision_witness"]
    r=h.pose_review(s,o,rig,"L",1,3,c);assert json.loads(json.dumps(r))==old["review"] and sha(source)==before
    (out/"cold-reopen-receipt.json").write_text(json.dumps({"exact":True,"source_sha256":before,"review_sha256":h.digest(r),"synthetic_not_art":True},indent=2))
else:raise ValueError(mode)
