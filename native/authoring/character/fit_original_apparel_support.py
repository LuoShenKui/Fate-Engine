"""Original B05 recovery-only apparel support fit and strict candidate gate.

Use the exact original B05 .blend + matching GLB. No source replacement,
profile signing, physical Cook, artist approval or new face/hair generation.
The independent existing garment artwork and its seven semantic mesh roles
remain; fit their depth and support skin weights, not their projected design.
"""
import bpy,sys,json,math,hashlib,tempfile,shutil
from pathlib import Path
from collections import Counter
from itertools import combinations,product
from mathutils import Vector
from mathutils.bvhtree import BVHTree

sys.path.insert(0,str(Path(__file__).resolve().parent))
from preflight_original_dcc_glb import GLB,report

B05_BLEND='013d29baf715690bb26f1de9eb8f277ed723b64ed44ddd41f54fee23acc91f6e'
B05_GLB='06c52a3e2d1ead930b97fb41c3508bb45aa5d24d10f0a0e600b3bf9a8ab74c76'
PIECES={**{f'Fate_Original_Collar_{s}':.003 for s in (-1,1)},
        **{f'Fate_Original_Bow_{s}':.006 for s in (-1,1)},
        **{f'Fate_Original_Bow_Tail_{s}':.005 for s in (-1,1)},'Fate_Original_Bow_Knot':.008}
SUPPORT=('Fate_BaseBody_v01','Fate_Original_Tailored_Vest','Fate_Neck_Interface_v01')
POSES={'neutral':{},'modest':{'Fate_UpperArm.L':(15,0,0),'Fate_UpperArm.R':(-15,0,0),'Fate_ForeArm.L':(40,0,0),'Fate_ForeArm.R':(-40,0,0)},
 'arm_twist':{'Fate_UpperArm.L':(20,15,0),'Fate_UpperArm.R':(-20,-15,0),'Fate_ForeArm.L':(40,0,0),'Fate_ForeArm.R':(-40,0,0)},
 'chest_lean':{'Fate_Chest':(15,0,0)},'chest_twist':{'Fate_Chest':(0,0,15)},
 'neck_tilt':{'Fate_Neck':(8,0,10),'Fate_Head':(0,0,-10)}}

def need(ok,message):
    if not ok:raise ValueError(message)

def digest(p):return hashlib.sha256(p.read_bytes()).hexdigest()

def geometry(o):
    ev=o.evaluated_get(bpy.context.evaluated_depsgraph_get());m=ev.to_mesh();m.calc_loop_triangles()
    v=[ev.matrix_world@x.co for x in m.vertices];t=[tuple(q.vertices) for q in m.loop_triangles];ev.to_mesh_clear()
    need(v and t,'Empty support/accessory mesh')
    return v,t,BVHTree.FromPolygons(v,t,all_triangles=True)

def ray(p,trees):
    hits=[]
    for o,(v,t,tree) in trees:
        loc,n,index,d=tree.ray_cast(Vector((p.x,-.5,p.z)),Vector((0,1,0)),1.)
        if loc is not None:hits.append((loc.y,o,loc,index,v,t))
    return min(hits,key=lambda x:x[0]) if hits else None

def bary(p,a,b,c):
    v0=b-a;v1=c-a;v2=p-a
    d00=v0.dot(v0);d01=v0.dot(v1);d11=v1.dot(v1);d20=v2.dot(v0);d21=v2.dot(v1)
    denom=d00*d11-d01*d01
    need(abs(denom)>1e-15,'Degenerate support triangle')
    u=(d11*d20-d01*d21)/denom;v=(d00*d21-d01*d20)/denom
    result=[1-u-v,u,v]
    need(all(-1e-4<=x<=1.0001 for x in result),'Support hit has invalid triangle coordinates')
    return result

def weights(o,tri,b,rig):
    w={}
    for vi,amount in zip(tri,b):
        for g in o.data.vertices[vi].groups:
            name=o.vertex_groups[g.group].name
            if name in rig.data.bones:w[name]=w.get(name,0)+max(0.,amount*g.weight)
    w={k:v for k,v in w.items() if v>1e-6};total=sum(w.values())
    need(.999<total<1.001 and 1<=len(w)<=4,'Support skin weight transfer outside exact native budget')
    return {k:v/total for k,v in w.items()}

def samples(v,t):
    return v+[sum((v[i] for i in q),Vector())/3 for q in t]+[(v[a]+v[b])/2 for q in t for a,b in zip(q,q[1:]+q[:1])]

def original_gaps(decor,trees):
    results={}
    for o in decor:
        v,t,_=geometry(o);points=samples(v,t);hits=[ray(p,trees) for p in points]
        need(all(h is not None for h in hits),'Original accessory has unsupported projected samples: '+o.name)
        gaps=[(h[0]-p.y)*1000 for p,h in zip(points,hits)]
        results[o.name]={'ray_min_gap_mm':min(gaps),'ray_max_gap_mm':max(gaps),'sample_count':len(points)}
    return results

