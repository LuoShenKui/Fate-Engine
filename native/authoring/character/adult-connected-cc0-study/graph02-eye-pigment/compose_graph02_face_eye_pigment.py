"""Reviewed diagnostic *material-only* copy onto exact FaceStyle01.
No rig/Cook/signing. Source and sculpt remain unchanged.
"""
import bpy,sys,json,hashlib,math
from pathlib import Path
import numpy as np

target,donor,donor_receipt,out=map(Path,sys.argv[sys.argv.index('--')+1:])
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
target_sha,donor_sha,receipt_sha=sha(target),sha(donor),sha(donor_receipt)
assert target_sha=='d86f2e5d3843934ba47f4c3f42d0ba314b65bbd0dbb20232b24129dfc8af05f3'
assert donor_sha=='a8991981ee2ea0723072c4c88ade633c581eb90958ea4bcc2b5cb4d301d63278'
assert receipt_sha=='14be54094309df9a050ad5673dfc448aabced7ee73ae129b72f8fd19a4fbc813'
receipt=json.loads(donor_receipt.read_bytes());assert receipt['candidate_blend_sha256']==donor_sha and receipt['pigment_variant']=='flat-cel-v2' and receipt['geometry_shape_key_skin_transform_original_uv_identical']
out.mkdir(exist_ok=False)
bpy.ops.wm.open_mainfile(filepath=str(target.resolve()),use_scripts=False)
s=bpy.context.scene
names=['Fate_Artist_CC0_Adult_ConnectedBody_Draft','Fate_Artist_CC0_Eye_L_Draft','Fate_Artist_CC0_Eye_R_Draft']
dst=[s.objects[n] for n in names]
RIM_UV='Fate_Artist_UpperLidRim_UV';OLD_UV='UVMap'
def coords(k):return np.array([tuple(x.co)for x in k.data],dtype=np.float64)
def matrix(o):return [list(r) for r in o.matrix_world]
def topo(o):return {'vertices':len(o.data.vertices),'edges':[list(e.vertices) for e in o.data.edges],'faces':[list(f.vertices)for f in o.data.polygons],'face_loops':[list(f.loop_indices)for f in o.data.polygons]}
def uv(o,name):return [list(v.uv)for v in o.data.uv_layers[name].data]
def keys(o):return {k.name:{'rows':coords(k).tolist(),'relative_key':k.relative_key.name,'value':float(k.value),'mute':bool(k.mute)}for k in o.data.shape_keys.key_blocks}
def active_pos(o):
 k=o.data.shape_keys.key_blocks;res=coords(k[0])
 for x in list(k)[1:]:
  if not x.mute and x.value!=0:res+=x.value*(coords(x)-coords(x.relative_key))
 return res
def geometry(o):
 return {'topology':topo(o),'base':[list(v.co)for v in o.data.vertices],'shape_keys':keys(o),'vertex_group_names':[g.name for g in o.vertex_groups],'weights':[[[g.group,g.weight]for g in v.groups]for v in o.data.vertices],'modifiers':[(m.name,m.type)for m in o.modifiers],'matrix':matrix(o),'original_uv':uv(o,OLD_UV)}
def digest(x):return hashlib.sha256(json.dumps(x,sort_keys=True,separators=(',',':')).encode()).hexdigest()
before=[digest(geometry(o))for o in dst]
assert all('FATE_ARTIST_OrbitalAlmond_EnclosedSocket02' in o.data.shape_keys.key_blocks and abs(o.data.shape_keys.key_blocks['FATE_ARTIST_OrbitalAlmond_EnclosedSocket02'].value-1)<1e-7 for o in dst)
assert all(k.value==0. for o in dst for k in o.data.shape_keys.key_blocks if k.name.startswith(('FATE_EXP_','FATE_ARTIST_Smile'))),'Composition neutral expression only'
with bpy.data.libraries.load(str(donor.resolve()),link=False) as (available,loaded):
 assert all(n in available.objects for n in names);loaded.objects=names
