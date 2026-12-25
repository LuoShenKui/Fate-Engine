#include "native_edit_session.h"
#include "native_project_files.h"
#include <json.hpp>

#include <algorithm>
#include <filesystem>
#include <iostream>
#include <limits>
#include <stdexcept>

namespace fs=std::filesystem;
// Test-only production fixture: use the same transactional API as the native
// inspector to author the selected painted candidate on a disposable Project.
int apply_painted(const char* path)
{
    std::string error;
    auto editor=NativeEditSession::Open(path,error);
    if (!editor || !editor->Project().character) return 10;
    const std::string name="F00_000_Hair_00_HAIR_01";
    using Style=NativeEditSession::HairBandStyle;
    const Style expected{{.68F,.22F,.04F,.38F},.2F,{.14F,.24F,.38F}};
    const Style painted{{.68F,.24F,.025F,.50F},0.F,{.12F,.22F,.34F}};
    const auto& slots=editor->Project().character->materials;
    const auto it=std::ranges::find(slots,name,&CharacterMaterial::name);
    if (it==slots.end() || NativeEditSession::CurrentHairBandStyle(*it)!=expected || !it->hair_image)
        return 11;
    const auto next=editor->ConfigureCharacterHairStyle(name,painted,error);
    const auto read=NativeEditSession::Open(path,error);
    if (!next || !read || !read->Project().character) {std::cerr<<error<<'\n';return 12;}
    const auto& out=read->Project().character->materials;
    if (out.size()!=slots.size() || read->Project().character_runtime_sha256!=editor->Project().character_runtime_sha256 ||
        read->Project().character_motion_sha256!=editor->Project().character_motion_sha256 ||
        read->Project().scene_runtime_sha256!=editor->Project().scene_runtime_sha256) return 13;
    for (std::size_t i=0;i<slots.size();++i)
    {
        const auto& a=slots[i];const auto& b=out[i];
        if (a.name!=b.name || a.base_color!=b.base_color || a.base_texture!=b.base_texture ||
            a.hair_image!=b.hair_image || a.alpha!=b.alpha || a.face_layer!=b.face_layer) return 14;
        if (NativeEditSession::CurrentHairBandStyle(b)!=(a.name==name ? painted : NativeEditSession::CurrentHairBandStyle(a)))
            return 15;
    }
    std::cout << "Painted candidate authored by NativeEditSession; saved profile SHA "
              <<read->Project().character_material_sha256<<'\n';
    return 0;
}
int main(int argc,char** argv)
{
    if (argc==3 && std::string_view(argv[2])=="--apply-painted") return apply_painted(argv[1]);
    if (argc!=2) return 1;
    const auto path=fs::u8path(argv[1]),dir=path.parent_path();
    const auto profile=dir/"shino_material_profile.json", recipe=dir/"navigation.recipe.json";
    const auto asset=dir/"actor.vrm", manifest=dir/"actor.asset.json";
    const auto profile_bytes=ReadNativeSourceFile(profile),recipe_bytes=ReadNativeSourceFile(recipe);
    const auto asset_bytes=ReadNativeSourceFile(asset),manifest_bytes=ReadNativeSourceFile(manifest);
    const auto descriptor=ReadNativeSourceFile(path);
    const auto original_sources=[&] {
        return ReadNativeSourceFile(profile)==profile_bytes && ReadNativeSourceFile(recipe)==recipe_bytes &&
            ReadNativeSourceFile(asset)==asset_bytes && ReadNativeSourceFile(manifest)==manifest_bytes;
    };
    const auto revisions=[&] {
        unsigned total=0;
        for (const auto& item:fs::directory_iterator(dir))
            total+=item.path().filename().string().starts_with("hair-style-");
        return total;
    };
    std::string error;
    auto edit=NativeEditSession::Open(argv[1],error);
    if (!edit || !edit->Project().character || !original_sources()) return 2;
    const std::string name="F00_000_Hair_00_HAIR_01";
    const auto get=[&](const NativeProject& p) -> const CharacterMaterial& {
        const auto& m=p.character->materials;
        const auto x=std::ranges::find(m,name,&CharacterMaterial::name);
        if (x==m.end()) throw std::runtime_error("Missing actual Shino hair slot");
        return *x;
    };
    const auto& start=get(edit->Project());
    if (!start.hair_image || start.semantic!="Hair") return 3;
    const auto original=NativeEditSession::CurrentHairBandStyle(start);
    using Style=NativeEditSession::HairBandStyle;
    const Style painted{{.70F,.23F,.025F,.35F},.12F,{.12F,.20F,.32F},true};
    const auto reject=[&](std::string_view slot,const Style& style,
                         const NativeEditSession::DescriptorPreflight& prepare={}) {
        const auto result=edit->ConfigureCharacterHairStyle(slot,style,error,prepare);
        return !result && !error.empty() && revisions()==0 && original_sources() &&
            ReadNativeSourceFile(path)==descriptor;
    };
    auto zero=painted;zero.band[1]=0.F;
    auto soft=painted;soft.band[2]=.5F;
    auto nan=painted;nan.view_response=std::numeric_limits<float>::quiet_NaN();
    auto tint=painted;tint.tint[2]=1.1F;
    if (!reject("missing",painted) || !reject("F00_000_00_Face_00_SKIN",painted) ||
        !reject(name,zero) || !reject(name,soft) || !reject(name,nan) ||
        !reject(name,tint) || !reject(name,original) ||
        !reject(name,painted,[](const NativeProject&,std::string& e){e="GPU preflight refused";return false;})) return 4;
    const auto next=edit->ConfigureCharacterHairStyle(name,painted,error);
    const auto reopened=NativeEditSession::Open(argv[1],error);
    if (!next || !reopened || revisions()!=1 || !original_sources()) return 5;
    const auto& changed=get(reopened->Project());
    if (NativeEditSession::CurrentHairBandStyle(changed)!=painted || changed.hair_image!=start.hair_image ||
        changed.base_color!=start.base_color || changed.base_texture!=start.base_texture ||
        changed.alpha!=start.alpha || changed.alpha_cutoff!=start.alpha_cutoff ||
        changed.face_layer!=start.face_layer || changed.hair_cutout_mips!=start.hair_cutout_mips ||
        reopened->Project().character_runtime_sha256!=edit->Project().character_runtime_sha256 ||
        reopened->Project().character_motion_sha256!=edit->Project().character_motion_sha256 ||
        reopened->Project().scene_runtime_sha256!=edit->Project().scene_runtime_sha256) return 6;
    const auto& a=edit->Project().character->materials;
    const auto& b=reopened->Project().character->materials;
    if (a.size()!=b.size()) return 7;
    for (std::size_t i=0;i<a.size();++i)
        if (a[i].name!=name && (a[i].name!=b[i].name ||
            NativeEditSession::CurrentHairBandStyle(a[i])!=NativeEditSession::CurrentHairBandStyle(b[i]) ||
            a[i].hair_image!=b[i].hair_image || a[i].base_color!=b[i].base_color)) return 7;
    const auto restored=reopened->ConfigureCharacterHairStyle(name,original,error);
    const auto restored_read=NativeEditSession::Open(argv[1],error);
    if (!restored || !restored_read || revisions()!=2 || !original_sources() ||
        NativeEditSession::CurrentHairBandStyle(get(restored_read->Project()))!=original ||
        get(restored_read->Project()).hair_image!=start.hair_image) return 8;
    // A checkbox-only edit must retain the existing concise numeric JSON
    // and all other material fields, not round-trip them through float32.
    auto before_mask=nlohmann::ordered_json::parse(ReadNativeSourceFile(path));
    const auto selected_profile=dir/before_mask.at("character").at("material_profile").at("path").get<std::string>();
    auto before_mask_profile=nlohmann::ordered_json::parse(ReadNativeSourceFile(selected_profile));
    auto mips_only=original;mips_only.mask_mips=!original.mask_mips;
    auto mips_save=restored_read->ConfigureCharacterHairStyle(name,mips_only,error);
    if (!mips_save) return 9;
    auto after_mask=nlohmann::ordered_json::parse(ReadNativeSourceFile(path));
    const auto after_profile=dir/after_mask.at("character").at("material_profile").at("path").get<std::string>();
    auto after_mask_profile=nlohmann::ordered_json::parse(ReadNativeSourceFile(after_profile));
    auto& mask=after_mask_profile.at("materials").at(name).at("hair_band");
    if (mips_only.mask_mips) { if (!mask.at("mask_mips").get<bool>()) return 16;mask.erase("mask_mips"); }
    else mask["mask_mips"]=true;
    if (after_mask_profile!=before_mask_profile || !original_sources()) return 17;
    auto mask_cold=NativeEditSession::Open(argv[1],error);
    if (!mask_cold || NativeEditSession::CurrentHairBandStyle(get(mask_cold->Project()))!=mips_only ||
        !mask_cold->ConfigureCharacterHairStyle(name,original,error) ||
        ReadNativeSourceFile(path)!=before_mask.dump(2)+'\n' || !original_sources()) return 18;
    std::cout << "Painted hair band authoring saved, reopened and restored; signed image, alpha, assets and other slots unchanged.\n";
}
