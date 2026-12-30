import bpy,sys,json,math
from pathlib import Path
from collections import defaultdict,Counter
from mathutils import Vector
p=Path(sys.argv[sys.argv.index('--')+1]);sc=next(s for s in bpy.data.scenes if s.get('fate_offline_body_v04b'));bpy.context.window.scene=sc;rig=sc.objects[sc['fate_keypose_rig']];o=sc.objects['Fate_OriginalBody_Authoring_v04b_UNAPPROVED'];m=o.data;gn={x.index:x.name for x in o.vertex_groups};w=[{gn[g.group]:float(g.weight)for g in v.groups}for v in m.vertices]
res={}
for side in ('L','R'):
 h=rig.data.bones['Fate_Hand.'+side];H=h.matrix_local.inverted();a=H@rig.data.bones['Fate_Index1.'+side].head_local;b=H@rig.data.bones['Fate_Little1.'+side].head_local;Y=Vector((0,1,0));W=b-a;W=(W-Y*W.dot(Y)).normalized();N=W.cross(Y).normalized();N=N if N.z>0 else -N;rows=[]
 for i,v in enumerate(m.vertices):
  if not any(x.endswith('.'+side)and any(k in x for k in ('Hand','Thumb','Index','Middle','Ring','Little','Wrist'))for x in w[i]):continue
  q=H@v.co;rows.append({'i':i,'local':list(q),'width':q.dot(W),'longitudinal':q.y,'depth':q.dot(N),'deform':{n:a for n,a in w[i].items()if n in rig.data.bones},'semantic':{n:a for n,a in w[i].items()if n not in rig.data.bones}})
 res[side]={'width_axis_hand':list(W),'normal_axis_hand':list(N),'rows':rows};print(side,'W',list(W),'N',list(N),'nrows',len(rows))
 for lo,hi in [(-.04,-.005),(-.005,.008),(.008,.038),(.038,.065),(.065,.087),(.087,.105),(.105,.18)]:
  rr=[r for r in rows if lo<=r['longitudinal']<hi and r['deform'].get('Fate_Hand.'+side,0)>.5];
  if rr:print(lo,hi,'count',len(rr),'width',min(r['width']for r in rr),max(r['width']for r in rr),'depth',min(r['depth']for r in rr),max(r['depth']for r in rr),'y',min(r['longitudinal']for r in rr),max(r['longitudinal']for r in rr))
 print('hand-ring-group',Counter(n for r in rows for n in r['semantic']))
p.write_text(json.dumps(res,indent=2)+'\n')
