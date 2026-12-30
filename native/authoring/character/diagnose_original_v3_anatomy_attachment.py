"""Read-only exact old source-to-rejected-candidate attachment triangle diagnosis.
Distance estimates are numerical diagnostics, not a loosened contact gate.
"""
import sys,pathlib,math
from mathutils import Vector
from mathutils.bvhtree import BVHTree
from mathutils.geometry import closest_point_on_tri
sys.path.insert(0,str(pathlib.Path(__file__).resolve().parent));from preflight_original_dcc_glb import GLB
s,c=map(pathlib.Path,sys.argv[sys.argv.index('--')+1:]);a,b=GLB(s.read_bytes()),GLB(c.read_bytes())
def ac(g,i):x=g.doc['accessors'][i];_,_,r=g.accessor(i,x['type'],[x['componentType']],morph='sparse'in x);return list(r)
def geom(g,name,w):n=next(x for x in g.doc['nodes']if x.get('name')==name);m=g.doc['meshes'][n['mesh']];p=m['primitives'][0];v=[Vector(x)for x in ac(g,p['attributes']['POSITION'])];ix=[x[0]for x in ac(g,p['indices'])];t=[tuple(ix[i:i+3])for i in range(0,len(ix),3)];ds={k:[Vector(x)for x in ac(g,q['POSITION'])]for k,q in zip(m.get('extras',{}).get('targetNames',[]),p.get('targets',[]),strict=True)};return [x+sum((q[i]*w.get(k,0.)for k,q in ds.items()),Vector())for i,x in enumerate(v)],t
# Exact actual triangle pair geometry, not arbitrary distance gate.
def segdist(p1,q1,p2,q2):
 d1=q1-p1;d2=q2-p2;r=p1-p2;a=d1.dot(d1);e=d2.dot(d2);f=d2.dot(r)
 if a<1e-20 and e<1e-20:return (p1-p2).length
 if a<1e-20:s=0.;t=max(0.,min(1.,f/e))
 else:
  c=d1.dot(r)
  if e<1e-20:t=0.;s=max(0.,min(1.,-c/a))
  else:
   b=d1.dot(d2);den=a*e-b*b;s=max(0.,min(1.,(b*f-c*e)/den))if abs(den)>1e-20 else 0.;t=(b*s+f)/e
   if t<0:t=0.;s=max(0.,min(1.,-c/a))
   elif t>1:t=1.;s=max(0.,min(1.,(b-c)/a))
 return (p1+s*d1-p2-t*d2).length
def tri_gap(t,u):
 return min([(p-closest_point_on_tri(p,*u)).length for p in t]+[(p-closest_point_on_tri(p,*t)).length for p in u]+[segdist(t[i],t[(i+1)%3],u[j],u[(j+1)%3])for i in range(3)for j in range(3)])
def case(k,l,w):
 av,at=geom(a,k,w);an,ant=geom(a,l,w);bv,bt=geom(b,k,w);bn,bnt=geom(b,l,w);assert at==bt and ant==bnt
 def pairs(v,t,u,q):return set(BVHTree.FromPolygons(v,t,all_triangles=True).overlap(BVHTree.FromPolygons(u,q,all_triangles=True)))
 lost=pairs(av,at,an,ant)-pairs(bv,bt,bn,bnt);print(k,l,'lost',lost)
 for i,j in sorted(lost):
  sa=[av[k]for k in at[i]];sb=[an[k]for k in ant[j]];ca=[bv[k]for k in at[i]];cb=[bn[k]for k in ant[j]]
  ideal=lambda v:Vector((v.x,v.y,v.z+.24*(v.y-1.395)))
  print('actual pair',i,j,'source geometry gap micron',tri_gap(sa,sb)*1e6,'candidate geometry gap micron',tri_gap(ca,cb)*1e6,'max shared affine residual micron',max((ideal(v)-q).length for v,q in zip(sa+sb,ca+cb))*1e6)
  print('source vertices',[[tuple(round(c,7)for c in p)for p in x]for x in (sa,sb)],'candidate vertices',[[tuple(round(c,7)for c in p)for p in x]for x in (ca,cb)])
case('Fate_Head_Base_v01','Fate_Neck_Interface_v01',{'FATE_ID_JawTaper':.5,'FATE_ID_ChinLength':.5,'FATE_ID_CheekFull':.5})
case('Fate_Neck_Interface_v01','Fate_BaseBody_v01',{})
