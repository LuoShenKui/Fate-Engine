"""Strict actual original and artist-lattice GLB contact, morph and identity audit.
No raster/signature. Preserve true native v3 historical blink aperture/depth
contract, original triangles and exact unrelated streams. Never infer art pass.
"""
import sys,json,hashlib,copy,math
from pathlib import Path
from itertools import product
from mathutils import Vector
from mathutils.bvhtree import BVHTree
sys.path.insert(0,str(Path(__file__).resolve().parent))
from preflight_original_dcc_glb import GLB,report
from verify_original_full_head_contact import verify as verify_original_blink
source,study,out=map(Path,sys.argv[sys.argv.index('--')+1:])
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def need(ok,msg):
    if not ok:raise ValueError(msg)
r=json.loads((study/'study-receipt.json').read_text());candidate=study/'candidate.glb';need(r['kind']=='unsigned_unaccepted_original_v3_face_lattice_study' and not r['signed_runtime'] and r['source_glb_sha256']==sha(source)and r['candidate_glb_sha256']==sha(candidate) and r['editable_blend_sha256']==sha(study/'editable-lattice.blend'),'Exact original and artist lattice bake required')
need(not out.exists() and not out.is_symlink(),'Choose fresh independent contact receipt')
a,b=GLB(source.read_bytes()),GLB(candidate.read_bytes());face=set(r['original_named_face_regions']);need(report(candidate.read_bytes())['checks_pass'],'Native v3 structural preflight failed')
need(a.doc['nodes']==b.doc['nodes']and a.doc['skins']==b.doc['skins']and a.doc['extensions']==b.doc['extensions']and a.doc['materials']==b.doc['materials']and a.doc['images']==b.doc['images']and a.doc['textures']==b.doc['textures'] and a.doc['accessors']==b.doc['accessors'][:len(a.doc['accessors'])]and a.doc['bufferViews']==b.doc['bufferViews'][:len(a.doc['bufferViews'])]and bytes(a.buf[:a.length])==bytes(b.buf[:a.length]),'Original unrelated metadata or binary prefix changed')
ns={n['name']:n for n in a.doc['nodes']};count=0
for name,n in ns.items():
    if 'mesh'not in n:continue
    am,bm=a.doc['meshes'][n['mesh']],b.doc['meshes'][n['mesh']]
    if name not in face:need(am==bm,'Nonface mesh changed: '+name);count+=1;continue
    fixed=copy.deepcopy(bm);p,q=am['primitives'][0],fixed['primitives'][0]
    for k in ('POSITION','NORMAL'):need(q['attributes'][k]>=len(a.doc['accessors']),'Expected appended actual face stream');q['attributes'][k]=p['attributes'][k]
    for old,new in zip(p.get('targets',[]),q.get('targets',[]),strict=True):need(new['POSITION']>=len(a.doc['accessors']),'Expected appended true morph stream');new['POSITION']=old['POSITION']
    need(fixed==am,'Original face topology, weights/UV or expression names changed: '+name)

# Existing strict source blink projected area/margin remains a mandatory gate.
# Capture failures as rejected evidence, never weaken historical constraints.
blink_error=None;old_blink=verify_original_blink(source.read_bytes())
try:new_blink=verify_original_blink(candidate.read_bytes())
except ValueError as e:new_blink=None;blink_error=str(e)

def acc(g,i):
    q=g.doc['accessors'][i];_,_,rows=g.accessor(i,q['type'],[q['componentType']],morph='sparse'in q);return list(rows)
def geom(g,name):
    m=g.doc['meshes'][ns[name]['mesh']];p=m['primitives'][0];v=[Vector(x)for x in acc(g,p['attributes']['POSITION'])];ix=[x[0]for x in acc(g,p['indices'])];tri=[tuple(ix[i:i+3])for i in range(0,len(ix),3)];d={k:[Vector(x)for x in acc(g,q['POSITION'])]for k,q in zip(m.get('extras',{}).get('targetNames',[]),p.get('targets',[]),strict=True)};return v,tri,d
