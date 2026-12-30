#!/usr/bin/env python3
"""Verify a reviewed Fate Artist Pigment draft and assemble unsigned runtime-format resources.

No Blender, third-party image library, network, GLB mutation, profile signing or
private guide ingestion. Assembly is not UV0 mapping or artistic approval.
"""
from __future__ import annotations
import argparse
import datetime as dt
import hashlib
import json
import math
import os
from pathlib import Path
import re
import stat
import struct
import zlib

PNG = b'\x89PNG\r\n\x1a\n'
HEX = re.compile(r'[0-9a-f]{64}\Z')
NODE = re.compile(r'Fate_[A-Za-z0-9_.-]{1,58}\Z')
ROLES = {'HeadSkin','EyeSurface','EyeInk','Brow','MouthInk','HairBase','HairDetail'}
FACE = ('face_threshold_draft','face_protection_draft','face_painted_shadow_draft')
SEMANTICS = {'base_color',*FACE,'hair_band_draft','surface_ink_draft'}
TOP = {'version','kind','signed_runtime_materials','runtime_accepted','artist_attestation_scope',
       'geometry_bridge_unchanged','uv_contract','semantic_contract','maps'}
RECORD = {'source_object','export_node','material_role','uv_layer','uv_topology_sha256','uv_stats',
          'reviewed_neutral_geometry_sha256','map_semantic','colorspace','channels','width','height',
          'path','sha256','reviewed_rgba_pixel_sha256','origin','origin_file_sha256',
          'origin_rgba_pixel_sha256','artist_label','origin_note','created_utc','review_note','reviewed_utc'}
UV_STATS = {'vertices','loops','polygons','uv_min','uv_max','uv_layer_index','active_render_uv'}


def need(ok, reason):
    if not ok:
        raise ValueError(reason)


def sha(data):
    return hashlib.sha256(data).hexdigest()


def digest(value):
    return isinstance(value,str) and bool(HEX.fullmatch(value))


def unique_object(pairs):
    out = {}
    for key,value in pairs:
        need(key not in out, 'Duplicate JSON key')
        out[key] = value
    return out


def json_bytes(value):
    return (json.dumps(value,indent=2,sort_keys=True,ensure_ascii=False,allow_nan=False)+'\n').encode('utf-8')


def exact_keys(value, keys, label):
    need(isinstance(value,dict) and set(value)==keys, f'Invalid {label} schema')


def safe_text(value, limit, label, public=False):
    need(isinstance(value,str) and value==value.strip() and 1<=len(value)<=limit and
         not any(ord(c)<32 or ord(c)==127 for c in value), f'Invalid {label}')
    if public:
        need(not any(q in value for q in ('/','\\','@','http:','https:')), f'Non-public-safe {label}')


def read_regular(path, limit):
    st = path.lstat()
    need(stat.S_ISREG(st.st_mode) and 0<st.st_size<=limit,'Input is not a bounded regular file')
    fd=os.open(path,os.O_RDONLY|getattr(os,'O_NOFOLLOW',0)|getattr(os,'O_BINARY',0))
    with os.fdopen(fd,'rb') as f:
        opened=os.fstat(f.fileno())
        need(stat.S_ISREG(opened.st_mode) and (opened.st_dev,opened.st_ino,opened.st_size)==
             (st.st_dev,st.st_ino,st.st_size),'Input changed before read')
        data=f.read(limit+1)
    need(len(data)==st.st_size<=limit,'Input size changed while reading')
    return data


def chunk(tag,payload):
    return struct.pack('>I',len(payload))+tag+payload+struct.pack('>I',zlib.crc32(tag+payload)&0xffffffff)


def encode_png(w,h,kind,pixels,srgb=False):
    channels=1 if kind==0 else 4
    need(kind in (0,6) and len(pixels)==w*h*channels,'Incorrect clean PNG payload size')
    stride=w*channels
    raw=b''.join(b'\0'+pixels[i:i+stride] for i in range(0,len(pixels),stride))
    return PNG+chunk(b'IHDR',struct.pack('>IIBBBBB',w,h,8,kind,0,0,0))+(chunk(b'sRGB',b'\0') if srgb else b'')+chunk(b'IDAT',zlib.compress(raw,9))+chunk(b'IEND',b'')


