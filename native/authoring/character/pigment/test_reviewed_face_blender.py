"""Actual Blender source map review for the independent synthetic B05 fixture only."""
import bpy,sys,importlib.util
from pathlib import Path
import numpy as np
root=Path(__file__).resolve().parent
out=Path(sys.argv[sys.argv.index('--')+1])
assert not out.exists()
def load(name,path):
    spec=importlib.util.spec_from_file_location(name,path);m=importlib.util.module_from_spec(spec);spec.loader.exec_module(m);m.register();return m
studio=load('fate_studio',root.parent/'studio/fate_technical_art_studio.py')
pigment=load('fate_pigment',root/'fate_artist_pigment.py')
o=bpy.data.objects['ArtistFace'];bpy.ops.object.select_all(action='DESELECT');o.select_set(True);bpy.context.view_layer.objects.active=o
sc=bpy.context.scene;art=sc.fate_art_studio;art.node_name='Fate_Head_Base_v01';art.role='HeadSkin';art.replace_existing=True
before=pigment.uv_fingerprint(o,'FateFaceFixtureUV');geom=pigment.neutral_geometry_sha(o)
assert bpy.ops.fate_art.tag_mesh()=={'FINISHED'}
st=sc.fate_pigment;st.uv_layer='FateFaceFixtureUV';st.artist='Synthetic QA';st.origin_note='Original synthetic three channel test pixels';st.size='128'
u,v=np.meshgrid(np.arange(128),np.arange(128))
for i,(semantic,amp) in enumerate((('face_threshold_draft',u+v),('face_protection_draft',(u<64)*80),('face_painted_shadow_draft',(v>64)*120))):
    st.semantic=semantic;st.attested=True;assert bpy.ops.fate_pigment.create_canvas()=={'FINISHED'}
    a=np.full((128,128,4),255,np.uint8);a[:,:,:3]=np.asarray(amp,dtype=np.uint8)[:,:,None]
    im=sc.fate_pigment_entries[i].image;im.pixels.foreach_set(np.ascontiguousarray(a[::-1]).astype(np.float32).ravel()/255);im.update()
    assert np.array_equal(pigment.rgba(im),a)
    st.entry_index=i;st.review_note='Synthetic fixture only current pixels and source UV review';st.review_confirm=True
    assert bpy.ops.fate_pigment.review_current()=={'FINISHED'}
assert pigment.uv_fingerprint(o,'FateFaceFixtureUV')==before and pigment.neutral_geometry_sha(o)==geom
st.destination=str(out);assert bpy.ops.fate_pigment.export_bundle()=={'FINISHED'}
print('Synthetic source actual Blender three independently reviewed masks, exact neutral geometry and named UV unchanged.')