src=list(loaded.objects);assert len(src)==len(dst) and all(o is not None and o.type=='MESH' for o in src)
# Appended but unlinked objects do not have reliable matrix_world evaluation.
# Link to a temporary local collection, update the actual depsgraph, and
# destroy every temporary object/mesh/collection before candidate save.
review_collection=bpy.data.collections.new('Fate_Temporary_Donor_Verification');s.collection.children.link(review_collection)
for o in src:review_collection.objects.link(o)
bpy.context.view_layer.update()
artist_group_additions={}
for old,new in zip(src,dst):
 assert topo(old)==topo(new),f'Exact authored face/corner topology required: {old.name} / {new.name}'
 assert matrix(old)==matrix(new),f'Exact evaluated rest transform required: {old.name} {matrix(old)} / {new.name} {matrix(new)}'
 assert uv(old,OLD_UV)==uv(new,OLD_UV),'Original UV chart mismatch'
 assert [list(v.co)for v in old.data.vertices]==[list(v.co)for v in new.data.vertices],'Base mesh mismatch'
 sk=keys(old);dk=keys(new)
 for name,k in sk.items():
  assert name in dk and k==dk[name],f'Existing authored key differs: {name}'
 # Additional artist shape key allowed only on the actual sculpt, never inferred.
 if old!=src[0]:
  assert np.array_equal(active_pos(old),active_pos(new)),'Eye active geometry changed'
  assert all(np.array_equal(coords(k),coords(k.relative_key)) for k in new.data.shape_keys.key_blocks if k.name not in sk),'Extra eye key has nonzero geometry'
 body_unchanged=[(m.name,m.type)for m in old.modifiers]==[(m.name,m.type)for m in new.modifiers]
 assert body_unchanged
 # The exact FaceStyle01 source adds explicit ART_CC0_Style_* sculpt
 # selection groups, not a rig. Compare every original named group/weight,
 # allow only that reviewed selection namespace, and retain all target groups.
 old_groups={g.name for g in old.vertex_groups};new_groups={g.name for g in new.vertex_groups}
 extra=new_groups-old_groups
 assert old_groups<=new_groups and all(g.startswith('ART_CC0_Style_')for g in extra)
 assert not any(m.type=='ARMATURE' for o in (old,new) for m in o.modifiers) and all(o.parent is None or o.parent.type!='ARMATURE' for o in (old,new)),'This exact pigment-only study is unrigged'
 def old_rows(o):return [sorted((o.vertex_groups[g.group].name,g.weight)for g in v.groups if o.vertex_groups[g.group].name in old_groups)for v in o.data.vertices]
 assert old_rows(old)==old_rows(new),'Original named author groups changed'
 artist_group_additions[new.name]=sorted(extra)
# Real rim assignment and corner UV transferred only when active sculpt rows
# physically match. Merely matching vertex counts is insufficient.
db,sb=dst[0],src[0];assert len(sb.data.materials)==2 and RIM_UV in sb.data.uv_layers and RIM_UV not in db.data.uv_layers
skin,rim=sb.data.materials;assert rim.name.startswith('Fate_Artist_ActualUpperLidRim_Pigment_Draft')
rim_faces=[p.index for p in sb.data.polygons if p.material_index==1]
assert len(rim_faces)==22 and all(p.material_index in (0,1) for p in sb.data.polygons)
rim_vertices=sorted({v for f in rim_faces for v in sb.data.polygons[f].vertices})
dp,sp=active_pos(db),active_pos(sb)
max_rim_delta=float(np.linalg.norm(dp[rim_vertices]-sp[rim_vertices],axis=1).max())
assert max_rim_delta<=1e-8,'Actual sculpt rim moved, cannot copy unmapped limb tissue UV'
target_prior_materials=[m.name if m else None for m in db.data.materials]
target_slots=[p.material_index for p in db.data.polygons]
# Preserve existing target skin palette, if any; if unpainted, explicitly add
# selected study's neutral skin base rather than silently borrow other artwork.
if not target_prior_materials:
 db.data.materials.append(skin)
 assert set(target_slots)=={0}