def decode_clean_png(raw, semantic, width, height):
    """Decode only the exact clean v1 exporter envelope, not arbitrary PNGs."""
    kind=6 if semantic=='base_color' else 0
    mode=4 if kind==6 else 1
    need(raw.startswith(PNG),'Map is not PNG')
    tags=[];chunks=[];i=len(PNG)
    while i<len(raw):
        need(i+12<=len(raw),'Truncated PNG chunk')
        n=struct.unpack_from('>I',raw,i)[0];tag=raw[i+4:i+8];end=i+8+n
        need(end+4<=len(raw),'Truncated PNG payload')
        payload=raw[i+8:end]
        need(zlib.crc32(tag+payload)&0xffffffff==struct.unpack_from('>I',raw,end)[0],'PNG CRC mismatch')
        tags.append(tag);chunks.append(payload);i=end+4
        need(len(tags)<=4,'Unexpected extra PNG chunks')
    expected=[b'IHDR',b'sRGB',b'IDAT',b'IEND'] if kind==6 else [b'IHDR',b'IDAT',b'IEND']
    need(tags==expected and chunks[-1]==b'','PNG is not clean reviewed draft format; metadata/trailing data rejected')
    need(chunks[0]==struct.pack('>IIBBBBB',width,height,8,kind,0,0,0),'PNG type/dimensions disagree with review')
    if kind==6:
        need(chunks[1]==b'\0','Base-color sRGB chunk is invalid')
    compressed=chunks[-2];size=(width*mode+1)*height
    decoder=zlib.decompressobj()
    try:
        rows=decoder.decompress(compressed,size+1)
    except zlib.error as ex:
        raise ValueError('Invalid PNG compression') from ex
    need(len(rows)==size and decoder.eof and not decoder.unconsumed_tail and not decoder.unused_data,
         'PNG decompressed payload is not exact bounded scanline size')
    stride=width*mode+1
    need(all(rows[i]==0 for i in range(0,size,stride)),'PNG must contain clean exporter filter-zero rows')
    return b''.join(rows[i+1:i+stride] for i in range(0,size,stride))


def reviewed_digest(w,h,pixels,semantic):
    if semantic=='base_color':
        rgba=pixels
    else:
        rgba=bytearray(w*h*4)
        rgba[0::4]=rgba[1::4]=rgba[2::4]=pixels
        rgba[3::4]=b'\xff'*(w*h)
    return sha(struct.pack('>II',w,h)+rgba)


def allowed(role, semantic):
    return role in ROLES and semantic in SEMANTICS and (
        semantic in ('base_color','surface_ink_draft') or semantic in FACE and role=='HeadSkin' or
        semantic=='hair_band_draft' and role in ('HairBase','HairDetail'))


def utc(value):
    need(isinstance(value,str),'Missing explicit UTC review timestamp')
    try:
        stamp=dt.datetime.fromisoformat(value)
    except ValueError as ex:
        raise ValueError('Invalid review timestamp') from ex
    need(stamp.utcoffset()==dt.timedelta(0),'Review timestamps must use UTC')
    return stamp


def validate_uv(stats):
    exact_keys(stats,UV_STATS,'UV statistics')
    for key in ('vertices','loops','polygons'):
        need(type(stats[key]) is int and 0<stats[key]<=12_000_000,'Invalid source topology counts')
    need(type(stats['uv_layer_index']) is int and 0<=stats['uv_layer_index']<=1024 and
         type(stats['active_render_uv']) is bool,'Invalid named UV layer metadata')
    for key in ('uv_min','uv_max'):
        v=stats[key]
        need(isinstance(v,list) and len(v)==2 and all(type(x) in (float,int) and math.isfinite(x) and -1e-6<=x<=1.000001 for x in v),
             'UV values outside finite [0,1] source chart')
    need(all(a<=b for a,b in zip(stats['uv_min'],stats['uv_max'])),'Invalid UV bounds')