coordinated=r.get('coordinated_head_neck')is True
facial=face|{'Fate_Head_Base_v01','Fate_MouthLine','Fate_NoseInterior','Fate_Ear_L','Fate_Ear_R','Fate_Neck_Interface_v01'}
for side in ('L','R'):facial|={f'Fate_{p}_{side}'for p in ('Brow','Eye_Surface','UpperLid','LowerLid','EyelidSkin_Upper','EyelidSkin_Lower')}
external=set()
if coordinated:
    external={k for k,n in ns.items()if 'mesh'in n and (k.startswith(('Fate_Hair_Cap_','Fate_BackLock_','Fate_SideLock_','Fate_Fringe_','Fate_Original_Collar_','Fate_Original_Bow_'))or k in ('Fate_BaseBody_v01','Fate_Original_Tailored_Vest'))}
regions=sorted(facial|external)
base={k:geom(a,k)for k in regions};new={k:geom(b,k)for k in regions}
# Same old original triangle IDs; UV seam duplicate vertices represent
# shared topological point in original source, not new collision.
source_identity={k:{tuple(v):i for i,v in enumerate(base[k][0])}for k in regions}
tri_points={k:[{source_identity[k][tuple(base[k][0][i])]for i in t}for t in base[k][1]]for k in regions}
shared_points={k:[{tuple(base[k][0][i])for i in t}for t in base[k][1]]for k in regions}
for k in regions:need(base[k][1]==new[k][1]and set(base[k][2])==set(new[k][2]),'Actual retained triangle/morph topology mismatch')
protected=set();neck_protected=set();body_protected=set()
for role,key in (('Fate_Head_Base_v01','protected_head_cap_z_max_m'),('Fate_Neck_Interface_v01','protected_neck_support_z_max_m'),('Fate_BaseBody_v01','protected_body_below_seam_z_max_m')):
    cap=r.get(key)
    if cap is None:continue
    v0,_,d0=base[role];v1,_,d1=new[role];ids={i for i,v in enumerate(v0)if v.y<=cap}
    need(len(ids)==r['original_named_face_regions'][role]['protected_exact_cap_vertices'] and all(tuple(v0[i])==tuple(v1[i]) and all(tuple(d0[k][i])==tuple(d1[k][i])for k in d0)for i in ids),'Exact protected original POSITION/morph rows changed: '+role)
    m=a.doc['meshes'][ns[role]['mesh']]['primitives'][0];q=b.doc['meshes'][ns[role]['mesh']]['primitives'][0];n0=acc(a,m['attributes']['NORMAL']);n1=acc(b,q['attributes']['NORMAL']);need(all(n0[i]==n1[i]for i in ids),'Exact protected original normals changed: '+role)
    if role=='Fate_Head_Base_v01':protected=ids
    elif role=='Fate_Neck_Interface_v01':neck_protected=ids
    else:body_protected=ids

def pose(g,w):
    vs,tri,ds=g;return [v+sum((d[i]*w.get(k,0.)for k,d in ds.items()),Vector())for i,v in enumerate(vs)]
def tree(v,t):return BVHTree.FromPolygons(v,t,all_triangles=True)
def self_pairs(k,t):return {(i,j)for i,j in t.overlap(t)if i<j and not tri_points[k][i]&tri_points[k][j]}
def pairs(k,l,ta,tb):return {(i,j)for i,j in ta.overlap(tb)if not shared_points[k][i]&shared_points[l][j]}
def oriented(v,t):return [(v[b]-v[a]).cross(v[c]-v[a])for a,b,c in t]
head='Fate_Head_Base_v01';pair_roles=set()
neck='Fate_Neck_Interface_v01';body='Fate_BaseBody_v01'
for k in facial:
    if k!=head:pair_roles.add((head,k))
if coordinated:
    for k in external:
        pair_roles.add((neck,k))
        if k!=body:pair_roles.add((body,k))
        if k.startswith(('Fate_Hair_Cap_','Fate_BackLock_','Fate_SideLock_','Fate_Fringe_')):pair_roles.add((head,k))
for side in ('L','R'):
    iris='Fate_Eye_Surface_'+side
    parts=['Fate_EyelidSkin_Upper_'+side,'Fate_EyelidSkin_Lower_'+side,'Fate_UpperLid_'+side,'Fate_LowerLid_'+side]
    for k in parts:pair_roles.add((iris,k))
