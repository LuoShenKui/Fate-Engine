"""Installable Fate Technical Art Authoring local extension.
Wraps the exact published geometry and pigment add-ons; no auto-install,
network access, runtime signing or artist asset publishing.
"""
from . import fate_technical_art_studio as studio
from . import fate_artist_pigment as pigment
from . import readiness
from . import handoff
from . import fate_keypose_authoring as motion
from . import fate_artist_garment as garment
from . import fate_face_retopology_workbench as retopo
import bpy
_registered=[]
def register():
    # Standalone scripts use same Blender class/operator/property IDs. Never
    # override an independently enabled version or silently unregister it.
    if (any(hasattr(bpy.types.Scene,n) for n in ('fate_art_studio','fate_pigment','fate_pigment_entries','fate_handoff','fate_keypose','fate_garment','fate_retopo_role','fate_retopo_landmark'))
        or any(hasattr(bpy.types,c.__name__) for m in (studio,pigment,readiness,handoff,motion,garment,retopo) for c in getattr(m,"classes",getattr(m,"CLASSES",())))):
        raise RuntimeError("Disable the standalone Fate Studio/Pigment/Motion/Garment/Retopo add-ons first, then enable this combined extension.")
    try:
        for m in (studio,pigment,readiness,handoff,motion,garment,retopo):
            m.register()
            _registered.append(m)
    except Exception:
        for m in reversed(_registered):
            m.unregister()
        _registered.clear()
        raise
def unregister():
    for m in reversed(_registered):
        m.unregister()
    _registered.clear()
