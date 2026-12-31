"""Actual new rest topology revision on exact Primary01 connected skin.
True shared seam, retained actual source coords/UV, new artist-shaped
orbital surface strips and posterior closure. No old key/index transfer.
Actual full-body raw + level1 contact/geometry and source face lineage.
No eyeball/copy, no signing.
"""
import bpy,sys,json,hashlib
from pathlib import Path
from collections import Counter,defaultdict
from mathutils import Vector
from mathutils.bvhtree import BVHTree
source,source_receipt,selection,recipe,solve_receipt,out=map(Path,sys.argv[sys.argv.index("--")+1:]);out.mkdir(exist_ok=False)
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def digest(x):return hashlib.sha256(json.dumps(x,sort_keys=True,separators=(",",":"),allow_nan=False).encode()).hexdigest()
def need(ok,msg):
 if not ok:raise ValueError(msg)
before=sha(source);r=json.loads(source_receipt.read_text());s=json.loads(selection.read_text());R=json.loads(recipe.read_text());q=json.loads(solve_receipt.read_text())
need(before==r["candidate_source_sha256"] and sha(recipe)==q["private_recipe_sha256"] and sha(selection)==R["boundary_selection_sha256"]==q["boundary_selection_sha256"] and r["primary_delta_sha256"]==R["primary_delta_sha256"]==q["primary_delta_sha256"],"Exact Primary01 source or replacement recipe changed")
need(q["new_total_bad_boundary_or_direction_edges"]==0 and q["new_patch_zero_area_triangles"]==0 and q["all_new_exterior_front_facing"],"Actual source design geometric gate failed")
bpy.ops.wm.open_mainfile(filepath=str(source),use_scripts=False);scene=bpy.context.scene;old=scene.objects["Fate_Artist_CC0_Adult_ConnectedBody_Draft"];m=old.data
need(set(o.name for o in scene.objects if o.type=="MESH")=={old.name},"New retopo input must be connected skin only")
keys=m.shape_keys.key_blocks;B=keys["Basis"];O=keys["FATE_ARTIST_OrbitalAlmond_EnclosedSocket02"];S=keys["FATE_ARTIST_ConnectedFaceStyle01"];P=keys["FATE_ARTIST_PRIMARY_MatureNeutral01"]
for k in (O,S,P):k.value=1
for x in old.modifiers:need(x.type=="SUBSURF","Unexpected exact source modifier");x.levels=x.render_levels=1
need(digest({"vertices":[list(v.co)for v in B.data],"faces":[list(p.vertices)for p in m.polygons]})==R["old_source_topology_sha256"]==s["source_topology_sha256"],"Exact original connected source topology changed")
V=[p.co+(o.co-p.co)+(s.co-p.co)+(r.co-p.co)for p,o,s,r in zip(B.data,O.data,S.data,P.data)];F=[list(p.vertices)for p in m.polygons];N=len(V);need(N==R["old_source_vertex_count"],"Old source vertex count changed")
# Source-face ID for actual raw/eval triangle correspondence (not guessed
# original vertex index on new art). Child face order is deterministic by
# actual source polygon and its original corner order; verify child count.
face_attr=m.attributes.new("ART_OrbitalRetopo_SourceFaceID","INT","FACE")
for i,a0 in enumerate(face_attr.data):a0.value=i+1
def stream(obj,local_vertices=None,evaluated=False):
 if evaluated:
  bpy.context.view_layer.update();d=bpy.context.evaluated_depsgraph_get();e=obj.evaluated_get(d);mm=e.to_mesh();V=[e.matrix_world@p.co for p in mm.vertices]
 else:
  mm=obj.data;V=[obj.matrix_world@p for p in local_vertices]if local_vertices is not None else [obj.matrix_world@p.co for p in mm.vertices]
 A=mm.attributes.get("ART_OrbitalRetopo_SourceFaceID");need(A and A.domain=="FACE"and A.data_type=="INT","Actual source face witness absent")
 owners=[x.value for x in A.data];need(all(x>0 for x in owners),"Invalid source-face ID")
 if evaluated:
  orig=obj.data.attributes["ART_OrbitalRetopo_SourceFaceID"]
  expected=Counter({orig.data[p.index].value:len(p.vertices)for p in obj.data.polygons})
  need(Counter(owners)==expected,"Actual subdivision source-face child counts differ")
 T=[];K=[];counts=Counter()
 for i,p in enumerate(mm.polygons):
  q=tuple(p.vertices);f=owners[i];child=counts[f];counts[f]+=1
  for j in range(1,len(q)-1):T.append((q[0],q[j],q[j+1]));K.append((f,child,j-1))
 if evaluated:e.to_mesh_clear()
 need(len(set(K))==len(K),"Duplicate actual triangle lineage")
 return V,T,K