# All actual distinct identity/smile and blink endpoint/intermediates, combined.
weights=list(product((0.,1.),repeat=3))+[(.5,.5,.5)];values=[];worst_area=1.;worst_orientation=1.;new_pairs_total=0;new_self_total=0;bad_total=0;lost_attachment_total=0;lost_body_attachment_total=0;attachment_heads=set();attachment_necks=set();body_join_necks=set();body_join_vertices=set()
# Cache per-region actual geometry states; all 243 combinations inspect actual
# head/eye contact without re-evaluating unchanged iris tree every time.
cache={}
def state(k,w):
    key=(k,tuple(sorted((n,w.get(n,0.))for n in base[k][2])))
    if key in cache:return cache[key]
    v0=pose(base[k],w);v1=pose(new[k],w);t=base[k][1];ta=tree(v0,t);tb=tree(v1,t);c0,c1=oriented(v0,t),oriented(v1,t);bad=0;mins=[1.,1.]
    for x,y in zip(c0,c1):
        if x.length<1e-10:
            if y.length>=1e-10:pass
            continue
        ratio=y.length/x.length;orient=x.dot(y)/(x.length*x.length)
        mins[0]=min(mins[0],ratio);mins[1]=min(mins[1],orient);bad+=ratio<.15 or orient<=.15
    s0=self_pairs(k,ta);s1=self_pairs(k,tb);cache[key]=(ta,tb,bad,mins,s1-s0,s0,s1);return cache[key]
for wa in weights:
    for smile in (0.,.5,1.):
        for blink in (0.,.125,.25,.375,.5,.625,.75,.875,1.):
            w=dict(zip(('FATE_ID_JawTaper','FATE_ID_ChinLength','FATE_ID_CheekFull'),wa));w['FATE_EXP_Smile']=smile;w['FATE_EXP_Blink']=blink
            s={k:state(k,w)for k in regions};newself={k:len(x[4])for k,x in s.items()if x[4]};bad={k:x[2]for k,x in s.items()if x[2]};newpair={};lost_attachment=0;attachment=None;lost_body_attachment=0;body_attachment=None
            for k,l in sorted(pair_roles):
                x,y=s[k],s[l];oldpairs=pairs(k,l,x[0],y[0]);newpairs=pairs(k,l,x[1],y[1]);delta=newpairs-oldpairs
                if delta:newpair[k+'|'+l]=len(delta)
                if coordinated and (k,l)==(head,neck):
                    lost_attachment=len(oldpairs-newpairs);attachment_heads.update(i for ti,_ in oldpairs for i in base[head][1][ti]);attachment_necks.update(i for _,ti in oldpairs for i in base[neck][1][ti]);attachment={'source_pairs':len(oldpairs),'candidate_pairs':len(newpairs),'lost_original_pairs':lost_attachment,'source_pair_sha256':hashlib.sha256(json.dumps(sorted(oldpairs),separators=(',',':')).encode()).hexdigest(),'candidate_pair_sha256':hashlib.sha256(json.dumps(sorted(newpairs),separators=(',',':')).encode()).hexdigest()}
                elif coordinated and (k,l)==(neck,body):
                    lost_body_attachment=len(oldpairs-newpairs);body_join_necks.update(i for ti,_ in oldpairs for i in base[neck][1][ti]);body_join_vertices.update(i for _,ti in oldpairs for i in base[body][1][ti]);body_attachment={'source_pairs':len(oldpairs),'candidate_pairs':len(newpairs),'lost_original_pairs':lost_body_attachment,'source_pair_sha256':hashlib.sha256(json.dumps(sorted(oldpairs),separators=(',',':')).encode()).hexdigest(),'candidate_pair_sha256':hashlib.sha256(json.dumps(sorted(newpairs),separators=(',',':')).encode()).hexdigest()}
            area=min(x[3][0]for x in s.values());orient=min(x[3][1]for x in s.values());worst_area=min(worst_area,area);worst_orientation=min(worst_orientation,orient);new_pairs_total+=sum(newpair.values());new_self_total+=sum(newself.values());bad_total+=sum(bad.values())
            lost_attachment_total+=lost_attachment;lost_body_attachment_total+=lost_body_attachment;values.append({'identity':wa,'smile':smile,'blink':blink,'new_nonboundary_contact_pairs':newpair,'new_nonadjacent_self_pairs':newself,'orientation_failures':bad,'min_area_ratio':area,'min_oriented_area_ratio':orient,'head_neck_attachment':attachment,'neck_body_attachment':body_attachment})
