"""Read-only original head/neck/body seam and skirt collision partition gate.

Exact geometric seam position is mandatory (including UV seam split copies).
This verifies a candidate *before* native Cook. It never signs or edits an asset;
no claim of native posed contacts or appearance. Body/Head/Neck remain separate
one-primitive role nodes because the current Cook shares body/skirt streams.
"""
import argparse, hashlib, json, math
from collections import Counter, defaultdict
from pathlib import Path
from preflight_original_dcc_glb import GLB, expect, report
from migrate_original_full_head_expressions import primitive, nodes, stream, rig, same_base
from review_original_body_v02_composition import collision_corners

ROLES={"Fate_Head_Base_v01":"Fate_Head_Skin", "Fate_Neck_Interface_v01":"Fate_Neck_Skin", "Fate_BaseBody_v01":"Fate_BaseBody_Neutral"}
HEAD,NECK,BODY=ROLES
SKIRT="Fate_Original_Pleated_Skirt"
EPS_NORMAL=1e-6
EPS_WEIGHT=1e-7
EPS_DELTA=1e-7

def digest(raw):return hashlib.sha256(raw).hexdigest()

def rows(g,name):
    _,node,mesh,p=primitive(g,name)
    expect(set(node)=={"name","mesh","skin"} and node["skin"]==0,"Expected original common rig-space identity mesh node: "+name)
    expect(set(p["attributes"])=={"POSITION","NORMAL","TEXCOORD_0","JOINTS_0","WEIGHTS_0"},"Original attribute set required: "+name)
    a={k:stream(g,i)[2] for k,i in p["attributes"].items()}
    expect(len(set(map(len,a.values())))==1,"Incomplete stream: "+name)
    palette=[g.doc["nodes"][i]["name"] for i in g.doc["skins"][0]["joints"]]
    weights=[]
    for js,ws in zip(a['JOINTS_0'],a['WEIGHTS_0']):
        w=defaultdict(float)
        for j,v in zip(js,ws):
            expect(math.isfinite(v) and v>=0 and j<len(palette),"Invalid skin row")
            if v:w[palette[j]]+=v
        expect(abs(sum(w.values())-1)<1e-5,"Non-normalized skin row")
        weights.append(dict(w))
    targets={}
    names=mesh.get("extras",{}).get("targetNames",[])
    expect(len(names)==len(set(names))==len(p.get("targets",[])),"Ambiguous target names")
    for key,entry in zip(names,p.get("targets",[])):
        expect(set(entry)=={"POSITION"},"Expected POSITION-only original identity/expression channels")
        targets[key]=stream(g,entry["POSITION"])[2]
        expect(len(targets[key])==len(weights),"Incomplete target row")
    indices=[i[0] for i in stream(g,p["indices"])[2]]
    expect(len(indices)%3==0 and all(i<len(weights) for i in indices),"Invalid indexed triangles")
    return {"pos":a['POSITION'],"norm":a['NORMAL'],"uv":a['TEXCOORD_0'],"weights":weights,"targets":targets,"indices":indices}

def boundary(data):
    """Weld exact positions; verify one oriented manifold component per role."""
    pos=data['pos']; ix=data['indices']; directed=defaultdict(list); copies=defaultdict(set)
    faces=set();links=defaultdict(lambda:defaultdict(set));edge_faces=defaultdict(list)
    for k in range(0,len(ix),3):
        ids=ix[k:k+3]; pts=[pos[i] for i in ids]
        expect(len(set(pts))==3,"Degenerate geometric seam topology")
        a,b,c=pts; u=tuple(y-x for x,y in zip(a,b));v=tuple(y-x for x,y in zip(a,c))
        cross=(u[1]*v[2]-u[2]*v[1],u[2]*v[0]-u[0]*v[2],u[0]*v[1]-u[1]*v[0])
        expect(sum(x*x for x in cross)>1e-24,"Zero-area or collinear role triangle")
        canonical=tuple(sorted(pts));expect(canonical not in faces,"Duplicate geometric role face")
        faces.add(canonical)
        for i,j in zip(ids,pts):copies[j].add(i)
        for u,v in zip(pts,pts[1:]+pts[:1]):
            edge=tuple(sorted((u,v)));directed[edge].append((u,v));edge_faces[edge].append(canonical)
        for u,v,w in zip(pts,pts[1:]+pts[:1],pts[2:]+pts[:2]):
            links[u][v].add(w);links[u][w].add(v)
    expect(faces and all(len(v)<=2 and (len(v)!=2 or v[0]==v[1][::-1]) for v in directed.values()),"Non-manifold or inconsistent role face winding")
    # A vertex link must be one circle (interior) or one path (boundary),
    # not a bow-tie or two disconnected fans touching at a vertex.
    def connected(graph):
        if not graph:return False
        seen=set();todo=[next(iter(graph))]
        while todo:
            v=todo.pop()
            if v not in seen:seen.add(v);todo.extend(graph[v]-seen)
        return seen==set(graph)
    for graph in links.values():
        degrees=Counter(map(len,graph.values()))
        expect(set(degrees)<= {1,2} and degrees[1] in (0,2) and connected(graph),"Disconnected or non-manifold vertex link fan")
    graph={f:set() for f in faces}
    for pair in edge_faces.values():
        if len(pair)==2:a,b=pair;graph[a].add(b);graph[b].add(a)
    expect(connected(graph),"Disconnected role face component")
    return {k:v[0] for k,v in directed.items() if len(v)==1},copies

