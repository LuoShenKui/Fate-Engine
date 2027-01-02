"""Opt-in Blender foreground panel; local unsigned inspection only.
Manually save source, select actual raw Skin faces in Edit mode, return to
Object mode at L2 and choose three actual mesh roles. Never auto-save.
"""
import bpy,os,sys,tempfile,subprocess,time
from pathlib import Path
from types import SimpleNamespace
from bpy.props import PointerProperty,StringProperty,FloatVectorProperty,FloatProperty,EnumProperty,BoolProperty
sys.path.insert(0,str(Path(__file__).resolve().parent))
from static_inspection_request import SCHEMA,canonical,sha,need,regular,exclusive,validate
from static_inspection_child import measure_request
from static_inspection_artist_revision import publish_revision
_active=None
def mesh_poll(self,obj):return obj.type=="MESH"
class FateReviewSettings(bpy.types.PropertyGroup):
    skin: PointerProperty(type=bpy.types.Object,poll=mesh_poll)
    left_eye: PointerProperty(type=bpy.types.Object,poll=mesh_poll)
    right_eye: PointerProperty(type=bpy.types.Object,poll=mesh_poll)
    output: StringProperty(name="New private revision folder",subtype="DIR_PATH")
    pivot: FloatVectorProperty(name="Native Y-up pivot (X,Z,-Y)",size=3)
    radius: FloatProperty(name="Metric radius (m)",default=.8,min=.15,max=2)
    front: EnumProperty(name="Native front",items=[("+z","+Z","Native +Z"),("-z","-Z","Native -Z")])
    confirm: BoolProperty(name="Confirm selected raw Skin faces and metric framing",default=False)
def source_and_selection(context):
    need(not bpy.app.background and context.mode=="OBJECT" and not bpy.context.preferences.filepaths.use_scripts_auto_execute,"foreground Object Mode with script autoexecute disabled")
    cfg=context.window_manager.fate_static_review;source=Path(bpy.data.filepath)
    need(source.suffix==".blend","explicit previously saved Blender workfile")
    source_sha=sha(regular(source,256*1024*1024))
    roles=[];objs=(cfg.skin,cfg.left_eye,cfg.right_eye)
    need(all(o is not None and o.type=="MESH" and len(o.material_slots)==1 and o.material_slots[0].material is not None for o in objs) and len({o.name for o in objs})==3,"explicit distinct three mesh/material role choices")
    for role,o in zip(("Skin","LeftEye","RightEye"),objs):
        roles.append({"role":role,"object":o.name,"material":o.material_slots[0].material.name})
    need(len(objs[0].modifiers)==1 and objs[0].modifiers[0].type=="MULTIRES" and objs[0].modifiers[0].levels==2,"artist must explicitly set existing saved L2 source")
    selected=sorted(p.index for p in objs[0].data.polygons if p.select)
    need(selected and cfg.confirm,"confirm explicit current raw selection and camera")
    frame={"pivot":list(cfg.pivot),"radius":cfg.radius,"front":cfg.front}
    return source,source_sha,roles,selected,frame
