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
import bpy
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
_modules=(studio,pigment,readiness,handoff,motion,garment,retopo,hair,eyelid)
_scene_props=('fate_art_studio','fate_pigment','fate_pigment_entries','fate_handoff','fate_keypose','fate_garment','fate_retopo_role','fate_retopo_landmark','fate_hair_scalp','fate_hair_root_tolerance','fate_eyelid_side','fate_eyelid_ordinal')
_registered=[]
def register():
    if (any(hasattr(bpy.types.Scene,n) for n in _scene_props)
        or hasattr(bpy.types.Object,"fate_hair_plate")
        or hasattr(bpy.types,FATEHAIR_PT_mass_first.__name__)
        or any(hasattr(bpy.types,c.__name__) for m in _modules for c in getattr(m,"classes",getattr(m,"CLASSES",())))):
        raise RuntimeError("Disable standalone Fate Studio/Pigment/Motion/Garment/Retopo/Hair/Eyelid add-ons first, then enable this combined extension.")
    try:
        for m in _modules:
            m.register()
            _registered.append(m)
        bpy.utils.register_class(FATEHAIR_PT_mass_first)
    except Exception:
        for m in reversed(_registered):m.unregister()
        _registered.clear()
        raise
def unregister():
    if hasattr(bpy.types,FATEHAIR_PT_mass_first.__name__):bpy.utils.unregister_class(FATEHAIR_PT_mass_first)
    for m in reversed(_registered):m.unregister()
    _registered.clear()
