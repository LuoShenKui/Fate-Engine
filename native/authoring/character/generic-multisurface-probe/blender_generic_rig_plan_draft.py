"""Transient Blender selection-to-existing-v2-plan authoring. No source writes."""
import bpy,sys,json
import copy
from pathlib import Path
from bpy.app.handlers import persistent
from bpy.props import BoolProperty,StringProperty
from bpy.types import Operator,Panel
sys.path.insert(0,str(Path(__file__).resolve().parent))
from generic_multisurface_handoff_v2 import SCHEMA,MiB,MAX_PLAN,canonical,read,pin,fresh,write,validate,semantic_tree,read_plan,private_dir
from verify_generic_multisurface_glb import need,sha,strict,ident,MAX_WITNESS,MAX_NODES
from blender_generic_multisurface_handoff_v2 import capture,startup,open_capture
from blender_generic_multisurface_probe import actual_open

DRAFT_SCHEMA="fate.artist.generic-rig-plan-draft.v1"
draft=None
@persistent
def clear_on_load(_):
    global draft
    draft=None

def current_source():
    p=Path(bpy.data.filepath)
    need(p.is_absolute() and p.resolve(strict=True)==p and not bpy.context.preferences.filepaths.use_scripts_auto_execute,
         "Explicit saved canonical local source with auto-execution disabled")
    return p

def graph(rig):
    return {b.name:b.parent.name if b.parent else None for b in rig.data.bones}

def active_rig(ctx):
    o=ctx.view_layer.objects.active
    need(o is not None and o.type=="ARMATURE" and o.select_get(),"Select the actual active deform armature")
    return o

