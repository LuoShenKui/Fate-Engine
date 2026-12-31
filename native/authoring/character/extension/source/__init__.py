"""Installable local Fate Technical Art Authoring extension; no publishing."""
from . import fate_technical_art_studio as studio
from . import fate_artist_pigment as pigment
from . import readiness
from . import handoff
from . import fate_keypose_authoring as motion
from . import fate_artist_garment as garment
from . import fate_face_retopology_workbench as retopo
from . import fate_hair_plate as hair
# Canonical standalone eyelid imports its sibling by an absolute module name.
# Bind it explicitly to our exact packaged Retopo helper, never an existing
# differently-versioned standalone in sys.modules. Restore both globals.
import sys
_abs="fate_face_retopology_workbench"
_missing=object()
_previous=sys.modules.get(_abs,_missing)
_paths=list(sys.path)
try:
    sys.modules[_abs]=retopo
    from . import fate_artist_eyelid_review as eyelid
finally:
    if _previous is _missing:sys.modules.pop(_abs,None)
    else:sys.modules[_abs]=_previous
    sys.path[:]=_paths
if eyelid.audit is not retopo.audit or eyelid.edge is not retopo.edge or eyelid.canonical is not retopo.canonical:
    raise RuntimeError("Eyelid review failed exact packaged Retopo helper binding")
from . import fate_hair_volume_lock as volume_lock
from . import fate_artist_eye_patch as eye_patch
from . import fate_hair_root_witness as root_witness
from . import fate_artist_eye_ink_attachment as eye_ink
if volume_lock.hp is not hair or root_witness.vol is not volume_lock or root_witness.hp is not hair or any(getattr(eye_patch,k) is not getattr(retopo,k) for k in ("ordered_cycle","edge","canonical","need","component")):
    raise RuntimeError("Optional source tool failed exact packaged helper binding")
# EyeInk depends on exact pure helper functions, not EyePatch RNA.
# In particular signed_area/nonoverlap do not require optional registration.
if (eye_ink.retopo is not retopo or eye_ink.eyelid is not eyelid or eye_ink.ep is not eye_patch
    or any(getattr(eye_ink,k) is not getattr(retopo,k) for k in ("need","edge","canonical"))):
    raise RuntimeError("EyeInk failed exact packaged source helper binding")
import bpy
from bpy.props import BoolProperty, EnumProperty

# Optional classes are not registered on initial enable. A local explicit
# user choice registers the exact canonical companion; no operation is run.
_optional = {
    "VOLUME_LOCK": (volume_lock, "enable_volume_lock", ()),
    "EYE_PATCH": (eye_patch, "enable_eye_patch", tuple("fate_eye_patch_"+n for n in ("sclera","iris","frame","min_depth","max_depth","row","role","alpha"))),
    "ROOT_WITNESS": (root_witness, "enable_root_witness", ("fate_hair_root_guide",)),
    "EYE_INK": (eye_ink, "enable_eye_ink", ("fate_eye_ink_attach",)),
}
# Explicit dependency order: a source witness is not a substitute for the
# separately enabled canonical closed-lock tool. Never adopt a standalone.
_optional_dependencies={"ROOT_WITNESS":("VOLUME_LOCK",)}
_optional_registered=[]
def _prefs():
    addon=bpy.context.preferences.addons.get(__package__)
    return addon.preferences if addon else None
def _classes(m):return getattr(m,"classes",getattr(m,"CLASSES",()))
def _rna_name(c):
    # Blender registers Operator RNA by bl_idname, not Python class name.
    if issubclass(c,bpy.types.Operator):
        namespace,op=c.bl_idname.split(".",1)
        return namespace.upper()+"_OT_"+op
    return getattr(c,"bl_idname","") or c.__name__
def _rna_owner(c):
    # PropertyGroup subclasses are registered in RNA but not exposed on bpy.types.
    name=_rna_name(c)
    if issubclass(c,bpy.types.PropertyGroup):
        return bpy.types.PropertyGroup.bl_rna_get_subclass_py(name)
    return getattr(bpy.types,name,None)
