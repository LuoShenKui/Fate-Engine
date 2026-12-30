"""Actual Blender helper for pinned original B05 technical visual fixture only."""
import bpy,sys,importlib.util,json
from pathlib import Path
from mathutils import Matrix
import numpy as np
mode,folder=sys.argv[sys.argv.index('--')+1:]
out=Path(folder);auth=Path(__file__).resolve().parent.parent
if mode=='extract':
    # Copy the existing original full head into independent head-rest space;
    # no reproportioning, synthetic portrait or hand-designed new model.
    old=bpy.data.objects['Fate_Head_Base_v01'];rig=bpy.data.objects['Fate_HeadRig_v01']
    mesh=old.data.copy();obj=bpy.data.objects.new('ArtistFaceVisualFixture',mesh)
    mesh.materials.clear();mesh.materials.append(bpy.data.materials.new('SyntheticVisualFixtureRole'))
    bpy.context.scene.collection.objects.link(obj);obj.vertex_groups.clear()
    assert not obj.vertex_groups and not obj.modifiers and not obj.parent
    assert len(mesh.vertices)==2502 and len(mesh.polygons)==2540 and mesh.uv_layers[0].name=='Fate_UV0'
    for key in mesh.shape_keys.key_blocks:key.value=0
    mesh.transform(rig.data.bones['Fate_Head'].matrix_local.inverted(),shape_keys=True);mesh.update()
    bpy.data.libraries.write(str(out/'head-source-rest.blend'),{obj},fake_user=True)
    mapping={'version':1,'meshes':[{'source_object':obj.name,'export_node':'Fate_Head_Base_v01',
        'replace_existing':True,'material_role':'HeadSkin','source_to_head_rest':[list(r) for r in Matrix.Identity(4)]}]}
    (out/'mapping.json').write_text(json.dumps(mapping,indent=2)+'\n')
elif mode=='paint':
    rgb=np.load(out/'reviewed-rgb-fixture.npy')
    def load(name,path):
        spec=importlib.util.spec_from_file_location(name,path);m=importlib.util.module_from_spec(spec);spec.loader.exec_module(m);m.register();return m
    studio=load('fate_studio',auth/'studio/fate_technical_art_studio.py')
    pig=load('fate_pigment',auth/'pigment/fate_artist_pigment.py')
    o=bpy.data.objects['ArtistFaceVisualFixture']
    if o.name not in bpy.context.scene.objects:bpy.context.scene.collection.objects.link(o)
    bpy.ops.object.select_all(action='DESELECT');o.select_set(True);bpy.context.view_layer.objects.active=o
    st=bpy.context.scene.fate_art_studio;st.node_name='Fate_Head_Base_v01';st.role='HeadSkin';st.replace_existing=True
    assert bpy.ops.fate_art.tag_mesh()=={'FINISHED'}
    st=bpy.context.scene.fate_pigment;st.uv_layer='Fate_UV0';st.artist='Synthetic visual QA'
    st.origin_note='Original project mask fixture no external art';st.size='512'
    for i,semantic in enumerate(('face_threshold_draft','face_protection_draft','face_painted_shadow_draft')):
        st.semantic=semantic;st.attested=True;assert bpy.ops.fate_pigment.create_canvas()=={'FINISHED'}
        a=np.full((512,512,4),255,np.uint8);a[:,:,:3]=rgb[:,:,i,None]
        im=bpy.context.scene.fate_pigment_entries[i].image
        im.pixels.foreach_set(np.ascontiguousarray(a[::-1]).astype(np.float32).ravel()/255);im.update()
        assert np.array_equal(pig.rgba(im),a)
        st.entry_index=i;st.review_note='Synthetic exact source UV and test mask only';st.review_confirm=True
        assert bpy.ops.fate_pigment.review_current()=={'FINISHED'}
    st.destination=str(out/'draft');assert bpy.ops.fate_pigment.export_bundle()=={'FINISHED'}
else:raise ValueError('Expected exact fixture extraction or paint mode')
