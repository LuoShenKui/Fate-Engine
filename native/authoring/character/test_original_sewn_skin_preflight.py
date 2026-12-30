"""Focused synthetic seam corner tests (no signed fixture or art claims)."""
import copy
from preflight_original_sewn_skin import seam, boundary

def mesh(points,triangles):
    # Deliberately split every triangle corner, as a UV discontinuity/exporter may.
    pos=[points[i] for tri in triangles for i in tri]
    return {'pos':pos,'indices':list(range(len(pos))),'norm':[(0.,1.,0.)]*len(pos),
            'weights':[{'Fate_Head':.4,'Fate_Neck':.6} for _ in pos], 'targets':{}}

ring=[(-1.,0.,-1.),(1.,0.,-1.),(1.,0.,1.),(-1.,0.,1.)]
a=mesh(ring+[(0.,1.,0.)],[(i,(i+1)%4,4)for i in range(4)])
b=mesh(ring+[(0.,-1.,0.)],[((i+1)%4,i,4)for i in range(4)])
r=seam(a,b,'synthetic')
assert r['welded_ring_vertices']==4 and r['role_a_split_rows']==r['role_b_split_rows']==8

def reject(change,reason):
    c=copy.deepcopy(b);change(c)
    try:seam(a,c,'synthetic')
    except ValueError as e:assert reason in str(e),str(e)
    else:raise AssertionError('Accepted invalid seam: '+reason)

reject(lambda c:c['pos'].__setitem__(0,(1.,.001,-1.)),'partial seam')
reject(lambda c:c['norm'].__setitem__(0,(1.,0.,0.)),'NORMAL differs')
reject(lambda c:c['weights'].__setitem__(0,{'Fate_Head':.5,'Fate_Neck':.5}),'joint weights differ')
reject(lambda c:c['targets'].__setitem__('FATE_EXP_Smile',[(.001,0.,0.)]+[(0.,)*3]*11),'target delta differs')
reject(lambda c:c['indices'].__setitem__(slice(None),[i for t in range(0,12,3)for i in (t+1,t,t+2)]),'winding mismatch')
print('Sewn ring synthetic seam: 1 positive (all 16 seam rows), 5 negatives (position, normal, weights, expression, winding) passed; no Cook or art approval.')