def _optional_conflict(key):
    m,_,props=_optional[key]
    return any(hasattr(bpy.types.Scene,n) for n in props) or any(_rna_owner(c) is not None for c in _classes(m))
def _register_optional(key):
    if key in _optional_registered:return
    for prerequisite in _optional_dependencies.get(key,()):
        if prerequisite not in _optional_registered:
            raise RuntimeError("Enable packaged "+prerequisite+" explicitly before "+key)
    if _optional_conflict(key):
        raise RuntimeError("Disable standalone "+key+" first; its existing registration was not changed")
    m,_,props=_optional[key]
    try:m.register()
    except Exception:
        # No class/property conflict existed before this call. Remove only
        # our own partial registration, never a previously registered tool.
        for n in props:
            if hasattr(bpy.types.Scene,n):delattr(bpy.types.Scene,n)
        for c in reversed(_classes(m)):
            if _rna_owner(c) is c:bpy.utils.unregister_class(c)
        raise
    _optional_registered.append(key)
def _check_dependents(key,include_external=False):
    for dependent,prerequisites in _optional_dependencies.items():
        if key in prerequisites and (dependent in _optional_registered or (include_external and _optional_conflict(dependent))):
            raise RuntimeError("Disable "+dependent+" explicitly first; "+key+" is its prerequisite")
def _unregister_optional(key):
    if key in _optional_registered:
        _check_dependents(key)  # reverse add-on unload removes dependents first
        _optional[key][0].unregister()
        _optional_registered.remove(key)
def _change_optional(key,enable):
    prefs=_prefs()
    if not prefs:raise RuntimeError("Enable the combined Fate extension before selecting optional tools")
    if enable:_register_optional(key)
    else:
        _check_dependents(key,include_external=True)
        _unregister_optional(key)
    setattr(prefs,_optional[key][1],enable)
def _draw_optional(layout,key,label):
    enabled=key in _optional_registered
    layout.label(text=label+(" — enabled" if enabled else " — opt-in, off"))
    prerequisites=_optional_dependencies.get(key,())
    allowed=enabled or all(p in _optional_registered for p in prerequisites)
    if not allowed:layout.label(text="Enable closed volume locks first.")
    blocked=enabled and any(key in prereqs and d in _optional_registered for d,prereqs in _optional_dependencies.items())
    if blocked:layout.label(text="Disable selected root witness first.")
    row=layout.row();row.enabled=allowed and not blocked
    op=row.operator("fate_authoring.toggle_source_tool",text=("Disable " if enabled else "Enable ")+label)
    op.tool=key;op.enable=not enabled

class FATE_AuthoringPreferences(bpy.types.AddonPreferences):
    bl_idname=__package__
    enable_volume_lock: BoolProperty(default=False)
    enable_eye_patch: BoolProperty(default=False)
    enable_root_witness: BoolProperty(default=False)
    enable_eye_ink: BoolProperty(default=False)
    def draw(self,context):
        l=self.layout
        l.label(text="Optional local artist source checks; no auto generation")
        _draw_optional(l,"VOLUME_LOCK","closed volume locks")
        _draw_optional(l,"EYE_PATCH","curved eye patches")
        _draw_optional(l,"ROOT_WITNESS","selected scalp root witness")
        _draw_optional(l,"EYE_INK","artist eye-ink attachment")

class FATE_OT_toggle_source_tool(bpy.types.Operator):
    bl_idname="fate_authoring.toggle_source_tool"
    bl_label="Toggle optional artist source tool"
    bl_options={"INTERNAL"}
    tool: EnumProperty(items=(("VOLUME_LOCK","Closed volume locks","Artist wire ring source"),("EYE_PATCH","Curved eye patches","Actual authored sclera/iris disk pair"),("ROOT_WITNESS","Selected scalp root witness","Explicit selected triangle/barycentric source metadata"),("EYE_INK","Artist EyeInk attachment","Explicit authored skin-supported ink strip")))
    enable: BoolProperty(default=True)
    def execute(self,context):
        try:
            _change_optional(self.tool,self.enable)
            self.report({"INFO"},"Optional registration changed; no source operation executed")
            return {"FINISHED"}
        except (RuntimeError,ValueError) as exc:
            self.report({"ERROR"},str(exc));return {"CANCELLED"}

