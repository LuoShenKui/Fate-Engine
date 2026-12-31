#!/usr/bin/env python3
"""Actual Blender-exported generic rig and three measured authored Actions.
Test-only reviewed signed closure; no production signing or admission.
"""
import copy
import importlib.util
import json
import math
import struct
from pathlib import Path
import shutil
import sys
import tempfile
import hashlib
from native_project_v2_precision_fixture import sha, dump, inventory, call

GLB_SHA = 'f503a599050f25f01a827ff226faf3c156471b4c5af94fd2ba3f171d931799f8'
WITNESS_SHA = 'a716e7ce9711e5db19476a8dfaf7b913e1e6ac42316b334bc35a2ce46b16f8ab'
CLIPS = {
    'grasp-a': ('7990c02219ce2c6a1e71e679d4ead40f42163a4893cb73dfb1da5a69820ba849', ['GraspA','GraspA_End']),
    'tail': ('4135b6c4d40bcbf14e485c911cb55c0f7867ae1f28dd26d20c06bbc988b21e4d', ['TailPivot','TailLink','TailEnd']),
    'wing-a': ('6e7bb7fe20a1bd6355fffa4573878cc69f81d29d7131ff1fbaa560ce2160dca0', ['WingA','WingA_Ray1','WingA_Ray2']),
}
TIMES = [0,.25,.5,.75,1]
EPS = 3e-4

def digest(value):
    return hashlib.sha256((json.dumps(value,sort_keys=True,separators=(',',':'),allow_nan=False)+'\n').encode()).hexdigest()

def matrix(columns): return [[columns[4*c+r] for c in range(4)] for r in range(4)]
def flat(rows): return [rows[r][c] for c in range(4) for r in range(4)]
def mul(a,b): return [[sum(a[r][k]*b[k][c] for k in range(4)) for c in range(4)] for r in range(4)]
def transform(m,v): return [sum(m[r][k]*(*v,1)[k] for k in range(4)) for r in range(3)]
def diff(a,b):
    assert len(a)==len(b) and all(math.isfinite(x) for x in (*a,*b))
    return max(abs(x-y) for x,y in zip(a,b,strict=True))

def trs(node,q):
    x,y,z,w=q; norm=math.sqrt(x*x+y*y+z*z+w*w); assert abs(norm-1)<1e-5
    x,y,z,w=(v/norm for v in q)
    r=[[1-2*(y*y+z*z),2*(x*y-z*w),2*(x*z+y*w)],
       [2*(x*y+z*w),1-2*(x*x+z*z),2*(y*z-x*w)],
       [2*(x*z-y*w),2*(y*z+x*w),1-2*(x*x+y*y)]]
    s=node.get('scale',[1,1,1]); t=node.get('translation',[0,0,0])
    assert 'matrix' not in node
    return [[r[i][j]*s[j] for j in range(3)]+[t[i]] for i in range(3)]+[[0,0,0,1]]