def fit(decor,supports,rig):
    trees=[(o,geometry(o)) for o in supports];baseline=original_gaps(decor,trees);fits={}
    for o in decor:
        original=[o.matrix_world@v.co for v in o.data.vertices];relief=max(v.y for v in original)
        matched=[]
        for p in original:
            hit=ray(p,trees);need(hit is not None,'No matching support for '+o.name)
            y,s,loc,ti,verts,tris=hit;tri=tris[ti]
            w=weights(s,tri,bary(loc,*[verts[i] for i in tri]),rig)
            offset=PIECES[o.name]+min(.0025,max(0.,(relief-p.y)*.3))
            target=Vector((p.x,y-offset,p.z))
            matched.append((target,w,s.name))
        o.vertex_groups.clear()
        for i,(target,w,source) in enumerate(matched):
            o.data.vertices[i].co=o.matrix_world.inverted()@target
            for name,value in w.items():
                group=o.vertex_groups.get(name) or o.vertex_groups.new(name=name)
                group.add([i],value,'REPLACE')
        o.data.update()
        fits[o.name]={'support':sorted(set(x[2] for x in matched)),
            'max_displacement_mm':max((p-x[0]).length*1000 for p,x in zip(original,matched))}
        need(fits[o.name]['max_displacement_mm']<65,'Excessive original accessory movement')
    return baseline,fits

def evaluate(decor,supports,rig):
    shape_sets=list(product((0.,1.),repeat=3))+[(.5,.5,.5)];cases=[]
    try:
        for values in shape_sets:
            for o in supports:
                if o.data.shape_keys:
                    for k in o.data.shape_keys.key_blocks:
                        for suffix,value in zip(('Waist','Shoulder','LegBuild'),values):
                            if k.name.endswith(suffix):k.value=value
            for name,pose in POSES.items():
                for b in rig.pose.bones:b.rotation_mode='XYZ';b.rotation_euler=tuple(math.radians(x) for x in pose.get(b.name,(0,0,0)))
                bpy.context.view_layer.update();trees=[(o,geometry(o)) for o in supports]
                row={'params':values,'pose':name,'pieces':{},'inter_piece_overlaps':{}};piece_trees={}
                for o in decor:
                    v,t,tree=geometry(o);piece_trees[o.name]=tree
                    points=samples(v,t);gaps=[];negative=0
                    for p in points:
                        near=[]
                        for _,(sv,st,bt) in trees:
                            q,n,i,d=bt.find_nearest(p)
                            if q is not None:near.append((d,(p-q).dot(n)))
                        need(bool(near),'Missing support nearest surface')
                        d,signed=min(near);gaps.append(d*1000);negative+=signed<-.0001
                    overlaps=sum(len(tree.overlap(x[2])) for _,x in trees)
                    row['pieces'][o.name]={'min_gap_mm':min(gaps),'max_gap_mm':max(gaps),
                        'penetrating_samples':negative,'support_overlaps':overlaps}
                for a,b in combinations(piece_trees,2):
                    n=len(piece_trees[a].overlap(piece_trees[b]))
                    if n:row['inter_piece_overlaps'][a+' / '+b]=n
                cases.append(row)
        return cases
    finally:
        for o in supports:
            if o.data.shape_keys:
                for k in o.data.shape_keys.key_blocks:k.value=0
        for b in rig.pose.bones:b.rotation_euler=(0,0,0)
        bpy.context.view_layer.update()