source_raw=stream(old,V);source_eval=stream(old,evaluated=True)
remove=set(R["removed_source_face_ids"]);kept=[(i,p)for i,p in enumerate(F)if i not in remove]
added=[list(p)for p in R["new_faces"]];allF=[p for _,p in kept]+added
used=sorted({i for p in allF for i in p});mp={i:j for j,i in enumerate(used)}
allV=V+[Vector(x)for x in R["new_vertices"]];need(max(used)<len(allV),"Replacement vertex ID outside source")
newV=[allV[i].copy()for i in used];newF=[[mp[i]for i in f]for f in allF]
mesh=bpy.data.meshes.new("Fate_CC0_MaturePrimary02_OrbitalRetopo_Skin");mesh.from_pydata(newV,[],newF);mesh.update()
obj=bpy.data.objects.new("Fate_Artist_CC0_MaturePrimary02Retopo_SkinDraft",mesh);scene.collection.objects.link(obj);obj.matrix_world=old.matrix_world.copy()
need(len(mesh.vertices)==q["new_total_used_vertices"]and len(mesh.polygons)==q["new_total_faces"],"Actual new topology mismatch")
# Exact retained source vertex positions, face corner order and materials.
for oldid,newid in mp.items():
 if oldid<N:need((mesh.vertices[newid].co-V[oldid]).length==0,"Retained skin source position drift")
for material in m.materials:mesh.materials.append(material)
owners=[];source_material=set(m.polygons[i].material_index for i in remove);need(len(source_material)==1,"New orbital patch has ambiguous source skin material")
for j,(i,f) in enumerate(kept):
 p=mesh.polygons[j];need(tuple(p.vertices)==tuple(mp[x]for x in f),"Retained actual face corner ordering drift");p.material_index=m.polygons[i].material_index;p.use_smooth=m.polygons[i].use_smooth;owners.append(i+1)
newowners={};exterior=set();offset=len(kept);base_max=len(F)
for side in ("L","R"):
 count=q["patches"][side]["new_faces"];nvis=q["patches"][side]["new_exterior_skin_quads"]+q["patches"][side]["new_exterior_transition_triangles"]
 for k in range(count):
  j=offset+k;mesh.polygons[j].material_index=next(iter(source_material));mesh.polygons[j].use_smooth=True;fid=base_max+(j-len(kept))+1;owners.append(fid);newowners[fid]=side
  if k<nvis:exterior.add(fid)
 offset+=count
need(offset==len(mesh.polygons),"Actual new patch face partition differs")
a0=mesh.attributes.new("ART_OrbitalRetopo_SourceFaceID","INT","FACE")
for i,x in enumerate(a0.data):x.value=owners[i]
UV={}
for olduv in m.uv_layers:
 newuv=mesh.uv_layers.new(name=olduv.name)
 # New patch intentionally unwrapped; retain only source actual UV
 # corners unchanged for original faces, no runtime material review.
 for j,(i,f) in enumerate(kept):
  for a,b in zip(mesh.polygons[j].loop_indices,m.polygons[i].loop_indices):
   newuv.data[a].uv=olduv.data[b].uv;need((newuv.data[a].uv-olduv.data[b].uv).length==0,"Retained actual UV changed")
 UV[olduv.name]={"retained_corner_count":sum(len(f)for _,f in kept),"new_patch_uv_review_required":True}
if m.uv_layers.active is not None and mesh.uv_layers.get(m.uv_layers.active.name):mesh.uv_layers.active=mesh.uv_layers.get(m.uv_layers.active.name)
# No old shape keys or source rig weights transfer to different topology.
# Preserve only artist named style support groups entirely retained with
# exact new index map; old ocular groups discarded and rebuilt explicitly.
retained_groups=[]
for group in old.vertex_groups:
 if not group.name.startswith("ART_CC0_Style_"):continue
 members=[(v.index,g.weight)for v in m.vertices for g in v.groups if g.group==group.index and g.weight>0]
 if members and all(i in mp for i,w in members):
  ng=obj.vertex_groups.new(name=group.name)
  for i,w in members:ng.add([mp[i]],w,"REPLACE")
  retained_groups.append(group.name)
