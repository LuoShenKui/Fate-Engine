"""Artist shared-boundary primary hair outer flow loft, no automated skull cap.
All control curves are independently editable; adjacent flow patches share
actual vertices by construction, with separate stable paint UV corner islands.
"""
import bpy,math,hashlib,json
from collections import Counter,defaultdict
from mathutils import Vector
from mathutils.bvhtree import BVHTree

def require(ok,msg):
    if not ok:raise ValueError(msg)
def digest(x):return hashlib.sha256(json.dumps(x,sort_keys=True,separators=(",",":"),allow_nan=False).encode()).hexdigest()
def eval_bezier(a,b,t):
    return (1-t)**3*a.co+3*(1-t)**2*t*a.handle_right+3*(1-t)*t*t*b.handle_left+t**3*b.co
def sample_curve(o,steps):
    require(o.type=="CURVE" and len(o.data.splines)==1,"One independently editable boundary curve required")
    s=o.data.splines[0];require(s.type=="BEZIER" and not s.use_cyclic_u and len(s.bezier_points)>=4,"Open Bezier boundary required")
    points=s.bezier_points;M=o.matrix_world
    result=[]
    for i,(a,b)in enumerate(zip(points,points[1:])):
        for j in range(steps+1):
            if i and not j:continue
            p=M@eval_bezier(a,b,j/steps)
            require(all(math.isfinite(k)for k in p),"Nonfinite boundary")
            result.append(p)
    return result
def curve_receipt(o):
    p=o.data.splines[0].bezier_points
    return {"id":o["FatePrimaryFlowBoundary"],"matrix":[list(x)for x in o.matrix_world],
            "knots":[{"co":list(x.co),"left":list(x.handle_left),"right":list(x.handle_right)}for x in p]}
def mixed(p0,p1,p2,p3,t):
    # Cross-panel Hermite from actual neighboring authored boundaries;
    # each shared boundary is exactly reproduced at u=0 and u=1.
    a=(p2-p0)*.5;b=(p3-p1)*.5
    return (2*t**3-3*t*t+1)*p1+(t**3-2*t*t+t)*a+(-2*t**3+3*t*t)*p2+(t**3-t*t)*b
