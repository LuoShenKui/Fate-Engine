"""Actual abstract closed grid authoring/cold POINT witness; no human inputs."""
import bpy,sys,json,stat
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parent))
from static_inspection_request import SCHEMA,canonical,sha,need,exclusive,validate,regular,read_request,verify_live_cold
from static_inspection_child import measure_request
from static_inspection_synthetic_blender import cube,mat,refusal
from capture_static_inspection_ownership import measure_ownership
from static_inspection_face_ownership import validate_table
ATTR="AbstractAuthoredOwnership"
def read_pinned(p,pin,lim=256*1024*1024):
    raw=regular(p,lim);need(sha(raw)==pin,"exact independent synthetic input pin");return raw
def fresh(out):
    need(out.is_absolute() and out.resolve()==out and not out.exists(),"fresh canonical synthetic output")
    out.mkdir(mode=0o700);need(stat.S_IMODE(out.stat().st_mode)==0o700,"private synthetic directory")
def startup():
    need(bpy.app.background and not bpy.data.filepath and not bpy.context.preferences.filepaths.use_scripts_auto_execute and "--factory-startup" in sys.argv and "--disable-autoexec" in sys.argv,"fresh factory noautoexec")
def grid():
    N=12;vertices=[];lookup={};faces=[];chart=[];selected=[]
    # Explicit synthetic closed cube grid. For each face use outward-oriented axes.
    for axis,side,uaxis,vaxis in ((0,0,2,1),(0,N,1,2),(1,0,0,2),(1,N,2,0),(2,0,1,0),(2,N,0,1)):
        for u in range(N):
            for v in range(N):
                corners=[]
                for a,b in ((u,v),(u+1,v),(u+1,v+1),(u,v+1)):
                    q=[0,0,0];q[axis]=side;q[uaxis]=a;q[vaxis]=b;q=tuple(q)
                    if q not in lookup:lookup[q]=len(vertices);vertices.append(q)
                    corners.append(lookup[q])
                if axis==2 and side==N:selected.append(len(faces))
                faces.append(corners);chart.append((axis,side,u,v))
    me=bpy.data.meshes.new("AbstractOwnershipGrid.mesh");me.from_pydata([tuple(.1*(a-N/2) for a in q) for q in vertices],[],faces);me.update()
    ob=bpy.data.objects.new("AbstractOwnershipGrid",me);bpy.context.scene.collection.objects.link(ob)
    uv=me.uv_layers.new(name="UV0")
    for p,(axis,side,u,v) in zip(me.polygons,chart):
        p.use_smooth=True
        for l,(a,b) in zip(p.loop_indices,((u,v),(u+1,v),(u+1,v+1),(u,v+1))):
            # Intentional synthetic UV seam at the middle of each chart.
            U=(.1+.35*a/6) if u<6 else (.55+.35*(a-6)/6)
            uv.data[l].uv=(U,.1+.8*b/N)
    uv.active_render=True
    # Explicit abstract raw authored values: broad plateaus and a transition.
    # No human/geometry-fitting inference. IDs and values retained before source save.
    plan=[[i,0.0 if x<=4 else 1.0 if x>=8 else (x-4)/4] for i,(x,y,z) in enumerate(vertices)]
    need(len(selected)==N*N and len(vertices)==6*N*N+2,"exact closed abstract geometry")
    return ob,selected,plan
