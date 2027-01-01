"""Blender-only synthetic proof. No original or external assets, no writes."""
import copy,json,struct,sys,unittest
from pathlib import Path
import bpy
sys.path.insert(0,str(Path(__file__).resolve().parent))
import verify_connected_skin_rest_bind as R
from test_connected_skin_split import source,make_glb,wire
from verify_connected_skin_split import verify,sha
from preflight_original_dcc_glb import GLB

def pack(m):return [x for c in range(4) for x in m.col[c]]
def rewire(raw,fn):
    g=GLB(raw);d=copy.deepcopy(g.doc);b=bytearray(g.buf[:g.length]);fn(d,b)
    d['buffers'][0]['byteLength']=len(b);b.extend(bytes(-len(b)%4));return wire(d,b)

def bones_fixture(w):
    arm=bpy.data.armatures.new('SyntheticBindData');rig=bpy.data.objects.new(w['rig_object'],arm);bpy.context.collection.objects.link(rig)
    bpy.context.view_layer.objects.active=rig;rig.select_set(True);bpy.ops.object.mode_set(mode='EDIT')
    a=arm.edit_bones.new('Root');a.head=(0,0,0);a.tail=(0,0,.1)
    b=arm.edit_bones.new('Child');b.head=(0,0,.1);b.tail=(0,0,.2);b.parent=a
    bpy.ops.object.mode_set(mode='OBJECT')
    mesh=bpy.data.meshes.new('SyntheticBindMesh');obj=bpy.data.objects.new(w['source_object'],mesh);bpy.context.collection.objects.link(obj);obj.parent=rig
    for name in w['bone_names']:obj.vertex_groups.new(name=name)
    mod=obj.modifiers.new('SyntheticArmature','ARMATURE');mod.object=rig
    bpy.context.view_layer.update()
    return R.source_rig(w),rig,obj

def candidate(w,actual):
    def bind(d,b):
        nodes=d['nodes'];ri=len(nodes);nodes.append({'name':w['rig_object'],'children':list(d['scenes'][0]['nodes'])})
        d['scenes'][0]['nodes']=[ri]
        for n in nodes:
            if n['name']in actual:
                n.pop('translation',None);n['matrix']=pack(actual[n['name']][1])
        sk=d['skins'][0];sk.pop('skeleton',None)
        mats=[pack(actual[nodes[i]['name']][3])for i in sk['joints']]
        payload=b''.join(struct.pack('<16f',*m)for m in mats)
        b.extend(bytes(-len(b)%4));view=len(d['bufferViews']);d['bufferViews'].append({'buffer':0,'byteOffset':len(b),'byteLength':len(payload)});b.extend(payload)
        sk['inverseBindMatrices']=len(d['accessors']);d['accessors'].append({'bufferView':view,'componentType':5126,'count':len(mats),'type':'MAT4'})
    return rewire(make_glb(w),bind)

def receipt(w,g):
    r=verify(w,g);r['source_witness_sha256']=sha(json.dumps(w,sort_keys=True).encode());return r

