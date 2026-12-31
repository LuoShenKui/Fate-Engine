"""Explicit artist hair pigment swatches and tapered stroke design, no reference pixels."""
from PIL import Image,ImageDraw
from pathlib import Path
import sys,json,hashlib
out=Path(sys.argv[1]);out.mkdir(exist_ok=False)
SIZE=1024;AA=2
BASE=(63,40,36);DARK=(43,27,27);MID=(82,52,47);SOFT=(104,70,64);LIGHT=(122,86,78)
# Each plan specifies distinct authored directional highlight location,
# widths/tips, two thin strand curves. These are deliberate local pigment
# sketches, no random fibers, no image/model copying, no baked lighting.
PRIMARY=[
 (.24,.34,.15,.09,.11),(.33,.37,.17,.08,.19),(.41,.32,.15,.09,.27),(.56,.38,.19,.10,.32),
 (.47,.41,.16,.08,.29),(.59,.35,.18,.10,.38),(.33,.31,.18,.08,.21),(.44,.35,.15,.09,.28),
 (.52,.37,.18,.10,.34),(.40,.36,.19,.08,.22),(.57,.34,.16,.08,.35),(.48,.38,.18,.09,.31)]
# Secondary clump highlight swatches distinct by artist group, keep
# broad muted value hierarchy rather than glossy white reflectors.
SECONDARY={
 "Sweep.hero":(.36,.33,.25,.14,.14),
 "Sweep.crown":(.48,.29,.22,.11,.25),
 "Left.temple":(.31,.38,.16,.10,.17),
 "Left.back":(.55,.38,.20,.12,.34),
 "Right.front":(.43,.32,.20,.10,.22),
 "Right.flow":(.40,.37,.20,.11,.18),
 "Right.back":(.55,.36,.19,.10,.31)}
def atlas():return Image.new("RGB",(SIZE*AA,SIZE*AA),BASE)
def paint(im,rect,plan,secondary):
    x,y,w,h=rect;pad=12
    # UV bottom-left to PNG top-left exactly, inside declared allocation.
    def pos(p):
        u,v=p;return (round(AA*(x+pad+(w-2*pad)*u)),round(AA*(SIZE-y-pad-(h-2*pad)*v)))
    dr=ImageDraw.Draw(im)
    def poly(points,col):dr.polygon([pos(p)for p in points],fill=col)
    def stroke(points,col,pix):dr.line([pos(p)for p in points],fill=col,width=round(pix*AA),joint="curve")
    u,v,half,tail,drift=plan
    # Paint one soft tapered directional band, broad quiet pigment at
    # crown rather than a periodic synthetic texture.
    a=max(.08,u-half);b=min(.92,u+half)
    pol=[(a,v+.03),(a+.05,v-.07),(u-.06,v-.09),(b-.02,v-.035),
         (b,v+.035),(b-.06,v+.09),(u+.02,v+.10+tail*.12),(a+.06,v+.13)]
    poly(pol,SOFT if secondary else MID)
    if secondary:
        poly([(u-.10,v-.02),(u-.045,v-.045),(u+.075,v-.033),(u+.135,v+.005),
              (u+.075,v+.045),(u-.025,v+.06)],LIGHT)
    # Tapered long shapes aligned with actual lock V, not straight stripes.
    l=max(.06,drift);r=min(.92,drift+.54)
    poly([(l,.08),(l+.055,.25),(l+.03,.53),(l+.075,.80),(l+.045,.95),
          (l+.015,.80),(l,.54),(l+.014,.25)],DARK if secondary else (53,34,32))
    poly([(r,.12),(r-.032,.31),(r+.025,.56),(r-.025,.82),(r-.065,.94),
          (r-.045,.76),(r-.015,.56),(r-.054,.31)],MID if secondary else (71,45,41))
    if secondary:
        stroke([(u-.10,.09),(u-.075,.23),(u-.055,.48),(u-.03,.69),(u+.04,.90)],(91,60,55),2)
        stroke([(u+.17,.12),(u+.21,.29),(u+.18,.49),(u+.20,.66),(u+.15,.88)],(48,29,29),2)
def save(im,p):im.resize((SIZE,SIZE),Image.Resampling.LANCZOS).save(p);return hashlib.sha256(p.read_bytes()).hexdigest()
primary=atlas();ps={}
for i,p in enumerate(PRIMARY):
    side="left" if i<6 else "right";slot=f"HairPrimary.{side}.{i%6:02d}"
    rect=((i%4)*256,(i//4)*336,248,328)
    paint(primary,rect,p,False);ps[slot]={"rect_px":rect,"stroke_plan":p}
secondary=atlas();ss={}
for i,(name,p) in enumerate(SECONDARY.items()):
    rect=((i%4)*256,(i//4)*512,248,504)
    paint(secondary,rect,p,True);ss[name]={"rect_px":rect,"stroke_plan":p}
result={"kind":"artist_explicit_hair_pigment_draft","palette":{"base":BASE,"dark":DARK,"mid":MID,"soft":SOFT,"light":LIGHT},
        "size_px":SIZE,"primary":ps,"secondary":ss,
        "primary_sha256":save(primary,out/"bob05-primary-pigment.png"),
        "secondary_sha256":save(secondary,out/"bob05-layer-pigment.png"),
        "private_reference_ingested":False,"native_signed":False,"artist_accepted":False}
(out/"receipt.json").write_text(json.dumps(result,indent=2)+"\n")
print(json.dumps({"primary":result["primary_sha256"],"secondary":result["secondary_sha256"]},indent=2))