def load_reviewed_bundle(source, expected_manifest_sha):
    need(digest(expected_manifest_sha),'Supply the exact approved draft manifest SHA-256')
    need(source.is_dir() and not source.is_symlink(),'Draft must be a regular non-symlink directory')
    source=source.resolve(strict=True);maps_dir=source/'maps'
    need(maps_dir.is_dir() and not maps_dir.is_symlink(),'Missing regular maps directory')
    manifest_bytes=read_regular(source/'pigment-manifest.json',1024*1024)
    need(sha(manifest_bytes)==expected_manifest_sha,'Draft manifest SHA-256 mismatch')
    manifest=json.loads(manifest_bytes,object_pairs_hook=unique_object,parse_constant=lambda _: (_ for _ in ()).throw(ValueError('Nonfinite JSON constant')))
    exact_keys(manifest,TOP,'draft manifest')
    need(type(manifest['version']) is int and manifest['version']==1 and manifest['kind']=='artist_pigment_draft_bundle' and
         manifest['signed_runtime_materials'] is False and manifest['runtime_accepted'] is False and manifest['geometry_bridge_unchanged'] is True,
         'Only unsigned reviewed v1 artist pigment drafts are accepted')
    for key in ('artist_attestation_scope','uv_contract','semantic_contract'):
        safe_text(manifest[key],2048,key)
    records=manifest['maps'];need(isinstance(records,list) and 1<=len(records)<=64,'Draft must contain 1–64 reviewed maps')
    need(set(p.name for p in source.iterdir())=={'maps','pigment-manifest.json'},'Unrelated draft root contents refused')
    groups={};names=set();decoded_budget=64*1024*1024
    for entry in records:
        exact_keys(entry,RECORD,'draft map')
        node,role,semantic=entry['export_node'],entry['material_role'],entry['map_semantic']
        need(isinstance(node,str) and bool(NODE.fullmatch(node)) and isinstance(role,str) and isinstance(semantic,str) and allowed(role,semantic),
             'Invalid exact node, material role or map semantic')
        safe_text(entry['source_object'],1024,'source object');safe_text(entry['uv_layer'],256,'UV layer')
        for key in ('uv_topology_sha256','reviewed_neutral_geometry_sha256','sha256','reviewed_rgba_pixel_sha256','origin_rgba_pixel_sha256'):
            need(digest(entry[key]),f'Invalid {key}')
        validate_uv(entry['uv_stats'])
        for key,limit in (('artist_label',96),('origin_note',240),('review_note',240)):
            safe_text(entry[key],limit,key,True)
        need(utc(entry['created_utc'])<=utc(entry['reviewed_utc']),'Review timestamp precedes registration')
        origin,origin_sha=entry['origin'],entry['origin_file_sha256']
        need((origin=='original_blank_blender_canvas' and origin_sha is None) or
             (origin=='artist_declared_original_local_png' and digest(origin_sha)),'Invalid artist origin attestation record')
        expected_path=f'maps/{node}__{semantic}.png';basename=Path(expected_path).name
        need(entry['path']==expected_path and basename not in names,'Invalid or duplicate exact draft map path')
        names.add(basename)
        width,height=entry['width'],entry['height'];base_color=semantic=='base_color';limit=2048 if base_color else 1024
        need(type(width) is int and type(height) is int and 1<=width<=limit and 1<=height<=limit and
             entry['colorspace']==('sRGB' if base_color else 'linear') and entry['channels']==('RGBA8' if base_color else 'scalar Gray8 opaque'),
             'Review map size or semantic colorspace/channel mismatch')
        decoded_budget-=width*height*(4 if base_color else 1);need(decoded_budget>=0,'Decoded draft exceeds 64 MiB budget')
        raw=read_regular(maps_dir/basename,32*1024*1024)
        need(sha(raw)==entry['sha256'],'Reviewed map file SHA-256 mismatch')
        pixels=decode_clean_png(raw,semantic,width,height)
        need(reviewed_digest(width,height,pixels,semantic)==entry['reviewed_rgba_pixel_sha256'],'Current decoded map pixels disagree with review')
        uv={key:entry[key] for key in ('export_node','material_role','uv_layer','uv_topology_sha256','uv_stats','reviewed_neutral_geometry_sha256')}
        group=groups.setdefault(node,{'uv':uv,'source_object':entry['source_object'],'maps':{}})
        need(group['uv']==uv and group['source_object']==entry['source_object'],'Same node maps disagree on reviewed UV, role or neutral geometry')
        need(semantic not in group['maps'],'Duplicate node/map semantic')
        group['maps'][semantic]={'record':entry,'raw':raw,'pixels':pixels}
    need(set(p.name for p in maps_dir.iterdir())==names,'Unrelated map files refused')
    return groups