class SameRig(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.w=source(True);cls.old=source(False);cls.actual,cls.rig,cls.obj=bones_fixture(cls.w)
        cls.t=candidate(cls.old,cls.actual);cls.g=candidate(cls.w,cls.actual)
    def review(self,g=None,t=None,r=None):
        g=g or self.g;t=t or self.t
        rec=receipt(self.w,g)if r is None else r
        return R.review(t,g,self.w,self.actual,rec,rec['source_witness_sha256'])
    def test_changed_topology_same_actual_source_deform_rig(self):
        self.assertNotEqual(len(self.old['triangles']),len(self.w['triangles']))
        self.assertNotEqual(sha(self.t),sha(self.g));r=self.review()
        self.assertTrue(r['same_order_named_rest_bind_reviewed']);self.assertFalse(r['native_exact_cook_compatibility_verified'])
        self.assertFalse(r['visual_accepted']);self.assertEqual(r['joint_count'],2)
    def test_same_names_wrong_rest_direct_parent_ibm(self):
        def changed_local(d,b):d['nodes'][2]['matrix'][12]+=.01
        def changed_parent(d,b):d['nodes'][1].pop('children');d['nodes'][-1]['children'].append(2)
        def changed_ibm(d,b):
            a=d['accessors'][d['skins'][0]['inverseBindMatrices']];v=d['bufferViews'][a['bufferView']]
            struct.pack_into('<f',b,v['byteOffset']+12*4,.1)
        for change,msg in ((changed_local,'Rest local'),(changed_parent,'direct parent'),(changed_ibm,'inverse bind')):
            with self.subTest(change=change.__name__):
                with self.assertRaisesRegex(ValueError,msg):self.review(t=rewire(self.t,change))
    def test_wrong_role_transform_and_skin_duplicate(self):
        def shifted(d,b):d['nodes'][0]['translation']=[.01,0,0]
        def wrong_skin(d,b):d['nodes'][0]['skin']=1
        def duplicate_joint(d,b):d['skins'][0]['joints']=[1,1]
        def multi_parent(d,b):
            # Keep role mesh metadata intact so existing geometry split
            # verification passes and the actual graph guard is challenged.
            ri=len(d['nodes'])-1
            d['nodes'][ri]['children'].append(len(d['nodes']))
            d['nodes'].append({'name':'SyntheticExtraParent','children':[2]})
        def moved_role_under_joint(d,b):
            d['nodes'][-1]['children'].remove(0);d['nodes'][1]['children'].append(0)
        for fn,msg in ((shifted,'identity mesh node'),(wrong_skin,'identity mesh node'),(duplicate_joint,'named skin palette'),(multi_parent,'parents'),(moved_role_under_joint,'Skinned mesh/skin frame')):
            with self.subTest(change=fn.__name__):
                with self.assertRaisesRegex(ValueError,msg):
                    self.review(g=rewire(self.g,fn))
    def test_template_palette_order(self):
        def reordered(d,b):
            skin=d['skins'][0];skin['joints'].reverse()
            v=d['bufferViews'][d['accessors'][skin['inverseBindMatrices']]['bufferView']]
            i=v['byteOffset'];b[i:i+128]=b[i+64:i+128]+b[i:i+64]
        def shifted_template(d,b):d['nodes'][0]['translation']=[.01,0,0]
        def foreign_template_skin(d,b):d['nodes'][0]['skin']=1
        def unowned_template_mesh(d,b):d['nodes'][0]['mesh']=len(d['meshes'])
        for fn in (shifted_template,foreign_template_skin,unowned_template_mesh):
            with self.assertRaisesRegex(ValueError,'Skinned mesh/skin frame'):
                self.review(t=rewire(self.t,fn))
        with self.assertRaisesRegex(ValueError,'palette order'):
            self.review(t=rewire(self.t,reordered))
    def test_non_lbs_source_refusals(self):
        mod=self.obj.modifiers[0]
        for attr,bad in (('use_vertex_groups',False),('use_bone_envelopes',True),('use_deform_preserve_volume',True),('use_multi_modifier',True),('vertex_group','Child')):
            old=getattr(mod,attr)
            try:
                setattr(mod,attr,bad)
                with self.assertRaisesRegex(ValueError,'Ordinary vertex LBS'):R.source_rig(self.w)
            finally:setattr(mod,attr,old)
        vg=self.obj.vertex_groups.new(name='NotABone')
        try:
            with self.assertRaisesRegex(ValueError,'nonbone source'):R.source_rig(self.w)
        finally:self.obj.vertex_groups.remove(vg)
    def test_receipt_mismatch_and_changed_source(self):
        rec=receipt(self.w,self.g);rec['source_vertex_count']+=1
        with self.assertRaisesRegex(ValueError,'receipt'):self.review(r=rec)
        p=self.rig.pose.bones['Child'];old=p.matrix_basis.copy()
        try:
            p.location.x=.02;bpy.context.view_layer.update()
            with self.assertRaisesRegex(ValueError,'not neutral'):R.source_rig(self.w)
        finally:p.matrix_basis=old;bpy.context.view_layer.update()

if __name__=='__main__':
    R.fresh_background(__file__,False)
    suite=unittest.defaultTestLoader.loadTestsFromTestCase(SameRig)
    if not unittest.TextTestRunner(verbosity=2).run(suite).wasSuccessful():raise RuntimeError('Synthetic same-rig review failed')
