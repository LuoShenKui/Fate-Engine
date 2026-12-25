#include "native_edit_session.h"
#include "native_project_files.h"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <stdexcept>

namespace fs = std::filesystem;
namespace
{
void Require(bool ok,const char* diagnostic)
{
    if (!ok) throw std::runtime_error(diagnostic);
}
struct Scratch
{
    fs::path path = fs::temp_directory_path() /
        ("fate-empty-project-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    Scratch() { Require(fs::create_directory(path),"Could not allocate test directory"); }
    ~Scratch() { std::error_code ignored; fs::remove_all(path,ignored); }
};

auto Open(const fs::path& path,std::string& error)
{
    const auto utf8=path.u8string();
    return NativeEditSession::Open(reinterpret_cast<const char*>(utf8.c_str()),error);
}
auto RuntimeLoad(const fs::path& path,std::string& error)
{
    const auto utf8=path.u8string();
    return LoadNativeProject(reinterpret_cast<const char*>(utf8.c_str()),error);
}

void Write(const fs::path& path,const std::string& bytes)
{
    std::ofstream file(path,std::ios::binary);
    file << bytes;
    file.close();
    Require(bool(file),"Test fixture write failed");
}
}

int main(int argc,char** argv)
{
    try
    {
        Require(argc==2,"Pass the checked-in fixture directory");
        const auto fixture=fs::u8path(argv[1]);
        Scratch temp;
        const auto root=temp.path / "Empty Scene";
        const auto descriptor=root / "fate.project.json";
        const auto recipe=root / "scene.recipe.json";
        std::string error;
        const auto launcher=NativeEditSession::StartScreen();
        Require(!launcher.HasSource() && launcher.Project().empty_scene,"Launcher is not detached and empty");
        auto edit=NativeEditSession::CreateEmpty(root,error);
        if (!edit) throw std::runtime_error(error);
        Require(edit->HasSource() && edit->Project().empty_scene && edit->Project().bricks.empty() &&
            edit->Project().geometry.triangles.empty() && !edit->Project().character && !edit->IsDirty(),
            "New project contains fixture data");
        const auto& profiles=edit->Project().fidelity_profiles;
        Require(profiles.size()==3 && profiles[0].id=="classic-cel" && profiles[1].id=="bishoujo" &&
            profiles[2].id=="volumetric-anime" && edit->Project().SelectedFidelity()==&profiles[0],
            "New project does not start with the three canonical styles");
        const auto canonical=fixture/"../../style/profiles/anime/native-fidelity";
        for (const auto& profile : profiles)
            for (const auto* suffix : {".json",".ramp.json"})
            {
                const auto name=profile.id+suffix;
                Require(ReadNativeSourceFile(root/"fidelity"/name)==ReadNativeSourceFile(canonical/name),
                    "Starter Fidelity data does not preserve canonical preset bytes");
            }
        const auto preset_file=root/"fidelity"/"classic-cel.json";
        const auto preset_bytes=ReadNativeSourceFile(preset_file);
        Write(preset_file,preset_bytes+" ");
        Require(!Open(descriptor,error) && error.find("checksum mismatch")!=std::string::npos,
            "Project accepted a tampered starter preset");
        Write(preset_file,preset_bytes);
        const auto original_project=ReadNativeSourceFile(descriptor);
        const auto original_recipe=ReadNativeSourceFile(recipe);
        Require(!NativeEditSession::CreateEmpty(root,error),"Duplicate folder creation should be refused");
        Require(ReadNativeSourceFile(descriptor)==original_project,"Existing descriptor changed");
        const auto reopened=Open(descriptor,error);
        Require(reopened && reopened->Project().empty_scene,"Blank project did not reopen in editor");
        Require(!RuntimeLoad(descriptor,error),"Runtime accepted a blank authoring project");
        Require(!edit->BindFirstEnvironment("../outside.asset.json",error),"Missing asset accepted");
        fs::copy_file(fixture / "navigation.asset.json",temp.path / "outside.asset.json");
        Require(!edit->BindFirstEnvironment("../outside.asset.json",error),"Out-of-project manifest accepted");
        Require(!edit->BindFirstEnvironment(temp.path / "outside.asset.json",error),"Absolute manifest accepted");
        fs::create_directory(root / "assets");
        fs::copy_file(fixture / "navigation.asset.json",root / "assets" / "navigation.asset.json");
        Write(root / "assets" / "navigation_ring.glb","tampered");
        Require(!edit->BindFirstEnvironment("assets/navigation.asset.json",error) &&
            error.find("checksum mismatch")!=std::string::npos,"Tampered asset did not hit runtime digest gate");
        Require(ReadNativeSourceFile(descriptor)==original_project,"Rejected bind mutated descriptor");
        fs::copy_file(fixture / "navigation_ring.glb",root / "assets" / "navigation_ring.glb",
            fs::copy_options::overwrite_existing);
        Write(recipe,original_recipe+"\n");
        Require(!edit->BindFirstEnvironment("assets/navigation.asset.json",error),
            "Concurrent Recipe mutation was overwritten");
        Write(recipe,original_recipe);
        Write(descriptor,original_project+"\n");
        Require(!edit->BindFirstEnvironment("assets/navigation.asset.json",error),
            "Concurrent descriptor mutation was overwritten");
        Write(descriptor,original_project);
        auto bound=edit->BindFirstEnvironment("assets/navigation.asset.json",error);
        if (!bound) throw std::runtime_error(error);
        Require(!bound->Project().empty_scene && !bound->Project().geometry.triangles.empty() &&
            bound->Project().bricks.empty() && !bound->IsDirty(),"Cooked environment did not replace empty scene");
        Require(!bound->BindFirstEnvironment("assets/navigation.asset.json",error),"First bind may not replace an asset");
        Require(!edit->BindFirstEnvironment("assets/navigation.asset.json",error),"Stale editor overwrote new binding");
        Require(ReadNativeSourceFile(recipe)==original_recipe,"Binding changed Recipe bytes");
        const auto runtime=RuntimeLoad(descriptor,error);
        Require(runtime && runtime->scene_runtime_sha256==bound->Project().scene_runtime_sha256,
            "Runtime did not reopen the exact editor-selected asset");
        const auto authoring=Open(descriptor,error);
        Require(authoring && authoring->Project().geometry.triangles==runtime->geometry.triangles,
            "Authoring reopen did not resolve the same geometry");
        const auto import_root=temp.path / "Raw Environment Import";
        const auto import_descriptor=import_root / "fate.project.json";
        auto raw=NativeEditSession::CreateEmpty(import_root,error);
        if (!raw) throw std::runtime_error(error);
        const auto raw_before=ReadNativeSourceFile(import_descriptor);
        const auto raw_recipe=ReadNativeSourceFile(import_root / "scene.recipe.json");
        const auto original_glb=temp.path / "navigation from outside project.glb";
        fs::copy_file(fixture / "navigation_ring.glb",original_glb);
        auto metadata=NativeEditSession::AssetImportMetadata{
            "Navigation Ring","Fate Engine","fate-official","MIT",true,true,true,true};
        const auto blank_items=std::distance(fs::directory_iterator(import_root),fs::directory_iterator{});
        auto no_license=metadata;
        no_license.license_id.clear();
        Require(!raw->ImportFirstEnvironment(original_glb,no_license,error),"No license accepted");
        const auto bad_glb=temp.path / "invalid.glb";
        Write(bad_glb,"glTFinvalid GLB header, geometry and body");
        Require(!raw->ImportFirstEnvironment(bad_glb,metadata,error) && error.find("decode")!=std::string::npos,
            "Malformed GLB did not hit the geometry decoder");
        Require(std::distance(fs::directory_iterator(import_root),fs::directory_iterator{})==blank_items &&
            ReadNativeSourceFile(import_descriptor)==raw_before,"Rejected import left extra files or changed descriptor");
        auto imported=raw->ImportFirstEnvironment(original_glb,metadata,error);
        if (!imported) throw std::runtime_error(error);
        const auto digest=imported->Project().scene_runtime_sha256;
        const auto stored=import_root / ("environment-"+digest) / "environment.glb";
        Require(digest==runtime->scene_runtime_sha256 && ReadNativeSourceFile(stored)==ReadNativeSourceFile(original_glb),
            "Imported snapshot differs from verified original");
        const auto import_manifest=ReadNativeSourceFile(stored.parent_path() / "environment.asset.json");
        Require(import_manifest.find("fate-official")!=std::string::npos &&
            import_manifest.find("MIT")!=std::string::npos && import_manifest.find(temp.path.string())==std::string::npos,
            "License/provenance was lost or source path was exported");
        Require(!raw->ImportFirstEnvironment(original_glb,metadata,error) && fs::exists(stored),
            "Duplicate import succeeded or removed previous payload");
        fs::remove(original_glb);
        auto imported_runtime=RuntimeLoad(import_descriptor,error);
        auto imported_editor=Open(import_descriptor,error);
        Require(imported_runtime && imported_editor && imported_runtime->scene_runtime_sha256==digest &&
            imported_editor->Project().geometry.triangles==runtime->geometry.triangles &&
            ReadNativeSourceFile(import_root / "scene.recipe.json")==raw_recipe,
            "Runtime/editor reopen depends on the original source or changed the Recipe");
        Require(imported_editor->PreviewFidelity(1) && imported_editor->SaveFidelityDefault(error),
            "Could not select a built-in style after importing an environment");
        imported_runtime=RuntimeLoad(import_descriptor,error);
        Require(imported_runtime && imported_runtime->SelectedFidelity()->id=="bishoujo" &&
            imported_runtime->fidelity_profiles.size()==3 &&
            ReadNativeSourceFile(import_root / "scene.recipe.json")==raw_recipe,
            "Starter style did not survive runtime reopen, or it changed Recipe bytes");
        const auto assets=import_root / "props";
        fs::create_directory(assets);
        fs::copy_file(fixture / "navigation.asset.json",assets / "navigation.asset.json");
        fs::copy_file(fixture / "navigation_ring.glb",assets / "navigation_ring.glb");
        const auto instance=[&](const std::string& id,const std::string& manifest,const std::string& revision,
            const char* position) {
            return "{\"id\":\"" + id + "\",\"asset_manifest\":\"" + manifest +
                "\",\"runtime_sha256\":\"" + revision + "\",\"position_meters\":" + position + "}";
        };
        const auto placed_recipe=[&](const std::string& a,const std::string& b) {
            auto text=raw_recipe;
            text.insert(text.rfind('}'),",\"static_instances\":["+a+","+b+"]");
            Write(import_root / "scene.recipe.json",text);
        };
        const auto a=instance("prop-a","props/navigation.asset.json",digest,"[4,0,0]");
        const auto b=instance("prop-b","props/navigation.asset.json",digest,"[-7,1,0]");
        placed_recipe(a,b);
        const auto placed=RuntimeLoad(import_descriptor,error);
        const auto placed_editor=Open(import_descriptor,error);
        const auto& base=imported_runtime->geometry;
        Require(placed && placed_editor && placed->static_instances.size()==2 &&
            placed->geometry.positions.size()==base.positions.size()*3 &&
            placed->geometry.triangles.size()==base.triangles.size()*3 &&
            placed_editor->Project().geometry.positions==placed->geometry.positions,
            "Editor and runtime did not see two independent static placements");
        Require(placed->geometry.positions[base.positions.size()]==base.positions[0]+4.F &&
            placed->geometry.positions[base.positions.size()*2]==base.positions[0]-7.F &&
            placed->geometry.positions[base.positions.size()*2+1]==base.positions[1]+1.F &&
            placed->geometry.triangles[base.triangles.size()]==base.triangles[0]+static_cast<int>(base.positions.size()/3),
            "Static placement positions and index offsets do not agree");
        placed_recipe(a,a);
        Require(!RuntimeLoad(import_descriptor,error),"Duplicate static instance ID accepted");
        placed_recipe(a,instance("prop-b","props/navigation.asset.json",std::string(64,'0'),"[0,0,0]"));
        Require(!RuntimeLoad(import_descriptor,error),"Stale cached instance revision accepted");
        fs::copy_file(fixture / "navigation.asset.json",temp.path / "outside-prop.asset.json");
        placed_recipe(a,instance("prop-b","../outside-prop.asset.json",digest,"[0,0,0]"));
        Require(!RuntimeLoad(import_descriptor,error),"Out-of-project static instance accepted");
        placed_recipe(a,b);
        Write(assets / "navigation_ring.glb","tampered second asset");
        Require(!RuntimeLoad(import_descriptor,error) && error.find("checksum mismatch")!=std::string::npos,
            "Changed secondary asset bypassed the runtime gate");
        Write(import_root / "scene.recipe.json",raw_recipe);
        fs::copy_file(fixture / "navigation_ring.glb",assets / "navigation_ring.glb",fs::copy_options::overwrite_existing);
        auto edit_places=Open(import_descriptor,error);
        Require(edit_places.has_value(),"Could not open static placement authoring session");
        const auto edit_manifest=fs::path("props/navigation.asset.json");
        Require(!edit_places->PlaceStaticInstance("../outside-prop.asset.json",{0,0,0},error) &&
            !edit_places->IsDirty() && !edit_places->Undo(),"Rejected placement changed edit state or history");
        Require(edit_places->PlaceStaticInstance(edit_manifest,{4,0,0},error) &&
            edit_places->PlaceStaticInstance(edit_manifest,{-7,1,0},error),"Editor could not place two props");
        Require(edit_places->IsDirty() && edit_places->GeometryRevision()==2 &&
            edit_places->Project().geometry.positions==placed->geometry.positions &&
            ReadNativeSourceFile(import_root / "scene.recipe.json")==raw_recipe,
            "Projected placements do not match the loader or unsaved changes reached disk");
        auto play=edit_places->CreatePlayProject();
        play.geometry.positions.clear();
        play.static_instances.clear();
        Require(edit_places->Project().static_instances.size()==2 && !edit_places->Project().geometry.positions.empty(),
            "Play mutated editable static placements");
        Require(edit_places->Undo(&error) && edit_places->Project().static_instances.size()==1 &&
            edit_places->Undo(&error) && !edit_places->IsDirty() && edit_places->Project().geometry.positions==base.positions &&
            edit_places->Redo(&error) && edit_places->Redo(&error) &&
            edit_places->Project().geometry.positions==placed->geometry.positions,
            "Placement undo/redo did not restore exact geometry and save state");
        Require(edit_places->Undo(&error) && edit_places->Undo(&error),"Could not stage failed redo regression");
        Write(assets / "navigation_ring.glb","tampered between undo and redo");
        Require(!edit_places->Redo(&error) && error.find("checksum mismatch")!=std::string::npos &&
            !edit_places->IsDirty() && edit_places->Project().geometry.positions==base.positions,
            "A rejected redo mutated authoring state");
        fs::copy_file(fixture / "navigation_ring.glb",assets / "navigation_ring.glb",fs::copy_options::overwrite_existing);
        Require(edit_places->Redo(&error) && edit_places->Redo(&error),"Redo was lost after a reversible validation failure");
        Write(assets / "navigation_ring.glb","tampered before save");
        Require(!edit_places->Save(error) && edit_places->IsDirty() &&
            ReadNativeSourceFile(import_root / "scene.recipe.json")==raw_recipe,
            "Saving a tampered prop wrote a broken Recipe");
        fs::copy_file(fixture / "navigation_ring.glb",assets / "navigation_ring.glb",fs::copy_options::overwrite_existing);
        Require(edit_places->Save(error) && !edit_places->IsDirty(),"Valid static placements did not save");
        const auto saved_runtime=RuntimeLoad(import_descriptor,error);
        const auto saved_editor=Open(import_descriptor,error);
        Require(saved_runtime && saved_editor &&
            saved_runtime->static_instances==edit_places->Project().static_instances &&
            saved_editor->Project().geometry.positions==edit_places->Project().geometry.positions,
            "Saved placements did not reopen in both entry points");
        Require(edit_places->Undo(&error) && edit_places->IsDirty() && edit_places->Redo(&error) && !edit_places->IsDirty(),
            "Undo and redo after Save do not track the persisted revision");
        std::cout << "Authoring placed two props, isolated Play, restored precise geometry via undo/redo, rejected a broken save, and reopened the saved Recipe.\n";
        const auto original_placements=edit_places->Project().static_instances;
        const auto original_revision=edit_places->GeometryRevision();
        const auto saved_before_reedit=ReadNativeSourceFile(import_root / "scene.recipe.json");
        const auto first_id=original_placements.front().id;
        const auto second_id=original_placements.back().id;
        const auto invalid=std::numeric_limits<float>::quiet_NaN();
        Require(!edit_places->MoveStaticInstance(first_id,{invalid,0,0},error) && !error.empty() &&
            !edit_places->MoveStaticInstance("not-in-scene",{0,0,0},error) &&
            !edit_places->RemoveStaticInstance("not-in-scene",error) &&
            !edit_places->MoveStaticInstance(first_id,original_placements.front().position,error) &&
            edit_places->GeometryRevision()==original_revision && !edit_places->IsDirty(),
            "Invalid edits or no-op moves mutated the scene or command history");
        const std::array<float,3> new_position={13,0,-2};
        Require(edit_places->MoveStaticInstance(first_id,new_position,error) &&
            edit_places->Project().static_instances.front().id==first_id &&
            edit_places->Project().static_instances.front().position==new_position &&
            edit_places->Project().static_instances.back()==original_placements.back() &&
            edit_places->Project().geometry.positions!=saved_runtime->geometry.positions,
            "Moving one asset did not preserve its ID and leave the other intact");
        const auto moved_snapshot=edit_places->CreatePlayProject();
        Require(edit_places->RemoveStaticInstance(second_id,error) &&
            edit_places->Project().static_instances.size()==1 &&
            moved_snapshot.static_instances.size()==2 &&
            ReadNativeSourceFile(import_root / "scene.recipe.json")==saved_before_reedit,
            "Removal broke the Play snapshot or modified disk before Save");
        const auto reduced_geometry=edit_places->Project().geometry.positions;
        Require(edit_places->Undo(&error) &&
            edit_places->Project().static_instances.back()==original_placements.back() &&
            edit_places->Project().geometry.positions==moved_snapshot.geometry.positions &&
            edit_places->Undo(&error) && edit_places->Project().static_instances==original_placements &&
            !edit_places->IsDirty() && edit_places->Project().geometry.positions==saved_runtime->geometry.positions &&
            edit_places->Redo(&error) && edit_places->Redo(&error) &&
            edit_places->Project().geometry.positions==reduced_geometry,
            "Move/remove history did not restore exact order, positions and geometry");
        Require(edit_places->Save(error),"Moved/removed placement could not be saved");
        const auto after_reedit=RuntimeLoad(import_descriptor,error);
        const auto editor_reedit=Open(import_descriptor,error);
        Require(after_reedit && editor_reedit && after_reedit->static_instances.size()==1 &&
            after_reedit->static_instances.front().id==first_id &&
            after_reedit->static_instances.front().position==new_position &&
            editor_reedit->Project().geometry.positions==reduced_geometry &&
            edit_places->Undo(&error) && edit_places->IsDirty() && edit_places->Redo(&error) && !edit_places->IsDirty(),
            "Move/remove failed to persist or failed to track dirty state after Save");
        std::cout << "Moved and removed static placements by stable ID, preserved Play projection, undo/redo order, and reopened the exact recorded result.\n";
        Require(edit_places->TransformStaticInstance(first_id,new_position,35.F,1.5F,error) &&
            edit_places->Save(error),"Could not save a transformed source instance");
        const auto source=edit_places->Project().static_instances.front();
        const auto before_copy=ReadNativeSourceFile(import_root / "scene.recipe.json");
        const auto before_copy_geometry=edit_places->Project().geometry.positions;
        const auto before_copy_revision=edit_places->GeometryRevision();
        Require(!edit_places->DuplicateStaticInstance("not-in-scene",error) && !error.empty() &&
            !edit_places->IsDirty(),"A missing source recorded a duplicate");
        Write(assets / "navigation_ring.glb","stale revision before duplicate");
        Require(!edit_places->DuplicateStaticInstance(first_id,error) &&
            error.find("checksum mismatch")!=std::string::npos &&
            edit_places->GeometryRevision()==before_copy_revision &&
            edit_places->Project().static_instances==std::vector{source} && !edit_places->IsDirty(),
            "Duplication accepted a changed GLB or mutated the edit session after rejection");
        fs::copy_file(fixture / "navigation_ring.glb",assets / "navigation_ring.glb",fs::copy_options::overwrite_existing);
        const auto duplicate=edit_places->DuplicateStaticInstance(first_id,error);
        Require(duplicate && *duplicate!=first_id,"Did not create an independent instance ID");
        auto expected=source;
        expected.id=*duplicate;
        expected.position[0]+=1.F;
        const std::vector expected_placements{source,expected};
        const auto duplicated_geometry=edit_places->Project().geometry.positions;
        Require(edit_places->Project().static_instances==expected_placements &&
            edit_places->GeometryRevision()==before_copy_revision+1 &&
            duplicated_geometry.size()>before_copy_geometry.size() &&
            ReadNativeSourceFile(import_root / "scene.recipe.json")==before_copy,
            "Duplicate altered the source, selected a different asset revision, or reached disk before Save");
        const auto duplicated_play=edit_places->CreatePlayProject();
        Require(edit_places->Undo(&error) && !edit_places->IsDirty() &&
            edit_places->Project().static_instances==std::vector{source} &&
            edit_places->Project().geometry.positions==before_copy_geometry &&
            duplicated_play.static_instances==expected_placements &&
            edit_places->Redo(&error) && edit_places->Project().static_instances==expected_placements &&
            edit_places->Project().geometry.positions==duplicated_geometry && edit_places->Save(error),
            "One undo/redo did not restore the exact copy, stable ID and geometry");
        const auto reopened_copy=RuntimeLoad(import_descriptor,error);
        Require(reopened_copy && reopened_copy->static_instances==expected_placements &&
            reopened_copy->geometry.positions==duplicated_geometry,"Duplicate did not reopen from the saved Recipe");
        std::cout << "Duplicated a transformed prop by pinned revision with a new ID, revalidated the asset, and preserved undo/redo, Play and reload.\n";
        const std::array tint{.8F,.15F,.2F};
        Require(!edit_places->SetStaticInstanceBaseColor(first_id,std::array{invalid,0.F,0.F},error) &&
            !edit_places->SetStaticInstanceBaseColor(first_id,std::array{0.F,2.F,0.F},error) &&
            !edit_places->IsDirty() && edit_places->Project().geometry.color_ranges.empty(),
            "Bad base color mutated the saved placement");
        Require(edit_places->SetStaticInstanceBaseColor(first_id,tint,error) &&
            edit_places->Project().static_instances.front().base_color_linear==tint &&
            !edit_places->Project().static_instances.back().base_color_linear &&
            edit_places->Project().geometry.positions==duplicated_geometry &&
            edit_places->Project().geometry.triangles==reopened_copy->geometry.triangles &&
            edit_places->Project().geometry.color_ranges==std::vector{SceneGeometry::ColorRange{
                reopened_copy->static_triangle_starts[0],reopened_copy->static_triangle_starts[1],tint}},
            "Base color bled across placements or changed collision geometry");
        Require(edit_places->Undo(&error) && !edit_places->IsDirty() &&
            edit_places->Project().geometry.color_ranges.empty() &&
            edit_places->Redo(&error) && edit_places->Save(error),
            "Base color could not be undone, redone and saved");
        auto reopened_color=Open(import_descriptor,error);
        Require(reopened_color && reopened_color->Project().static_instances.front().base_color_linear==tint &&
            !reopened_color->Project().static_instances.back().base_color_linear &&
            reopened_color->SetStaticInstanceBaseColor(first_id,std::nullopt,error) &&
            reopened_color->Save(error),"Saved color did not reopen, or no way to restore inherited color");
        const auto restored=RuntimeLoad(import_descriptor,error);
        Require(restored && restored->static_instances==expected_placements && restored->geometry.color_ranges.empty(),
            "Restoring default color left a render override in the Recipe");
        std::cout << "Per-instance linear base color validated independently of geometry; undo, save, reopen and default restore passed.\n";
        const auto original_shadow_geometry=restored->geometry;
        Require(reopened_color->SetStaticInstanceSceneShadowCasting(first_id,false,error) &&
            !reopened_color->Project().static_instances.front().casts_scene_shadow &&
            reopened_color->Project().static_instances.back().casts_scene_shadow &&
            reopened_color->Project().geometry.positions==original_shadow_geometry.positions &&
            reopened_color->Project().geometry.triangles==original_shadow_geometry.triangles &&
            std::ranges::equal(reopened_color->Project().geometry.CollisionPositions(),original_shadow_geometry.CollisionPositions()) &&
            std::ranges::equal(reopened_color->Project().geometry.CollisionTriangles(),original_shadow_geometry.CollisionTriangles()) &&
            reopened_color->Project().geometry.no_scene_shadow==std::vector{SceneGeometry::NoSceneShadowRange{
                restored->static_triangle_starts[0],restored->static_triangle_starts[1]}},
            "Scene shadow exclusion changed non-shadow geometry or sibling placement");
        Require(reopened_color->Undo(&error) && !reopened_color->IsDirty() &&
            reopened_color->Project().geometry.no_scene_shadow.empty() &&
            reopened_color->Redo(&error) && reopened_color->Save(error),
            "Scene shadow transaction undo/redo/save failed");
        auto reopened_shadow=Open(import_descriptor,error);
        Require(reopened_shadow && !reopened_shadow->Project().static_instances.front().casts_scene_shadow &&
            reopened_shadow->Project().geometry.no_scene_shadow.size()==1 &&
            reopened_shadow->SetStaticInstanceSceneShadowCasting(first_id,true,error) &&
            reopened_shadow->Save(error),
            "Scene shadow transaction cold reopen/default restoration failed");
        reopened_color=Open(import_descriptor,error);
        Require(reopened_color && reopened_color->Project().static_instances==expected_placements &&
            reopened_color->Project().geometry.no_scene_shadow.empty(),"Scene shadow restoration changed placement");
        std::cout << "Per-instance scene shadow casting preserves render/collision geometry, undo and cold reload.\n";
        // Start at a saved Recipe to isolate the new import command from earlier history.
        const auto prop_source=temp.path/"standalone prop.GLB";
        fs::copy_file(fixture/"navigation_ring.glb",prop_source);
        const auto before_prop_descriptor=ReadNativeSourceFile(import_descriptor);
        const auto before_prop_recipe=ReadNativeSourceFile(import_root/"scene.recipe.json");
        const auto prop_revision=reopened_color->GeometryRevision();
        const auto prop_folder=import_root/("prop-"+digest);
        const std::array prop_pos{28.F,0.F,-4.F};
        const auto before_prop_entries=std::distance(fs::directory_iterator(import_root),fs::directory_iterator{});
        Require(!reopened_color->ImportStaticProp(bad_glb,metadata,prop_pos,error) &&
            error.find("Invalid static instance GLB")!=std::string::npos &&
            std::distance(fs::directory_iterator(import_root),fs::directory_iterator{})==before_prop_entries &&
            !reopened_color->ImportStaticProp(prop_source,no_license,prop_pos,error) &&
            !reopened_color->ImportStaticProp(prop_source,metadata,{invalid,0,0},error) &&
            !fs::exists(prop_folder) && reopened_color->GeometryRevision()==prop_revision &&
            !reopened_color->IsDirty() && ReadNativeSourceFile(import_descriptor)==before_prop_descriptor &&
            ReadNativeSourceFile(import_root/"scene.recipe.json")==before_prop_recipe,
            "Failed raw prop import left an asset, mutated files, or changed command history");
        const auto pre_import_play=reopened_color->CreatePlayProject();
        Require(reopened_color->ImportStaticProp(prop_source,metadata,prop_pos,error) &&
            reopened_color->IsDirty() && reopened_color->GeometryRevision()==prop_revision+1,
            "Raw prop did not create a single unsaved placement");
        const auto imported_prop=reopened_color->Project().static_instances.back();
        const auto manifest=fs::path("prop-"+digest)/"prop.asset.json";
        Require(imported_prop.position==prop_pos && imported_prop.manifest==manifest.generic_string() &&
            imported_prop.runtime_sha256==digest &&
            ReadNativeSourceFile(prop_folder/"prop.glb")==ReadNativeSourceFile(prop_source) &&
            ReadNativeSourceFile(import_root/"scene.recipe.json")==before_prop_recipe &&
            pre_import_play.static_instances==expected_placements &&
            reopened_color->CreatePlayProject().static_instances.back()==imported_prop,
            "Raw prop changed existing placements, persisted before Save or did not capture the exact payload");
        fs::remove(prop_source);
        Require(reopened_color->Undo(&error) && !reopened_color->IsDirty() &&
            reopened_color->Project().static_instances==expected_placements && fs::exists(import_root/manifest) &&
            reopened_color->Redo(&error) && reopened_color->Project().static_instances.back()==imported_prop &&
            reopened_color->Save(error) && ReadNativeSourceFile(import_descriptor)==before_prop_descriptor,
            "Undo, redo from the immutable snapshot, or saving the placement failed");
        auto prop_reopened=Open(import_descriptor,error);
        const auto prop_runtime=RuntimeLoad(import_descriptor,error);
        Require(prop_reopened && prop_runtime && prop_runtime->static_instances.back()==imported_prop &&
            prop_runtime->static_instances==prop_reopened->Project().static_instances &&
            prop_runtime->geometry.positions==prop_reopened->Project().geometry.positions,
            "Editor and runtime did not reopen the same imported prop after its original was removed");
        fs::copy_file(fixture/"navigation_ring.glb",prop_source);
        const auto original_prop_manifest=ReadNativeSourceFile(import_root/manifest);
        auto different_metadata=metadata;
        different_metadata.name="Must not replace metadata";
        Require(!prop_reopened->ImportStaticProp(prop_source,different_metadata,{0,0,0},error) &&
            !prop_reopened->IsDirty() && ReadNativeSourceFile(import_root/manifest)==original_prop_manifest &&
            prop_reopened->PlaceStaticInstance(manifest,{20.F,0,0},error),
            "Duplicate import overwrote the first snapshot, or it could not be explicitly reused");
        std::cout << "Raw static prop rejected bad geometry and duplicate overwrite; pinned import, undo/redo, save and source-offline reopen passed.\n";
        std::cout << "Two translated static instances reopened identically through editor and runtime; duplicate IDs, stale revisions, outside manifests, and changed GLBs were rejected.\n";
        std::cout << "Blank editor project, strict runtime rejection, verified environment binding, raw GLB import, failure cleanup, and editor/runtime reopen passed.\n";
        return 0;
    }
    catch (const std::exception& ex)
    {
        std::cerr << ex.what() << '\n';
        return 1;
    }
}