def aperture_corners(data,old_edges):
    """Protect original complete eye-aperture incident triangles, including UV splits."""
    pos=data['pos'];ix=data['indices'];protected={p for e in old_edges for p in e};out=Counter()
    def corner(i):return (pos[i],data['norm'][i],data['uv'][i],tuple(sorted(data['weights'][i].items())),tuple((k,v[i]) for k,v in sorted(data['targets'].items())))
    for k in range(0,len(ix),3):
        ids=ix[k:k+3]
        if any(pos[i] in protected for i in ids):
            c=[corner(i) for i in ids];out[min(tuple(c[i:]+c[:i]) for i in range(3))]+=1
    return out

def row_close(a,b,eps):return all(abs(x-y)<=eps for x,y in zip(a,b))

def seam(a,b,label):
    ae,ac=boundary(a);be,bc=boundary(b); shared=set(ae)&set(be)
    expect(len(shared)>=3,label+": no exact sewn boundary ring")
    graph=defaultdict(set)
    for u,v in sorted(shared):
        expect(ae[(u,v)]==be[(u,v)][::-1],label+": facing/winding mismatch")
        graph[u].add(v);graph[v].add(u)
    expect(all(len(v)==2 for v in graph.values()),label+": partial seam/T junction")
    seen=set();todo=[next(iter(graph))]
    while todo:
        u=todo.pop()
        if u not in seen:seen.add(u);todo.extend(graph[u]-seen)
    expect(seen==set(graph),label+": several disconnected seam rings")
    expect(set(ac)&set(bc)==seen,label+": role overlap or isolated shared vertex outside seam")
    for pos in seen:
        for i in ac[pos]:
            for j in bc[pos]:
                expect(row_close(a['norm'][i],b['norm'][j],EPS_NORMAL),label+": split NORMAL differs")
                aw,bw=a['weights'][i],b['weights'][j]
                expect(all(abs(aw.get(k,0)-bw.get(k,0))<=EPS_WEIGHT for k in aw.keys()|bw.keys()),label+": split named joint weights differ")
                for key in a['targets'].keys()|b['targets'].keys():
                    x=a['targets'][key][i] if key in a['targets'] else (0.,)*3
                    y=b['targets'][key][j] if key in b['targets'] else (0.,)*3
                    expect(row_close(x,y,EPS_DELTA),label+": split target delta differs: "+key)
    return {"welded_boundary_edges":len(shared),"welded_ring_vertices":len(seen),"role_a_split_rows":sum(len(ac[p]) for p in seen),"role_b_split_rows":sum(len(bc[p]) for p in seen),"exact_position":True,"normal_and_semantic_weight_and_all_target_rows_match":True}