class FATEEYE_PT_patch_discovery(bpy.types.Panel):
    bl_label="Independent eye layers and ink (optional)"
    bl_idname="FATEEYE_PT_patch_discovery"
    bl_space_type="VIEW_3D";bl_region_type="UI";bl_category="Fate Retopo"
    bl_order=-10
    def draw(self,context):
        l=self.layout
        l.label(text="Actual artist sclera/iris meshes only.")
        _draw_optional(l,"EYE_PATCH","curved eye patch review")
        l.label(text="No eye, face, rig or texture generation.")
        _draw_optional(l,"EYE_INK","artist eye-ink attachment")
        l.label(text="Actual authored strip / selected skin support.")

class FATEHAIR_PT_mass_first(bpy.types.Panel):
    bl_label="Artist volume first — secondary accents only"
    bl_idname="FATEHAIR_PT_mass_first"
    bl_space_type="VIEW_3D";bl_region_type="UI";bl_category="Fate Hair"
    bl_order=-10
    def draw(self,context):
        l=self.layout
        l.label(text="Create approved continuous hair mass first.")
        l.label(text="Plates are flow / line / paint accents.")
        l.label(text="Draft source only; no visual acceptance.")
        _draw_optional(l,"VOLUME_LOCK","closed volume lock review")
        l.label(text="Actual artist section rings, not auto hair.")
        _draw_optional(l,"ROOT_WITNESS","selected scalp root witness")
        l.label(text="Root witness only; no snap or file auto-write.")
_modules=(studio,pigment,readiness,handoff,motion,garment,retopo,hair,eyelid)
_scene_props=('fate_art_studio','fate_pigment','fate_pigment_entries','fate_handoff','fate_keypose','fate_garment','fate_retopo_role','fate_retopo_landmark','fate_hair_scalp','fate_hair_root_tolerance','fate_eyelid_side','fate_eyelid_ordinal')
_registered=[]
_wrapper_classes=(FATE_AuthoringPreferences,FATE_OT_toggle_source_tool,FATEHAIR_PT_mass_first,FATEEYE_PT_patch_discovery)
_wrapper_registered=[]
def register():
    if (any(hasattr(bpy.types.Scene,n) for n in _scene_props)
        or hasattr(bpy.types.Object,"fate_hair_plate")
        or any(hasattr(bpy.types,c.__name__) for c in _wrapper_classes)
        or any(hasattr(bpy.types,c.__name__) for m in _modules for c in getattr(m,"classes",getattr(m,"CLASSES",())))):
        raise RuntimeError("Disable standalone Fate Studio/Pigment/Motion/Garment/Retopo/Hair/Eyelid add-ons first, then enable this combined extension.")
    try:
        for m in _modules:
            m.register()
            _registered.append(m)
        for c in _wrapper_classes:
            bpy.utils.register_class(c)
            _wrapper_registered.append(c)
        # The saved preference is explicit opt-in. Initial preferences
        # are false, so install/enable never registers geometry tools.
        prefs=_prefs()
        if prefs:
            desired={key for key,(_,prop,_) in _optional.items() if getattr(prefs,prop)}
            # Saved invalid/hand-edited dependency state must fail closed;
            # no implicit preference rewrite or prerequisite activation.
            for key in desired:
                for prerequisite in _optional_dependencies.get(key,()):
                    if prerequisite not in desired:
                        raise RuntimeError("Saved optional preference for "+key+" requires explicit "+prerequisite)
            for key in _optional:
                if key in desired:_register_optional(key)
    except Exception:
        unregister()
        raise
def unregister():
    for key in list(reversed(_optional_registered)):_unregister_optional(key)
    for c in reversed(_wrapper_registered):bpy.utils.unregister_class(c)
    _wrapper_registered.clear()
    for m in reversed(_registered):m.unregister()
    _registered.clear()