class FATE_OT_create_static_review_revision(bpy.types.Operator):
    bl_idname="fate.create_static_review_revision"
    bl_label="Create Review Revision"
    bl_description="Create a new local unsigned static inspection revision; no auto-save, rig or Project"
    @classmethod
    def poll(cls,context):return not bpy.app.background and context.mode=="OBJECT" and _active is None
    def finish(self,context,cancel=False):
        global _active
        proc=getattr(self,"proc",None)
        if proc is not None and proc.poll() is None:
            try:proc.terminate()
            except ProcessLookupError:pass
            try:proc.wait(timeout=.25)
            except subprocess.TimeoutExpired:
                try:proc.kill()
                except ProcessLookupError:pass
                try:proc.wait(timeout=.25)
                except subprocess.TimeoutExpired:pass
        log=getattr(self,"log",None)
        timer=getattr(self,"timer",None)
        if timer is not None:context.window_manager.event_timer_remove(timer);self.timer=None
        if proc is not None and proc.poll() is None:
            # No unbounded UI wait and no new operation while child survives.
            self.report({"ERROR"},"Cancelled child still stopping; review remains busy until reaped.")
            token=SimpleNamespace(proc=proc,log=log,reap_pending=True);_active=token
            def reap():
                global _active
                if token.proc.poll() is None:return .25
                if token.log is not None and not token.log.closed:token.log.close()
                if _active is token:_active=None
                return None
            try:bpy.app.timers.register(reap,first_interval=.25,persistent=True)
            except Exception:self.report({"ERROR"},"Automatic child reap registration failed; use Check Stopped Child to release busy after process exits.")
            return {"CANCELLED"}
        if log is not None and not log.closed:log.close()
        _active=None
        return {"CANCELLED"} if cancel else {"FINISHED"}
    def execute(self,context):
        global _active
        if _active is not None:return {"CANCELLED"}
        try:
            self.source,self.source_sha,self.roles,self.selected,self.frame=source_and_selection(context)
            cfg=context.window_manager.fate_static_review
            self.out=Path(cfg.output)
            need(self.out.is_absolute() and self.out.resolve()==self.out and not self.out.exists() and self.out.parent.is_dir() and not self.out.is_relative_to(self.source.parent),"explicit fresh canonical output outside source directory")
            # Expensive real live measurement; no geometry/mode/modifier state writes.
            rows,_,_,_=measure_request(self.roles,self.selected,False)
            self.request=validate({"schema":SCHEMA,"source_sha256":self.source_sha,"roles":rows,"skin_raw_faces":self.selected})
            need(source_and_selection(context)==(self.source,self.source_sha,self.roles,self.selected,self.frame),"live source/selection/metric changed during measurement")
            # Separate private request/log sibling, because the child reserves output outside inputs.
            self.reqdir=Path(tempfile.mkdtemp(prefix=".fate-review-request-",dir=self.out.parent))
            self.reqpath=self.reqdir/"request.json";data=canonical(self.request);exclusive(self.reqpath,data);self.reqsha=sha(data)
            b=Path(bpy.app.binary_path).resolve();need(b.is_absolute() and b.is_file(),"actual current trusted Blender executable")
            cmd=[str(b),"--factory-startup","-b","--disable-autoexec","-t","1","--python-exit-code","2","--python",str(Path(__file__).resolve().parent/"static_inspection_child.py"),"--",str(self.source),str(self.reqpath),str(self.out),self.reqsha]
            fd=os.open(self.reqdir/"child.log",os.O_WRONLY|os.O_CREAT|os.O_EXCL|os.O_NOFOLLOW,0o600);self.log=os.fdopen(fd,"wb")
            self.proc=subprocess.Popen(cmd,stdout=self.log,stderr=subprocess.STDOUT,env={**os.environ,"PYTHONDONTWRITEBYTECODE":"1","OMP_NUM_THREADS":"1"})
            self.started=time.monotonic();_active=self
            self.timer=context.window_manager.event_timer_add(.2,window=context.window);context.window_manager.modal_handler_add(self)
            self.report({"INFO"},"Cold review export running; Esc cancels. No source save.")
            return {"RUNNING_MODAL"}
        except Exception as e:self.report({"ERROR"},str(e));return self.finish(context,True)
    def modal(self,context,event):
        if event.type=="ESC" and event.value=="PRESS":self.report({"WARNING"},"Cancelled; incomplete local output is not a revision.");return self.finish(context,True)
        if event.type!="TIMER":return {"RUNNING_MODAL"}
        try:
            status=self.proc.poll()
            if status is None:
                need(time.monotonic()-self.started<=180,"cold export timed out")
                return {"RUNNING_MODAL"}
            self.log.close();need(status==0,"cold export failed; inspect retained local child log")
            need(source_and_selection(context)==(self.source,self.source_sha,self.roles,self.selected,self.frame),"source/selection/metric changed during cold export")
            rows,_,_,_=measure_request(self.roles,self.selected,False)
            need(rows==self.request["roles"],"actual live source changed during cold export")
            need(source_and_selection(context)==(self.source,self.source_sha,self.roles,self.selected,self.frame),"source/selection/metric changed during final live measurement")
            marker_sha=publish_revision(self.source,self.reqpath,self.reqsha,self.out,self.frame)
            context.window_manager.fate_static_review.confirm=False
            self.report({"INFO"},"Unsigned local review revision created; SHA "+marker_sha)
            return self.finish(context)
        except Exception as e:self.report({"ERROR"},str(e));return self.finish(context,True)
    def cancel(self,context):self.finish(context,True)
class FATE_OT_reap_static_review_child(bpy.types.Operator):
    bl_idname="fate.reap_static_review_child"
    bl_label="Check Stopped Child"
    @classmethod
    def poll(cls,context):return _active is not None and getattr(_active,"reap_pending",False)
    def execute(self,context):
        global _active
        token=_active
        if token.proc.poll() is None:
            self.report({"WARNING"},"Owned child still stopping; new review remains blocked.")
            return {"CANCELLED"}
        if token.log is not None and not token.log.closed:token.log.close()
        if _active is token:_active=None
        self.report({"INFO"},"Stopped child reaped; incomplete output is not a review revision.")
        return {"FINISHED"}
class FATE_PT_static_review(bpy.types.Panel):
    bl_label="Static Character Review"
    bl_idname="FATE_PT_static_review"
    bl_space_type="VIEW_3D";bl_region_type="UI";bl_category="Fate"
    def draw(self,context):
        l=self.layout;cfg=context.window_manager.fate_static_review
        l.label(text="Unsigned local inspection — not a Project asset")
        l.label(text="Save at L2; select raw Skin faces; return to Object Mode")
        for prop in ("skin","left_eye","right_eye","output","pivot","radius","front","confirm"):l.prop(cfg,prop)
        if cfg.skin and context.mode=="OBJECT":l.label(text="Selected raw faces: "+str(sum(p.select for p in cfg.skin.data.polygons)))
        l.operator(FATE_OT_create_static_review_revision.bl_idname)
        if _active is not None and getattr(_active,"reap_pending",False):l.operator(FATE_OT_reap_static_review_child.bl_idname)
classes=(FateReviewSettings,FATE_OT_create_static_review_revision,FATE_OT_reap_static_review_child,FATE_PT_static_review)
def register():
    for c in classes:bpy.utils.register_class(c)
    bpy.types.WindowManager.fate_static_review=PointerProperty(type=FateReviewSettings)
def unregister():
    need(_active is None,"cancel active local revision before unloading operator")
    del bpy.types.WindowManager.fate_static_review
    for c in reversed(classes):bpy.utils.unregister_class(c)

if __name__=="__main__":register()
