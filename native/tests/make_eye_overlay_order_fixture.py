"""Independent synthetic native GLB/project fixture for real overlay ordering.
No third-party geometry, no private images, no renderer changes. The two
visible alpha regions overlap physically in projection; alpha-zero lobes are
actual indexed geometry deliberately moving primitive bounds/centroids.
Not a generated human character or accepted artwork.
"""
import argparse,hashlib,json,math,shutil,struct,zlib
from pathlib import Path
def digest(data):return hashlib.sha256(data).hexdigest()
def write_json(path,doc):
 data=(json.dumps(doc,indent=2,ensure_ascii=True)+'\n').encode();path.write_bytes(data);return digest(data)
def png(rgb):
 # All rows identical; left texels alpha128, right texels alpha0.
 def chunk(kind,data):
  return struct.pack('>I',len(data))+kind+data+struct.pack('>I',zlib.crc32(kind+data)&0xffffffff)
 row=b'\0'+b''.join(bytes((*rgb,128 if x<2 else 0))for x in range(4))
 return b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',struct.pack('>IIBBBBB',4,4,8,6,0,0,0))+chunk(b'IDAT',zlib.compress(row*4))+chunk(b'IEND',b'')
def build_glb():
 data=bytearray();views=[];accessors=[]
 def view(raw,target=None):
  data.extend(b'\0'*((-len(data))%4));start=len(data);data.extend(raw);record={'buffer':0,'byteOffset':start,'byteLength':len(raw)}
  if target is not None:record['target']=target
  views.append(record);return len(views)-1
 def accessor(rows,fmt,kind,component,target,bounds=False):
  raw=b''.join(struct.pack('<'+fmt,*row)for row in rows)
  record={'bufferView':view(raw,target),'componentType':component,'count':len(rows),'type':kind}
  if bounds:record.update(min=[min(x[i]for x in rows)for i in range(len(rows[0]))],max=[max(x[i]for x in rows)for i in range(len(rows[0]))])
  accessors.append(record);return len(accessors)-1
 # Flat opaque backing and small opaque lid covering a deliberate portion
 # of common visible patch. Visible red/green quads both lie in front.
 # Invisible lobes have *zero* alpha, do not write depth and alter the
 # actual whole-primitive center only. This is a test witness, not an
 # artist asset or recommended modeling technique.
 def quad(x0,x1,y0,y1,z):return [(x0,y0,z),(x1,y0,z),(x1,y1,z),(x0,y1,z)]
 def primitive(slot,quads):
  pts=[];uv=[];idx=[]
  for points,u in quads:
   off=len(pts);pts+=points;uv += [(u,.375)]*4;idx += [(off+i,)for i in (0,1,2,0,2,3)]
  num=len(pts)
  return {'mode':4,'material':slot,'indices':accessor(idx,'H','SCALAR',5123,34963),
     'attributes':{'POSITION':accessor(pts,'3f','VEC3',5126,34962,True),
      'NORMAL':accessor([(0.,0.,1.)]*num,'3f','VEC3',5126,34962),
      'TEXCOORD_0':accessor(uv,'2f','VEC2',5126,34962),
      'JOINTS_0':accessor([(0,0,0,0)]*num,'4B','VEC4',5121,34962),
      'WEIGHTS_0':accessor([(1.,0.,0.,0.)]*num,'4f','VEC4',5126,34962)}}
 primitives=[
  primitive(0,[(quad(-.42,.42,1.05,1.85,0.),.25)]),
  primitive(1,[(quad(-.06,.04,1.30,1.68,.16),.25)]),
  primitive(2,[(quad(-.22,.22,1.30,1.68,.055),.25),(quad(-.72,-.50,1.35,1.6,.28),.75)]),
  primitive(3,[(quad(-.22,.22,1.30,1.68,.065),.25),(quad(.50,.72,1.35,1.6,-.18),.75)]),
  # Independently observable ungrouped ordinary transparent draw, outside overlap patch.
  primitive(4,[(quad(.29,.38,1.73,1.81,.07),.25)])]
 materials=[]
 for name,col,tex in [('Overlay.Base',(0,0,0,1),None),('Overlay.Occluder',(.2,.2,.2,1),None),
                      ('Overlay.Red',(1,1,1,1),0),('Overlay.Green',(1,1,1,1),1),('Overlay.OrdinaryBlue',(1,1,1,1),2)]:
  pbr={'baseColorFactor':list(col),'metallicFactor':0.,'roughnessFactor':1.}
  if tex is not None:pbr['baseColorTexture']={'index':tex}
  materials.append({'name':name,'alphaMode':'BLEND'if tex is not None else'OPAQUE','pbrMetallicRoughness':pbr})
 images=[{'name':f'Alpha.{name}','mimeType':'image/png','bufferView':view(png(rgb))}for name,rgb in
         [('Red',(255,0,0)),('Green',(0,255,0)),('Blue',(0,0,255))]]
 ident=[1.,0.,0.,0.,0.,1.,0.,0.,0.,0.,1.,0.,0.,0.,0.,1.]
 inverse=accessor([ident],'16f','MAT4',5126,None)
 doc={'asset':{'version':'2.0','generator':'Fate independent Eye Overlay ordering CPU/GPU fixture'},
      'scene':0,'scenes':[{'nodes':[0,1]}],
      'nodes':[{'name':'Head'},{'name':'OverlayFixtureMesh','mesh':0,'skin':0}],
      'skins':[{'joints':[0],'skeleton':0,'inverseBindMatrices':inverse}],
      'meshes':[{'name':'OverlayFixture','primitives':primitives}],
      'materials':materials,'images':images,'samplers':[{'magFilter':9728,'minFilter':9728,'wrapS':33071,'wrapT':33071}],
      'textures':[{'source':i,'sampler':0}for i in range(3)],
      'buffers':[{'byteLength':len(data)}],'bufferViews':views,'accessors':accessors}
 # Align BIN and JSON chunks as glTF specifies; buffer byteLength is actual payload.
 text=json.dumps(doc,separators=(',',':')).encode();text+=b' '*((-len(text))%4);data.extend(b'\0'*((-len(data))%4))
 glb=struct.pack('<4sII',b'glTF',2,12+8+len(text)+8+len(data))+struct.pack('<I4s',len(text),b'JSON')+text+struct.pack('<I4s',len(data),b'BIN\0')+data
 # Independent analytic bound center witness from exact source primitive arrays.
 views_order=[]
 for yaw in range(0,360,45):
  a=math.radians(yaw);forward=(-math.sin(a),0.,-math.cos(a))
  center={'Overlay.Red':((-.72+.22)/2,1.49,(.055+.28)/2),
          'Overlay.Green':((-.22+.72)/2,1.49,(-.18+.065)/2)}
  order=sorted(center,key=lambda k:-sum(x*y for x,y in zip(center[k],forward)))
  views_order.append({'front_relative_yaw':yaw,'synthetic_bind_centroid_legacy_order':order})
 return bytes(glb),views_order

