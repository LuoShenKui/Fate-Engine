#include "native_edit_session.h"

#include <iostream>
#include <stdexcept>
#include <string_view>

namespace
{
void Check(bool ok, const char* message)
{
    if (!ok) throw std::runtime_error(message);
}
void VerifyFaceRecipe(const char* path)
{
    std::string error;auto edit=NativeEditSession::Open(path,error);
    if(!edit)throw std::runtime_error(error);
    const auto found=std::ranges::find(edit->Project().fidelity_profiles,std::string("bishoujo"),&NativeFidelityProfile::id);
    Check(found!=edit->Project().fidelity_profiles.end(),"missing Bishoujo author fixture");
    const auto index=static_cast<std::size_t>(found-edit->Project().fidelity_profiles.begin());
    Check(edit->PreviewFidelity(index),"cannot preview Bishoujo");
    const auto baseline=*edit->Project().SelectedFidelity();
    Check(baseline.face && baseline.actor_moods.size()==4,"missing real face-key moods");
    const auto mood_id=baseline.actor_moods[1].id;
    const auto before_mood=baseline.actor_moods[1].face_key;
    const auto other_mood=baseline.actor_moods[2].face_key;
    const NativeFaceKey changed{{.23F,.45F,-.93F},ActorKeySpace::Camera,std::array{1.F,.86F,.82F}};
    auto invalid=changed;invalid.direction={0.F,0.F,0.F};
    Check(!edit->PreviewFaceKey(invalid) && !edit->IsDirty() && edit->PreviewPresentationMood(mood_id),
        "invalid preview or missing mood");
    const auto effective=edit->EffectiveFaceKey();
    Check(edit->PreviewFaceKey(changed) && !edit->IsDirty() && edit->CanApplyFaceKeyPreview() &&
        !edit->PreviewPresentationMood(baseline.actor_moods[2].id),
        "preview did not remain isolated to selected mood");
    const auto play=edit->CreatePlayProject();
    Check(play.initial_presentation_mood==mood_id && play.SelectedFidelity()->actor_moods[1].face_key==changed &&
        edit->Project().SelectedFidelity()->actor_moods[1].face_key==before_mood,
        "Play preview did not isolate authored face key");
    Check(edit->ApplyFaceKeyPreview() && edit->HasFaceKeyOverride() && edit->IsDirty() &&
        edit->EffectiveFaceKey()==changed && edit->Undo() && !edit->IsDirty() &&
        edit->EffectiveFaceKey()==effective && edit->Redo() && edit->Save(error),
        "face key apply/undo/redo/save failed");
    auto cold=NativeEditSession::Open(path,error);
    Check(cold && cold->PreviewFidelity(index) && cold->PreviewPresentationMood(mood_id) && !cold->IsDirty() &&
        cold->EffectiveFaceKey()==changed && cold->Project().SelectedFidelity()->signed_preset_sha256==baseline.signed_preset_sha256 &&
        cold->Project().SelectedFidelity()->face_key==baseline.face_key &&
        cold->Project().SelectedFidelity()->actor_moods[2].face_key==other_mood &&
        cold->Project().SelectedFidelity()->actor_key_light==baseline.actor_key_light &&
        cold->Project().SelectedFidelity()->SceneKeyLight()==baseline.SceneKeyLight(),
        "cold reloaded override changed independent authored data");
    Check(cold->ClearFaceKeyOverride() && cold->EffectiveFaceKey()==effective &&
        cold->Undo() && cold->EffectiveFaceKey()==changed && cold->Redo() && cold->Save(error),
        "clear/undo/redo failed to restore signed mood");
    cold=NativeEditSession::Open(path,error);
    Check(cold && cold->PreviewFidelity(index) && cold->PreviewPresentationMood(mood_id) &&
        cold->EffectiveFaceKey()==effective && cold->Project().face_key_overrides.empty(),
        "cleared mood did not cold reload signed style");
    Check(cold->PreviewPresentationMood({}) && cold->PreviewFaceKey(changed) &&
        cold->ApplyFaceKeyPreview() && cold->Save(error),"base face key save failed");
    cold=NativeEditSession::Open(path,error);
    Check(cold && cold->PreviewFidelity(index) && cold->EffectiveFaceKey()==changed &&
        cold->Project().SelectedFidelity()->actor_moods[1].face_key==before_mood &&
        cold->ClearFaceKeyOverride() && cold->Save(error),"base face key did not stay separate or clear");
    cold=NativeEditSession::Open(path,error);
    Check(cold && cold->PreviewFidelity(index) && cold->EffectiveFaceKey()==baseline.face_key &&
        cold->Project().face_key_overrides.empty(),"base signed default not restored");
    std::cout<<"Face Recipe base/mood preview, signed default, Play, invalid, undo, redo, clear, and cold reopen passed\n";
}
void Verify(const char* path)
{
    std::string error;
    auto edit = NativeEditSession::Open(path,error);
    if (!edit) throw std::runtime_error(error);
    Check(edit->Project().character && edit->Project().fidelity_profiles.size() == 2,"missing fixture");
    const auto initial = edit->Project().SelectedFidelity()->actor_key_light;
    const auto scene = edit->Project().SelectedFidelity()->key_light;
    const auto other = edit->Project().fidelity_profiles[1].actor_key_light;
    const auto digest = edit->Project().SelectedFidelity()->signed_preset_sha256;
    const std::array<float,3> direction{1,0,0};
    Check(!edit->PreviewActorKeyLight({0,0,0}),"accepted invalid direction");
    Check(edit->PreviewActorKeyLight(direction) && !edit->IsDirty() &&
        edit->CreatePlayProject().SelectedFidelity()->actor_key_light == direction &&
        edit->Project().SelectedFidelity()->actor_key_light == initial,"preview mutated authored data");
    Check(edit->ApplyActorKeyLightPreview() && edit->IsDirty() && !edit->ActorKeyLightPreview(),
        "apply did not author Recipe light");
    Check(edit->Undo() && !edit->IsDirty() && edit->Project().SelectedFidelity()->actor_key_light == initial &&
        edit->Redo() && edit->IsDirty(),"undo/redo did not restore persisted state");
    if (!edit->Save(error)) throw std::runtime_error(error);
    auto reopened = edit->ReadReload(error);
    if (!reopened) throw std::runtime_error(error);
    Check(!reopened->IsDirty() && reopened->Project().SelectedFidelity()->actor_key_light == direction &&
        reopened->Project().SelectedFidelity()->key_light == scene &&
        reopened->Project().SelectedFidelity()->signed_preset_sha256 == digest &&
        reopened->Project().fidelity_profiles[1].actor_key_light == other,"wrong reloaded light or changed unrelated preset");
    auto play = reopened->CreatePlayProject();
    play.fidelity_profiles[0].actor_key_light.reset();
    Check(reopened->Project().SelectedFidelity()->actor_key_light == direction,"Play mutated editor");
    Check(edit->Undo() && edit->IsDirty() && edit->Save(error),"could not save undone override");
    reopened = edit->ReadReload(error);
    Check(reopened && reopened->Project().SelectedFidelity()->actor_key_light == initial &&
        reopened->Project().actor_key_light_overrides.empty(),"undo-save did not restore inherited light");
    const auto original_space=reopened->Project().SelectedFidelity()->actor_key_space;
    Check(reopened->PreviewActorKeyLight(initial.value_or(scene),ActorKeySpace::Camera) && !reopened->IsDirty() &&
        reopened->CreatePlayProject().SelectedFidelity()->actor_key_space==ActorKeySpace::Camera &&
        reopened->Project().SelectedFidelity()->actor_key_space==original_space &&
        reopened->ApplyActorKeyLightPreview() && reopened->IsDirty() &&
        reopened->Undo() && !reopened->IsDirty() &&
        reopened->Project().SelectedFidelity()->actor_key_space==original_space &&
        reopened->Redo() && reopened->Save(error),"actor-light space preview/undo/redo failed");
    auto saved_camera=reopened->ReadReload(error);
    Check(saved_camera && saved_camera->Project().SelectedFidelity()->actor_key_space==ActorKeySpace::Camera &&
        saved_camera->Project().SelectedFidelity()->SceneKeyLight()==scene &&
        saved_camera->Project().SelectedFidelity()->signed_preset_sha256==digest,
        "actor-light space did not round trip, or changed its signed preset or scene light");
    Check(reopened->Undo() && reopened->Save(error),"could not undo saved camera key");
    reopened=reopened->ReadReload(error);
    Check(reopened && reopened->Project().actor_key_light_overrides.empty() &&
        reopened->Project().SelectedFidelity()->actor_key_space==original_space,
        "undo and reload did not restore signed key space");
    const std::array<float,3> scene_edit{.3F,-1.F,.1F};
    const auto profile_id=reopened->Project().SelectedFidelity()->id;
    Check(!reopened->PreviewSceneKeyLight({0,0,0}) && !reopened->IsDirty(),
        "invalid scene direction was accepted");
    Check(reopened->PreviewSceneKeyLight(scene_edit) && !reopened->IsDirty() &&
        reopened->Project().SelectedFidelity()->SceneKeyLight()==scene &&
        reopened->CreatePlayProject().SelectedFidelity()->SceneKeyLight()==scene_edit &&
        reopened->CreatePlayProject().SelectedFidelity()->IndependentActorKeyLight()==initial.value_or(scene),
        "scene preview mutated editor or redirected the inherited actor light");
    Check(reopened->PreviewFidelity(1) && !reopened->SceneKeyLightPreview() &&
        reopened->PreviewFidelity(0) && reopened->PreviewSceneKeyLight(scene_edit) &&
        reopened->ApplySceneKeyLightPreview() && reopened->IsDirty() && !reopened->SceneKeyLightPreview() &&
        reopened->Undo() && !reopened->IsDirty() && reopened->Redo() && reopened->Save(error),
        "scene override did not survive fidelity switching, undo, redo, or save");
    reopened=reopened->ReadReload(error);
    Check(reopened && reopened->Project().scene_key_light_overrides.at(profile_id)==scene_edit &&
        reopened->Project().SelectedFidelity()->SceneKeyLight()==scene_edit &&
        reopened->Project().SelectedFidelity()->IndependentActorKeyLight()==initial.value_or(scene) &&
        reopened->Project().SelectedFidelity()->signed_preset_sha256==digest &&
        !reopened->Project().fidelity_profiles[1].scene_key_light_override,
        "wrong override, actor inheritance, signed preset, or unrelated fidelity after reopen");
    Check(reopened->ClearSceneKeyLightOverride() && reopened->Save(error),"scene reset could not be saved");
    reopened=reopened->ReadReload(error);
    Check(reopened && reopened->Project().scene_key_light_overrides.empty() &&
        reopened->Project().SelectedFidelity()->SceneKeyLight()==scene &&
        reopened->Project().SelectedFidelity()->IndependentActorKeyLight()==initial,
        "scene preset and legacy actor behavior were not restored");

    const auto base=reopened->Project().SelectedFidelity()->scene_shadows;
    const auto key=reopened->Project().SelectedFidelity()->IndependentActorKeyLight();
    const auto second=reopened->Project().fidelity_profiles[1].EffectiveSceneShadows();
    NativeSceneShadowStyle shadows{.65F,2.F,{.4F,.6F,.8F},true};
    const NativeSceneShadowStyle disabled{0.F,2.F,{.4F,.6F,.8F},true};
    auto invalid=shadows; invalid.softness_texels=4.F;
    Check(!reopened->PreviewSceneShadowStyle(invalid),"invalid shadow preview accepted");
    Check(reopened->PreviewSceneShadowStyle(shadows) && !reopened->IsDirty() &&
        reopened->Project().SelectedFidelity()->EffectiveSceneShadows()==base &&
        reopened->CreatePlayProject().SelectedFidelity()->EffectiveSceneShadows()==shadows &&
        reopened->CreatePlayProject().SelectedFidelity()->IndependentActorKeyLight()==key.value_or(scene),
        "shadow preview altered authored settings or character light");
    Check(reopened->PreviewFidelity(1) && !reopened->SceneShadowPreview() &&
        reopened->Project().SelectedFidelity()->EffectiveSceneShadows()==second &&
        reopened->PreviewFidelity(0) && reopened->PreviewSceneShadowStyle(shadows) &&
        reopened->ApplySceneShadowPreview() && reopened->IsDirty() &&
        reopened->Undo() && !reopened->IsDirty() && reopened->Redo() && reopened->Save(error),
        "shadow profile switching, undo, redo, or save failed");
    reopened=reopened->ReadReload(error);
    Check(reopened && reopened->Project().scene_shadow_overrides.at(profile_id)==shadows &&
        reopened->Project().SelectedFidelity()->signed_preset_sha256==digest &&
        reopened->Project().SelectedFidelity()->scene_shadows==base &&
        reopened->Project().SelectedFidelity()->EffectiveSceneShadows()==shadows &&
        reopened->Project().fidelity_profiles[1].EffectiveSceneShadows()==second,
        "shadow override changed signed preset or another style");
    Check(reopened->PreviewSceneShadowStyle(disabled) && reopened->ApplySceneShadowPreview() &&
        reopened->Save(error),"explicit zero shadow override failed");
    auto cold=reopened->ReadReload(error);
    Check(cold && cold->Project().SelectedFidelity()->EffectiveSceneShadows()==disabled &&
        cold->Project().SelectedFidelity()->scene_shadow_override==disabled,
        "zero override was confused with inheritance");
    Check(cold->ClearSceneShadowOverride() && cold->Undo() &&
        cold->Project().SelectedFidelity()->EffectiveSceneShadows()==disabled &&
        cold->Redo() && cold->Save(error),"restore preset undo/redo/save failed");
    cold=cold->ReadReload(error);
    Check(cold && cold->Project().scene_shadow_overrides.empty() &&
        cold->Project().SelectedFidelity()->EffectiveSceneShadows()==base &&
        cold->Project().SelectedFidelity()->IndependentActorKeyLight()==key,
        "reset did not restore inherited style and actor light");

}
void VerifySignedShadow(const char* path)
{
    std::string error;
    auto edit=NativeEditSession::Open(path,error);
    if (!edit) throw std::runtime_error(error);
    const auto baseline=*edit->Project().SelectedFidelity();
    if (!baseline.scene_moods.empty())
    {
        const auto id=baseline.actor_moods.front().id;
        Check(!edit->PreviewPresentationMood("unknown") && edit->PreviewPresentationMood(id) &&
            !edit->IsDirty() && edit->Project().initial_presentation_mood.empty() &&
            edit->CreatePlayProject().initial_presentation_mood==id &&
            !edit->PreviewSceneKeyLight({1,1,1}) &&
            edit->PreviewFidelity(1) && edit->PresentationMoodPreview().empty() &&
            edit->PreviewFidelity(0) && edit->PreviewSceneKeyLight({1,1,1}) &&
            !edit->PreviewPresentationMood(id),"mood preview did not remain isolated");
        edit->ResetSceneKeyLightPreview();
        Check(edit->PreviewPresentationMood(id) && edit->PreviewPresentationMood({}),
            "mood base reset failed");
    }
    Check(baseline.scene_shadows && baseline.scene_shadows->actor_cast &&
        edit->Project().fidelity_profiles.size()==3,"expected signed three-style street");
    const auto second=edit->Project().fidelity_profiles[1];
    const auto third=edit->Project().fidelity_profiles[2];
    const NativeSceneShadowStyle disabled{0.F,1.F,{.6F,.7F,.8F},false};
    const NativeSceneShadowStyle custom{.52F,2.2F,{.38F,.50F,.72F},true};
    Check(edit->PreviewSceneShadowStyle(disabled) && edit->ApplySceneShadowPreview() &&
        edit->Save(error),"explicit disable failed against nonzero signed preset");
    auto cold=edit->ReadReload(error);
    Check(cold && cold->Project().SelectedFidelity()->EffectiveSceneShadows()==disabled &&
        cold->Project().SelectedFidelity()->scene_shadows==baseline.scene_shadows,
        "signed preset got overwritten by zero");
    Check(cold->ClearSceneShadowOverride() &&
        cold->Project().SelectedFidelity()->EffectiveSceneShadows()==baseline.scene_shadows &&
        cold->Undo() && cold->Project().SelectedFidelity()->EffectiveSceneShadows()==disabled &&
        cold->Redo() && cold->Save(error),"restore signed style failed");
    Check(cold->PreviewSceneShadowStyle(custom) && cold->ApplySceneShadowPreview() &&
        cold->PreviewFidelity(1) && cold->PreviewSceneShadowStyle(disabled) &&
        cold->ApplySceneShadowPreview() && cold->PreviewFidelity(2) &&
        cold->Project().SelectedFidelity()->EffectiveSceneShadows()==third.EffectiveSceneShadows() &&
        cold->Undo() && cold->Project().fidelity_profiles[1].EffectiveSceneShadows()==second.EffectiveSceneShadows() &&
        cold->Redo() && cold->Save(error),"multi-profile override or undo targeting failed");
    cold=NativeEditSession::Open(path,error);
    Check(cold && cold->Project().SelectedFidelity()->EffectiveSceneShadows()==custom &&
        cold->Project().fidelity_profiles[1].EffectiveSceneShadows()==disabled &&
        cold->Project().fidelity_profiles[2].EffectiveSceneShadows()==third.EffectiveSceneShadows() &&
        cold->Project().SelectedFidelity()->IndependentActorKeyLight()==baseline.IndependentActorKeyLight() &&
        cold->Project().SelectedFidelity()->signed_preset_sha256==baseline.signed_preset_sha256,
        "cold reopen did not preserve custom and disabled styles independently");
    std::cout << "Signed street three-profile save / disable / restore / undo / cold-open passed\n";

}
}

int main(int argc, char** argv)
{
    try
    {
        if(argc==3 && std::string_view(argv[1])=="--face-key"){VerifyFaceRecipe(argv[2]);return 0;}
        if (argc==3 && std::string_view(argv[1])=="--signed-shadow") { VerifySignedShadow(argv[2]); return 0; }
        Check(argc == 2,"expected staged project");
        Verify(argv[1]);
        VerifyFaceRecipe(argv[1]);
        std::cout << "Recipe character and scene light isolation, preview, apply, undo/redo, reload and Play isolation passed\n";
        return 0;
    }
    catch (const std::exception& error)
    {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