def inspect(baseline,candidate,profile):
    a,b=map(GLB,(baseline,candidate));pre=report(candidate);expect(pre['checks_pass'],"Original preflight rejected candidate")
    expect(rig(a)==rig(b),"Original named rest rig changed")
    expect(nodes(a).keys()==nodes(b).keys(),"Original node inventory changed")
    expect(a.doc.get('extensions',{}).get('FATE_npr_expression')==b.doc.get('extensions',{}).get('FATE_npr_expression'),"Authored original v3 expression owner/channel binding changed")
    for key in ("materials","textures","samplers","images"):
        expect(a.doc.get(key)==b.doc.get(key),"Original material/texture metadata changed: "+key)
    for image in a.doc.get("images",[]):
        _,ao,az=a.view(image["bufferView"]);_,bo,bz=b.view(image["bufferView"])
        expect(a.buf[ao:ao+az]==b.buf[bo:bo+bz],"Original image bytes changed")
    for name in nodes(a):
        _,_,am,ap=primitive(a,name);_,_,bm,bp=primitive(b,name)
        expect(am.get('extras',{}).get('targetNames',[])==bm.get('extras',{}).get('targetNames',[]),"Original target catalog changed: "+name)
        if name not in ROLES:
            expect({k:v for k,v in nodes(a)[name][1].items() if k!="mesh"}=={k:v for k,v in nodes(b)[name][1].items() if k!="mesh"},"Retained node transform changed")
            same_base(a,b,name)
            expect([ {k:stream(a,i) for k,i in t.items()} for t in ap.get('targets',[])]==[{k:stream(b,i) for k,i in t.items()} for t in bp.get('targets',[])],"Unreviewed non-skin target changed")
    for name,slot in ROLES.items():
        _,_,_,p=primitive(b,name)
        expect(b.doc['materials'][p['material']]['name']==slot ,"Skin slot/image policy changed: "+name)
    cfg=profile['materials']['Fate_Original_Pleated_Skirt']['garment_contact']
    expect(cfg['body_slot']==ROLES[BODY] and cfg.get('jolt_cloth') and 'jolt_authored_cage' not in cfg,"Original automatic skirt contact recipe required")
    bounds=cfg['body_bounds'];old=collision_corners(a,bounds);new=collision_corners(b,bounds)
    expect(old==new,"Lower physical body contact corners or identity endpoints changed; independent recook/approval mandatory")
    ar={name:rows(b,name) for name in ROLES}
    expect(not any(k.startswith('FATE_EXP_') for k in ar[BODY]['targets']),"Body/Skirt shared stream cannot retain dynamic targets")
    _,_,_,sp=primitive(b,SKIRT)
    expect(len(ar[BODY]['pos'])+len(stream(b,sp['attributes']['POSITION'])[2])<65536,"Cook shared physical stream 16-bit budget exceeded")
    out={"head_neck":seam(ar[HEAD],ar[NECK],'Head↔Neck'),"neck_body":seam(ar[NECK],ar[BODY],'Neck↔Body')}
    # Neck must actually be the connecting annulus, not a hidden independent shell.
    h,_=boundary(ar[HEAD]); n,_=boundary(ar[NECK]); body,_=boundary(ar[BODY]); old_head,_=boundary(rows(a,HEAD))
    expect(set(n)==(set(n)&set(h))|(set(n)&set(body)) and not (set(h)&set(body)),"Neck has unmatched boundary or direct head/body overlap")
    expect(set(body)<=set(n),"Body has an unrelated open boundary")
    # In this bounded seam-only revision the original open eye apertures
    # must remain identical. Broader face topology/eyelid reauthoring requires
    # a separate explicit contact/UV and expression admission path.
    expect(set(h)-set(n)==set(old_head) and all(h[k]==v for k,v in old_head.items()),"Original unrelated head apertures changed")
    old_aperture=aperture_corners(rows(a,HEAD),old_head)
    expect(old_aperture==aperture_corners(ar[HEAD],old_head),"Original eye aperture incident geometry/UV/skin/morph corner rows changed")
    return {"schema":1,"kind":"unsigned_original_sewn_skin_partition_preflight","baseline_sha256":digest(baseline),"candidate_sha256":digest(candidate),"lower_contact_bounds":bounds,"lower_contact_triangle_count":sum(old.values()),"exact_lower_contact_corners_and_identity_targets":True,"rig_rest_and_non_skin_meshes_exact":True,"original_eye_incident_triangle_count":sum(old_aperture.values()),"original_eye_incident_semantic_corners_exact":True,"seams":out,"native_cook_verified":False,"posed_contact_verified":False,"visual_accepted":False,"automatic_signing":False}

def main():
    p=argparse.ArgumentParser(description=__doc__)
    for k in ('baseline','candidate','physical-profile','output'):p.add_argument('--'+k,type=Path,required=True)
    p.add_argument('--profile-sha256',required=True)
    args=p.parse_args()
    try:
        raw=args.physical_profile.read_bytes();expect(digest(raw)==args.profile_sha256,"Exact physical material profile digest required")
        result=inspect(args.baseline.read_bytes(),args.candidate.read_bytes(),json.loads(raw));result['physical_profile_sha256']=digest(raw)
        with args.output.open('x') as f:json.dump(result,f,indent=2);f.write('\n')
    except (ValueError,KeyError,IndexError,OSError,TypeError) as e:p.exit(1,f"Sewn skin preflight rejected: {e}\n")

if __name__=='__main__':main()