class ActualRig:
    def __init__(self,path):
        assert sha(path)==GLB_SHA
        raw=path.read_bytes(); magic,version,length=struct.unpack_from('<4sII',raw)
        assert magic==b'glTF' and version==2 and length==len(raw)
        size,kind=struct.unpack_from('<I4s',raw,12);assert kind==b'JSON'
        self.g=json.loads(raw[20:20+size]); n,k=struct.unpack_from('<I4s',raw,20+size)
        self.bin=raw[28+size:];assert k==b'BIN\x00' and n==len(self.bin)
        self.nodes=self.g['nodes']; self.names=[n['name'] for n in self.nodes];assert len(set(self.names))==len(self.names)==20
        self.parents={child:i for i,node in enumerate(self.nodes) for child in node.get('children',[])}
        self.joints=self.g['skins'][0]['joints']; assert len(self.g['skins'])==1 and len(self.joints)==18
        assert len(self.g['meshes'])==1 and len(self.g['meshes'][0]['primitives'])==1
        mesh=self.g['meshes'][0]; prim=mesh['primitives'][0];assert mesh['weights']==[0] # base skin only
        a=prim['attributes'];self.positions=self.accessor(a['POSITION'],'VEC3',5126)
        self.indices=self.accessor(a['JOINTS_0'],'VEC4',5121);self.weights=self.accessor(a['WEIGHTS_0'],'VEC4',5126)
        self.ibm=[matrix(x) for x in self.accessor(self.g['skins'][0]['inverseBindMatrices'],'MAT4',5126)]
        assert len(self.positions)==len(self.indices)==len(self.weights)==54 and len(self.ibm)==18
        assert all(abs(sum(w)-1)<1e-6 and min(w)>=0 and max(j)<18 for j,w in zip(self.indices,self.weights))

    def accessor(self,index,kind,component):
        a=self.g['accessors'][index];v=self.g['bufferViews'][a['bufferView']]
        assert a['type']==kind and a['componentType']==component and 'sparse' not in a and v['buffer']==0
        fmt='<'+{5126:'f',5121:'B'}[component]*{'VEC3':3,'VEC4':4,'MAT4':16}[kind]
        stride=v.get('byteStride',struct.calcsize(fmt));start=v.get('byteOffset',0)+a.get('byteOffset',0)
        assert stride>=struct.calcsize(fmt) and start+(a['count']-1)*stride+struct.calcsize(fmt)<=v.get('byteOffset',0)+v['byteLength']<=len(self.bin)
        return [struct.unpack_from(fmt,self.bin,start+i*stride) for i in range(a['count'])]

    def world(self,motion,t):
        rotations={row['node']:next(q[1:] for q in row['rotation_xyzw'] if q[0]==t) for row in motion['tracks']}
        out={}
        def visit(i):
            if i not in out:
                node=self.nodes[i]; m=trs(node,rotations.get(node['name'],node.get('rotation',[0,0,0,1])))
                out[i]=mul(visit(self.parents[i]),m) if i in self.parents else m
            return out[i]
        return [visit(i) for i in range(20)]

    def skin(self,world):
        palette=[mul(world[j],ib) for j,ib in zip(self.joints,self.ibm,strict=True)]
        return [[sum(w*transform(palette[j],p)[k] for j,w in zip(js,ws,strict=True)) for k in range(3)]
                for p,js,ws in zip(self.positions,self.indices,self.weights,strict=True)]

    def related(self,names):
        selected={self.names.index(n) for n in names}
        def descendant(i):return i in selected or (i in self.parents and descendant(self.parents[i]))
        nodes={i for i in range(20) if descendant(i)}
        vertices={i for i,(j,w) in enumerate(zip(self.indices,self.weights)) if any(weight>0 and self.joints[joint] in nodes for joint,weight in zip(j,w))}
        assert nodes and vertices and len(vertices)<54
        return nodes,vertices

def verify_source(repo):
    base=repo/'native/authoring/character'; glb=base/'generic-rig-handoff-import-proof/actual3/actual-technical-neutral.glb'
    rig=ActualRig(glb); motion_root=base/'generic-motion-handoff-proof'; path=motion_root/'numeric-witness1/witness.json'
    assert sha(path)==WITNESS_SHA; witness=json.loads(path.read_bytes())
    assert witness['neutral_glb_sha256']==GLB_SHA and witness['source_files_unchanged'] is True
    assert witness['native_runtime_tested'] is False and witness['runtime_signed'] is False
    mapping=witness['node_mapping'];assert len(mapping)==20
    for i,row in enumerate(mapping):
        assert (row['node_index'],row['name'],row['parent_index'])==(i,rig.names[i],rig.parents.get(i))
    result={}; assert set(witness['actions'])==set(CLIPS)
    for group,(pin,tracks) in CLIPS.items():
        source=motion_root/'actual1'/group/'unsigned'; motion=source/'motion.json'; prior=source/'receipt.json'
        act=witness['actions'][group]; old=json.loads(prior.read_bytes()); clip=json.loads(motion.read_bytes())
        assert sha(motion)==pin==act['motion_json_sha256']==old['motion_json_sha256']
        assert sha(prior)==act['receipt_sha256'] and old['action_blend_sha256']==act['action_blend_sha256']
        assert old['neutral_blend_sha256']==witness['neutral_blend_sha256'] and old['neutral_glb_sha256']==GLB_SHA
        assert old['selected_track_names']==tracks and set(tracks)=={x['node'] for x in clip['tracks']}
        assert clip['version']==1 and clip['duration_seconds']==1 and all([k[0] for k in x['rotation_xyzw']]==TIMES for x in clip['tracks'])
        sample_rows=act['samples']; historical=old['actual_pose_samples'];assert len(sample_rows)==len(historical)==9
        for i,(sample,previous) in enumerate(zip(sample_rows,historical,strict=True)):
            assert sample['seconds']==previous['seconds']==i/8 and sample['frame']==previous['frame']==1+12*i/8
            bones=sample['actual_native_world_rows'];rows=sample['actual_glb_node_world_rows']
            assert digest(bones)==sample['actual_native_world_rows_sha256']==previous['actual_native_world_rows_sha256']
            assert digest(rows)==sample['actual_glb_node_world_rows_sha256'] and len(rows)==20 and set(bones)==set(rig.names[:18])
            assert all(rows[j]==bones[rig.names[j]] for j in range(18))
        result[group]=(motion,clip,sample_rows[::2],tracks)
    return glb,rig,result

