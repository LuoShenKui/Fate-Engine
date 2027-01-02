"""Independent synthetic closed periodic quad graph, never human anatomy/DCC."""
import copy
import json
import unittest
from face_ownership_graph_contract import digest, validate_raw, validate_evaluated

N = 26
SOURCE = 'a'*64
EVALUATED = 'b'*64


def encoded(value):
    return json.dumps(value, sort_keys=True, separators=(',', ':')).encode()


def quad_graph(n):
    def v(x,y): return (y % n)*n + x % n
    return [[v(x,y),v(x+1,y),v(x+1,y+1),v(x,y+1)] for y in range(n) for x in range(n)]


def synthetic_raw():
    faces = quad_graph(N)
    # Closed periodic grid, region is 22x22 with two independent 2x2 holes.
    # Hole boundary/outer cycle known analytically, not tested helper output.
    holes = ((5,5),(18,18))
    owner = {y*N+x for y in range(2,24) for x in range(2,24)
             if not any(a <= x < a+2 and b <= y < b+2 for a,b in holes)}
    def square(x,y,k):
        path = ([y*N+i for i in range(x,x+k)] + [j*N+x+k for j in range(y,y+k)] +
                [(y+k)*N+i for i in range(x+k,x,-1)] + [j*N+x for j in range(y+k,y,-1)])
        return [list(sorted((a,b))) for a,b in zip(path,path[1:]+path[:1])]
    edges = square(2,2,22)+[e for x,y in holes for e in square(x,y,2)]
    boundary = set(v for e in edges for v in e)
    vertices = {v for f in owner for v in faces[f]}
    # Independent Manhattan distances to explicitly constructed square
    # boundaries. In this fixture, all paths to nearest boundary can stay
    # within the owner rectangle (or terminate earlier at a hole).
    distance = {v:min(abs(v%N-b%N)+abs(v//N-b//N) for b in boundary) for v in vertices}
    inv = {'source_sha256':SOURCE,'raw_vertices_world':[[0,0,0]]*(N*N), 'raw_faces':faces,
           'raw_face_sets':{'inside':{'faces':sorted(owner)},'outside':{'faces':sorted(set(range(len(faces)))-owner)}}}
    ib = encoded(inv)
    proposal = {'source_sha256':SOURCE,'source_inventory_sha256':digest(ib),
                'reviewed_exterior_facekey_proposal_raw_ids':sorted(owner), 'actual_exterior_owner_face_count':len(owner),
                'actual_selected_face_set_histogram':{'inside':len(owner)},'actual_outer_and_inner_boundary_edges':edges,
                'actual_boundary_component_sizes':[88,8,8]}
    pb = encoded(proposal)
    def ring(d): return sorted(v for v,actual in distance.items() if actual==d)
    declaration = {'schema':'fate.static-inspection.artist-raw-topology-rings.v1','source_sha256':SOURCE,
                   'inventory_sha256':digest(ib),'proposal_sha256':digest(pb), 'boundary_vertex_ids':sorted(boundary),
                   'zero_guard_rings':[{'distance':1,'vertex_ids':ring(1)}],
                   'transition_rings':[{'distance':2,'weight':.25,'vertex_ids':ring(2)}, {'distance':3,'weight':.75,'vertex_ids':ring(3)}],
                   'core_vertex_ids':sorted(v for v,d in distance.items() if d>3)}
    weights=[0.0]*(N*N)
    for v in declaration['core_vertex_ids']:weights[v]=1.
    for row in declaration['transition_rings']:
        for v in row['vertex_ids']:weights[v]=row['weight']
    db=encoded(declaration)
    measured=encoded({'schema':'fate.static-inspection.measured-raw-point-ownership.v1','source_sha256':SOURCE,'declaration_sha256':digest(db),'values':weights})
    return inv,owner,ib,pb,declaration,measured


def synthetic_evaluated():
    inv,owner,ib,pb,declaration,measured = synthetic_raw()
    # Pure graph child quad subdivision connectivity model: 4x4 quads per
    # raw parent and two oriented triangles each. Not Blender evaluation.
    n=4*N
    rows=[]
    for i,q in enumerate(quad_graph(n)):
        parent=(i//n//4)*N+(i%n//4)
        rows.extend(([parent,[q[0],q[1],q[2]]],[parent,[q[0],q[2],q[3]]]))
    values=[0.0]*(n*n)
    values[(4*12+2)*n+4*12+2]=1.
    values[(4*12+1)*n+4*12+2]=.5
    selection=encoded({'schema':'fate.static-inspection.explicit-l2-mask.v1', 'source_sha256':SOURCE,
                       'evaluated_l2_sha256':EVALUATED,'skin_triangles':list(range(len(rows)))})
    db=encoded(declaration)
    return dict(inventory_bytes=ib,proposal_bytes=pb,declaration_bytes=db,actual_raw_values_bytes=measured,
                inventory_sha256=digest(ib),proposal_sha256=digest(pb),declaration_sha256=digest(db),actual_raw_values_sha256=digest(measured),
                actual_triangle_rows=rows,actual_values=values,actual_evaluated_values_sha256=digest(encoded(values)),
                full_eval_before_sha256=EVALUATED,full_eval_after_sha256=EVALUATED, independently_pinned_eval_sha256=EVALUATED,
                selection_bytes=selection,selection_sha256=digest(selection))


class GraphContractTest(unittest.TestCase):
    def setUp(self):
        self.inv,self.owner,self.ib,self.pb,self.d,self.measured=synthetic_raw()
    def check(self,d=None):
        db=encoded(self.d if d is None else d)
        measured=json.loads(self.measured);measured['declaration_sha256']=digest(db);mb=encoded(measured)
        return validate_raw(self.ib,self.pb,db,mb,inventory_sha256=digest(self.ib),proposal_sha256=digest(self.pb),declaration_sha256=digest(db),actual_raw_values_sha256=digest(mb))
    def test_raw_good(self):
        r=self.check();self.assertEqual(r['boundary_cycles'],[8,8,88]);self.assertEqual(r['owner_faces'],476)
        self.assertGreater(r['core_vertices'],0);self.assertGreater(r['transition_vertices'],0);self.assertGreater(r['zero_vertices'],0)
        self.assertFalse(r['actual_l2_verified']);self.assertFalse(r['art_accepted'])
    def test_missing_or_nonmonotone_or_invented_rings(self):
        for change in ('missing','reverse','zero_missing','hole_missing','outside_core','wrong_pin'):
            with self.subTest(change=change):
                d=copy.deepcopy(self.d)
                if change=='missing':d['transition_rings'][0]['vertex_ids'].pop()
                if change=='reverse':d['transition_rings'][1]['weight']=.1
                if change=='zero_missing':d['zero_guard_rings']=[]
                if change=='hole_missing':d['boundary_vertex_ids']=[v for v in d['boundary_vertex_ids'] if not (5<=v%N<=7 and 5<=v//N<=7)]
                if change=='outside_core':d['core_vertex_ids'].insert(0,0)
                if change=='wrong_pin':d['proposal_sha256']='f'*64
                with self.assertRaises(ValueError):self.check(d)
    def test_evaluated_graph_good(self):
        r=validate_evaluated(**synthetic_evaluated());self.assertEqual(r['core_vertices'],1);self.assertEqual(r['transition_vertices'],1)
        self.assertGreater(r['zero_vertices'],0);self.assertGreater(r['excluded_zero_corners'],0);self.assertTrue(r['bound_evaluated_graph_policy_checked']);self.assertFalse(r['dcc_interpolation_verified']);self.assertFalse(r['art_accepted'])
    def test_evaluated_spill_parent_float32_and_lineage(self):
        for change in ('spill','parent','float32','nan','wrong_eval','wrong_mask','missing_core','cross_declaration','wrong_raw_field','wrong_raw_owner','wrong_scalar_pin'):
            with self.subTest(change=change):
                kw=synthetic_evaluated()
                if change=='spill':kw['actual_values'][0]=.25
                if change=='parent':kw['actual_triangle_rows'][0][0]=1
                if change=='float32':kw['actual_values'][(4*12+1)*4*N+4*12+2]=.1
                if change=='nan':kw['actual_values'][0]=float('nan')
                if change=='wrong_eval':kw['full_eval_after_sha256']='c'*64
                if change=='wrong_mask':kw['selection_sha256']='d'*64
                if change=='missing_core':kw['actual_values']=[min(x,.5) for x in kw['actual_values']]
                if change=='cross_declaration':
                    d=json.loads(kw['declaration_bytes']);d['transition_rings'][0]['weight']=.375
                    kw['declaration_bytes']=encoded(d);kw['declaration_sha256']=digest(kw['declaration_bytes'])
                if change=='wrong_raw_field':
                    m=json.loads(kw['actual_raw_values_bytes']);m['values'][0]=.25
                    kw['actual_raw_values_bytes']=encoded(m);kw['actual_raw_values_sha256']=digest(kw['actual_raw_values_bytes'])
                if change=='wrong_raw_owner':
                    p=json.loads(kw['proposal_bytes']);p['reviewed_exterior_facekey_proposal_raw_ids'].pop()
                    kw['proposal_bytes']=encoded(p);kw['proposal_sha256']=digest(kw['proposal_bytes'])
                if change in ('spill','parent','float32','missing_core'):
                    kw['actual_evaluated_values_sha256']=digest(encoded(kw['actual_values']))
                if change=='wrong_scalar_pin':kw['actual_evaluated_values_sha256']='f'*64
                with self.assertRaises(ValueError):validate_evaluated(**kw)


if __name__=='__main__':unittest.main()