def loft(left,right,panel_cam,panel_hem,steps=8,subcols=4,size=1024,pad=10):
    require(len(left)==len(right)>=4 and left[-1]==right[-1],"Require shared actual rear boundary curve")
    samples={"left":[sample_curve(o,steps)for o in left],"right":[sample_curve(o,steps)for o in right]}
    R=len(samples["left"][0]);G=len(left)
    require(all(len(v)==R for arr in samples.values()for v in arr),"Guide longitudinal sample count mismatch")
    require(all((a[0]-b[0]).length<1e-8 for a,b in zip(samples["left"],samples["right"])),"Part seam source endpoints differ")
    require(all((a-b).length<1e-8 for a,b in zip(samples["left"][-1],samples["right"][-1])),"Shared back guide differs")
    C=(G-1)*subcols+1
    V=[];F=[];lookup={};face_owner=[];uv_corner=[];panel={}
    def key(side,r,c):
        if r==0:return ("part",c)
        if c==C-1:return ("rear",r)
        return side,r,c
    def point(side,r,c):
        arr=samples[side];j=min(c//subcols,G-2);t=(c-j*subcols)/subcols
        a,b=arr[j][r],arr[j+1][r]
        if r==0 or r==R-1:pos=a.lerp(b,t)
        else:pos=mixed(arr[max(0,j-1)][r],a,b,arr[min(G-1,j+2)][r],t)
        if r>0 and r<R-1 and 0<t<1:
            # Artist-specified broad gentle panel ridge, not a new sheet.
            # Zero at every shared boundary and the crown/hem.
            n=Vector((pos.x,pos.y+.048,max(0.,pos.z-1.53)*.8))
            if n.length>1e-6:
                envelope=math.sin(math.pi*r/(R-1))**.75
                pos+=n.normalized()*(panel_cam[side][j]*math.sin(math.pi*t)**2*envelope)
        if r/(R-1)>.76 and 0<t<1:
            # Artist-directed asymmetric lower lobes, with actual connected
            # inward hem curvature. Dip and inturn are explicit per panel,
            # fade across the lower quarter and vanish at shared boundaries.
            dip,inturn=panel_hem[side][j]
            fac=((r/(R-1)-.76)/.24)**2*math.sin(math.pi*t)**2
            normal=Vector((pos.x,pos.y+.048,0))
            pos.z-=dip*fac
            if normal.length>1e-6:pos-=normal.normalized()*(inturn*fac)
        return pos
    for side in ("left","right"):
        for r in range(R):
            for c in range(C):
                k=key(side,r,c);p=point(side,r,c)
                if k in lookup:
                    require((V[lookup[k]]-p).length<1e-8,"Primary shared vertex seam mismatch")
                else:lookup[k]=len(V);V.append(p)
    for sidx,side in enumerate(("left","right")):
        for j in range(G-1):
            i=sidx*(G-1)+j;slot=f"HairPrimary.{side}.{j:02d}"
            x=(i%4)*256;y=(i//4)*336;w=248;h=328
            require(x+w<=size and y+h<=size,"Atlas allocation outside")
            panel[slot]={"side":side,"source_pair":[arr["FatePrimaryFlowBoundary"]for arr in (left if side=="left" else right)[j:j+2]],
                         "rect_px":[x,y,w,h],"padding_px":pad,"camber_m":panel_cam[side][j],"hem_dip_and_inturn_m":panel_hem[side][j],"faces":0}
            for r in range(R-1):
                for q in range(subcols):
                    c=j*subcols+q
                    corners=[(r,c),(r,c+1),(r+1,c+1),(r+1,c)]
                    if side=="right":corners=list(reversed(corners))
                    F.append(tuple(lookup[key(side,rr,cc)]for rr,cc in corners));face_owner.append(slot);panel[slot]["faces"]+=1
                    uv_corner.append([((x+pad+(w-2*pad)*((cc-j*subcols)/subcols if side=="left" else 1-(cc-j*subcols)/subcols))/size,
                                       (y+pad+(h-2*pad)*rr/(R-1))/size)for rr,cc in corners])
    # Explicit UV seam edges are material-owner boundaries, including
    # part and rear shared topology; exact position is welded.
    edge_faces=defaultdict(list)
    for i,poly in enumerate(F):
        for a,b in zip(poly,poly[1:]+poly[:1]):edge_faces[tuple(sorted((a,b)))].append(i)
    seams={e for e,fs in edge_faces.items()if len(fs)==1 or len({face_owner[x]for x in fs})>1}
    part={tuple(sorted((lookup[key("left",0,c)],lookup[key("left",0,c+1)])))for c in range(C-1)}
    return V,F,face_owner,uv_corner,panel,seams,part,{"rows":R,"columns_each_side":C,"shared_part_vertices":C,"shared_rear_vertices":R-1}
def mesh_object(name,collection,lofted):
    V,F,owners,uv,panel,seams,part,grid=lofted
    m=bpy.data.meshes.new(name);m.from_pydata(V,[],F);m.update()
    materials=[]
    for slot in panel:
        mat=bpy.data.materials.new(slot);mat["FateHairRole"]="HairBase";mat.diffuse_color=(.12,.068,.052,1)
        m.materials.append(mat);materials.append(slot)
    layer=m.uv_layers.new(name="Fate_PrimaryHair_UV0")
    for p,slot,q in zip(m.polygons,owners,uv):
        p.material_index=materials.index(slot);p.use_smooth=True
        for li,point in zip(p.loop_indices,q):layer.data[li].uv=point
    for e in m.edges:e.use_seam=tuple(sorted(e.vertices)) in seams
    # Soft sculptural part crease on exact welded topology, not a bald gap.
    crease=m.attributes.new("crease_edge","FLOAT","EDGE")
    for e in m.edges:
        if tuple(sorted(e.vertices)) in part:
            y=sum(m.vertices[i].co.y for i in e.vertices)*.5
            crease.data[e.index].value=.10 if y<-.045 else .0
    o=bpy.data.objects.new(name,m);collection.objects.link(o)
    o["FatePrimaryFlowDraft"]=1;o["topology_status"]="UNREVIEWED_DRAFT";o.color=(.12,.068,.052,1)
    return o
def audit_topology(V,F):
    edge=defaultdict(list);adj=defaultdict(set);badquad=0
    for n,(a,b,c,d)in enumerate(F):
        n0=(V[b]-V[a]).cross(V[c]-V[a]);n1=(V[c]-V[a]).cross(V[d]-V[a])
        badquad+=n0.length<=1e-10 or n1.length<=1e-10 or n0.normalized().dot(n1.normalized())<=.25
        for u,v in zip((a,b,c,d),(b,c,d,a)):
            edge[tuple(sorted((u,v)))].append((u,v));adj[u].add(v);adj[v].add(u)
    pending=set(range(len(V)));components=[]
    while pending:
        st=[pending.pop()];count=1
        while st:
            for q in adj[st.pop()]:
                if q in pending:pending.remove(q);st.append(q);count+=1
        components.append(count)
    boundary=[e for e,f in edge.items()if len(f)==1];bad=0;graph=defaultdict(set)
    for a,b in boundary:graph[a].add(b);graph[b].add(a)
    loops=[];pending=set(graph)
    while pending:
        st=[pending.pop()];seen=set(st)
        while st:
            for q in graph[st.pop()]:
                if q in pending:pending.remove(q);st.append(q);seen.add(q)
        loops.append({"vertices":len(seen),"closed":all(len(graph[q])==2 for q in seen)})
    inconsistent=sum(len(f)==2 and f[0]==f[1] for f in edge.values())
    return {"vertices":len(V),"quads":len(F),"components":components,"boundary_loops":loops,
            "nonmanifold_edge_count":sum(len(f)>2 for f in edge.values()),"inconsistent_winding_edges":inconsistent,"bad_quads":int(badquad)}
def triangles(V,F):
    return [(a,b,c)for p in F for a,b,c in ((p[0],p[1],p[2]),(p[0],p[2],p[3]))]
def contact_audit(V,T,body_tree,eye_trees):
    tree=BVHTree.FromPolygons(V,T,all_triangles=True)
    self_pairs=[(i,j)for i,j in tree.overlap(tree)if i<j and not set(T[i])&set(T[j])]
    body=tree.overlap(body_tree)
    return {"body_triangle_pairs":len(body),"eye_triangle_pairs":sum(len(tree.overlap(e))for e in eye_trees),
            "nonadjacent_self_pairs":len(self_pairs),
            "body_contact_triangle_centroid_z":([min(sum(V[j].z for j in T[i])/3 for i,_ in body),
                                                  max(sum(V[j].z for j in T[i])/3 for i,_ in body)]if body else None),
            "tree":tree}
