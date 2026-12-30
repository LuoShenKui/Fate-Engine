"""Synthetic reviewed orbit cloth/hand aggregation sensitivity only."""
from pathlib import Path
import sys
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/"authoring/character"))
from verify_reviewed_fullrun_orbit import cloth_metrics,hand_metrics
from run_reviewed_fullrun_technical_diagnostic import observed_original_hand

def need(ok,why):
    if not ok:raise RuntimeError(why)

def reject(func,why):
    try:func()
    except ValueError as e:need(why in str(e),str(e))
    else:raise RuntimeError("malformed actual audit accepted")

def main():
    cloth=[f"StreetJoltCloth,{i},{2*(i+1)},{int(i%5==0)},0.0004,0.1,0.4,0.001,0.4,0,64" for i in range(168)]
    contact=[f"StreetGarmentContact,{i},8,0,7,.005,2"for i in range(168)]
    need(cloth_metrics(cloth+contact)["existing_cloth_contact_limits_pass"],"original cloth limits synthetic positive")
    bad=list(cloth);bad[31]=bad[31].replace(",0.4,0.001",",0.5,0.001")
    need(not cloth_metrics(bad+contact)["existing_cloth_contact_limits_pass"],"strict original cage strain equality must reject")
    bad=list(contact);bad[12]="StreetGarmentContact,12,8,1,7,.005,2"
    need(not cloth_metrics(cloth+bad)["existing_cloth_contact_limits_pass"],"garment residual did not reject")
    reject(lambda:cloth_metrics(cloth[:-1]+contact),"bad StreetJoltCloth rows")
    # Actual original tags require bilateral per-slot geometric measurements;
    # absent original evidence is unknown, including legacy VRM-only tags.
    need(hand_metrics([])["hand_contact_pass"]is None,"absent original hand evidence invented pass")
    need(hand_metrics(["StreetHandGarmentContact,0,0,200,0","HandGarmentSurfaceAudit,168,0,1"])["hand_contact_pass"]is None,
         "wrong rig legacy hand evidence accepted")
    hand=[f"OriginalHandGarmentContact,{i},{s},0,{200+s},0"for i in range(168)for s in (0,1)]
    summary=["OriginalHandGarmentAuditSummary,168,336,0,1,1"]
    need(hand_metrics(hand+summary)["hand_contact_pass"],"bilateral original positive")
    reject(lambda:hand_metrics(hand[:-1]+summary),"incomplete")
    wrong=list(hand);wrong[67]=wrong[67].replace(",201,0",",0,0")
    reject(lambda:hand_metrics(wrong+summary),"invalid actual original hand")
    wrong=list(hand);wrong[67]=wrong[67].replace(",201,0",",201,4")
    need(not hand_metrics(wrong+["OriginalHandGarmentAuditSummary,168,336,4,1,0"])["hand_contact_pass"],"actual hand residual did not reject")
    reject(lambda:hand_metrics(wrong+summary),"summary inconsistent")
    empty=observed_original_hand([])
    need(empty["observed_peak_pairs"] is None and empty["fully_observed_expected_bilateral_frames"]==0,"partial absent hand observation fabricated clear")
    sample=observed_original_hand(hand[:8]+["OriginalHandGarmentContact,4,0,0,200,4", "OriginalHandGarmentContact,4,0,0,200,4", "OriginalHandGarmentContact,4,1,0,0,0"])
    need(sample["first_actual_contact"]["frame"]==4 and sample["observed_peak_pairs"]==4 and sample["distinct_observed_frames"]==5 and sample["fully_observed_expected_bilateral_frames"]==4 and sample["duplicate_frame_side_slot_rows"]==1 and sample["invalid_rows"]==1 and sample["observed_only_not_acceptance"],"partial hand evidence lost/overstated")
    print("Synthetic reviewed orbit aggregation: original cloth limits and complete bilateral original hand slot measurement PASS; missing/VRM-only hand unknown; invalid coverage, genuine garment/hand contact and strain rejected. No native fullrun acceptance.")

if __name__=="__main__":main()