# Additional body identity endpoints and midpoint: lower body exact outside
# the artist upper-neck seam, preserve both known actual attachment roles.
body_cases=[]
if coordinated:
    for wv in list(product((0.,1.),repeat=3))+[(.5,.5,.5)]:
        w=dict(zip(('FATE_ID_BodyWaist','FATE_ID_BodyShoulder','FATE_ID_BodyLegBuild'),wv));s={k:state(k,w)for k in regions};newpair={};lost_head=0;lost_body=0;body_joins={}
        for k,l in sorted(pair_roles):
            x,y=s[k],s[l];oldpairs=pairs(k,l,x[0],y[0]);newpairs=pairs(k,l,x[1],y[1]);delta=newpairs-oldpairs
            if delta:newpair[k+'|'+l]=len(delta)
            if (k,l)in ((head,neck),(neck,body)):
                lost=len(oldpairs-newpairs);join=k+'|'+l;body_joins[join]={'source_pairs':len(oldpairs),'candidate_pairs':len(newpairs),'lost_original_pairs':lost,'source_pair_sha256':hashlib.sha256(json.dumps(sorted(oldpairs),separators=(',',':')).encode()).hexdigest(),'candidate_pair_sha256':hashlib.sha256(json.dumps(sorted(newpairs),separators=(',',':')).encode()).hexdigest()}
                if (k,l)==(head,neck):lost_head+=lost
                else:lost_body+=lost
        newself={k:len(x[4])for k,x in s.items()if x[4]};bad={k:x[2]for k,x in s.items()if x[2]};new_pairs_total+=sum(newpair.values());new_self_total+=sum(newself.values());bad_total+=sum(bad.values());lost_attachment_total+=lost_head;lost_body_attachment_total+=lost_body
        body_cases.append({'identity':wv,'new_nonboundary_contact_pairs':newpair,'new_nonadjacent_self_pairs':newself,'orientation_failures':bad,'lost_original_head_neck_attachment_pairs':lost_head,'lost_original_neck_body_attachment_pairs':lost_body,'actual_join_pair_receipts':body_joins})
strict=bool(new_blink is not None and not(new_pairs_total or new_self_total or bad_total or lost_attachment_total or lost_body_attachment_total));result={'schema':1,'kind':'original_v3_face_lattice_actual_contact_review','candidate_glb_sha256':sha(candidate),'exact_original_topology_uv_rig_expressions':True,'exact_nonface_meshes':count,'exact_original_protected_cap_vertices':len(protected),'exact_original_lower_neck_support_vertices':len(neck_protected),'exact_original_body_below_neck_seam_vertices':len(body_protected),'coordinated_head_neck':coordinated,'actual_original_attachment_head_vertices':sorted(attachment_heads),'actual_original_attachment_neck_vertices':sorted(attachment_necks),'lost_original_head_neck_attachment_pairs':lost_attachment_total,'actual_source_neck_body_attachment_neck_vertices':sorted(body_join_necks),'actual_source_neck_body_attachment_body_vertices':sorted(body_join_vertices),'lost_original_neck_body_attachment_pairs':lost_body_attachment_total,'body_identity_cases':body_cases,'original_strict_blink_coverage_depth_gate':new_blink is not None,'blink_gate_error':blink_error,'blink_source_receipt':old_blink,'blink_candidate_receipt':new_blink,'face_pose_cases':values,'total_new_nonboundary_pairs':new_pairs_total,'total_new_self_pairs':new_self_total,'total_orientation_failures':bad_total,'minimum_area_ratio':worst_area,'minimum_oriented_area_ratio':worst_orientation,'full_face_gate':strict,'signed_runtime':False,'visual_accepted':False}
with out.open('x')as f:json.dump(result,f,indent=2);f.write('\n')
print('Original v3 actual face gate',strict,'cases',len(values),'historical blink',new_blink is not None,blink_error,'new contacts',new_pairs_total,'self',new_self_total,'orientation',bad_total,'lost original head-neck / neck-body attachment',lost_attachment_total,lost_body_attachment_total,'additional body identity cases',len(body_cases))
