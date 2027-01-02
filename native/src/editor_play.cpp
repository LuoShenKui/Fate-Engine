#include "editor_play.h"
#include "native_edit_session.h"
#include "native_session.h"
#include "editor_workspace.h"
#include "editor_imgui_renderer.h"
#include "native_npr_pass_schedule.h"

#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <utility>

int RunEditorPlay(const NativeEditSession& edit, bool headless_smoke, NativeSmokeEvidence* evidence
#ifdef FATE_NATIVE_COMPOSED_EDITOR_OPERATOR_TEST
    , NativeEditorPreviewStopControl* stop_check
#endif
    )
{
    if (edit.Project().empty_scene)
    {
        std::cerr << "Bind an environment before entering Play.\n";
        return EXIT_FAILURE;
    }
    std::optional<NativeProject> play(edit.CreatePlayProject());
    std::optional<SceneGeometry> geometry(std::move(play->geometry));
    const auto door = std::ranges::find_if(play->bricks, [](const auto& brick) { return brick.locked.has_value(); });
    const auto* door_brick=door==play->bricks.end() ? nullptr : &*door;
    auto kernel = std::make_unique<WorldKernel>();
    if (!kernel->Start(*play)) return EXIT_FAILURE;
    std::cout << "Editor Play uses an isolated Recipe instance";
    if (door_brick)
        std::cout << "; door hinge at " << door->position[0] << ", " << door->position[1] << ", " << door->position[2];
    else
        std::cout << "; no door Brick";
    std::cout << "." << std::endl;
    // The optional manual offscreen check uses the normal runtime, not the
    // finite scripted 132-frame Door regression. All ordinary calls unchanged.
    const bool scripted_door=headless_smoke && door_brick
#ifdef FATE_NATIVE_COMPOSED_EDITOR_OPERATOR_TEST
        && !stop_check
#endif
        ;
    return RunNativeSession(play,geometry,door_brick,std::move(kernel),nullptr,
        scripted_door,headless_smoke,evidence,NativeSessionPurpose::EditorPreview
#ifdef FATE_NATIVE_COMPOSED_EDITOR_OPERATOR_TEST
        ,nullptr,stop_check
#endif
        );
}

namespace
{
// Exercise the production graphics and workspace lifetimes around Play even
// on a machine which has no native desktop display.
bool SubmitEditorBeforeOrAfterPlay(NativeEditSession& edit)
{
    bgfx::Init init;
    init.type = bgfx::RendererType::Vulkan;
    init.swapChain.width = init.swapChain.height = 0;
    if (!bgfx::init(init)) return false;
    ImGui::CreateContext();
    bool ok = false;
    {
        auto& io = ImGui::GetIO();
        io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
        io.IniFilename = nullptr;
        io.DisplaySize = {640, 400};
        EditorImguiRenderer gui;
        EditorWorkspace workspace(edit);
        SceneViewportTarget surface;
        ok = bgfx::getRendererType() == init.type && gui.Initialize() &&
            workspace.Initialize() && workspace.CanPlay() && surface.Resize(640, 400);
        for (int i = 0; ok && i < 3; ++i)
        {
            ImGui::NewFrame();
            workspace.Draw();
            ImGui::Render();
            bgfx::setViewFrameBuffer(fate::npr::comparison_ui, surface.Framebuffer());
            ok = gui.Submit(*ImGui::GetDrawData(), fate::npr::comparison_ui, 640, 400);
            const auto completed_frame=bgfx::frame();
            if(ok)workspace.ProcessEnvironmentRevisionAfterFrame(completed_frame);
        }
    }
    ImGui::DestroyContext();
    bgfx::resetView(SceneRenderer::viewport_view);
    bgfx::resetView(fate::npr::comparison_ui);
    bgfx::shutdown();
    return ok;
}
}

int VerifyEditorPlay(const char* path)
{
    std::string error;
    auto edit = NativeEditSession::Open(path, error);
    if (!edit) { std::cerr << error << '\n'; return EXIT_FAILURE; }
    if (edit->Project().bricks.empty())
    {
        NativeSmokeEvidence before, after;
        const auto original=edit->Project().static_instances;
        const auto original_geometry=edit->Project().geometry.positions;
        if (original.empty() || !SubmitEditorBeforeOrAfterPlay(*edit) ||
            RunEditorPlay(*edit,true,&before)!=EXIT_SUCCESS) return EXIT_FAILURE;
        const auto id=original.front().id;
        auto position=original.front().position;
        position[0]+=8.F;
        if (!edit->MoveStaticInstance(id,position,error) || !SubmitEditorBeforeOrAfterPlay(*edit) ||
            RunEditorPlay(*edit,true,&after)!=EXIT_SUCCESS || !SubmitEditorBeforeOrAfterPlay(*edit))
        {
            std::cerr << "Could not play the edited doorless Recipe: " << error << '\n';
            return EXIT_FAILURE;
        }
        const auto on_disk=NativeEditSession::Open(path,error);
        if (before.preview_digest.empty() || before.preview_digest==after.preview_digest ||
            before.frames==0 || after.frames==0 || !on_disk || on_disk->Project().static_instances!=original ||
            !edit->IsDirty() || edit->Project().static_instances.front().position!=position ||
            !edit->Undo(&error) || edit->IsDirty() || edit->Project().geometry.positions!=original_geometry)
        {
            std::cerr << "Doorless Play did not preserve editable history, disk Recipe or the rendered edit.\n";
            return EXIT_FAILURE;
        }
        std::cout << "Doorless Play rendered a different frame for an unsaved placement, then returned with Recipe and undo intact.\n";
        return EXIT_SUCCESS;
    }
    if (!edit->SelectStep(0)) return EXIT_FAILURE;
    const auto original = edit->Project().bricks[0].position;
    auto altered = original;
    altered[0] += 0.1F;
    if (!edit->MoveSelected(altered) || !SubmitEditorBeforeOrAfterPlay(*edit) ||
        RunEditorPlay(*edit, true) != EXIT_SUCCESS ||
        !SubmitEditorBeforeOrAfterPlay(*edit)) return EXIT_FAILURE;
    const auto on_disk = NativeEditSession::Open(path, error);
    if (!on_disk || on_disk->Project().bricks[0].position != original || !edit->IsDirty() ||
        edit->SelectedStep() != 0 || edit->Project().bricks[0].position != altered ||
        !edit->Undo() || edit->Project().bricks[0].position != original || edit->IsDirty())
    {
        std::cerr << "Play changed editor selection, edit history, or the persisted Recipe.\n";
        return EXIT_FAILURE;
    }
    std::cout << "Offscreen editor -> actual runtime -> editor passed; unsaved edit, Recipe, selection and undo preserved.\n";
    return EXIT_SUCCESS;
}