rim_witness={}
for side,d0 in s["sides"].items():
 row=d0["directed_shared_boundary"];rim_old=R["new_rim_ids"][side];need(len(row)==len(rim_old)==34,"New exact rim count changed")
 rim_ids=[mp[i]for i in rim_old];inner=row.index(d0["seam_inner_alignment"]);outer=row.index(d0["seam_outer_alignment"])
 row2=rim_ids[inner:]+rim_ids[:inner];j=row2.index(rim_ids[outer]);path1=row2[:j+1];path2=[row2[0]]+row2[:j-1:-1]
 pts=[mesh.vertices[i].co for i in rim_ids];z=lambda p:sum(mesh.vertices[i].co.z for i in p)/len(p)
 upper,lower=(path1,path2)if z(path1)>z(path2)else(path2,path1)
 for label,ids in (("rim",rim_ids),("upper_arc",upper),("lower_arc",lower),("canthi",[rim_ids[inner],rim_ids[outer]]),("shared_seam",[mp[i]for i in row])):obj.vertex_groups.new(name=f"ART_CC0_NewEye_{label}.{side}").add(ids,1.0,"REPLACE")
 rim_witness[side]={"new_source_rim_vertex_ids":rim_ids,"actual_world_positions":[list(obj.matrix_world@mesh.vertices[i].co)for i in rim_ids],"upper_arc":upper,"lower_arc":lower,"canthus_inner":rim_ids[inner],"canthus_outer":rim_ids[outer],"actual_shared_seam_source_old_ids":row,"actual_shared_seam_new_ids":[mp[i]for i in row]}
# Actual strict source topology, no boundary gap or bad directed edges.
def edgecheck(F):
 e=Counter();d=Counter()
 for q in F:
  for a,b in zip(q,q[1:]+q[:1]):e[tuple(sorted((a,b)))]+=1;d[a,b]+=1
 return sum(n!=2 or d[a,b]!=1 or d[b,a]!=1 for (a,b),n in e.items())
need(edgecheck([list(p.vertices)for p in mesh.polygons])==0,"Actual new body seam or edge winding invalid")
sub=obj.modifiers.new("New orbital neutral cage review subdivision","SUBSURF");sub.levels=sub.render_levels=1;sub.subdivision_type="CATMULL_CLARK"
bpy.context.view_layer.update()
new_raw=stream(obj);new_eval=stream(obj,evaluated=True)
def hitrows(stream):
 V,T,K=stream;tree=BVHTree.FromPolygons(V,T,all_triangles=True)
 return {tuple(sorted((K[a],K[b])))for a,b in tree.overlap(tree)if a<b and not set(T[a])&set(T[b])}
def tri_geom(stream):
 V,T,K=stream;D={}
 for (a,b,c),k in zip(T,K):
  n=(V[b]-V[a]).cross(V[c]-V[a]);D[k]=n
 return D
old_raw_pairs=hitrows(source_raw);old_eval_pairs=hitrows(source_eval);old_raw_geom=tri_geom(source_raw);old_eval_geom=tri_geom(source_eval);new_raw_geom=tri_geom(new_raw);new_eval_geom=tri_geom(new_eval)
def report(oldpairs,newstream,oldgeo,newgeo):
 pairs=hitrows(newstream)
 npairs={p for p in pairs if p[0][0]>base_max or p[1][0]>base_max}
 retained_new={p for p in pairs-oldpairs if p not in npairs}
 retained={k for k in newgeo if k[0]<=base_max};need(all(k in oldgeo for k in retained),"Retained source triangle lineage lost")
 area=[];orient=[]
 for k in retained:
  a,b=oldgeo[k],newgeo[k]
  if a.length>1e-12:area.append(b.length/a.length);orient.append(a.normalized().dot(b.normalized())if b.length else-1)
 visible=[n for k,n in newgeo.items()if k[0]in exterior];new=[n for k,n in newgeo.items()if k[0]>base_max]
 return {"whole_body_triangles":len(newgeo),"source_prior_whole_body_raw_BVH_pairs":len(oldpairs),"new_body_whole_BVH_pairs":len(pairs),"any_pair_involving_new_patch":len(npairs),"new_patch_pair_lineage":sorted(npairs)[:80],"new_retained_retained_pair_ids":len(retained_new),"new_retained_pair_lineage":sorted(retained_new)[:80],"retained_triangles":len(retained),"retained_min_area_ratio":min(area),"retained_min_normal_dot":min(orient),"retained_low_area_triangles":sum(x<.1 for x in area),"retained_reversed_triangles":sum(x<=0 for x in orient),"new_patch_triangles":len(new),"new_patch_min_area_m2":min(n.length*.5 for n in new),"new_patch_degenerate_triangles":sum(n.length*.5<=1e-12 for n in new),"new_exterior_front_facing_negative_triangles":sum(n.y>=0 for n in visible),"new_exterior_min_front_dot":min(-n.y/max(n.length,1e-20)for n in visible)}
