"""Explicit artist partial capture in a private Base copy, no rig or weights."""
import json,os,sys,hashlib
import numpy as np
from pathlib import Path
import bpy
sys.path.insert(0,str(Path(__file__).resolve().parent))
from fate_artist_standard_neutral_rig import SOURCE_PINS,NAMES,pin,sha,open_source,source_state,camera_state
from standard_neutral_rig_contract import digest,need,read_json
from partial_landmark_contract import SCHEMA,ROLES,validate

def inventory(scene,path):
    need(Path(bpy.data.filepath).resolve()==path and not bpy.context.preferences.filepaths.use_scripts_auto_execute and not bpy.data.use_autopack,
         "Exact private current file/no-autoexec")
    for im in bpy.data.images:
        need(im.name=="Render Result" and im.type=="RENDER_RESULT" and im.source=="VIEWER" and not im.filepath and not im.filepath_raw and
             not im.packed_file and not im.packed_files and not im.has_data and tuple(im.size)==(0,0),"Unexpected image content")
    need(not bpy.data.libraries and not bpy.data.texts and len(bpy.data.scenes)==1 and set(bpy.data.objects)==set(scene.objects) and
         {o.name for o in scene.objects if o.type=="MESH"}=={v[0] for v in NAMES.values()} and all(o.type in ("MESH","CAMERA") for o in scene.objects) and
         set(bpy.data.meshes)=={o.data for o in scene.objects if o.type=="MESH"} and
         set(bpy.data.cameras)=={o.data for o in scene.objects if o.type=="CAMERA"} and not bpy.data.armatures and
         not bpy.data.actions and not bpy.data.materials and not bpy.data.node_groups and not bpy.data.curves and not bpy.data.lights and
         not scene.animation_data and (scene.world is None or not scene.world.animation_data) and scene.get("fate_cc0_standard_anatomy_base_candidate") and
         not scene.get("fate_workspace_stageable") and not scene.get("fate_art_accepted") and not scene.get("fate_native_accepted"),
         "Exact nonstageable neutral scene inventory")
def evaluated(scene):
    # Same actual evaluated L3 position/connectivity hashing as existing
    # prepare_standard_base_artist_handoff.evaluated_neutral.
    bpy.context.view_layer.update();dg=bpy.context.evaluated_depsgraph_get();out={}
    for name,*_ in NAMES.values():
        o=scene.objects[name];e=o.evaluated_get(dg);m=e.to_mesh(preserve_all_data_layers=True,depsgraph=dg)
        try:
            h=hashlib.sha256();counts=[len(m.vertices),len(m.edges),len(m.polygons),len(m.loops)];h.update(np.asarray(counts,dtype="<u8").tobytes())
            for seq,prop,dtype,n in ((m.vertices,"co","<f4",counts[0]*3),(m.edges,"vertices","<i4",counts[1]*2),(m.polygons,"loop_start","<i4",counts[2]),(m.polygons,"loop_total","<i4",counts[2]),(m.loops,"vertex_index","<i4",counts[3])):
                a=np.empty(n,dtype=dtype);seq.foreach_get(prop,a);need(np.isfinite(a).all(),"Actual evaluated neutral nonfinite");h.update(a.tobytes())
            out[name]={"vertex_edge_polygon_loop_count":counts,"actual_evaluated_local_positions_connectivity_sha256":h.hexdigest()}
        finally:e.to_mesh_clear()
    return digest(out)

class Session:
    def __init__(self,base,source_sha,out,copy):
        self.base=base;self.sha=source_sha;self.out=out;self.copy=copy;self.records={};self.revision=0
        self.scene=bpy.context.scene;self.before,self.meshes=source_state(self.scene)
        self.cams=camera_state(self.scene);self.witness=digest(self.before);inventory(self.scene,self.copy);self.evaluated=evaluated(self.scene)
    def guard(self):
        need(bpy.context.scene==self.scene and not bpy.data.use_autopack and sha(self.base)==self.sha,"Exact protected original source")
        inventory(self.scene,self.copy);need(sha(self.copy)==self.sha,"Private workfile was saved/changed; restart capture")
        now,meshes=source_state(self.scene)
        need(now==self.before and camera_state(self.scene)==self.cams,"Source geometry/UV/world/parent/camera changed")
        need(evaluated(self.scene)==self.evaluated,"Actual evaluated L3 neutral changed")
        return meshes
    def capture(self,role,bary,axis):
        body=self.scene.objects[NAMES["body"][0]]
        need(bpy.context.object==body and body.mode=="EDIT","Edit exact body; select exactly one actual triangle's three vertices")
        bpy.ops.object.mode_set(mode="OBJECT")
        meshes=self.guard();domain=meshes["body"]
        selected={v.index for v in body.data.vertices if v.select}
        tris=[t for t in domain["triangles"] if set(t)==selected]
        need(len(selected)==3 and len(tris)==1,"Select exactly three vertices of one actual oriented triangle")
        tri=tris[0];point=[sum(bary[k]*domain["vertices"][tri[k]][j] for k in range(3)) for j in range(3)]
        row={"role":role,"position_m":list(self.scene.cursor.location),"anchor":{"mesh":"body","triangle":list(tri),"barycentric":list(bary),"surface_m":point},
             "roll_axis_unit":list(axis),"operator_confirmed":True}
        next_records=dict(self.records);next_records[role]=row
        doc={"schema":SCHEMA,"source_sha256":self.sha,"source_witness_sha256":self.witness,"evaluated_neutral_sha256":self.evaluated,"records":[next_records[r] for r in ROLES if r in next_records],
             "missing_roles":[r for r in ROLES if r not in next_records],"stageable":False}
        validate(doc,self.sha,self.witness,self.evaluated,meshes)
        self.guard()
        path=self.out/("landmarks-%04d.json"%(self.revision+1))
        with os.fdopen(os.open(path,os.O_WRONLY|os.O_CREAT|os.O_EXCL,0o600),"w",encoding="utf8") as f:
            json.dump(doc,f,sort_keys=True,allow_nan=False,indent=2);f.write("\n")
        self.records=next_records;self.revision+=1
        return path.name