else:
 assert all(m is not None for m in db.data.materials)
 # Do not select a skin material at random on a painted target; same reviewed
 # existing palette required for all skin material rows used in this study.
 assert len(target_prior_materials)==1 and all(i==0 for i in target_slots)
 # existing reviewed skin material retained
db.data.materials.append(rim);rim_slot=len(db.data.materials)-1
layer=db.data.uv_layers.new(name=RIM_UV);source_uv=uv(sb,RIM_UV)
assert len(layer.data)==len(source_uv)
for item,row in zip(layer.data,source_uv):item.uv=row
layer.active_render=True;db.data.uv_layers.active=layer
for f in rim_faces:db.data.polygons[f].material_index=rim_slot
assert uv(db,RIM_UV)==source_uv
assert all(db.data.polygons[i].material_index==(rim_slot if i in rim_faces else target_slots[i]) for i in range(len(target_slots)))
for old,new,side in zip(src[1:],dst[1:],('L','R')):
 assert len(old.data.materials)==1 and old.data.materials[0].name.startswith(f'Fate_Artist_EyeSurface_PaintedOpaque_{side}_Draft')
 assert len(new.data.materials)==0 and all(p.material_index==0 for p in new.data.polygons),'Do not replace an existing reviewed eye material'
 new.data.materials.append(old.data.materials[0])
# Verify every imported texture is packed; donor files/dependencies do not
# survive as hidden standalone source objects or mutable external references.
materials=list(db.data.materials)+[e.data.materials[0] for e in dst[1:]]
texture_digests={}
for m in materials:
 if m in (skin,rim,src[1].data.materials[0],src[2].data.materials[0]):
  packed=[n.image for n in m.node_tree.nodes if n.type=='TEX_IMAGE' and n.image]
  assert len(packed)==1 and packed[0].packed_file is not None
  texture_digests[m.name]=hashlib.sha256(bytes(packed[0].packed_file.data)).hexdigest()
for o in src:
 mesh=o.data;bpy.data.objects.remove(o,do_unlink=True)
 if mesh.users==0:bpy.data.meshes.remove(mesh)
bpy.data.collections.remove(review_collection);bpy.context.view_layer.update()
assert [digest(geometry(o))for o in dst]==before,'Sculpt geometry, keys, pose, skin, world transform or original UV mutated'
assert sha(target)==target_sha and sha(donor)==donor_sha and sha(donor_receipt)==receipt_sha
bpy.context.preferences.filepaths.save_version=0
candidate=out/'Fate-FaceStyle01-FlatCelEyePigment-DRAFT.blend'
bpy.ops.wm.save_as_mainfile(filepath=str(candidate.resolve()),compress=True)
r={'kind':'actual_face_style01_v2_eye_pigment_only_composition','face_style_source_sha256':target_sha,'pigment_source_sha256':donor_sha,'pigment_receipt_sha256':receipt_sha,'candidate_sha256':sha(candidate),'both_input_sources_unchanged':True,'all_sculpt_geometry_keys_neutral_pose_skin_transforms_original_uv_unchanged':True,'eye_active_geometry_exact':True,'actual_rim_active_max_displacement_m':max_rim_delta,'existing_rim_faces':len(rim_faces),'rim_face_ids_sha256':digest(rim_faces),'rim_vertex_count':len(rim_vertices),'sculpt_prior_skin_materials':target_prior_materials,'sculpt_skin_reused':bool(target_prior_materials),'skin_material':db.data.materials[0].name,'rim_material':db.data.materials[rim_slot].name,'rim_uv_chart':RIM_UV,'exact_copied_rim_corner_uv':True,'eye_materials':{side:e.data.materials[0].name for side,e in zip(('L','R'),dst[1:])},'packed_texture_sha256':texture_digests,'no_external_texture_dependencies_in_imported_materials':True,'sculpt_selection_groups_retained':artist_group_additions,'source_unrigged':True,'new_meshes_added':False,'native_signed':False,'visual_accepted':False}
(out/'receipt.json').write_text(json.dumps(r,indent=2,sort_keys=True)+'\n');print(json.dumps(r,sort_keys=True))