rawreport=report(old_raw_pairs,new_raw,old_raw_geom,new_raw_geom);evalreport=report(old_eval_pairs,new_eval,old_eval_geom,new_eval_geom)
# Every child triangle of actual new patch must agree with parent base
# face normal. This is separate from planar exterior orientation and
# appropriate for interior cavity walls and posterior cap.
parents=defaultdict(Vector)
for k,n in new_raw_geom.items():
 if k[0]>base_max:parents[k[0]]=parents[k[0]]+n
dots=[parents[k[0]].normalized().dot(n.normalized())if parents[k[0]].length and n.length else-1 for k,n in new_eval_geom.items()if k[0]>base_max]
evalreport["new_patch_min_subdivided_parent_normal_dot"]=min(dots);evalreport["new_patch_inverted_relative_to_actual_parent_triangles"]=sum(x<=0 for x in dots)
relative=all(x["any_pair_involving_new_patch"]==x["new_retained_retained_pair_ids"]==x["retained_low_area_triangles"]==x["retained_reversed_triangles"]==x["new_patch_degenerate_triangles"]==x["new_exterior_front_facing_negative_triangles"]==0 for x in (rawreport,evalreport))and evalreport["new_patch_inverted_relative_to_actual_parent_triangles"]==0
strict=relative and rawreport["new_body_whole_BVH_pairs"]==evalreport["new_body_whole_BVH_pairs"]==0
# No old mesh or clinical eye objects included in new candidate. Outside
# source geometry exact bake, no old shape keys claimed compatible.
bpy.data.objects.remove(old,do_unlink=True)
need(set(x.name for x in scene.objects if x.type=="MESH")=={obj.name},"Unexpected retained old geometry")
obj["fate_artist_retopo_skin_only"]=True;obj["new_patch_uv_and_rig_review_required"]=True;obj["fate_artist_art_accepted"]=False
target=out/"Fate-CC0-MaturePrimary02-OrbitalRetopo-SKIN-ONLY-DRAFT.blend";bpy.ops.wm.save_as_mainfile(filepath=str(target),compress=True)
(out/"private-retopo-rim-witness.json").write_text(json.dumps(rim_witness,indent=2))
doc={"kind":"actual_primary02_orbital_retopology_new_neutral_skin_revision","exact_source_sha256":before,"source_receipt_sha256":sha(source_receipt),"replacement_recipe_sha256":sha(recipe),"solve_receipt_sha256":sha(solve_receipt),"candidate_source_sha256":sha(target),"actual_source_unchanged":sha(source)==before,"actual_retained_source_vertices_exact":sum(i<N for i in used),"actual_retained_source_faces_exact":len(kept),"actual_shared_skin_seams_merged":True,"actual_new_total_vertices":len(mesh.vertices),"actual_new_total_faces":len(mesh.polygons),"actual_new_edge_boundary_or_direction_invalid":edgecheck(newF),"retained_uv_layers_exact":UV,"retained_artist_landmark_groups_only":retained_groups,"old_shape_keys_or_rig_weights_transferred":False,"new_eye_surfaces_authored":False,"new_eye_contact_pending":True,"actual_raw_whole_body":rawreport,"actual_subsurf1_whole_body":evalreport,"relative_skin_source_geometry_pass":relative,"strict_absolute_skin_geometry_pass":strict,"private_rim_witness_sha256":sha(out/"private-retopo-rim-witness.json"),"art_accepted":False,"runtime_accepted":False}
(out/"receipt.json").write_text(json.dumps(doc,indent=2));print(json.dumps(doc,indent=2))
