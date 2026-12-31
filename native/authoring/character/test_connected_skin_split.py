#!/usr/bin/env python3
"""Synthetic actual GLB export split, no owner assets or runtime signing."""
import copy,json,struct,subprocess,sys,tempfile,unittest
from pathlib import Path
import verify_connected_skin_split as V
from preflight_original_dcc_glb import GLB
NATIVE=Path(__file__).resolve().parents[2]
sys.path.insert(0,str(NATIVE/'tests'))
from native_character_morph_import_test import wire

ROLES={k:{'node':'Fate_Test_'+k,'material':'Fate_Test_'+k+'_Skin'}for k in V.ROLE_NAMES}
def f32(x):return struct.unpack('<f',struct.pack('<f',x))[0]
def source(open_apertures):
    ring=[(-3,-3),(-1,-3),(1,-3),(3,-3),(3,-1),(3,1),(3,3),(1,3),(-1,3),(-3,3),(-3,1),(-3,-1)]
    count=len(ring);positions=[(f32(x*.01),f32(y*.1),f32(z*.01))for y in (-2,-1,0,1,2)for x,z in ring];positions += [(0.,f32(-.2),0.),(0.,f32(.2),0.)]
    triangles=[];apertures={k:{'topology':'closed','reason':'Synthetic closed source skin; no aperture invented','vertex_cycle':[]}for k in V.APERTURES}
    def face(role,ids):triangles.append({'role':role,'corners':[{'vertex':i,'uv':[.125+.125*j,.25+.125*j],'normal':[0.,1.,0.]}for j,i in enumerate(ids)]})
    # Winding side: bottom ring i -> upper i -> upper next then bottom next.
    for j in range(4):
        role=('body','neck','head','head')[j]
        for i in range(count):
            a=j*count+i;b=j*count+(i+1)%count;c=(j+1)*count+i;d=(j+1)*count+(i+1)%count
            if open_apertures and j==3 and i in (0,4,8):
                label=V.APERTURES[(0,4,8).index(i)];apertures[label]={'topology':'open','reason':'Synthetic explicit independent aperture loop','vertex_cycle':[a,c,d]}
            else:face(role,(a,c,d))
            face(role,(a,d,b))
    for i in range(count):
        face('body',(i,(i+1)%count,5*count));face('head',(4*count+(i+1)%count,4*count+i,5*count+1))
    verts=[]
    for i,p in enumerate(positions):verts.append({'position':list(p),'weights':{'Root':.75,'Child':.25},'targets':{'FATE_ID_Synthetic':[f32(.001),0.,0.],'FATE_EXP_Synthetic':[0.,f32(.002),0.]if i>=3*count and i!=5*count else [0.,0.,0.]}})
    return {'schema':1,'kind':'fate.connected_skin_source_witness.v1','source_mode':'synthetic_test_only','source_blend_sha256':V.sha(b'synthetic explicit connected source rows'),'mapping_sha256':V.sha(json.dumps(ROLES).encode()),'source_object':'SyntheticConnectedSkin','rig_object':'SyntheticRig','coordinate_space':'gltf_y_up_x_z_minus_y','role_map':ROLES,'bone_names':['Root','Child'],'target_names':['FATE_ID_Synthetic','FATE_EXP_Synthetic'],'vertices':verts,'triangles':triangles,'apertures':apertures,'native_bound':False,'signed_runtime':False,'visual_accepted':False}

def make_glb(w,mutation=None):
    g=GLB((NATIVE/'fixtures/skinned_triangle.glb').read_bytes());d=copy.deepcopy(g.doc);b=bytearray(g.buf[:d['buffers'][0]['byteLength']]);d['meshes']=[];d['materials']=[];d['nodes'][0]={'name':ROLES['head']['node'],'mesh':0,'skin':0};d['nodes']+= [{'name':ROLES[k]['node'],'mesh':i,'skin':0}for i,k in enumerate(V.ROLE_NAMES)if i>0];d['scenes'][0]['nodes']=[0,1,3,4]
    def acc(vals,kind,component,fmt):
        b.extend(bytes(-len(b)%4));view=len(d['bufferViews']);raw=b''.join(struct.pack('<'+fmt*len(x),*x)for x in vals);d['bufferViews'].append({'buffer':0,'byteOffset':len(b),'byteLength':len(raw)});b.extend(raw);i=len(d['accessors']);d['accessors'].append({'bufferView':view,'componentType':component,'count':len(vals),'type':kind});return i
    role_rows=V.role_rows(w,V.ROLE_NAMES)
    if mutation:mutation(role_rows,d)
    for i,role in enumerate(V.ROLE_NAMES):
        r=role_rows[role];d['materials'].append({'name':ROLES[role]['material']});names=list(r['targets']);joint=[(0,1,0,0)]*len(r['pos']);weight=[(x.get('Root',0.),x.get('Child',0.),0.,0.)for x in r['weights']]
        p={'attributes':{'POSITION':acc(r['pos'],'VEC3',5126,'f'),'NORMAL':acc(r['norm'],'VEC3',5126,'f'),'TEXCOORD_0':acc(r['uv'],'VEC2',5126,'f'),'JOINTS_0':acc(joint,'VEC4',5121,'B'),'WEIGHTS_0':acc(weight,'VEC4',5126,'f')},'indices':acc([(n,)for n in r['indices']],'SCALAR',5123,'H'),'material':i,'targets':[{'POSITION':acc(r['targets'][n],'VEC3',5126,'f')}for n in names]}
        d['meshes'].append({'primitives':[p],'extras':{'targetNames':names}})
    if mutation and getattr(mutation,'post',None):mutation.post(d)
    d['buffers'][0]['byteLength']=len(b);b.extend(bytes(-len(b)%4));return wire(d,b)

