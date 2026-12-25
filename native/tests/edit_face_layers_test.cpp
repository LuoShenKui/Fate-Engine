#include "native_edit_session.h"
#include "native_project_files.h"
#include <json.hpp>

#include <algorithm>
#include <filesystem>
#include <iostream>
#include <limits>

namespace fs=std::filesystem;
int main(int argc,char** argv)
{
    if (argc!=2) return 1;
    std::string error;
    const auto path=fs::u8path(argv[1]);
    const auto dir=path.parent_path();
    const auto old_profile=dir/"legacy.material.json", recipe=dir/"navigation.recipe.json";
    const auto project_bytes=ReadNativeSourceFile(path), recipe_bytes=ReadNativeSourceFile(recipe);
    const auto old_bytes=ReadNativeSourceFile(old_profile);
    const auto count=[&] {
        unsigned count=0;
        for (const auto& entry : fs::directory_iterator(dir))
            count+=entry.path().filename().string().starts_with("face-roles-");
        return count;
    };
    const auto untouched=[&] {
        return ReadNativeSourceFile(path)==project_bytes && ReadNativeSourceFile(recipe)==recipe_bytes &&
            ReadNativeSourceFile(old_profile)==old_bytes && count()==0;
    };
    auto edit=NativeEditSession::Open(argv[1],error);
    if (!edit || !edit->Project().character || !untouched()) {std::cerr<<error<<'\n';return 2;}
    using Selection=NativeEditSession::FaceLayerSelection;
    const Selection valid{{"F00_000_Hair_00_HAIR_01"},{"F00_000_00_FaceBrow_00_FACE"}};
    const auto refuse=[&](const Selection& selection,std::string_view expected,
                          const NativeEditSession::DescriptorPreflight& preflight={}) {
        const auto next=edit->ConfigureCharacterFaceLayers(selection,error,preflight);
        const auto ok=!next && error.find(expected)!=std::string::npos && untouched();
        std::cout << error << ", rollback=" << ok << '\n';
        return ok;
    };
    if (!refuse({valid.bangs,{}},"both") ||
        !refuse({valid.bangs,valid.bangs},"duplicate") ||
        !refuse({{"nonexistent"},valid.lines},"Unknown") ||
        !refuse({{"F00_000_00_Face_00_SKIN"},valid.lines},"Invalid face layering role") ||
        !refuse(valid,"renderer preflight refused",[](const NativeProject&,std::string& s){
            s="renderer preflight refused";return false;
        })) return 3;

    const auto next=edit->ConfigureCharacterFaceLayers(valid,error);
    const auto reload=NativeEditSession::Open(argv[1],error);
    const auto total=[](const NativeProject& p,FaceLayerRole role) {
        return std::ranges::count(p.character->materials,role,&CharacterMaterial::face_layer);
    };
    if (!next || !reload || !reload->Project().character ||
        next->Project().character_material_sha256!=reload->Project().character_material_sha256 ||
        next->Project().character_material_sha256==edit->Project().character_material_sha256 ||
        next->Project().character_runtime_sha256!=edit->Project().character_runtime_sha256 ||
        next->Project().character_motion_sha256!=edit->Project().character_motion_sha256 ||
        next->Project().scene_runtime_sha256!=edit->Project().scene_runtime_sha256 ||
        ReadNativeSourceFile(recipe)!=recipe_bytes || ReadNativeSourceFile(old_profile)!=old_bytes || count()!=1 ||
        total(reload->Project(),FaceLayerRole::BangsOccluder)!=1 || total(reload->Project(),FaceLayerRole::RevealLine)!=1)
    {
        std::cerr<<error<<'\n';return 4;
    }
    auto cleared=reload->ConfigureCharacterFaceLayers({},error);
    if (!cleared || total(cleared->Project(),FaceLayerRole::BangsOccluder)!=0 ||
        total(cleared->Project(),FaceLayerRole::RevealLine)!=0 ||
        ReadNativeSourceFile(recipe)!=recipe_bytes || ReadNativeSourceFile(old_profile)!=old_bytes || count()!=2)
    {
        std::cerr<<error<<'\n';return 5;
    }
    std::cout << "Face-layer role revision written, reopened, then cleared without replacing original assets.\n";

    const auto name=valid.lines.front();
    const auto get_slot=[&](const NativeProject& project) -> const CharacterMaterial& {
        const auto& materials=project.character->materials;
        const auto it=std::ranges::find(materials,name,&CharacterMaterial::name);
        if (it==materials.end()) throw std::runtime_error("Missing selected slot");
        return *it;
    };
    const auto base=get_slot(cleared->Project()).base_color;
    const auto preserved_descriptor=ReadNativeSourceFile(path);
    const auto colors=[&] {
        unsigned count=0;
        for (const auto& entry:fs::directory_iterator(dir))
            count+=entry.path().filename().string().starts_with("base-color-");
        return count;
    };
    const std::array<float,3> ink{.028F,.024F,.040F};
    const auto reject_color=[&](std::string_view slot,std::optional<std::array<float,3>> rgb,
                                const NativeEditSession::DescriptorPreflight& preflight={}) {
        auto result=cleared->ConfigureCharacterBaseColor(slot,rgb,error,preflight);
        return !result && !error.empty() && colors()==0 && ReadNativeSourceFile(path)==preserved_descriptor;
    };
    if (!reject_color("missing",ink) || !reject_color(name,std::array{-.1F,.3F,.4F}) ||
        !reject_color(name,std::array{.2F,1.1F,.4F}) ||
        !reject_color(name,std::array{.2F,std::numeric_limits<float>::quiet_NaN(),.4F}) ||
        !reject_color(name,ink,[](const NativeProject&,std::string& e){e="GPU preflight refused";return false;}))
        return 6;
    const auto recolored=cleared->ConfigureCharacterBaseColor(name,ink,error);
    const auto color_reload=NativeEditSession::Open(argv[1],error);
    if (!recolored || !color_reload || colors()!=1 ||
        get_slot(color_reload->Project()).authored_base_rgb!=ink ||
        get_slot(color_reload->Project()).base_color!=std::array{ink[0],ink[1],ink[2],base[3]} ||
        color_reload->Project().character_runtime_sha256!=cleared->Project().character_runtime_sha256 ||
        color_reload->Project().character_motion_sha256!=cleared->Project().character_motion_sha256 ||
        color_reload->Project().scene_runtime_sha256!=cleared->Project().scene_runtime_sha256 ||
        ReadNativeSourceFile(recipe)!=recipe_bytes || ReadNativeSourceFile(old_profile)!=old_bytes)
        return 7;
    const auto& before_slots=cleared->Project().character->materials;
    const auto& after_slots=color_reload->Project().character->materials;
    if (before_slots.size()!=after_slots.size()) return 8;
    for (std::size_t i=0;i<before_slots.size();++i)
        if (before_slots[i].name!=name &&
            (before_slots[i].base_color!=after_slots[i].base_color ||
             before_slots[i].authored_base_rgb!=after_slots[i].authored_base_rgb)) return 8;
    const auto restored=color_reload->ConfigureCharacterBaseColor(name,std::nullopt,error);
    if (!restored || colors()!=2 || get_slot(restored->Project()).authored_base_rgb ||
        get_slot(restored->Project()).base_color!=base ||
        restored->Project().character_runtime_sha256!=cleared->Project().character_runtime_sha256 ||
        ReadNativeSourceFile(recipe)!=recipe_bytes || ReadNativeSourceFile(old_profile)!=old_bytes)
        return 9;
    std::cout << "Signed material color override saved, reopened and cleared; asset, alpha and other material slots preserved.\n";

    // Actual paired hair-tone workflow: two independent revisions must compose,
    // not re-read the imported profile and silently discard the first slot.
    const std::string back="F00_000_HairBack_00_HAIR", front="F00_000_Hair_00_HAIR_01";
    const std::array<float,3> hair_rgb{.065F,.088F,.145F};
    const auto& original_slots=restored->Project().character->materials;
    const auto lookup=[&](const NativeProject& project,const std::string& slot) -> const CharacterMaterial& {
        const auto& materials=project.character->materials;
        const auto it=std::ranges::find(materials,slot,&CharacterMaterial::name);
        if(it==materials.end())throw std::runtime_error("Missing paired hair slot");
        return *it;
    };
    const auto same_unedited=[&](const NativeProject& project,const bool back_override,const bool front_override) {
        const auto& materials=project.character->materials;
        if(materials.size()!=original_slots.size())return false;
        for(std::size_t i=0;i<materials.size();++i)
        {
            const auto& a=original_slots[i];const auto& b=materials[i];
            const bool override=(a.name==back&&back_override)||(a.name==front&&front_override);
            auto color=a.base_color;
            if(override)std::copy(hair_rgb.begin(),hair_rgb.end(),color.begin());
            if(a.name!=b.name||b.base_color!=color||
                b.authored_base_rgb!=(override?std::optional{hair_rgb}:a.authored_base_rgb)||
                a.base_texture!=b.base_texture||a.base_texcoord!=b.base_texcoord||
                a.alpha!=b.alpha||a.alpha_cutoff!=b.alpha_cutoff||
                a.semantic!=b.semantic||a.region!=b.region||a.eye_catchlight!=b.eye_catchlight||
                a.hair_image!=b.hair_image||a.hair_band!=b.hair_band||
                a.hair_highlight_tint!=b.hair_highlight_tint||a.hair_view_response!=b.hair_view_response||
                a.hair_cutout_mips!=b.hair_cutout_mips||a.hair_mask_mips!=b.hair_mask_mips||
                a.face_layer!=b.face_layer||a.outline_width_scale!=b.outline_width_scale||
                a.use_outline_vertex_alpha!=b.use_outline_vertex_alpha)return false;
        }
        return project.character_runtime_sha256==restored->Project().character_runtime_sha256&&
            project.character_motion_sha256==restored->Project().character_motion_sha256&&
            project.scene_runtime_sha256==restored->Project().scene_runtime_sha256&&
            ReadNativeSourceFile(recipe)==recipe_bytes&&ReadNativeSourceFile(old_profile)==old_bytes;
    };
    if(lookup(restored->Project(),back).semantic!="Hair"||lookup(restored->Project(),front).semantic!="Hair")return 10;
    auto back_edit=restored->ConfigureCharacterBaseColor(back,hair_rgb,error);
    auto back_reload=NativeEditSession::Open(argv[1],error);
    if(!back_edit||!back_reload||!same_unedited(back_reload->Project(),true,false))return 11;
    const auto first_revision=ReadNativeSourceFile(path);
    if(back_reload->ConfigureCharacterBaseColor(front,hair_rgb,error,[](const NativeProject&,std::string& e){
        e="second color preflight refused";return false;})||ReadNativeSourceFile(path)!=first_revision)return 12;
    auto both=back_reload->ConfigureCharacterBaseColor(front,hair_rgb,error);
    auto both_reload=NativeEditSession::Open(argv[1],error);
    if(!both||!both_reload||!same_unedited(both_reload->Project(),true,true))return 13;
    auto front_only=both_reload->ConfigureCharacterBaseColor(back,std::nullopt,error);
    auto front_reload=NativeEditSession::Open(argv[1],error);
    if(!front_only||!front_reload||!same_unedited(front_reload->Project(),false,true))return 14;
    auto neither=front_reload->ConfigureCharacterBaseColor(front,std::nullopt,error);
    auto final_reload=NativeEditSession::Open(argv[1],error);
    if(!neither||!final_reload||!same_unedited(final_reload->Project(),false,false))return 15;
    std::cout << "Paired signed hair color revisions compose, survive cold reopen and clear independently.\n";
    const std::string face_slot="F00_000_00_Face_00_SKIN";
    const auto& field=lookup(final_reload->Project(),face_slot).face_field;
    if(!field||field->painted_shadow)return 16;
    const CharacterFacePaintedShadow paint{.18F,{.55F,.08F,0.F}};
    const auto before_paint=ReadNativeSourceFile(path);
    const auto refuse_paint=[&](const std::string& slot,CharacterFacePaintedShadow style,
        const NativeEditSession::DescriptorPreflight& prepare={}) {
        return !final_reload->ConfigureCharacterFacePaintedShadow(slot,style,error,prepare)&&
            !error.empty()&&ReadNativeSourceFile(path)==before_paint;
    };
    if(!refuse_paint(back,paint)||!refuse_paint(face_slot,{-.1F,paint.tint_linear})||
        !refuse_paint(face_slot,{1.1F,paint.tint_linear})||
        !refuse_paint(face_slot,{.2F,{.1F,std::numeric_limits<float>::quiet_NaN(),.3F}})||
        !refuse_paint(face_slot,paint,[](const NativeProject&,std::string& e){e="GPU preflight refused";return false;}))return 17;
    auto painted=final_reload->ConfigureCharacterFacePaintedShadow(face_slot,paint,error);
    auto paint_reload=NativeEditSession::Open(argv[1],error);
    if(!painted||!paint_reload||!same_unedited(paint_reload->Project(),false,false))return 18;
    const auto& after_field=lookup(paint_reload->Project(),face_slot).face_field;
    if(!after_field||after_field->painted_shadow!=paint||after_field->image!=field->image||
        after_field->head!=field->head||after_field->parameters!=field->parameters||
        after_field->shadow_fill_luma!=field->shadow_fill_luma||after_field->uv_rect!=field->uv_rect)return 19;
    auto unpainted=paint_reload->ConfigureCharacterFacePaintedShadow(face_slot,std::nullopt,error);
    auto unpaint_reload=NativeEditSession::Open(argv[1],error);
    if(!unpainted||!unpaint_reload||!same_unedited(unpaint_reload->Project(),false,false)||
        lookup(unpaint_reload->Project(),face_slot).face_field->painted_shadow||
        lookup(unpaint_reload->Project(),face_slot).face_field->parameters!=field->parameters)return 20;
    std::cout<<"Painted face shadow saved, rejected invalid inputs, reopened and cleared independently of directional field.\n";

    // Artist regions must not replace semantic/built-in regions or mutate
    // other signed profile fields. Verify actual cold descriptor and profile.
    const std::string skirt="F00_001_01_Bottoms_01_CLOTH";
    const std::string region="Artist.DarkFabric";
    if(lookup(unpaint_reload->Project(),skirt).region!="")return 21;
    const auto before_region=ReadNativeSourceFile(path);
    const auto descriptor=nlohmann::json::parse(before_region);
    const auto start_profile=dir/fs::u8path(descriptor.at("character").at("material_profile").at("path").get<std::string>());
    const auto start_bytes=ReadNativeSourceFile(start_profile);
    const auto region_revisions=[&] {
        unsigned count=0;for(const auto& e:fs::directory_iterator(dir))
            count+=e.path().filename().string().starts_with("artist-region-");
        return count;
    };
    const auto before_count=region_revisions();
    const auto refuse_region=[&](std::string_view slot,std::string_view name,
        const NativeEditSession::DescriptorPreflight& prepare={}) {
        return !unpaint_reload->ConfigureCharacterArtistRegion(slot,name,error,prepare)&&
            !error.empty()&&ReadNativeSourceFile(path)==before_region&&
            ReadNativeSourceFile(start_profile)==start_bytes&&region_revisions()==before_count;
    };
    if(!refuse_region("missing",region)||!refuse_region(skirt,"Artist.Bad/Name")||
       !refuse_region(skirt,"Face")||!refuse_region(face_slot,region)||!refuse_region(skirt,"")||
       !refuse_region(skirt,region,[](const NativeProject&,std::string& e){e="GPU region preflight refused";return false;}))return 22;
    auto tagged=unpaint_reload->ConfigureCharacterArtistRegion(skirt,region,error);
    auto tag_reload=NativeEditSession::Open(argv[1],error);
    if(!tagged||!tag_reload||lookup(tag_reload->Project(),skirt).region!=region||
       lookup(tag_reload->Project(),skirt).semantic!="Cloth"||
       tag_reload->Project().character_runtime_sha256!=unpaint_reload->Project().character_runtime_sha256||
       tag_reload->Project().character_motion_sha256!=unpaint_reload->Project().character_motion_sha256)return 23;
    auto tagged_desc=nlohmann::json::parse(ReadNativeSourceFile(path));
    auto tagged_profile=dir/fs::u8path(tagged_desc.at("character").at("material_profile").at("path").get<std::string>());
    auto content=nlohmann::json::parse(ReadNativeSourceFile(tagged_profile));content.at("materials").at(skirt)["region"]="";
    tagged_desc.at("character").at("material_profile")=descriptor.at("character").at("material_profile");
    if(content!=nlohmann::json::parse(start_bytes)||tagged_desc!=descriptor||
       ReadNativeSourceFile(start_profile)!=start_bytes||ReadNativeSourceFile(recipe)!=recipe_bytes)return 24;
    auto cleared_region=tag_reload->ConfigureCharacterArtistRegion(skirt,"",error);
    auto cold_region=NativeEditSession::Open(argv[1],error);
    if(!cleared_region||!cold_region||lookup(cold_region->Project(),skirt).region!=""||
       cold_region->Project().character_material_sha256!=unpaint_reload->Project().character_material_sha256||
       !same_unedited(cold_region->Project(),false,false))return 25;
    std::cout<<"Artist region assigned, cold reopened, rejected malformed/built-in and preflight failures, cleared with exact profile hash.\n";
}
