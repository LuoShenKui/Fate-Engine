"""Actual native Verify CPU on the writer's purely abstract closure fixture.
No Blender, human anatomy, renderer or art approval.
"""
import copy,json,struct,subprocess,sys,tempfile
from pathlib import Path

def main(repo,exe):
    sys.path.insert(0,str(repo/'native/authoring/character/static-inspection-export'))
    from static_inspection_request import canonical,sha
    from static_inspection_face_companion_writer import publish_companion,MARKER,geometry_mask
    from test_static_inspection_face_companion_writer import synthetic
    with tempfile.TemporaryDirectory(prefix='fate-face-companion-verify-') as directory:
        root=Path(directory).resolve();base,bs,paths,out=synthetic(root);ms=publish_companion(base,bs,paths,out);marker=out/MARKER;valid=json.loads(marker.read_bytes())
        def invoke(path,pin,ok=True,expected=None,consent=None):
            r=subprocess.run([str(exe),str(base),bs,str(path),pin,consent if consent is not None else pin],capture_output=True,text=True,timeout=90)
            if ok:assert r.returncode==0 and r.stdout.startswith('NATIVE_STATIC_FACE_COMPANION_CLOSURE_OK '),(r.returncode,r.stdout,r.stderr)
            else:
                assert r.returncode in (2,3,4),(r.returncode,r.stdout,r.stderr)
                if expected is not None:assert expected in r.stderr,(expected,r.stderr)
            return r.stdout.strip()
        def files():return {str(p.relative_to(root)):(sha(p.read_bytes()),p.stat().st_mtime_ns) for p in root.rglob('*') if p.is_file() and not p.is_symlink()}
        before=files();print(invoke(marker,ms));assert files()==before
        # Exact independent optional typed light on the same marked scalar.
        light=root/'private-light.json';light.write_bytes(canonical(dict(schema='fate.static-inspection.face-light.v1',asset_sha256=valid['scalar_dependencies']['marked_glb']['sha256'],geometry_mask_sha256=valid['geometry_mask_sha256'],skin_material=valid['skin_material'],ramp_policy='existing_skin_ramp',key_space='actor',direction=[0,0,1],tint_linear=None)))
        second=root/'separate-profile-selection';second.mkdir(mode=0o700);ls=publish_companion(base,bs,paths,second,light=(light,sha(light.read_bytes())));lm=second/MARKER;before=files();assert 'explicit-light' in invoke(lm,ls);assert files()==before
        # Exact consent is checked before any dependency payload could be read.
        saved=paths['raw_point'].read_bytes();paths['raw_point'].unlink();invoke(marker,ms,False,'consent required',consent='0'*64);paths['raw_point'].write_bytes(saved)
        cases=['consent before missing dependency']
        saved=paths['authored_source'].read_bytes();paths['authored_source'].write_bytes(bytes([saved[0]^1])+saved[1:]);invoke(marker,ms,False,'SHA/size/inode changed');paths['authored_source'].write_bytes(saved);cases.append('stale authored source exact same size')
        def mutated(label,edits,expected,source_doc=valid):
            doc=copy.deepcopy(source_doc);old={}
            try:
                for role,edit in edits.items():
                    p=paths[role] if role!='face_light_profile' else light;old[p]=p.read_bytes();data=edit(old[p]);p.write_bytes(data)
                    ref=doc['face_light_profile'] if role=='face_light_profile' else doc['scalar_dependencies'][role];ref.update(sha256=sha(data),size_bytes=len(data))
                marker.write_bytes(canonical(doc));invoke(marker,sha(marker.read_bytes()),False,expected);cases.append(label)
            finally:
                for p,v in old.items():p.write_bytes(v)
                marker.write_bytes(canonical(valid))
        def change(f):
            def edit(data):j=json.loads(data);f(j);return canonical(j)
            return edit
        mutated('repinned raw POINT excluded spill',{'raw_point':change(lambda d:d['values'].__setitem__(0,.25))},'Actual raw POINT differs')
        mutated('repinned actual full evaluated excluded scalar',{'evaluated_values':change(lambda d:d.__setitem__(0,.25))},'Actual excluded evaluated parent corner')
        mutated('repinned selected table different actual source scalar',{'selected_table':change(lambda d:d['rows'][0].__setitem__(1,.5))},'Selected source scalar differs')
        mutated('repinned cold receipt fails independent cold identity',{'cold_receipt':change(lambda d:d.update(cold_verified=False))},'authority/measurement flag')
        def original_bin(data):
            b=bytearray(data);n=struct.unpack_from('<I',b,12)[0];b[28+n]^=1;return bytes(b)
        mutated('repinned marked original BIN prefix changed',{'marked_glb':original_bin},'Original raw BIN byte prefix changed')
        mutated('repinned foreign camera key',{'face_light_profile':change(lambda d:d.update(key_space='camera'))},'never camera-follow',source_doc=json.loads(lm.read_bytes()))
        # Actual full parent triangle order changed without changing graph
        # edges/counts/values. Re-pin both author/cold evidence along with
        # changed parent rows; native streamed witness must refuse order.
        doc=copy.deepcopy(valid);parents=paths['evaluated_parent_rows'];ar=paths['author_receipt'];cr=paths['cold_receipt'];saved={p:p.read_bytes() for p in (parents,ar,cr)}
        try:
            rr=json.loads(saved[parents]);rr[0][1]=rr[0][1][1:]+rr[0][1][:1];data=canonical(rr);parents.write_bytes(data);doc['scalar_dependencies']['evaluated_parent_rows'].update(sha256=sha(data),size_bytes=len(data))
            for role,p in [('author_receipt',ar),('cold_receipt',cr)]:
                v=json.loads(saved[p]);v['actual_l2_parent_rows_sha256']=sha(data);q=canonical(v);p.write_bytes(q);doc['scalar_dependencies'][role].update(sha256=sha(q),size_bytes=len(q))
            marker.write_bytes(canonical(doc));invoke(marker,sha(marker.read_bytes()),False,'source corner order differs');cases.append('repinned exact graph but foreign selected oriented parent row')
        finally:
            for p,v in saved.items():p.write_bytes(v)
            marker.write_bytes(canonical(valid))
        # Same-byte hardlink and group/other writable local dependency refuse.
        alias=root/'alias.json';alias.hardlink_to(paths['raw_point']);invoke(marker,ms,False,'canonical regular single-link');alias.unlink();cases.append('same-byte hardlink')
        path=paths['raw_point'];mode=path.stat().st_mode&0o777;path.chmod(0o666)
        try:invoke(marker,ms,False,'owner-local')
        finally:path.chmod(mode)
        cases.append('group/other writable external dependency')
        print(invoke(marker,ms));print(json.dumps({'actual_native_abstract_companion':True,'explicit_light':True,'negative_cases':cases,'dcc_interpolation_recomputed':False,'art_accepted':False},sort_keys=True))
if __name__=='__main__':main(*(Path(p).resolve() for p in sys.argv[1:]))
