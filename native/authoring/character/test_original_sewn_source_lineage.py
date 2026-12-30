"""Actual source-witness lineage regressions on explicit private A05 input.
No native exports or art admission. Deliberate mutations happen in memory only.
"""
import copy,json,sys
from pathlib import Path
from verify_original_sewn_source_lineage import inspect_source

def main(source,study,cage,witness,profile,required):
    source,study,cage,witness,profile,required=map(Path,(source,study,cage,witness,profile,required))
    inputs=[source,study/'sewn-study-receipt.json',witness,cage,study/'extended-pose-review.json',study/'physical-contact-source.json',profile,required]
    before=[p.read_bytes()for p in inputs];raw=before[0];r,w,c,p,physical,m=map(json.loads,before[1:7]);req=before[7]
    positive,_=inspect_source(raw,r,w,c,p,physical,m,req)
    assert positive['source_lower_contact_triangles_retained'] and positive['source_lower_contact_triangle_count']==1280 and positive['required_lower_contact_triangle_count']==1792 and not positive['source_matches_required_physical_lower_corners'] and positive['protected_original_eye_incident_triangles']==116 and not positive['native_admission'] and not positive['actual_export_verified']
    def reject(fn,reason):
        rr,ww,cc,pp,phy,mat=map(copy.deepcopy,(r,w,c,p,physical,m));fn(rr,ww,cc,pp,phy,mat)
        try:inspect_source(raw,rr,ww,cc,pp,phy,mat,req)
        except ValueError as e:assert reason in str(e),str(e)
        else:raise AssertionError('Unexpected admission: '+reason)
    reject(lambda r,w,*_:w['roles']['neck']['shape_keys'].append('FATE_EXP_Smile'),'two explicit static companion targets')
    reject(lambda r,w,*_:w['roles']['head']['global_vertex_ids'].__setitem__(0,w['roles']['head']['global_vertex_ids'][1]),'local→canonical lineage')
    reject(lambda r,w,*_:w['roles']['head']['triangles'][0][0]['uv'].__setitem__(0,.123),'Original retained UV')
    reject(lambda r,w,*_:r['source_provenance'][0]['source_vertices'].append(99999),'source provenance')
    reject(lambda r,w,*_:r['source_retained_triangles']['body'].pop(),'triangle partition')
    reject(lambda r,w,*_:r['explicit_seams'][0]['vertices'][0]['semantic_vertices'].__setitem__('neck',99999),'local ownership')
    reject(lambda r,w,*_:r['explicit_seams'][0]['vertices'][0]['morph_deltas']['FATE_ID_ChinLength'].__setitem__(2,.01),'morph rows altered')
    reject(lambda r,w,*_:r['explicit_seams'][0]['vertices'][0]['normal'].__setitem__(0,.9),'seam normal quantization')
    reject(lambda r,w,c,p,physical,*_:physical.__setitem__('actual_source_body_geometry_sha256','0'*64),'closed physical source geometry hash')
    assert [p.read_bytes()for p in inputs]==before
    print('Actual A05 original source witness verified: 1 exact source positive, 9 in-memory provenance/role/UV/partition/seam/physical-reference negatives; V03 physical closure explicitly NOT equivalent, no native/export/visual acceptance.')
if __name__=='__main__':main(*sys.argv[1:])