def main():
 p=argparse.ArgumentParser();p.add_argument('repo',type=Path);p.add_argument('out',type=Path)
 args=p.parse_args();repo=args.repo.resolve();out=args.out.resolve();assert not out.exists();out.mkdir(parents=True)
 # Small existing navigation scene dependencies, copied to separate new tree.
 dst=out/'native/fixtures';dst.mkdir(parents=True)
 for name in ('navigation.project.json','navigation.recipe.json','navigation.brick.lock.json','navigation.asset.json','navigation_ring.glb'):
  shutil.copy2(repo/'native/fixtures'/name,dst/name)
 door=out/'systems/brick/packages/door';door.parent.mkdir(parents=True);shutil.copytree(repo/'systems/brick/packages/door',door)
 style=out/'style/profiles/anime';style.mkdir(parents=True);shutil.copy2(repo/'style/profiles/anime/programmable-cel-v1.json',style/'programmable-cel-v1.json')
 glb,views=build_glb();(dst/'overlay-fixture.glb').write_bytes(glb);asset_sha=digest(glb)
 write_json(dst/'overlay-fixture.asset.json',{'asset':{'id':'fate.asset.overlay-fixture'},'runtime':{'format':'glb','entry':'overlay-fixture.glb','sha256':asset_sha},'license':{'id':'Fate-Internal-Original'},'compatibility':{'engine':'>=0.1.0','fate_asset_protocol':'>=0.1 <0.2'},'dependencies':[]})
 base=json.loads((dst/'navigation.project.json').read_text())
 materials={name:{'semantic':semantic,'region':region}for name,semantic,region in
    [('Overlay.Base','Skin','Face'),('Overlay.Occluder','Generic',''),('Overlay.Red','Eye',''),('Overlay.Green','Generic','Line'),('Overlay.OrdinaryBlue','Eye','')]}
 import copy
 def stage(name,profile):
  mat_name=f'overlay-{name}.material.json'
  profile_sha=write_json(dst/mat_name,profile)
  doc=copy.deepcopy(base);doc['character']={'asset_manifest':'overlay-fixture.asset.json','position_meters':[3.4,0,0],
       'material_profile':{'path':mat_name,'sha256':profile_sha}}
  write_json(dst/f'overlay-{name}.project.json',doc)
  return profile_sha
 variants={'ordinary':{'version':1,'materials':copy.deepcopy(materials)}}
 for name,a,b in (('red-green',0,1),('green-red',1,0)):
  slots=copy.deepcopy(materials)
  slots['Overlay.Red']['eye_overlay_stack']={'group':'Eye.L','rank':a}
  slots['Overlay.Green']['eye_overlay_stack']={'group':'Eye.L','rank':b}
  variants[name]={'version':2,'asset_sha256':asset_sha,'materials':slots}
 bad=copy.deepcopy(variants['red-green']);bad['materials']['Overlay.Green']['eye_overlay_stack']['rank']=0;variants['invalid-duplicate-rank']=bad
 bad=copy.deepcopy(variants['red-green']);bad['materials']['Overlay.Green']['eye_overlay_stack']['rank']=1.0;variants['invalid-float-rank']=bad
 bad=copy.deepcopy(variants['red-green']);bad['asset_sha256']='0'*64;variants['invalid-asset']=bad
 bad=copy.deepcopy(variants['red-green']);bad['version']=1;bad.pop('asset_sha256');variants['invalid-v1-reserved']=bad
 bad=copy.deepcopy(variants['red-green']);bad['materials']['Overlay.Green'].pop('eye_overlay_stack');variants['invalid-singleton']=bad
 receipt={'source':'independent synthetic geometry/PNG fixture, no human assets','asset_sha256':asset_sha,
   'material_profile_sha256':{name:stage(name,v)for name,v in variants.items()},'expected_bind_centroid_orders':views,
   'actual_gpu_verified':False,'art_accepted':False}
 write_json(out/'fixture-receipt.json',receipt)
 print(json.dumps(receipt,indent=2))
if __name__=='__main__':main()