class Draft:
    def __init__(self,ctx,rig_id):
        rig=active_rig(ctx);need(ctx.mode=="OBJECT" and ident(rig_id),"Neutral Object Mode and explicit rig ID")
        self.path=current_source();self.sha=sha(read(self.path,256*MiB))
        self.rig_name=rig.name;self.rig_pointer=rig.as_pointer();self.graph=graph(rig)
        self.rig_id=rig_id;self.bones={};self.surfaces=[];self.groups=[]
        need(0<len(self.graph)<=MAX_NODES-3 and all(b.use_deform for b in rig.data.bones),"Actual deform-only rig required")
    def rig(self,ctx):
        need(current_source()==self.path,"Source file changed; restart draft")
        rig=ctx.scene.objects.get(self.rig_name)
        need(rig is not None and rig.type=="ARMATURE" and rig.as_pointer()==self.rig_pointer and graph(rig)==self.graph,
             "Actual rig/ancestry changed; restart draft")
        return rig
    def active_bone(self,ctx):
        rig=self.rig(ctx)
        need(active_rig(ctx)==rig and ctx.mode in ("OBJECT","POSE"),"Select the actual draft rig in Object or Pose Mode")
        b=rig.data.bones.active
        need(b is not None and b.select and b.name in self.graph,"Select one actual active bone")
        return b.name
    def assign(self,ctx,bone,stable_id):
        need(bone==self.active_bone(ctx) and ident(stable_id),"Active bone preview changed or invalid explicit ID")
        need(stable_id!=self.rig_id and stable_id not in self.bones.values() and bone not in self.bones,
             "Duplicate bone ID/name; restart to revise existing assignments")
        self.bones[bone]=stable_id
    def complete_bones(self):
        need(set(self.bones)==set(self.graph),"Assign explicit stable IDs to every actual deform bone first")
    def members(self,root):
        self.complete_bones();need(root in self.graph,"Actual branch root absent")
        members=[]
        for b in self.bones:
            cur=b;seen=set()
            while cur is not None:
                need(cur in self.graph and cur not in seen,"Actual ancestry cycle or escape")
                if cur==root:members.append(self.bones[b]);break
                seen.add(cur);cur=self.graph[cur]
        return members
    def group(self,ctx,root,group_id,kind,member_json):
        need(root==self.active_bone(ctx) and ident(group_id) and ident(kind),"Explicit active root/group/kind")
        members=self.members(root)
        need(member_json==json.dumps(members,separators=(",",":")),"Actual complete descendant preview changed or incomplete")
        need(group_id not in {self.rig_id,*self.bones.values(),*(g["id"] for g in self.groups)} and
             not set(members)&{k for g in self.groups for k in g["bones"]},"Duplicate or overlapping branch")
        self.groups.append({"id":group_id,"kind":kind,"root":self.bones[root],"bones":members})
    def surface_preview(self,ctx):
        self.complete_bones();rig=self.rig(ctx);o=ctx.view_layer.objects.active
        need(ctx.mode=="OBJECT" and o is not None and o.select_get() and o.type=="MESH" and len(o.modifiers)==1 and
             o.modifiers[0].type=="ARMATURE" and o.modifiers[0].object==rig,"Select an actual mesh bound to this exact rig")
        need(len(o.data.materials)==1 and o.data.materials[0] and all(g.name in self.bones for g in o.vertex_groups),
             "One explicit material and known actual deform group inventory")
        return o.name,o.data.materials[0].name,[self.bones[g.name] for g in o.vertex_groups]
    def surface(self,ctx,obj,material,allowed_json,owner_id,node_id,role,exclusive):
        n,m,allowed=self.surface_preview(ctx)
        need((obj,material,allowed_json)==(n,m,json.dumps(allowed,separators=(",",":"))),
             "Actual owner/material/allowed domain preview changed")
        need(all(ident(x) for x in (owner_id,node_id,role)) and (not exclusive or allowed==[exclusive]),
             "Explicit role/owner/node and exact single exclusive bone if declared")
        need(n not in {s["object"] for s in self.surfaces},"Owner already declared; restart to revise existing assignments")
        self.surfaces.append({"id":owner_id,"node_id":node_id,"object":n,"role":role,"material":m,
                              "allowed_bones":allowed,"exclusive_bone":exclusive or None})
    def plan(self):
        self.complete_bones()
        plan={"schema":SCHEMA,"rig":{"id":self.rig_id,"object":self.rig_name},
              "bones":[{"id":k,"bone":b} for b,k in self.bones.items()],
              "surfaces":self.surfaces,"semantic_groups":self.groups}
        validate(plan);semantic_tree(plan,{self.bones[k]:self.bones[p] if p else None for k,p in self.graph.items()})
        return copy.deepcopy(plan)
    def save(self,ctx,out):
        self.rig(ctx);need(ctx.mode=="OBJECT","Return to neutral Object Mode before validating the plan")
        pin(self.path,self.sha,256*MiB)
        plan=self.plan();pb=canonical(plan)
        w,m=capture(plan,self.sha);wr,mr=canonical(w),canonical(m)
        need(len(pb)<=MAX_PLAN and len(wr)<=MAX_WITNESS and len(mr)<=8*MiB,"Bounded actual plan/source witness")
        pin(self.path,self.sha,256*MiB)
        # Only a draft: the loaded scene could have unsaved edits. Independent
        # saved-source verification below must rederive these two hashes.
        p=fresh(out,self.path);write(p/"plan.json",pb)
        write(p/"draft-receipt.json",canonical({"schema":DRAFT_SCHEMA,"source_sha256":self.sha,"plan_sha256":sha(pb),
            "live_witness_sha256":sha(wr),"live_source_map_sha256":sha(mr),"saved_source_verified":False,
            "stageable":False,"signed":False,"art_accepted":False}))
        pin(self.path,self.sha,256*MiB)

def state():
    need(draft is not None,"Begin an explicit saved-source plan draft");return draft

class Safe:
    def guard(self,fn):
        try:fn();return {"FINISHED"}
        except (ValueError,RuntimeError,OSError) as e:self.report({"ERROR"},str(e));return {"CANCELLED"}
    def dialog(self,ctx):return ctx.window_manager.invoke_props_dialog(self,width=550)

class FATE_OT_begin_generic_plan(Safe,Operator):
    bl_idname="fate_generic_plan.begin";bl_label="Begin generic rig plan"
    rig_id:StringProperty(name="Explicit stable rig ID")
    def invoke(self,ctx,event):return self.dialog(ctx)
    def execute(self,ctx):
        def f():
            global draft
            need(draft is None,"Restart/clear existing draft explicitly first")
            draft=Draft(ctx,self.rig_id)
        return self.guard(f)