class Connected(unittest.TestCase):
    def test_both_source_aperture_policies(self):
        for open_apertures in (False,True):
            w=source(open_apertures);g=make_glb(w);r=V.verify(w,g);self.assertEqual(r['export_partition']['head_neck']['welded_ring_vertices'],12);self.assertEqual(r['export_partition']['neck_body']['welded_ring_vertices'],12);self.assertEqual(r['export_partition']['union_boundary_edges'],9 if open_apertures else 0);self.assertTrue(all(x['uv_split_extra_rows']>0 for x in r['role_corner_verification'].values()));self.assertFalse(r['signed_runtime'])
    def test_zero_only_target_omission(self):
        w=source(True)
        def omit(rr,d):
            for role in ('neck','body'):rr[role]['targets'].pop('FATE_EXP_Synthetic')
        self.assertTrue(V.verify(w,make_glb(w,omit))['source_to_export_exact_positions_and_oriented_triangles'])
    def test_actual_export_row_and_partition_refusals(self):
        w=source(True)
        def reject(mut,text):
            with self.assertRaisesRegex(ValueError,text):V.verify(w,make_glb(w,mut))
        reject(lambda rr,d:rr['head']['uv'].__setitem__(0,(.75,.75)),'UV0 corner')
        reject(lambda rr,d:rr['neck']['norm'].__setitem__(0,(.01,1.,0.)),'NORMAL differs from source')
        reject(lambda rr,d:rr['neck']['norm'].__setitem__(0,(.00005,1.,0.)),'split NORMAL differs')
        reject(lambda rr,d:rr['neck']['weights'].__setitem__(0,{'Root':.5,'Child':.5}),'skin weight differs')
        reject(lambda rr,d:rr['head']['targets']['FATE_ID_Synthetic'].__setitem__(0,(.003,0.,0.)),'morph delta differs')
        reject(lambda rr,d:rr['head']['targets'].pop('FATE_ID_Synthetic'),'morph delta differs')
        reject(lambda rr,d:rr['head']['pos'].__setitem__(0,(.03,.01,.03)),'position not exact')
        reject(lambda rr,d:rr['head']['indices'].__setitem__(slice(0,3),[1,0,2]),'reversed or wrong-role')
        reject(lambda rr,d:rr['head']['indices'].__delitem__(slice(0,3)),'Incomplete source triangle coverage')
        def role(rr,d):pass
        role.post=lambda d:d['meshes'][0]['primitives'][0].__setitem__('material',1)
        reject(role,'material role mismatch')
        def duplicate(rr,d):pass
        duplicate.post=lambda d:d['nodes'].append({'name':'Other','mesh':0,'skin':0})
        reject(duplicate,'unique exported mesh')
        reject(lambda rr,d:d['nodes'][2].__setitem__('name','RenamedChild'),'named skin palette differs')
    def test_source_contract_refusals_and_cli(self):
        w=source(True);g=make_glb(w)
        for change,text in [(lambda s:s['apertures']['mouth_aperture'].update(topology='closed',vertex_cycle=[]),'aperture boundary'),(lambda s:s['vertices'].append(copy.deepcopy(s['vertices'][0])),'duplicate coincident'),(lambda s:s['triangles'][0].__setitem__('role','head'),'Disconnected|partial|overlap|boundary'),(lambda s:s['vertices'][0]['weights'].__setitem__('UnknownBone',.1),'named source weights')]:
            a=copy.deepcopy(w);change(a)
            with self.assertRaisesRegex(ValueError,text):V.verify(a,g)
        with tempfile.TemporaryDirectory()as tmp:
            root=Path(tmp);sp=root/'witness.json';bp=root/'split.glb';sp.write_text(json.dumps(w));bp.write_bytes(g);before={f.name:V.sha(f.read_bytes())for f in root.iterdir()};cmd=[sys.executable,'-B',str(Path(V.__file__)),'--witness',str(sp),'--witness-sha256',before[sp.name],'--glb',str(bp),'--glb-sha256',before[bp.name]]
            p=subprocess.run(cmd,capture_output=True,text=True,timeout=20);self.assertEqual(p.returncode,0,p.stderr);self.assertTrue(json.loads(p.stdout)['source_to_export_exact_positions_and_oriented_triangles']);cmd[-1]='0'*64;p=subprocess.run(cmd,capture_output=True,text=True,timeout=20);self.assertEqual(p.returncode,2,p.stderr);self.assertEqual(before,{f.name:V.sha(f.read_bytes())for f in root.iterdir()})
if __name__=='__main__':unittest.main(verbosity=2)