def edt_line(values):
    """Exact integer lower envelope of 1D parabolas f[i]+(q-i)^2."""
    centers=[];starts=[]
    for i,raw in enumerate(values):
        if raw is None:
            continue
        while centers:
            j=centers[-1]
            numerator=raw+i*i-values[j]-j*j
            denominator=2*(i-j)
            first=-(-numerator//denominator)  # first integer where new wins (ties allowed)
            if first>starts[-1]:
                break
            centers.pop();starts.pop()
        centers.append(i);starts.append(first if len(centers)>1 else -len(values))
    if not centers:
        return [None]*len(values)
    branch=0;result=[]
    for q in range(len(values)):
        while branch+1<len(centers) and starts[branch+1]<=q:
            branch+=1
        j=centers[branch];result.append(values[j]+(q-j)**2)
    return result


def ink_distance(pixels,size,threshold,max_distance):
    """Distance to explicitly attested high-valued centerline seed texels.

    This is neither a signed distance field nor a skeleton/thinning operation.
    A wide seed mask stays wide: the caller must provide centerline art.
    """
    need(type(threshold) is int and 1<=threshold<=255 and type(max_distance) is int and 8<=max_distance<=64,'Invalid explicit ink conversion parameters')
    need(64<=size<=1024 and len(pixels)==size*size,'Ink distance needs reviewed square 64–1024 scalar map')
    seed_count=sum(v>=threshold for v in pixels)
    need(0<seed_count<size*size,'Ink centerline threshold must select some but not every texel')
    horizontal=[]
    for y in range(size):
        row=pixels[y*size:(y+1)*size]
        horizontal.append(edt_line([0 if v>=threshold else None for v in row]))
    result=bytearray(size*size);cap=max_distance*max_distance
    for x in range(size):
        column=edt_line([row[x] for row in horizontal])
        for y,d2 in enumerate(column):
            if d2>=cap:
                q=255
            else:
                scaled=d2*255*255
                q=math.isqrt(scaled)//max_distance
                # Exact nearest-int quantization without a platform sqrt tie.
                if 4*scaled>=((2*q+1)*max_distance)**2:
                    q+=1
            result[y*size+x]=q
    return bytes(result),seed_count


def assemble(groups, manifest_sha, ink_threshold=None, ink_max_distance=None, allow_incomplete=False):
    blobs={};resources=[];blocked=[]
    def add(node,group,kind,data,width,height,semantics,requirements,extra=None):
        path=f'resources/{node}__{kind}.png'
        need(path not in blobs,'Duplicate assembled resource')
        blobs[path]=data
        sources=[]
        for semantic in semantics:
            record=group['maps'][semantic]['record']
            sources.append({key:record[key] for key in ('map_semantic','sha256','reviewed_rgba_pixel_sha256','artist_label','reviewed_utc')})
        resources.append({**group['uv'],'resource_kind':kind,'path':path,'sha256':sha(data),'width':width,'height':height,
                          'source_reviewed_maps':sources,'required_runtime_binding':requirements,**(extra or {})})
    def block(node,group,semantics,reason):
        blocked.append({**group['uv'],'source_semantics':list(semantics),'reason':reason})
    for node,group in sorted(groups.items()):
        maps=group['maps'];role=group['uv']['material_role']
        if 'base_color' in maps:
            m=maps['base_color'];entry=m['record']
            add(node,group,'base_color',m['raw'],entry['width'],entry['height'],['base_color'],
                {'resource_use':'embedded GLB baseColorTexture','requires':'explicit role and source-to-runtime UV0 mapping; preserve signed alpha/material schema'})
        faces=[k for k in FACE if k in maps]
        if faces:
            if len(faces)!=3:
                block(node,group,faces,'Incomplete face channels; explicitly review missing '+', '.join(k for k in FACE if k not in maps))
            else:
                dimensions={(maps[k]['record']['width'],maps[k]['record']['height']) for k in FACE}
                need(len(dimensions)==1,'Reviewed face channels have different dimensions; no automatic resample')
                w,h=dimensions.pop();rgba=bytearray(w*h*4)
                for channel,k in enumerate(FACE):rgba[channel::4]=maps[k]['pixels']
                rgba[3::4]=b'\xff'*(w*h)
                data=encode_png(w,h,6,bytes(rgba));need(len(data)<=1024*1024,'Assembled linear face field exceeds native 1 MiB limit')
                add(node,group,'face_field_rgba8',data,w,h,FACE,
                    {'resource_use':'external signed face_field.png/sha256 after explicit integration',
                     'target_semantic':'Skin','target_region':'Face',
                     'required_fields':['unique head rig node','softness','seam','shadow','light','optional painted_shadow strength/tint','verified UV0 or verified uv_rect'],
                     'channels':'R reviewed illumination threshold; G reviewed protection; B reviewed painted-shadow; A=255. Threshold field, not geometric signed distance.'})
        if 'hair_band_draft' in maps:
            m=maps['hair_band_draft'];entry=m['record']
            add(node,group,'hair_band_gray8',m['raw'],entry['width'],entry['height'],['hair_band_draft'],
                {'resource_use':'unique named embedded GLB image for hair_band.image','target_semantic':'Hair',
                 'required_fields':['verified UV0','unique embedded image name','center','width','softness','strength','optional view_response/highlight_tint/mask_mips'],
                 'channels':'linear scalar mask copied byte-exact; not an external hair-band profile'})
        if 'surface_ink_draft' in maps:
            m=maps['surface_ink_draft'];entry=m['record']
            if role not in ('HairBase','HairDetail'):
                block(node,group,['surface_ink_draft'],'Source role is protected face/eye/facial line; native surface ink only supports ordinary textured opaque/masked Skin/Hair/Cloth')
            elif ink_threshold is None or ink_max_distance is None:
                block(node,group,['surface_ink_draft'],'Unsigned distance conversion requires explicit centerline-seed attestation, threshold and max distance')
            else:
                w,h=entry['width'],entry['height'];need(w==h,'Ink centerline draft must be square; no automatic resample')
                values,count=ink_distance(m['pixels'],w,ink_threshold,ink_max_distance)
                data=encode_png(w,h,0,values);need(len(data)<=4*1024*1024,'Unsigned distance PNG exceeds native byte budget')
                add(node,group,'surface_ink_unsigned_distance_gray8',data,w,h,['surface_ink_draft'],
                    {'resource_use':'external internal_ink_distance PNG after explicit signed integration',
                     'requirements':['ordinary textured opaque/masked Hair/Cloth/Skin with exact bounded UV0','not face SDF, eye, facial role or blended','explicit half_width_texels in [0.5,max_distance/4] and strength/tint_linear_rgb in [0,1]']},
                    {'distance_encoding':{'metric':'exact Euclidean distance to nearest attested seed texel center, clamp and round nearest Gray8',
                                          'seed_threshold_inclusive':ink_threshold,'seed_count':count,'max_distance_texels':ink_max_distance,
                                          'resolution':w,'signed_distance':False,'centerline_attestation_required':True}})
    need(allow_incomplete or not blocked,'Incomplete/unintegrable draft group: '+'; '.join(item['export_node']+': '+item['reason'] for item in blocked))
    receipt={'version':1,'kind':'unsigned_artist_material_resource_bundle','source_draft_manifest_sha256':manifest_sha,
             'signed_runtime_materials':False,'runtime_accepted':False,'uv0_verified':False,
             'scope':'Byte and reviewed-pixel digest verification, not human authorship authentication or current artist geometry acceptance.',
             'uv_binding_requirement':'Independent source-to-export receipt must verify named source UV fingerprint, neutral geometry, node and role against actual target GLB TEXCOORD_0 (including seam splits and V orientation). No automatic binder or signing.',
             'resources':resources,'blocked':blocked,'incomplete':bool(blocked)}
    return receipt,blobs


def publish_fresh(source,destination,receipt,blobs):
    dest=destination.absolute()
    need(not dest.exists() and not dest.is_symlink(),'Choose a fresh resource output directory; no overwrite')
    need(dest.parent.is_dir() and not dest.parent.is_symlink(),'Choose an existing regular output parent')
    need(not dest.resolve().is_relative_to(source.resolve()),'Output must be outside the clean draft input')
    # Atomically reserve a new directory; never overwrite a pre-existing one.
    # Manifest is published last, so an interrupted directory has no receipt.
    dest.mkdir(exist_ok=False)
    created=[]
    try:
        (dest/'resources').mkdir()
        created.append(dest/'resources')
        for name,data in sorted(blobs.items()):
            path=dest/name
            with path.open('xb') as f:
                created.append(path);f.write(data)
        pending=dest/'.material-resource-manifest.pending'
        with pending.open('xb') as f:
            created.append(pending);f.write(json_bytes(receipt));f.flush();os.fsync(f.fileno())
        # Hard-link the complete receipt without replacing anything that may
        # have appeared at the final name. An interrupted stage has no receipt.
        final=dest/'material-resource-manifest.json'
        os.link(pending,final);created.append(final)
        pending.unlink()
    except BaseException:
        # Only remove the files we created. Unexpected files prevent rmdir;
        # never delete another program's unrelated contents.
        for path in reversed(created):
            try:
                if path.is_dir() and not path.is_symlink():path.rmdir()
                else:path.unlink(missing_ok=True)
            except OSError:pass
        try:dest.rmdir()
        except OSError:pass
        raise


def run(source,destination,manifest_sha,*,ink_threshold=None,ink_max_distance=None,ink_centerline=False,allow_incomplete=False):
    requested=ink_threshold is not None or ink_max_distance is not None or ink_centerline
    need(not requested or (ink_centerline is True and type(ink_threshold) is int and 1<=ink_threshold<=255 and
                           type(ink_max_distance) is int and 8<=ink_max_distance<=64),
         'Ink conversion needs explicit --ink-centerline, --ink-threshold 1..255 and --ink-max-distance 8..64')
    source=Path(source);destination=Path(destination)
    groups=load_reviewed_bundle(source,manifest_sha)
    receipt,blobs=assemble(groups,manifest_sha,ink_threshold,ink_max_distance,allow_incomplete)
    publish_fresh(source,destination,receipt,blobs)
    return receipt


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('draft',type=Path);parser.add_argument('output',type=Path)
    parser.add_argument('--manifest-sha256',required=True,help='Exact independently approved pigment-manifest.json digest')
    parser.add_argument('--allow-incomplete',action='store_true',help='Publish verified independent resources and explicit blocked entries; never fabricate omitted channels')
    parser.add_argument('--ink-centerline',action='store_true',help='Artist confirms high-valued seed pixels are centerline locations, not filled stroke coverage')
    parser.add_argument('--ink-threshold',type=int);parser.add_argument('--ink-max-distance',type=int)
    args=parser.parse_args()
    try:
        r=run(args.draft,args.output,args.manifest_sha256,ink_threshold=args.ink_threshold,ink_max_distance=args.ink_max_distance,
              ink_centerline=args.ink_centerline,allow_incomplete=args.allow_incomplete)
        print(json.dumps({'unsigned_resources':len(r['resources']),'blocked_groups':len(r['blocked']),'runtime_accepted':False,'uv0_verified':False}))
    except (OSError,ValueError,TypeError,KeyError,OverflowError) as e:
        parser.error(str(e))


if __name__=='__main__':main()