class FATE_OT_assign_generic_bone(Safe,Operator):
    bl_idname="fate_generic_plan.assign_bone";bl_label="Assign selected bone ID"
    bone:StringProperty(name="Actual selected bone")
    stable_id:StringProperty(name="Explicit stable bone ID")
    def invoke(self,ctx,event):
        try:self.bone=state().active_bone(ctx);return self.dialog(ctx)
        except ValueError as e:self.report({"ERROR"},str(e));return {"CANCELLED"}
    def execute(self,ctx):return self.guard(lambda:state().assign(ctx,self.bone,self.stable_id))

class FATE_OT_add_generic_group(Safe,Operator):
    bl_idname="fate_generic_plan.add_group";bl_label="Review complete selected branch"
    root:StringProperty(name="Actual selected root")
    group_id:StringProperty(name="Explicit group ID")
    kind:StringProperty(name="Opaque artist kind")
    member_json:StringProperty(name="Actual full descendants (stable IDs)")
    confirm:BoolProperty(name="Accept this complete branch",default=False)
    def invoke(self,ctx,event):
        try:
            self.root=state().active_bone(ctx);self.member_json=json.dumps(state().members(self.root),separators=(",",":"))
            self.confirm=False;return self.dialog(ctx)
        except ValueError as e:self.report({"ERROR"},str(e));return {"CANCELLED"}
    def draw(self,ctx):
        l=self.layout;l.label(text="Root: "+self.root);l.prop(self,"group_id");l.prop(self,"kind")
        for k in json.loads(self.member_json):l.label(text=k)
        l.prop(self,"confirm")
    def execute(self,ctx):
        def f():
            need(self.confirm,"Explicit branch confirmation required")
            state().group(ctx,self.root,self.group_id,self.kind,self.member_json)
        return self.guard(f)

class FATE_OT_add_generic_surface(Safe,Operator):
    bl_idname="fate_generic_plan.add_surface";bl_label="Review selected surface owner"
    obj:StringProperty(name="Actual selected mesh")
    material:StringProperty(name="Actual material")
    allowed_json:StringProperty(name="Actual allowed stable bone IDs")
    owner_id:StringProperty(name="Explicit surface ID")
    node_id:StringProperty(name="Explicit node ID")
    role:StringProperty(name="Explicit role")
    exclusive:StringProperty(name="Exclusive rigid bone ID (optional)")
    confirm:BoolProperty(name="Accept this actual named weight domain",default=False)
    def invoke(self,ctx,event):
        try:
            self.obj,self.material,a=state().surface_preview(ctx);self.allowed_json=json.dumps(a,separators=(",",":"))
            self.confirm=False;return self.dialog(ctx)
        except ValueError as e:self.report({"ERROR"},str(e));return {"CANCELLED"}
    def draw(self,ctx):
        l=self.layout;l.label(text="Mesh: "+self.obj);l.label(text="Material: "+self.material)
        for k in json.loads(self.allowed_json):l.label(text="Allowed: "+k)
        for key in ("owner_id","node_id","role","exclusive","confirm"):l.prop(self,key)
    def execute(self,ctx):
        def f():
            need(self.confirm,"Explicit actual surface domain confirmation required")
            state().surface(ctx,self.obj,self.material,self.allowed_json,self.owner_id,self.node_id,self.role,self.exclusive)
        return self.guard(f)

class FATE_OT_save_generic_plan(Safe,Operator):
    bl_idname="fate_generic_plan.save_draft";bl_label="Validate live and write new plan draft"
    destination:StringProperty(name="Fresh private sibling folder",subtype="DIR_PATH")
    confirm:BoolProperty(name="Write draft only; saved source must be checked independently",default=False)
    def invoke(self,ctx,event):self.confirm=False;return self.dialog(ctx)
    def execute(self,ctx):
        def f():
            need(self.confirm,"Explicit draft write required");state().save(ctx,Path(self.destination))
        return self.guard(f)

class FATE_OT_clear_generic_plan(Operator):
    bl_idname="fate_generic_plan.clear";bl_label="Discard transient plan"
    def execute(self,ctx):clear_on_load(None);return {"FINISHED"}