def compare(receipt,rig,clip,rows,tracks):
    assert receipt['node_names']==rig.names and set(receipt['resolved_track_nodes'])==set(tracks)
    assert receipt['sample_vertex_count']==54
    related_nodes,related_vertices=rig.related(tracks);neutral=None;neutral_skin=None
    metrics={'native_vs_blender_matrix':0.,'native_vs_glb_fk_matrix':0.,'blender_vs_glb_fk_matrix':0.,
             'native_vs_blender_skin_m':0.,'native_vs_glb_skin_m':0.,'raw_unrelated_skin_m':0.}
    def measure(key,a,b,eps=EPS):
        error=diff(a,b);metrics[key]=max(metrics[key],error);assert error<=eps,(key,error,eps)
    moved=0
    for frame,sample,t in zip(receipt['samples'],rows,TIMES,strict=True):
        assert frame['seconds']==sample['seconds']==t and len(frame['pose'])==20 and len(frame['skin'])==1
        body=frame['skin'][0];assert body['stream']==0 and body['skin']==0 and len(body['positions'])==54
        pose=frame['pose'];skin=body['positions'];actual=sample['actual_glb_node_world_rows'];oracle=rig.world(clip,t)
        actual_skin=rig.skin(actual);oracle_skin=rig.skin(oracle)
        if neutral is None:neutral=pose;neutral_skin=skin
        for i,p in enumerate(pose):
            measure('native_vs_blender_matrix',p,flat(actual[i]));measure('native_vs_glb_fk_matrix',p,flat(oracle[i]))
            measure('blender_vs_glb_fk_matrix',flat(actual[i]),flat(oracle[i]))
            if i not in related_nodes or t==1:assert p==neutral[i]
        count=0
        for i,p in enumerate(skin):
            measure('native_vs_blender_skin_m',p,actual_skin[i]);measure('native_vs_glb_skin_m',p,oracle_skin[i])
            if i not in related_vertices:
                assert p==neutral_skin[i];measure('raw_unrelated_skin_m',p,rig.positions[i],1e-5)
            if t==1:assert p==neutral_skin[i]
            if i in related_vertices and diff(p,neutral_skin[i])>1e-5:count+=1
        assert count==0 if t in (0,1) else count>0
        moved+=count
    return dict(metrics, node_samples=100, vertex_samples=270, moved_vertex_samples=moved,
                exact_unrelated_and_loop_return=True,strict_oracle_pass=True)