def verify_export(original,candidate):
    a,b=GLB(original),GLB(candidate)
    def nodes(g):return {n['name']:n for n in g.doc['nodes']}
    def access(g,i):
        x=g.doc['accessors'][i];n,c,r=g.accessor(i,x['type'],[x['componentType']],morph='sparse' in x)
        return n,c,list(r)
    def meshes(g,n):
        return [(q['material'],{k:access(g,i) for k,i in q['attributes'].items()},access(g,q['indices']),
            [{k:access(g,i) for k,i in t.items()} for t in q.get('targets',[])]) for q in g.doc['meshes'][n['mesh']]['primitives']]
    def images(g):
        return [(x.get('name'),hashlib.sha256(g.buf[o:o+s]).hexdigest()) for x in g.doc.get('images',[])
                for _,o,s in [g.view(x['bufferView'])]]
    def projected(p):
        coords=p[1]['POSITION'][2];idx=[x[0] for x in p[2][2]]
        # glTF X,Y correspond to source Blender X,Z. Compare oriented
        # triangle-corner positions, not indices (normal seam splits allowed).
        def key(tri):
            xy=[tuple(coords[i][:2]) for i in tri]
            return min(tuple(xy[k:]+xy[:k]) for k in range(3))
        return Counter(key(idx[i:i+3]) for i in range(0,len(idx),3))
    an,bn=nodes(a),nodes(b);need(set(an)==set(bn),'Accessor export changed node roles')
    changed=[];normal_splits={}
    for name,x in an.items():
        y=bn[name]
        need({k:v for k,v in x.items() if k!='mesh'}=={k:v for k,v in y.items() if k!='mesh'},'Rig or node transform changed: '+name)
        if 'mesh' not in x:continue
        am,bm=meshes(a,x),meshes(b,y)
        if am==bm:continue
        need(name in PIECES,'Unrelated geometry, normal or morph stream changed: '+name)
        need(len(am)==len(bm)==1 and am[0][0]==bm[0][0] and am[0][3]==bm[0][3] and projected(am[0])==projected(bm[0]),
             'Accessory projected triangle/role/shape changed: '+name)
        changed.append(name);normal_splits[name]=[am[0][1]['POSITION'][0],bm[0][1]['POSITION'][0]]
    need(set(changed)==set(PIECES),'Expected actual changes to all seven original accessory roles')
    need(a.doc['materials']==b.doc['materials'] and a.doc['textures']==b.doc['textures'] and
         a.doc['skins']==b.doc['skins'] and images(a)==images(b),'Original materials/images/skin changed')
    for sa,sb in zip(a.doc['skins'],b.doc['skins']):
        need(access(a,sa['inverseBindMatrices'])==access(b,sb['inverseBindMatrices']),'Original inverse binds changed')
    need(report(candidate)['checks_pass'],'Native original DCC GLB preflight rejected candidate')
    return {'changed_meshes':changed,'export_vertex_counts_before_after':normal_splits,
        'all_other_mesh_streams_exact':True,'projected_accessory_triangle_corners_exact':True,
        'rig_skin_material_texture_image_exact':True,'native_glb_preflight_verified':True}

def main(source,baseline_glb,output):
    need(digest(source)==B05_BLEND and digest(baseline_glb)==B05_GLB,'Only the pinned original B05 recovery source and GLB are supported')
    need(not output.exists() and not output.is_symlink() and output.parent.is_dir(),'Choose fresh private output')
    stage=Path(tempfile.mkdtemp(prefix='.fate-apparel-support-',dir=output.parent))
    try:
        bpy.ops.wm.open_mainfile(filepath=str(source),use_scripts=False)
        rig=bpy.data.objects['Fate_HeadRig_v01'];supports=[bpy.data.objects[n] for n in SUPPORT]
        decor=[o for o in bpy.data.objects if o.type=='MESH' and o.name.startswith(('Fate_Original_Collar_','Fate_Original_Bow'))]
        need({o.name for o in decor}==set(PIECES),'Unexpected original accessory roles')
        baseline,fits=fit(decor,supports,rig);cases=evaluate(decor,supports,rig)
        bad=[r for r in cases if r['inter_piece_overlaps'] or any(
            v['penetrating_samples'] or v['support_overlaps'] or v['min_gap_mm']<.2 or v['max_gap_mm']>12
            for v in r['pieces'].values())]
        need(len(cases)==54 and not bad,'Accessory support/contact gate rejected: '+json.dumps(bad[:2]))
        bpy.ops.wm.save_as_mainfile(filepath=str(stage/'candidate.blend'))
        bpy.ops.export_scene.gltf(filepath=str(stage/'candidate.glb'),export_format='GLB',export_skins=True,
            export_morph=True,export_morph_normal=False,export_animations=False)
        export=verify_export(baseline_glb.read_bytes(),(stage/'candidate.glb').read_bytes())
        need(digest(source)==B05_BLEND and digest(baseline_glb)==B05_GLB,'Original source changed during review')
        result={'version':1,'kind':'original_B05_apparel_support_candidate','source_blend_sha256':B05_BLEND,'source_glb_sha256':B05_GLB,
            'candidate_blend_sha256':digest(stage/'candidate.blend'),'candidate_glb_sha256':digest(stage/'candidate.glb'),
            'baseline':baseline,'fit':fits,'cases':cases,'export':export,
            'min_sample_gap_mm':min(v['min_gap_mm'] for r in cases for v in r['pieces'].values()),
            'max_sample_gap_mm':max(v['max_gap_mm'] for r in cases for v in r['pieces'].values()),
            'signed_project':False,'native_cook_verified':False,'physical_simulation_verified':False,'visual_accepted':False}
        (stage/'support-fit-receipt.json').write_text(json.dumps(result,indent=2)+'\n')
        need(not output.exists() and not output.is_symlink(),'Output appeared during fitting')
        stage.rename(output)
        print('54 sampled support/contact cases passed; minimum and maximum gap mm',result['min_sample_gap_mm'],result['max_sample_gap_mm'])
    finally:
        if stage.exists():shutil.rmtree(stage)

if __name__=='__main__':
    source,baseline,output=map(lambda x:Path(x).resolve(),sys.argv[sys.argv.index('--')+1:])
    main(source,baseline,output)