class FATE_PT_generic_plan(Panel):
    bl_label="Fate Generic Rig Plan Draft";bl_idname="FATE_PT_generic_plan"
    bl_space_type="VIEW_3D";bl_region_type="UI";bl_category="Fate Art"
    def draw(self,ctx):
        l=self.layout;l.label(text="Neutral untextured multisurface V2")
        if draft is None:l.operator("fate_generic_plan.begin");return
        l.label(text="Rig: "+draft.rig_name)
        for b,p in draft.graph.items():
            l.label(text=f"{b} | parent: {p or '-'} | ID: {draft.bones.get(b,'unassigned')}")
        l.operator("fate_generic_plan.assign_bone");l.operator("fate_generic_plan.add_group")
        for g in draft.groups:l.label(text=f"{g['id']}: {g['kind']} ({len(g['bones'])} bones)")
        l.operator("fate_generic_plan.add_surface")
        for s in draft.surfaces:l.label(text=f"{s['role']}: {s['object']}")
        l.operator("fate_generic_plan.save_draft");l.operator("fate_generic_plan.clear")
        l.label(text="No source save, stage or art approval.")

CLASSES=(FATE_OT_begin_generic_plan,FATE_OT_assign_generic_bone,FATE_OT_add_generic_group,
         FATE_OT_add_generic_surface,FATE_OT_save_generic_plan,FATE_OT_clear_generic_plan,FATE_PT_generic_plan)
def register():
    for c in CLASSES:bpy.utils.register_class(c)
    bpy.app.handlers.load_pre.append(clear_on_load)
def unregister():
    bpy.app.handlers.load_pre.remove(clear_on_load)
    for c in reversed(CLASSES):bpy.utils.unregister_class(c)
    clear_on_load(None)

def verify_saved(blend,bs,folder,receipt_sha,out):
    private_dir(folder);need({q.name for q in folder.iterdir()}=={"plan.json","draft-receipt.json"},"Exact draft inventory")
    raw=pin(folder/"draft-receipt.json",receipt_sha,MAX_PLAN);r=strict(raw,MAX_PLAN)
    need(canonical(r)==raw,"Exact canonical draft receipt")
    need(set(r)=={"schema","source_sha256","plan_sha256","live_witness_sha256","live_source_map_sha256","saved_source_verified","stageable","signed","art_accepted"} and
         r["schema"]==DRAFT_SCHEMA and r["source_sha256"]==bs and all(r[k] is False for k in ("saved_source_verified","stageable","signed","art_accepted")),
         "Exact unapproved draft receipt")
    p=folder/"plan.json";_,_,_,_,wr,mr=open_capture(blend,bs,p,r["plan_sha256"])
    need(sha(wr)==r["live_witness_sha256"] and sha(mr)==r["live_source_map_sha256"],"Saved source differs from live plan draft capture")
    pin(folder/"draft-receipt.json",receipt_sha,MAX_PLAN);pin(p,r["plan_sha256"],MAX_PLAN);pin(blend,bs,256*MiB)
    o=fresh(out,blend,p)
    review=canonical({"draft_receipt_sha256":receipt_sha,"source_sha256":bs,
        "plan_sha256":r["plan_sha256"],"witness_sha256":sha(wr),"source_map_sha256":sha(mr),
        "saved_source_verified":True,"stageable":False,"signed":False,"art_accepted":False})
    write(o/"saved-plan-review.json",review)
    private_dir(folder);need({q.name for q in folder.iterdir()}=={"plan.json","draft-receipt.json"},"Final exact draft inventory")
    pin(folder/"draft-receipt.json",receipt_sha,MAX_PLAN);pin(p,r["plan_sha256"],MAX_PLAN);pin(blend,bs,256*MiB)
    private_dir(o);need({q.name for q in o.iterdir()}=={"saved-plan-review.json"} and read(o/"saved-plan-review.json",MiB)==review,"Exact final independent saved-source review")

if __name__=="__main__":
    if "--" in sys.argv:
        startup(__file__);a=sys.argv[sys.argv.index("--")+1:]
        need(len(a)==6 and a[0]=="verify-saved","Explicit verify-saved BLEND SHA DRAFT RECEIPT_SHA FRESH_OUTPUT")
        verify_saved(Path(a[1]),a[2],Path(a[3]),a[4],Path(a[5]))
    else:register()
