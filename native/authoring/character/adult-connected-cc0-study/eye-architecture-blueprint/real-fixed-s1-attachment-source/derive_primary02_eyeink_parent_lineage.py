"""Read exact previously measured Primary02 source metadata only.
No Blender, new mesh, texture, reference pixels, or guessed loop-triangles.
Private output gives actual raw polygon/edge parent lineage for later
evaluated S1 fixed revision extraction and explicit artist placement."""
import argparse,json,hashlib
from pathlib import Path
from collections import Counter,defaultdict
p=argparse.ArgumentParser()
for k in ("skin","actual_receipt","rim_witness","recipe","solve_receipt","selection","graph","output"):p.add_argument(k,type=Path)
a=p.parse_args();sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
R=json.loads(a.recipe.read_text());Q=json.loads(a.solve_receipt.read_text());G=json.loads(a.graph.read_text());W=json.loads(a.rim_witness.read_text());A=json.loads(a.actual_receipt.read_text());S=json.loads(a.selection.read_text())
assert sha(a.skin)==A["candidate_source_sha256"]=="19412a00e16089b66693aabe66a16edcccc43464d617102c262014600b9bf206"and sha(a.rim_witness)==A["private_rim_witness_sha256"]and sha(a.recipe)==A["replacement_recipe_sha256"]==Q["private_recipe_sha256"]and sha(a.selection)==R["boundary_selection_sha256"]
F=G["faces"];removed=set(R["removed_source_face_ids"]);keep_ids=[i for i in range(len(F))if i not in removed];keep=[F[i]for i in keep_ids];newF=R["new_faces"];used=sorted({i for f in keep+newF for i in f});mp={i:j for j,i in enumerate(used)};oldN=len(F);N=R["old_source_vertex_count"];K=len(keep);allF=keep+newF
assert (len(used),len(allF))==(10412,10471)and K==9842
canon=lambda v:hashlib.sha256(json.dumps(v,sort_keys=True,separators=(",",":")).encode()).hexdigest()
def edges(f):return {tuple(sorted((x,y)))for x,y in zip(f,f[1:]+f[:1])}
owners=defaultdict(list)
for j,f in enumerate(allF):
 for e in edges(f):owners[e].append(j)
def lineage(j):return keep_ids[j]+1 if j<K else oldN+j-K+1
def edge_rows(row,band):
 rows=[]
 for x,y in zip(row,row[1:]+row[:1]):
  own=owners[tuple(sorted((x,y)))];assert len(own)==2 and sum(k in band for k in own)==1
  inn=next(k for k in own if k in band);other=next(k for k in own if k not in band)
  rows.append({"directed_raw_vertex_ids":[mp[x],mp[y]],"exterior_owner_raw_polygon":inn,"other_owner_raw_polygon":other,"exterior_parent_lineage_id":lineage(inn),"other_parent_lineage_id":lineage(other)})
 return rows
results={};offset=0;start=N
for side in ("L","R"):
 q=Q["patches"][side];extc=q["new_exterior_skin_quads"]+q["new_exterior_transition_triangles"];local=newF[offset:offset+q["new_faces"]];ext=local[:extc]
 row=[list(range(start+34*i,start+34*(i+1)))for i in range(8)]
 rim=R["new_rim_ids"][side];shared=S["sides"][side]["directed_shared_boundary"];assert rim==row[3]and [mp[i]for i in rim]==W[side]["new_source_rim_vertex_ids"]and [mp[i]for i in shared]==W[side]["actual_shared_seam_new_ids"]
 exterior_ids=list(range(K+offset,K+offset+extc));band=set(exterior_ids);boundary={e for j in band for e in edges(allF[j])if sum(k in band for k in owners[e])==1};assert boundary==edges(rim)|edges(shared)
 actual_F={j:[mp[i]for i in allF[j]]for j in exterior_ids};rinv={mp[i]:k for k,i in enumerate(rim)};upper=W[side]["upper_arc"];u=[rinv[i]for i in upper];assert len(u)==14 and len(set(u))==14
 re=edge_rows(rim,band);oe=edge_rows(shared,band)
 for e_rows in (re,oe):assert len({tuple(sorted((x["exterior_parent_lineage_id"],x["other_parent_lineage_id"])))for x in e_rows})==34
 assert not {tuple(sorted((x["exterior_parent_lineage_id"],x["other_parent_lineage_id"])))for x in re}&{tuple(sorted((x["exterior_parent_lineage_id"],x["other_parent_lineage_id"])))for x in oe}
 sectors=[]
 for j,(x,y)in enumerate(zip(u,u[1:])):
  near=[]
  for i in (1,2):
   face_set={row[i][x],row[i][y],row[i+1][x],row[i+1][y]};ids=[k for k in exterior_ids if set(allF[k])==face_set];assert len(ids)==1
   k=ids[0];near.append({"strip_rows":[i,i+1],"actual_raw_polygon":k,"actual_parent_face_lineage_id":lineage(k),"actual_ordered_raw_vertices":actual_F[k]})
  edge_rec=next(v for v in re if set(v["directed_raw_vertex_ids"])=={upper[j],upper[j+1]})
  assert edge_rec["exterior_owner_raw_polygon"]==near[-1]["actual_raw_polygon"]
  sectors.append({"upper_arc_ordinal":j,"directed_raw_rim_edge":[upper[j],upper[j+1]],"actual_rim_edge_parent_owner_pair":[edge_rec["exterior_parent_lineage_id"],edge_rec["other_parent_lineage_id"]],"near_rim_exterior_raw_polygon":near[-1]["actual_raw_polygon"],"actual_two_upper_support_quads":near})
 # Actual manually selected support stations only, not generated geometry.
 stations=[5,6,7,8,9,10,11,12]
 results[side]={"source_exterior_raw_polygon_range":[exterior_ids[0],exterior_ids[-1]],"actual_parent_face_lineage_ids":[lineage(j)for j in exterior_ids],"actual_exterior_polygon_counts":dict(Counter(len(f)for f in ext)),"actual_exterior_face_ordered_vertex_digest":canon(actual_F),"raw_exterior_band_boundary_proven_from_exact_recipe":True,"raw_rim_edge_parent_owner_witness":re,"raw_outer_edge_parent_owner_witness":oe,"existing_directed_upper_arc_actual_vertex_ids":upper,"proposed_upper_station_sectors":[sectors[j]for j in stations],"all_upper_sector_metadata":sectors,"actual_evaluated_neutral_child_triangle_indices_pending_Blend_extraction":True}
 offset+=q["new_faces"];start+=q["new_vertices"]
assert offset==len(newF)
doc={"kind":"real_primary02_eyeink_actual_raw_parent_edge_lineage_plan_not_generated","skin_source_sha256":sha(a.skin),"rim_witness_sha256":sha(a.rim_witness),"actual_source_receipt_sha256":sha(a.actual_receipt),"replacement_recipe_sha256":sha(a.recipe),"solve_receipt_sha256":sha(a.solve_receipt),"derived_actual_raw_counts":[len(used),len(allF)],"actual_raw_body_bvh_pairs_inherited":A["actual_raw_whole_body"]["new_body_whole_BVH_pairs"],"prior_actual_subsurf1_body_bvh_pairs":A["actual_subsurf1_whole_body"]["new_body_whole_BVH_pairs"],"source_unchanged":sha(a.skin)==A["candidate_source_sha256"],"source_art_accepted":False,"new_geometry_or_render_created":False,"side_plans":results}
assert not a.output.exists();a.output.write_text(json.dumps(doc,indent=2))