def create(out):
    startup();need(bpy.ops.wm.read_factory_settings(use_empty=True)=={"FINISHED"} and not bpy.data.filepath and not bpy.context.preferences.filepaths.use_scripts_auto_execute and not bpy.context.scene.objects,"empty actual factory")
    fresh(out);skin,faces,plan=grid();l=cube("AbstractFieldLeft",(.32,-.7,.2),.2);r=cube("AbstractFieldRight",(-.32,-.7,.2),.2)
    l.parent=skin;r.parent=skin
    mat(skin,"AbstractFieldSkinPigment",(21,32,43,255),out);mat(l,"AbstractFieldLeftPigment",(72,83,94,255),out);mat(r,"AbstractFieldRightPigment",(105,116,127,255),out)
    bpy.context.view_layer.objects.active=skin;skin.select_set(True);m=skin.modifiers.new("Abstract field L2","MULTIRES")
    for _ in range(2):need(bpy.ops.object.multires_subdivide(modifier=m.name,mode="CATMULL_CLARK")=={"FINISHED"},"actual grid multires")
    m.levels=m.render_levels=2;bpy.context.view_layer.update()
    source=out/"neutral.blend";bpy.context.preferences.filepaths.save_version=0;need(bpy.ops.wm.save_as_mainfile(filepath=str(source),compress=True)=={"FINISHED"},"fresh neutral source save")
    sh=sha(source.read_bytes());specs=[{"role":role,"object":o.name,"material":o.data.materials[0].name} for role,o in zip(("Skin","LeftEye","RightEye"),(skin,l,r))]
    rows,_,_,_=measure_request(specs,faces,False);request=validate({"schema":SCHEMA,"source_sha256":sh,"roles":rows,"skin_raw_faces":faces})
    rawplan={"kind":"explicit abstract grid POINT values","source_sha256":sh,"attribute":ATTR,"rows":plan}
    exclusive(out/"request.json",canonical(request));exclusive(out/"authored-raw-plan.json",canonical(rawplan))
    need(sha(source.read_bytes())==sh and skin.data.attributes.get(ATTR) is None,"neutral source unchanged/unmarked")
    exclusive(out/"source-receipt.json",canonical({"source_sha256":sh,"request_sha256":sha(canonical(request)),"plan_sha256":sha(canonical(rawplan)),"selected_raw_faces":len(faces),"source_raw_vertices":len(plan)}))
def input_data(neutral,cold,source_pin,request_pin,plan_pin,witness_pin,mask_pin):
    source=neutral/"neutral.blend";q=neutral/"request.json"
    read_pinned(source,source_pin);request=read_request(source,q,request_pin)
    plan=json.loads(read_pinned(neutral/"authored-raw-plan.json",plan_pin))
    w=json.loads(read_pinned(cold/"measured.json",witness_pin));mask=json.loads(read_pinned(cold/"selection.json",mask_pin))
    need(plan["source_sha256"]==source_pin and request["source_sha256"]==source_pin and w["source_sha256"]==source_pin and mask["source_sha256"]==source_pin and plan["attribute"]==ATTR,"exact neutral field source binding")
    return source,request,plan,w,mask
def open_exact(source):
    need(bpy.ops.wm.open_mainfile(filepath=str(source),use_scripts=False)=={"FINISHED"} and not bpy.data.use_autopack and not bpy.context.preferences.filepaths.use_scripts_auto_execute,"actual pinned cold open")
def author(neutral,cold,out,pins):
    startup();source,request,plan,w,mask=input_data(neutral,cold,*pins);fresh(out);open_exact(source)
    skin=bpy.context.scene.objects[request["roles"][0]["object"]];me=skin.data
    need(me.attributes.get(ATTR) is None and len(me.vertices)==len(plan["rows"]) and [row[0] for row in plan["rows"]]==list(range(len(me.vertices))),"exact explicit raw plan/neutral grid")
    # Actual missing/wrong-domain and wrong-type negative, restored before save.
    refusal(lambda:measure_ownership(skin,bpy.context.evaluated_depsgraph_get(),ATTR,pins[0],w,mask),"missing actual POINT")
    for domain,typ in (("FACE","FLOAT"),("POINT","INT")):
        a=me.attributes.new(ATTR,typ,domain);bpy.context.view_layer.update()
        try:refusal(lambda:measure_ownership(skin,bpy.context.evaluated_depsgraph_get(),ATTR,pins[0],w,mask),"wrong actual "+domain+"/"+typ)
        finally:me.attributes.remove(a);bpy.context.view_layer.update()
    a=me.attributes.new(ATTR,"FLOAT","POINT")
    for i,v in plan["rows"]:a.data[i].value=v
    bpy.context.view_layer.update();need([float(x.value) for x in a.data]==[v for _,v in plan["rows"]],"exact authored abstract raw scalar values")
    live,_,_,_=measure_request(request["roles"],request["skin_raw_faces"],False);verify_live_cold(request,live)
    dest=out/"authored.blend";bpy.context.preferences.filepaths.save_version=0
    need(bpy.ops.wm.save_as_mainfile(filepath=str(dest),compress=True)=={"FINISHED"},"fresh separately authored source save")
    ah=sha(dest.read_bytes());table=measure_ownership(skin,bpy.context.evaluated_depsgraph_get(),ATTR,ah,w,mask)
    need(sha(dest.read_bytes())==ah and sha(source.read_bytes())==pins[0],"both exact source files unchanged")
    exclusive(out/"ownership.json",canonical(table));exclusive(out/"authored-receipt.json",canonical({"authored_source_sha256":ah,"table_sha256":sha(canonical(table)),"source_sha256":pins[0],"actual_missing_domain_type_refused":True,"all_original_roles_exact":True}))