SESSION=None
class FATE_OT_partial_landmark(bpy.types.Operator):
    bl_idname="fate.capture_partial_landmark";bl_label="Capture explicit landmark"
    def execute(self,context):
        ui=context.window_manager
        if not ui.fate_confirm:
            self.report({"ERROR"},"Confirm the selected anatomical patch, cursor pivot and roll axis");return {"CANCELLED"}
        ui.fate_confirm=False
        try:
            name=SESSION.capture(ui.fate_role,tuple(ui.fate_bary),tuple(ui.fate_axis))
            self.report({"INFO"},"Private partial revision "+name);return {"FINISHED"}
        except (ValueError,RuntimeError,OSError) as e:
            self.report({"ERROR"},str(e));return {"CANCELLED"}
class FATE_PT_partial_landmark(bpy.types.Panel):
    bl_label="Fate: Partial Anatomy Evidence";bl_space_type="VIEW_3D";bl_region_type="UI";bl_category="Fate Landmarks"
    def draw(self,context):
        l=self.layout;w=context.window_manager
        l.label(text="Unreviewed; no rig, weights or export")
        l.label(text="Place cursor at actual internal pivot")
        l.label(text="Edit body: select triangle's 3 vertices")
        l.prop(w,"fate_role");l.prop(w,"fate_bary");l.prop(w,"fate_axis");l.prop(w,"fate_confirm")
        l.operator("fate.capture_partial_landmark")
        l.label(text="Captured %d / %d"%(len(SESSION.records),len(ROLES)))
        for role in ROLES:l.label(text=role+(": captured" if role in SESSION.records else ": missing"))
def setup(base,source_sha,out):
    global SESSION
    original=pin(base,source_sha);out=Path(out)
    need(out.is_absolute() and out.parent.resolve(strict=True)==out.parent and not out.exists() and not out.is_symlink(),"Fresh private directory")
    out.mkdir(mode=0o700)
    copy=out/"Private-Landmark-Workfile.blend"
    with original.open("rb") as r,os.fdopen(os.open(copy,os.O_WRONLY|os.O_CREAT|os.O_EXCL,0o600),"wb") as f:
        while chunk:=r.read(1024*1024):f.write(chunk)
    need(sha(copy)==source_sha and sha(original)==source_sha,"Exact fresh private copy")
    open_source(copy);SESSION=Session(original,source_sha,out,copy)
    bpy.types.WindowManager.fate_role=bpy.props.EnumProperty(items=[(r,r,r) for r in ROLES])
    bpy.types.WindowManager.fate_bary=bpy.props.FloatVectorProperty(name="Explicit barycentric weights",size=3,min=0,max=1,default=(0,0,0))
    bpy.types.WindowManager.fate_axis=bpy.props.FloatVectorProperty(name="Explicit world roll axis",size=3,min=-1,max=1,default=(0,0,0))
    bpy.types.WindowManager.fate_confirm=bpy.props.BoolProperty(name="I confirm actual patch, pivot and axis",default=False)
    bpy.utils.register_class(FATE_OT_partial_landmark);bpy.utils.register_class(FATE_PT_partial_landmark)
def cold(base,source_sha,partial,partial_sha):
    original=pin(base,source_sha);p=pin(partial,partial_sha)
    scene=open_source(original);before,meshes=source_state(scene);doc,h=read_json(p,1024*1024)
    need(h==partial_sha,"Exact partial evidence hash")
    inventory(scene,original);out=validate(doc,source_sha,digest(before),evaluated(scene),meshes)
    need(sha(original)==source_sha and sha(p)==partial_sha,"Source/evidence unchanged")
    print(json.dumps({"cold_partial_validated":True,"captured_roles":len(out),"missing_roles":doc["missing_roles"],"partial_sha256":h,"stageable":False,"rig_created":False,"weights_created":False,"artist_accepted":False},sort_keys=True))
if __name__=="__main__":
    need(not bpy.data.filepath and not bpy.context.preferences.filepaths.use_scripts_auto_execute and sys.argv.count("--")==1,"Isolated factory startup only")
    f=sys.argv[1:sys.argv.index("--")];a=sys.argv[sys.argv.index("--")+1:]
    prefix=["--factory-startup"]+(["-b"] if bpy.app.background else [])+["--disable-autoexec","-t","1","--python-exit-code","2","--python"]
    need(f[:-1]==prefix and Path(f[-1]).resolve(strict=True)==Path(__file__).resolve(strict=True),"Exact isolated startup argv")
    need(a and ((a[0]=="capture" and not bpy.app.background and len(a)==4) or (a[0]=="cold" and bpy.app.background and len(a)==5)) and a[2] in SOURCE_PINS,"Exact supported Base and explicit mode")
    if a[0]=="capture":setup(*a[1:])
    else:cold(*a[1:])
