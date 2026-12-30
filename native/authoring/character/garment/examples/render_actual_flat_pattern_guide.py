"""Render exact generated/artist-editable flat pattern geometry as SVG.
Diagram from actual source coordinates and seam paths (not generated art).
"""
import json,sys,math,html
from collections import Counter
from pathlib import Path
source,receipt,out=map(Path,sys.argv[1:]);j=json.loads(source.read_text());r=json.loads(receipt.read_text());pieces=j['pieces'];layout={x['panel']:x['layout_offset_xyz_m']for x in j['flat_layout']};ids=sorted({x['id']for x in j['actual_artist_tool_recorded_seams']});colors={k:f'hsl({(i*137.508)%360:.1f},65%,42%)'for i,k in enumerate(ids)}
coords={name:[(v[0]+layout[name][0],v[1]+layout[name][1])for v in d['flat_xyz_m']]for name,d in pieces.items()}
X=[x for p in coords.values()for x,y in p];Y=[y for p in coords.values()for x,y in p];xmin,xmax,ymin,ymax=min(X),max(X),min(Y),max(Y)
scale=720/max(xmax-xmin,ymax-ymin);margin=70;W=1120;H=max(int((ymax-ymin)*scale+180),112+26+len(ids)*18+25+24+7*19+40)
def xy(p):return (margin+(p[0]-xmin)*scale,110+(ymax-p[1])*scale)
def esc(s):return html.escape(str(s),quote=True)
def line(a,b,color,width=1,opacity=1):
 x,y=xy(a);u,v=xy(b);return f'<path d="M{x:.3f},{y:.3f} L{u:.3f},{v:.3f}" stroke="{color}" stroke-width="{width}" opacity="{opacity}" fill="none" stroke-linecap="round"/>'
c=[f'<svg xmlns="http://www.w3.org/2000/svg" width="{W}" height="{H}" viewBox="0 0 {W} {H}">','<rect width="100%" height="100%" fill="#f8fafc"/>','<text x="36" y="45" font-family="sans-serif" font-size="24" font-weight="bold" fill="#132f45">Fate Artist Garment · Everyday blouse flat pattern</text>','<text x="36" y="71" font-family="sans-serif" font-size="14" fill="#567084">Exact editable pattern geometry · paired seam A/B paths · original design draft, not art or native approval</text>']
fills={'Front':'#e3edf7','Back':'#e7f0e3','Sleeve':'#f5e8d4','Collar':'#f4ece0'}
for name,d in pieces.items():
 p=coords[name];edges=Counter(tuple(sorted((a,b)))for q in d['faces']for a,b in zip(q,q[1:]+q[:1]));fill=fills.get(name.split('_')[0],'#e9e9ef')
 for q in d['faces']:
  pts=' '.join(f'{x:.3f},{y:.3f}'for x,y in map(xy,[p[i]for i in q]));c.append(f'<polygon points="{pts}" fill="{fill}" stroke="#b5c4ce" stroke-width=".28"/>')
 for (a,b),n in edges.items():
  if n==1:c.append(line(p[a],p[b],"#304858",1.25))
 for row in d['seams']:
  path=row['vertices'];col=colors[row['id']]
  for a,b in zip(path,path[1:]):c.append(line(p[a],p[b],col,2.5))
  x,y=xy(p[path[0]]);c.append(f'<circle cx="{x:.2f}" cy="{y:.2f}" r="2.8" fill="{col}" stroke="#fff" stroke-width=".8"/>')
  a=p[path[len(path)//2]];x,y=xy(a);c.append(f'<text x="{x+4:.1f}" y="{y-3:.1f}" font-family="sans-serif" font-size="8" fill="{col}">{esc(row["id"])} {row["side"]}</text>')
 cx=sum(x for x,y in p)/len(p);cy=sum(y for x,y in p)/len(p);x,y=xy((cx,cy));c.append(f'<text x="{x:.1f}" y="{y:.1f}" text-anchor="middle" font-family="sans-serif" font-size="12" font-weight="bold" fill="#17354a">{esc(name.replace("_"," "))}</text>')
# metric ruler and actual source validation evidence, no arbitrary art claim
x0,y0=margin,H-40;c.append(f'<path d="M{x0},{y0} h{scale*.10:.2f}" stroke="#17354a" stroke-width="2"/>');c.append(f'<text x="{x0}" y="{y0-7}" font-family="sans-serif" font-size="11" fill="#17354a">100 mm</text>')
lx=840;ly=112;c.append(f'<text x="{lx}" y="{ly}" font-family="sans-serif" font-size="16" font-weight="bold" fill="#17354a">Matched seam IDs</text>')
for i,k in enumerate(ids):
 y=ly+26+i*18;c.append(f'<path d="M{lx},{y} h18" stroke="{colors[k]}" stroke-width="3"/>');c.append(f'<text x="{lx+25}" y="{y+4}" font-family="sans-serif" font-size="12" fill="#304858">{esc(k)}</text>')
y=ly+26+len(ids)*18+25;c.append(f'<text x="{lx}" y="{y}" font-family="sans-serif" font-size="14" font-weight="bold" fill="#17354a">Measured source</text>')
rows=[f'{r["actual_panel_count"]} panels / {r["actual_seam_paths"]} seams',f'{r["actual_vertices"]} vertices / {r["actual_triangles"]} triangles',f'Max metric mismatch {r["max_flat_seam_edge_mismatch_m"]*1000:.5f} mm',f'Initial body contacts {r["actual_initial_body_pairs"]}',f'Nonseam self {r["actual_initial_nonseam_self_pairs"]}',('Initial source preflight passed'if r['actual_tool_preflight_pass']else 'Initial source preflight REJECTED'),'Not production garment']
for i,t in enumerate(rows):c.append(f'<text x="{lx}" y="{y+24+i*19}" font-family="sans-serif" font-size="12" fill="#{("b43d4f" if "REJECTED" in t else "304858")}">{esc(t)}</text>')
c.append('</svg>');out.write_text('\n'.join(c)+'\n')
