#include "editor_export.h"

#include <SDL3/SDL.h>

#include <cstdlib>
#include <fstream>
#include <iostream>

int main(int argc,char** argv)
{
    if (argc!=5) return EXIT_FAILURE;
    const auto root=std::filesystem::u8path(argv[2]);
    const auto destination=std::filesystem::u8path(argv[3]);
    const std::string_view mode=argv[4];
    std::string status;
    auto edit=NativeEditSession::Open(argv[1],status);
    if (!edit) { std::cerr << status << '\n'; return EXIT_FAILURE; }
    EditorExport job;
    if (mode=="dirty-then-save")
    {
        if (!edit->MoveStaticInstance("prop",{9.F,0.F,0.F},status) || !edit->IsDirty() ||
            job.Start(*edit,root,destination,status) || !edit->IsDirty() ||
            std::filesystem::exists(destination) || !edit->Save(status)) return EXIT_FAILURE;
    }
    else if (mode=="transform-then-save")
    {
        std::array<float,3> position{9.F,0.F,0.F};
        auto original=edit->Project().geometry.positions;
        const auto starts=edit->Project().static_triangle_starts;
        if (edit->TransformStaticInstance("prop",position,181.F,1.F,status) ||
            edit->TransformStaticInstance("prop",position,90.F,0.F,status) ||
            edit->IsDirty() || edit->Project().geometry.positions!=original) return EXIT_FAILURE;
        if (!edit->TransformStaticInstance("prop",position,90.F,1.5F,status) || !edit->IsDirty() ||
            edit->Project().static_triangle_starts!=starts) return EXIT_FAILURE;
        const auto changed=edit->Project().geometry.positions;
        if (original==changed || edit->CreatePlayProject().geometry.positions!=changed ||
            !edit->Undo() || edit->Project().geometry.positions!=original || edit->IsDirty() ||
            !edit->Redo() || edit->Project().geometry.positions!=changed ||
            job.Start(*edit,root,destination,status) || std::filesystem::exists(destination) ||
            !edit->Save(status)) return EXIT_FAILURE;
        const auto reopened=NativeEditSession::Open(argv[1],status);
        if (!reopened || reopened->Project().geometry.positions!=changed ||
            reopened->Project().static_instances!=edit->Project().static_instances ||
            reopened->Project().static_triangle_starts!=starts) return EXIT_FAILURE;
    }
    else if (mode=="fidelity-default" || mode=="fidelity-stale")
    {
        const auto* initial=edit->SavedFidelity();
        if (!initial || edit->CanSaveFidelityDefault() || edit->SaveFidelityDefault(status) ||
            edit->PreviewFidelity(99) || !edit->PreviewFidelity(1) ||
            !edit->CanSaveFidelityDefault() || edit->SavedFidelity()!=initial ||
            edit->CreatePlayProject().active_fidelity != 1) return EXIT_FAILURE;
        if (mode=="fidelity-stale")
        {
            {
                std::ofstream descriptor(std::filesystem::u8path(argv[1]),std::ios::app);
                if (!(descriptor << "  \n")) return EXIT_FAILURE;
            }
            if (edit->SaveFidelityDefault(status) || edit->SavedFidelity()!=initial ||
                status.find("changed on disk")==std::string::npos) return EXIT_FAILURE;
            std::cout << status << '\n';
            return EXIT_SUCCESS;
        }
        const auto candidate=*edit->Project().SelectedFidelity();
        const auto light=edit->Project().actor_key_light_overrides;
        if (!edit->MoveStaticInstance("prop",{9.F,0.F,0.F},status) ||
            edit->CanSaveFidelityDefault() || edit->SaveFidelityDefault(status) ||
            !edit->Undo() || edit->IsDirty()) return EXIT_FAILURE;
        if (!edit->SaveFidelityDefault(status) || !edit->SavedFidelity() ||
            edit->SavedFidelity()->id!=candidate.id || edit->IsDirty() ||
            edit->CanSaveFidelityDefault() || !edit->Redo() || !edit->Undo() ||
            !edit->PreviewFidelity(2) || edit->CreatePlayProject().active_fidelity!=2)
            return EXIT_FAILURE;
        const auto reopened=NativeEditSession::Open(argv[1],status);
        const auto reloaded=edit->ReadReload(status);
        if (!reopened || !reloaded || !reopened->Project().SelectedFidelity() ||
            reopened->Project().SelectedFidelity()->id!=candidate.id ||
            reopened->Project().fidelity_profiles.size()!=3 ||
            reopened->Project().actor_key_light_overrides!=light ||
            reloaded->Project().active_fidelity!=2 || !reloaded->SavedFidelity() ||
            reloaded->SavedFidelity()->id!=candidate.id) return EXIT_FAILURE;
    }
    else if (mode=="stale")
    {
        // An external whitespace edit is still a different authored revision.
        std::ofstream recipe(root/"native/fixtures/navigation.recipe.json",std::ios::app);
        if (!(recipe << '\n')) return EXIT_FAILURE;
    }
    else if (mode=="stale-project")
    {
        std::ofstream descriptor(std::filesystem::u8path(argv[1]),std::ios::app);
        if (!(descriptor << '\n')) return EXIT_FAILURE;
    }
    else if (mode=="changed-payload")
    {
        std::ofstream payload(root/"native/fixtures/props/navigation_ring.glb",std::ios::binary|std::ios::app);
        if (!(payload << "edited payload")) return EXIT_FAILURE;
    }
    else if (mode=="missing-payload")
    {
        if (!std::filesystem::remove(root/"native/fixtures/props/navigation_ring.glb")) return EXIT_FAILURE;
    }
    else if (mode=="empty")
    {
        return !job.Start(*edit,root,destination,status) && !std::filesystem::exists(destination) ?
            EXIT_SUCCESS : EXIT_FAILURE;
    }

    if (!job.Start(*edit,root,destination,status)) { std::cerr << status << '\n'; return EXIT_FAILURE; }
    const auto end=SDL_GetTicks()+45000;
    while (job.Running() && SDL_GetTicks()<end)
    {
        SDL_Delay(5);
        job.Poll(status);
    }
    std::cout << status << '\n';
    const bool success=mode=="dirty-then-save" || mode=="fidelity-default" || mode=="transform-then-save";
    return !job.Running() && (status=="Verified standalone bundle exported.")==success ? EXIT_SUCCESS : EXIT_FAILURE;
}