def verify(neutral,cold,authored,out,pins,authored_pin,table_pin):
    startup();source,request,plan,w,mask=input_data(neutral,cold,*pins)
    path=authored/"authored.blend";read_pinned(path,authored_pin);prior=json.loads(read_pinned(authored/"ownership.json",table_pin));fresh(out);open_exact(path)
    skin=bpy.context.scene.objects[request["roles"][0]["object"]];a=skin.data.attributes[ATTR]
    need(a.domain=="POINT" and a.data_type=="FLOAT" and [float(x.value) for x in a.data]==[v for _,v in plan["rows"]],"actual cold authored raw POINT values exact")
    live,_,_,_=measure_request(request["roles"],request["skin_raw_faces"],False);verify_live_cold(request,live)
    table=measure_ownership(skin,bpy.context.evaluated_depsgraph_get(),ATTR,authored_pin,w,mask)
    need(canonical(table)==canonical(prior),"independent actual cold full scalar table exact")
    # Second independent direct evaluated scalar array read, not a fake analytic interpolation.
    e=skin.evaluated_get(bpy.context.evaluated_depsgraph_get());m=e.to_mesh(preserve_all_data_layers=True,depsgraph=bpy.context.evaluated_depsgraph_get())
    try:
        q=m.attributes[ATTR];need(q.domain=="POINT" and q.data_type=="FLOAT" and len(q.data)==len(m.vertices),"actual evaluated POINT type/count")
        actual=[[i,float(q.data[i].value)] for i,_ in table["rows"]]
        need(actual==table["rows"],"actual independent direct evaluated array exact")
    finally:e.to_mesh_clear()
    counts={"zero":sum(v==0 for _,v in actual),"full":sum(v==1 for _,v in actual),"interior":sum(.05<=v<=.95 for _,v in actual),"distinct":len({v for _,v in actual}),"referenced":len(actual)}
    need(all(counts[k]>0 for k in ("zero","full","interior")) and counts["distinct"]>=3,"actual plateaus/transition positive")
    need(sha(source.read_bytes())==pins[0] and sha(path.read_bytes())==authored_pin,"source files unchanged")
    exclusive(out/"cold-point-receipt.json",canonical({"authored_source_sha256":authored_pin,"table_sha256":table_pin,"counts":counts,"cold_exact":True,"all_original_roles_exact":True,"direct_array_exact":True,"no_interpolation_algorithm_claim":True}))
    print("ACTUAL ABSTRACT COLD POINT",json.dumps(counts,sort_keys=True),flush=True)
def main():
    args=sys.argv[sys.argv.index("--")+1:];mode=args[0]
    if mode=="create":need(len(args)==2,"explicit create args");create(Path(args[1]))
    elif mode=="author":need(len(args)==9,"explicit author args");author(*map(Path,args[1:4]),args[4:])
    elif mode=="verify":need(len(args)==12,"explicit verify args");verify(*map(Path,args[1:5]),args[5:10],args[10],args[11])
    else:raise ValueError("explicit abstract POINT mode")
if __name__=="__main__":main()
