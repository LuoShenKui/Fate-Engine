"""Actual Blender reviewed opaque base-color pixels for synthetic DCC fixture."""
import bpy
import importlib.util
from pathlib import Path
import sys
import numpy as np

root=Path(__file__).resolve().parent
out=Path(sys.argv[sys.argv.index("--")+1])
assert not out.exists()

def load(name,path):
    spec=importlib.util.spec_from_file_location(name,path)
    mod=importlib.util.module_from_spec(spec);spec.loader.exec_module(mod);mod.register();return mod

studio=load("fate_studio",root.parent/"studio/fate_technical_art_studio.py")
pigment=load("fate_pigment",root/"fate_artist_pigment.py")
obj=bpy.data.objects["ArtistFace"]
bpy.ops.object.select_all(action="DESELECT");obj.select_set(True);bpy.context.view_layer.objects.active=obj
sc=bpy.context.scene
art=sc.fate_art_studio;art.node_name="Fate_Head_Base_v01";art.role="HeadSkin";art.replace_existing=True
uv=pigment.uv_fingerprint(obj,"FateFaceFixtureUV");geom=pigment.neutral_geometry_sha(obj)
assert bpy.ops.fate_art.tag_mesh()=={"FINISHED"}
st=sc.fate_pigment;st.uv_layer="FateFaceFixtureUV";st.artist="Synthetic QA"
st.origin_note="Original synthetic color pattern";st.size="128";st.semantic="base_color";st.attested=True
assert bpy.ops.fate_pigment.create_canvas()=={"FINISHED"}
u,v=np.meshgrid(np.arange(128),np.arange(128))
a=np.full((128,128,4),255,np.uint8);a[:,:,0]=128+u;a[:,:,1]=64+v;a[:,:,2]=90
im=sc.fate_pigment_entries[0].image
im.pixels.foreach_set(np.ascontiguousarray(a[::-1]).astype(np.float32).ravel()/255);im.update()
assert np.array_equal(pigment.rgba(im),a)
st.entry_index=0;st.review_note="Synthetic pixels and exact UV chart only";st.review_confirm=True
assert bpy.ops.fate_pigment.review_current()=={"FINISHED"}
assert pigment.uv_fingerprint(obj,"FateFaceFixtureUV")==uv and pigment.neutral_geometry_sha(obj)==geom
st.destination=str(out);assert bpy.ops.fate_pigment.export_bundle()=={"FINISHED"}
print("Actual original synthetic Blender reviewed base-color pixels; source geometry/UV unchanged.")