def main(repo,exe):
    asset,rig,sources=verify_source(repo)
    spec=importlib.util.spec_from_file_location('native_stage',repo/'native/stage_native_project.py')
    stage=importlib.util.module_from_spec(spec);spec.loader.exec_module(stage)
    results={}
    with tempfile.TemporaryDirectory(prefix='fate-v2-dcc-precision-') as tmp:
        base=Path(tmp).resolve()
        for group,(source,clip,rows,tracks) in sources.items():
            root=base/group;root.mkdir()
            shutil.copyfile(asset,root/'character.glb');shutil.copyfile(source,root/'motion.json')
            for name in ('navigation.asset.json','navigation_ring.glb'):shutil.copyfile(repo/'native/fixtures'/name,root/name)
            dump(root/'recipe.json',{'version':1,'id':'generic-dcc-technical-room','steps':[]})
            dump(root/'lock.json',{'version':1,'packages':[]})
            dump(root/'material.json',{'version':1,'materials':{'GenericTechnical':{'semantic':'Generic'}}})
            manifest=root/'actor.asset.json';dump(manifest,{'asset':{'id':'fate.technical.dcc.'+group,'type':'CharacterAsset','version':'0.1.0'},
                'runtime':{'format':'glb','entry':'character.glb','sha256':GLB_SHA},
                'compatibility':{'engine':'>=0.1.0','fate_asset_protocol':'>=0.1 <0.2'},'dependencies':[],
                'license':{'id':'MIT','redistribution':True},'provenance':{'author':'Fate Engine','source':'actual original Blender technical fixture'}})
            names=['character.glb','navigation.asset.json','navigation_ring.glb','recipe.json','lock.json','actor.asset.json','material.json','motion.json']
            deps={name:sha(root/name) for name in names}
            doc={'version':2,'profile':'authored-precision-scene-clip','recipe':'recipe.json','brick_lockfile':'lock.json',
                 'asset_manifest':'navigation.asset.json','dependency_sha256':deps,'character':{'asset_manifest':'actor.asset.json',
                 'asset_manifest_sha256':deps['actor.asset.json'],'position_meters':[2,0,0],'binding':'scene',
                 'material_profile':{'path':'material.json','sha256':deps['material.json']},
                 'motion':{'path':'motion.json','sha256':deps['motion.json']},'presentation_pose_hz':12}}
            project=root/'project.json';dump(project,doc);reviewed=sha(project);baseline=inventory(root)
            receipt=call(exe,project,reviewed)
            assert receipt['profile']==doc['profile'] and receipt['sampler']=='authored-precision' and receipt['production_admitted'] is False
            assert receipt['project_sha256']==reviewed and receipt['dependency_sha256']==deps
            assert receipt['manifest_sha256']==deps['actor.asset.json'] and receipt['glb_sha256']==GLB_SHA
            assert receipt['motion_sha256']==deps['motion.json']==CLIPS[group][0] and receipt['material_sha256']==deps['material.json']
            assert receipt['scene_sha256']==deps['navigation_ring.glb'] and receipt['recipe_sha256']==deps['recipe.json']
            report=compare(receipt,rig,clip,rows,tracks)
            assert call(exe,project,reviewed)==receipt
            # A fresh relocation of the read-only audit input, not a shipping NativeBundle.
            relocated=base/(group+'-relocated');shutil.copytree(root,relocated)
            assert call(exe,relocated/'project.json',reviewed)==receipt and inventory(relocated)==baseline
            negatives=[]
            def invalid(label,edit,want,original_digest=False):
                bad=copy.deepcopy(doc);edit(bad);dump(project,bad)
                try:call(exe,project,reviewed if original_digest else sha(project),want)
                finally:dump(project,doc)
                negatives.append(label)
            invalid('outer unreviewed',lambda x:x['character'].update(position_meters=[3,0,0]),'reviewed Project digest mismatch',True)
            invalid('omitted consumed motion',lambda x:x['dependency_sha256'].pop('motion.json'),'undeclared dependency')
            invalid('wrong manifest link',lambda x:x['character'].update(asset_manifest_sha256='0'*64),'V2 Character manifest checksum mismatch')
            for filename,want in [('motion.json','Character motion checksum mismatch'),('character.glb','checksum mismatch')]:
                p=root/filename;raw=p.read_bytes();p.write_bytes(raw+b' ')
                try:call(exe,project,reviewed,want)
                finally:p.write_bytes(raw)
                negatives.append('actual byte tamper '+filename)
            # Same valid signed clip format, different legitimate Action: a different reviewed
            # descriptor may audit independently, but cannot impersonate the exact pinned Action.
            alternate=next(k for k in CLIPS if k!=group);p=root/'motion.json';raw=p.read_bytes()
            shutil.copyfile(sources[alternate][0],p)
            try:call(exe,project,reviewed,'Character motion checksum mismatch')
            finally:p.write_bytes(raw)
            negatives.append('substituted genuine other authored Action')
            output=root/'forbidden-bundle'
            try:stage.stage(root,project,exe,root/'missing-kernel',output,verify=False)
            except ValueError as err:assert 'Project v2 is review-only' in str(err)
            else:raise AssertionError('V2 DCC audit input was staged')
            assert not output.exists();negatives.append('ordinary stage refusal before output')
            assert inventory(root)==baseline and call(exe,project,reviewed)==receipt
            results[group]={'project_sha256':reviewed,'dependencies':deps,'pose_skin_sha256':receipt['pose_skin_sha256'],
                'measurements':report,'negative_cases':negatives,'cold_and_relocated_exact':True,'audit_inputs_unchanged':True}
    print(json.dumps({'test':'actual DCC signed precision scene clip read-only audit','glb_sha256':GLB_SHA,
        'dcc_numeric_witness_sha256':WITNESS_SHA,'verified_dcc_source_rows':27,'native_authored_key_samples':15,
        'native_midpoint_samples':0,'base_skin_only':True,'results':results,'runtime_editor_bundle_refused':True,
        'production_admitted':False,'art_accepted':False},sort_keys=True))

if __name__=='__main__':main(*(Path(p).resolve() for p in sys.argv[1:]))
