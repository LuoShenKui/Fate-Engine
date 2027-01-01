"""Synthetic pure schema test, no actual private/user reference data."""
import copy,sys,json
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/"authoring/character/studio"))
import prepare_private_midface_guide_only as G

def fixture():
    h="a"*64
    d={"kind":G.KIND,"privacy":"synthetic","artist_acceptance":False,"mesh_generated":False,"blender_executed":False,"asset_signed":False,"method":"synthetic","input_pins_sha256":{k:h for k in ("workfile","registration_manifest","registration_receipt","workfile_proof")},"guide_image_sha256":{v:h for v in G.VIEWS},"coordinate_frame":{"unit":"millimetres in exact registered Blender world","axes":"+X image-right front; -Y forward; +Z up","menton_world_mm":[0,0,0],"outer_hair_crown_z_mm":200,"scale_basis":"synthetic","projection":"synthetic","limitation":"synthetic"},"curves":[],"landmarks":{},"manual_projection_review":[],"limitations":["synthetic"]}
    for side in G.SIDES:
        s=1 if side=="positive_x"else -1
        for role,n in G.ROLES.items():
            p=[[s*(1+i),0,100]for i in range(n)]
            if role in ("aperture_upper","aperture_lower"):
                for i in range(1,n-1):p[i][2]+=1 if role=="aperture_upper"else -1
                d["landmarks"][side+"_manual_medial_canthus_mm"]=p[0].copy();d["landmarks"][side+"_manual_lateral_canthus_mm"]=p[-1].copy()
            if role=="nasal_sidewall_to_cheek":p=[[s,0,100-i]for i in range(n)]
            row={"id":side+"_"+role,"side":side,"intent":"synthetic","point_order":"superior_to_inferior"if role=="nasal_sidewall_to_cheek"else"medial_to_lateral","suggested_curve_type":"manual_editable_open_Bezier_INTERPOLATING_stations_not_handles","points_world_mm":p,"normalized_editor_note":"synthetic","projected_reference_pixels":{v:[[i,i]for i in range(n)]for v in G.VIEWS}}
            d["curves"].append(row)
            if side=="positive_x"and role in ("aperture_upper","aperture_lower"):
                for v in G.VIEWS:
                    r=row["projected_reference_pixels"][v];t=[r[0],r[len(r)//2],r[-1]]
                    d["manual_projection_review"].append({"curve_id":row["id"],"view":v,"approx_manual_visual_anchors_px":copy.deepcopy(t),"projected_station_triplet_px":copy.deepcopy(t),"difference_px":[[0,0]]*3,"max_abs_component_px":0,"note":"synthetic"})
    return d
def main():
    doc=fixture();r,a,t=G.validate(doc);assert len(r)==12 and sum(len(x["points_world_mm"])for x in r)==72 and G.close(list(G.frame(a,t)[0]),[0,0,.1],1e-12) and abs(G.frame(a,t)[1]-.37)<1e-12
    neg=[]
    def reject(fn,name):
        d=copy.deepcopy(doc);fn(d)
        try:G.validate(d)
        except (ValueError,KeyError,TypeError,IndexError):neg.append(name)
        else:raise AssertionError(name)
    reject(lambda d:d.update(artist_acceptance=True),"approval")
    reject(lambda d:d["coordinate_frame"].update(axes="bad"),"axis")
    reject(lambda d:d["coordinate_frame"].update(outer_hair_crown_z_mm=0),"degenerate frame")
    reject(lambda d:d["curves"].pop(),"missing path")
    reject(lambda d:d["curves"][0]["points_world_mm"].pop(),"missing station")
    reject(lambda d:d["curves"][0]["points_world_mm"][0].__setitem__(1,float("nan")),"nonfinite")
    reject(lambda d:d["curves"][8]["points_world_mm"][1].__setitem__(2,100.25),"mirror")
    def order(d):p=d["curves"][2]["points_world_mm"];p[1],p[2]=p[2],p[1]
    reject(order,"order")
    def dup(d):p=d["curves"][2]["points_world_mm"];p[2]=p[1].copy()
    reject(dup,"duplicate")
    reject(lambda d:d["landmarks"].update(positive_x_manual_medial_canthus_mm=[2,0,100]),"canthus")
    reject(lambda d:d["manual_projection_review"][0]["difference_px"][0].__setitem__(0,50),"historical arithmetic")
    reject(lambda d:d["input_pins_sha256"].update(workfile="invalid"),"historical pin")
    reject(lambda d:d["manual_projection_review"].pop(),"historical review")
    print(json.dumps({"synthetic_positive":True,"negative_count":len(neg),"negatives":neg,"actual_blender":False,"private_data_in_fixture":False}))
if __name__=="__main__":main()
