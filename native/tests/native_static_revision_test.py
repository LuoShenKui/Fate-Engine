"""Stage repo-owned tiny cooked geometry; exact two altered real GLB candidates."""
import hashlib,json,shutil,struct,subprocess,sys,tempfile
from pathlib import Path

def sha(path):return hashlib.sha256(path.read_bytes()).hexdigest()
def tree(root):return {p.relative_to(root).as_posix():sha(p) for p in root.rglob('*')if p.is_file()}
def dump(path,obj):path.write_text(json.dumps(obj,indent=2)+'\n')
def stage(root,source):
    fixtures=source/'native/fixtures'; p=root/'navigation.project.json';r=root/'navigation.recipe.json'
    for f in ('navigation.project.json','navigation.recipe.json','navigation.brick.lock.json','navigation.asset.json','navigation_ring.glb'):shutil.copyfile(fixtures/f,root/f)
    ramp=source/'style/profiles/anime/programmable-cel-v1.json';shutil.copyfile(ramp,root/'ramp.json');d=json.loads(p.read_text());d['anime_ramp_profile']='ramp.json';dump(p,d)
    lock=root/'navigation.brick.lock.json';d=json.loads(lock.read_text());d['packages']=[];dump(lock,d)
    old=(root/'navigation_ring.glb').read_bytes();manifest=json.loads((root/'navigation.asset.json').read_text());json_len=struct.unpack_from('<I',old,12)[0];data_offset=20+json_len+8
    for label in ('props','candidate','different-bounds'):
        dest=root/label;dest.mkdir();b=bytearray(old)
        if label=='candidate':
            # Actual geometry change at one corner, other vertices preserve
            # exact AABB. Each translated copy uses the changed position.
            struct.pack_into('<3f',b,data_offset,.3,0.,.2)
        elif label=='different-bounds':
            for i in range(4):
                x,y,z=struct.unpack_from('<3f',b,data_offset+12*i);struct.pack_into('<3f',b,data_offset+12*i,x,y+1.,z)
            doc=json.loads(old[20:20+json_len]);doc['accessors'][0]['min'][1]=doc['accessors'][0]['max'][1]=1
            j=json.dumps(doc,separators=(',',':')).encode();j+=b' '*(-len(j)%4);body=struct.pack('<II',len(j),0x4e4f534a)+j+bytes(b[20+json_len:]);b=bytearray(struct.pack('<4sII',b'glTF',2,12+len(body))+body)
        (dest/'navigation_ring.glb').write_bytes(b);m=json.loads(json.dumps(manifest));m['runtime']['sha256']=sha(dest/'navigation_ring.glb');dump(dest/'navigation.asset.json',m)
    rec=json.loads(r.read_text());rec['steps']=[];rows=[]
    for i,(id,mode) in enumerate((('prop','mesh'),('visual','visual_only'),('box','box'),('partition','mesh'))):
        row={'id':id,'asset_manifest':'props/navigation.asset.json','runtime_sha256':sha(root/'props/navigation_ring.glb'),'position_meters':[20+20*i,0,0],'yaw_degrees':15,'uniform_scale':.75,'base_color_linear':[.3,.5,.7],'casts_scene_shadow':False,'collision_mode':mode}
        if mode=='box':row['collision_box']={'center_meters':[1,0,1],'half_extents_meters':[1,.1,1]}
        if id=='partition':row['collision_partition']=True
        rows.append(row)
    rec['static_instances']=rows;dump(r,rec);return p,r

def main(binary,source):
    with tempfile.TemporaryDirectory(prefix='fate-reviewed-static-')as td:
        p,r=stage(Path(td),Path(source));before=tree(Path(td));x=subprocess.run([str(Path(binary).resolve()),str(p)],capture_output=True,text=True,timeout=120);print(x.stdout+x.stderr,end='');assert x.returncode==0,x.returncode
        after=tree(Path(td)); assert before.keys()==after.keys() and {k for k in before if before[k]!=after[k]}=={r.name},'unexpected asset/project mutation'
if __name__=='__main__':main(*sys.argv[1:])
