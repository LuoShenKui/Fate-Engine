"""Verify actual native runtime traces for original signed jog fixture.
The continuous Support phase owns the planted sole, not the 12 Hz held Gait
phase. Both samples must lie within the same support window.
"""
import json,sys
from pathlib import Path
import numpy as np
log,out=map(Path,sys.argv[1:]); data={}
for line in log.read_text().splitlines():
 f=line.split(',')
 if f[0] in ('StreetJoltCloth','StreetGarmentContact','Sole','Support'):
  frame=int(f[1]);table=data.setdefault(f[0],{});assert frame not in table
  row=np.array(f[2:],float);assert np.isfinite(row).all();table[frame]=row
frames=set(range(168))
for name in ('StreetJoltCloth','StreetGarmentContact','Sole','Support'):assert set(data[name])==frames,name
cloth=np.array([data['StreetJoltCloth'][i] for i in range(168)])
contact=np.array([data['StreetGarmentContact'][i] for i in range(168)])
assert np.array_equal(cloth[:,0],2*np.arange(1,169))
assert cloth[:,2].max()<=.0005 and cloth[:,4].max()<.5 and cloth[:,6].max()<.5
assert cloth[:,5].min()>=-.0005 and cloth[:,7].max()==0
assert contact[:,1].max()==0
assert 'StreetPoseCaptureSummary,12,1' in log.read_text()
result={'logical_frames':168,'cloth_steps':336,'pin_error':float(cloth[:,2].max()),'cage_strain':float(cloth[:,4].max()),'mapped_strain':float(cloth[:,6].max()),'capsule_clearance':float(cloth[:,5].min()),'contact_initial_pairs_max':int(contact[:,0].max()),'contact_remaining_pairs_max':int(contact[:,1].max()),'actual_capture_pairs':12}
for side in range(2):
 low,high=(.05,.35) if side==0 else (.55,.85)
 begin,end=(.02,.38) if side==0 else (.52,.88)
 core=[];edge=[];active_miss=0
 for i in range(1,168):
  a,b=data['Support'][i],data['Support'][i-1]
  if not(a[1] and b[1]):continue
  p,q=map(lambda r:r[7:].reshape(4,3)[2*side:2*side+2],(data['Sole'][i],data['Sole'][i-1]))
  slip=float(np.linalg.norm((p-q)[:,[0,2]],axis=1).max())
  if low<=a[0]<=high and low<=b[0]<=high:
   core.append(slip)
   if not(a[2+side] and b[2+side]):active_miss+=1
  if begin<=a[0]<=end and begin<=b[0]<=end:edge.append(slip)
 # Use conservative 3 mm core and 12 mm transition limits; no filtering out
 # unsuccessful solves. Require actual support exposure over multiple cycles.
 assert len(core)>=25 and max(core)<=.003 and max(edge)<=.012
 result['left' if side==0 else 'right']={'core_count':len(core),'core_max_m':max(core),'edge_max_m':max(edge),'core_without_two_active_flags':active_miss}
out.write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result,indent=2))
