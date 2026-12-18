#include "editor_workspace.h"
#include "editor_imgui_renderer.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace
{
bool PrepareScene(const NativeProject& project, SceneRenderer& scene, std::vector<std::size_t>& editable_doors)
{
    if (!scene.Initialize(project.geometry,false) ||
        (project.character && !scene.SetCharacter(*project.character,project.character_position))) return false;
    for (std::size_t i = 0; i < project.bricks.size(); ++i)
    {
        if (project.bricks[i].id != "fate.door.basic") continue;
        if (!scene.SetDoorPose(PoseFromDoorHinge(project.bricks[i].position,false),editable_doors.size())) return false;
        editable_doors.push_back(i);
    }
    return true;
}

void ApplyProjectFidelity(const NativeProject& project, SceneRenderer& scene)
{
    if (const auto* preset = project.SelectedFidelity()) scene.ApplyFidelity(*preset);
    else if (project.anime_ramp)
    {
        scene.SetAnimeProfile(&*project.anime_ramp);
        scene.SetAnimeEnabled(true);
        scene.SetOutlineEnabled(true);
    }
}
}

EditorWorkspace::EditorWorkspace(NativeEditSession& edit)
    : edit_(edit), scene_(std::make_unique<SceneRenderer>()) {}

bool EditorWorkspace::Initialize()
{
    const auto& project = edit_.Project();
    if (!PrepareScene(project,*scene_,editable_doors_)) return false;
    if (auto selected = edit_.SelectedStep()) draft_ = project.bricks[*selected].position;
    ApplyProjectFidelity(project,*scene_);
    RefreshRoutePreview();
    return true;
}

bool EditorWorkspace::ReloadFromDisk(std::string& error)
{
    auto next = edit_.ReadReload(error);
    if (!next) return false;
    auto next_scene = std::make_unique<SceneRenderer>();
    std::vector<std::size_t> doors;
    if (!PrepareScene(next->Project(),*next_scene,doors))
    {
        error = "Reload rejected: renderer could not prepare the new Scene Asset.";
        return false;
    }
    scene_.reset(); // Its borrowed asset/profile storage belongs to the still-live old edit.
    edit_ = std::move(*next);
    scene_ = std::move(next_scene);
    editable_doors_ = std::move(doors);
    draft_ = {};
    if (orbit_) orbit_->grabbed_panel.reset();
    motion_.reset();
    preview_seconds_=0.F;
    preview_playing_=false;
    // Bind profile pointers only once their final Project owner is in place.
    ApplyProjectFidelity(edit_.Project(),*scene_);
    RefreshRoutePreview();
    return true;
}

void EditorWorkspace::RefreshRoutePreview()
{
    route_preview_.clear();
    const auto& project = edit_.Project();
    if (project.character_route_goal)
    {
        NavigationMesh mesh;
        if (mesh.Bake(project.geometry.positions,project.geometry.triangles))
            route_preview_ = mesh.FindAuthoredRoute(project.character_position,*project.character_route_goal);
    }
}

CameraPlacement EditorWorkspace::ObservationCamera() const
{
    if (!orbit_) return {};
    const auto& o=*orbit_;
    const auto level=o.range*std::cos(o.elevation);
    return {{o.center[0]+level*std::sin(o.yaw),o.center[1]+o.range*std::sin(o.elevation),
        o.center[2]+level*std::cos(o.yaw)},o.center,true};
}

void EditorWorkspace::ToggleObservationCamera()
{
    if (orbit_) { orbit_.reset(); return; }
    const auto& project=edit_.Project();
    OrbitPreview next;
    if (const auto selected=edit_.SelectedStep(); selected && project.bricks[*selected].id=="fate.door.basic")
        next.center=PoseFromDoorHinge(project.bricks[*selected].position,false).center;
    else if (project.character)
    {
        next.center=project.character_position;
        next.center[1]+=0.95F;
        if (project.character->faces_negative_z) next.yaw+=3.141592654F;
    }
    else next.center[1]=0.6F;
    orbit_=next;
}

void EditorWorkspace::DrawMotionPreview()
{
    const auto& project=edit_.Project();
    if (!project.character || !project.character_motion)
    {
        motion_.reset();
        preview_playing_=false;
        return;
    }
    const auto* clip=project.character_motion.get();
    const float duration=clip->duration_seconds;
    const float last=std::nextafter(duration,0.F);
    const bool camera_grab=orbit_ && orbit_->grabbed_panel;
    const bool locked=drag_.has_value() || camera_grab;
    const bool toggle=ImGui::Shortcut(ImGuiKey_F11,ImGuiInputFlags_RouteGlobal);
    const bool back=ImGui::Shortcut(ImGuiMod_Alt|ImGuiKey_LeftArrow,ImGuiInputFlags_RouteGlobal);
    const bool forward=ImGui::Shortcut(ImGuiMod_Alt|ImGuiKey_RightArrow,ImGuiInputFlags_RouteGlobal);
    if (toggle && !locked && !ImGui::IsAnyItemActive()) ImGui::SetNextItemOpen(true,ImGuiCond_Always);
    motion_open_=ImGui::CollapsingHeader("Character motion preview");
    const bool toggle_shortcut=toggle && !locked && !ImGui::IsAnyItemActive();
    const auto ensure_motion=[&] {
        if (motion_) return true;
        auto start=std::make_unique<NativeCharacterMotion>();
        if (!start->Initialize(*project.character,*clip))
        {
            status_="Character motion could not initialize.";
            return false;
        }
        motion_=std::move(start);
        return true;
    };
    bool changed=false;
    if (toggle_shortcut && ensure_motion())
    {
        preview_playing_=!preview_playing_;
        changed=true;
    }
    if (motion_open_)
    {
        ImGui::BeginDisabled(locked);
        if (ImGui::Button(preview_playing_?"Pause motion":"Play motion") && ensure_motion())
        {
            preview_playing_=!preview_playing_;
            changed=true;
        }
        ImGui::SameLine();
        if (ImGui::Button("Bind pose") && motion_)
        {
            preview_seconds_=0.F;
            preview_playing_=false;
            motion_.reset();
            if (!scene_->SetCharacterPose(project.character->bind_world))
                status_="Character bind pose could not be restored.";
        }
        ImGui::SetNextItemWidth(245.F);
        if (ImGui::SliderFloat("Seconds",&preview_seconds_,0.F,last,"%.3f s",ImGuiSliderFlags_AlwaysClamp) &&
            ensure_motion())
        {
            preview_playing_=false;
            changed=true;
        }
        ImGui::EndDisabled();
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Preview only. Alt+Left/Right steps by 1/30 s; F11 plays or pauses.");
    }
    if (motion_ && motion_open_ && !locked && !ImGui::IsAnyItemActive() && back!=forward)
    {
        preview_seconds_=std::clamp(preview_seconds_+(forward ? 1.F : -1.F)/30.F,0.F,last);
        preview_playing_=false;
        changed=true;
    }
    if (motion_ && preview_playing_ && !locked && !changed)
    {
        const auto seconds=std::clamp(ImGui::GetIO().DeltaTime,0.F,0.05F);
        preview_seconds_=std::fmod(preview_seconds_+seconds,duration);
        changed=true;
    }
    if (motion_ && changed && (!motion_->SampleLoop(preview_seconds_) || !scene_->SetCharacterPose(motion_->WorldPose())))
    {
        preview_playing_=false;
        status_="Character motion sample could not be displayed.";
    }
}

void EditorWorkspace::DrawActorKeyPreview(const NativeFidelityProfile& active)
{
    const bool locked=drag_.has_value() || (orbit_ && orbit_->grabbed_panel);
    const bool panel=ImGui::Shortcut(ImGuiKey_F12,ImGuiInputFlags_RouteGlobal);
    const bool left=ImGui::Shortcut(ImGuiMod_Alt|ImGuiKey_A,ImGuiInputFlags_RouteGlobal);
    const bool right=ImGui::Shortcut(ImGuiMod_Alt|ImGuiKey_D,ImGuiInputFlags_RouteGlobal);
    if (panel && !locked && !ImGui::IsAnyItemActive())
        ImGui::SetNextItemOpen(!actor_light_open_,ImGuiCond_Always);
    actor_light_open_=ImGui::CollapsingHeader("Character key-light preview");
    if (!actor_light_open_) return;
    const auto base=active.actor_key_light.value_or(active.key_light);
    const auto current=edit_.ActorKeyLightPreview().value_or(base);
    const auto length=std::hypot(current[0],current[1],current[2]);
    if (!std::isfinite(length) || length<0.001F) return;
    constexpr float radians=0.0174532925199433F;
    float azimuth=std::atan2(current[0],current[2])/radians;
    float elevation=std::asin(std::clamp(current[1]/length,-1.F,1.F))/radians;
    bool changed=!locked && !ImGui::IsAnyItemActive() && left!=right;
    if (changed) azimuth=std::remainder(azimuth+(right ? 15.F : -15.F),360.F);
    ImGui::BeginDisabled(locked);
    changed |= ImGui::SliderFloat("Actor azimuth",&azimuth,-180.F,180.F,"%.1f deg");
    changed |= ImGui::SliderFloat("Actor elevation",&elevation,-89.F,89.F,"%.1f deg");
    if (changed)
    {
        const float level=std::cos(elevation*radians);
        const std::array direction{level*std::sin(azimuth*radians),std::sin(elevation*radians),
            level*std::cos(azimuth*radians)};
        if (edit_.PreviewActorKeyLight(direction)) scene_->SetActorKeyLight(direction);
    }
    if (ImGui::Button("Restore authored character lighting"))
    {
        edit_.ResetActorKeyLightPreview();
        scene_->SetActorKeyLight(active.actor_key_light);
    }
    ImGui::TextDisabled("Only the character. Alt+A/D rotates; F12 toggles controls.");
    ImGui::EndDisabled();
}

void EditorWorkspace::Draw()
{
    const auto dock = ImGui::DockSpaceOverViewport();
    ImGui::SetNextWindowDockID(dock, ImGuiCond_Once);
    bool viewport_drawn=false;
    if (ImGui::Begin("Fate Scene"))
    {
        const bool reload_key = ImGui::Shortcut(ImGuiKey_F8,ImGuiInputFlags_RouteGlobal);
        ImGui::BeginDisabled(drag_.has_value() || !edit_.CanReload());
        const bool reload_button = ImGui::Button("Reload from disk");
        ImGui::EndDisabled();
        if (!drag_ && (reload_button || (reload_key && !ImGui::IsAnyItemActive())))
        {
            std::string error;
            status_ = ReloadFromDisk(error) ? "Reloaded the verified Project." : error;
        }
        const auto& project = edit_.Project();
        const bool toggle_view=ImGui::Shortcut(ImGuiKey_F10,ImGuiInputFlags_RouteGlobal);
        ImGui::SameLine();
        ImGui::BeginDisabled(drag_.has_value());
        const bool switch_camera=ImGui::Button(orbit_?"Orthographic##ObservationCamera":"Orbit view##ObservationCamera",{138,0});
        ImGui::EndDisabled();
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("F10. Orbit view: right-drag inside the scene; wheel zooms.");
        if (!drag_ && (switch_camera || (toggle_view && !ImGui::IsAnyItemActive())))
            ToggleObservationCamera();
        ImGui::TextUnformatted(project.recipe_id.c_str());
        ImGui::SameLine();
        ImGui::TextUnformatted(edit_.IsDirty() ? "Unsaved" : "Saved");
        if (const auto* preset = project.SelectedFidelity())
        {
            ImGui::SetNextItemWidth(265.F);
            if (ImGui::BeginCombo("Fidelity preview",preset->label.c_str()))
            {
                for (std::size_t n = 0; n < project.fidelity_profiles.size(); ++n)
                {
                    ImGui::PushID(static_cast<int>(n));
                    const auto& candidate = project.fidelity_profiles[n];
                    if (ImGui::Selectable(candidate.label.c_str(),project.active_fidelity == n) &&
                        edit_.PreviewFidelity(n))
                    {
                        scene_->ApplyFidelity(candidate);
                        if (const auto* preview = edit_.ActorOutlinePreview()) scene_->SetActorOutlinePreview(*preview);
                        if (edit_.ActorKeyLightPreview()) scene_->SetActorKeyLight(edit_.ActorKeyLightPreview());
                    }
                    ImGui::PopID();
                }
                ImGui::EndCombo();
            }
            if (ImGui::IsItemHovered())
                ImGui::SetTooltip("Applies to this edit session and its Play run; does not replace the Project default.");
            const bool toggle_outline_panel = ImGui::Shortcut(ImGuiKey_F7,ImGuiInputFlags_RouteGlobal);
            const bool wider = ImGui::Shortcut(ImGuiMod_Alt|ImGuiKey_RightBracket,ImGuiInputFlags_RouteGlobal);
            const bool narrower = ImGui::Shortcut(ImGuiMod_Alt|ImGuiKey_LeftBracket,ImGuiInputFlags_RouteGlobal);
            if (toggle_outline_panel && !ImGui::IsAnyItemActive() && !drag_)
                ImGui::SetNextItemOpen(!outline_inspector_open_,ImGuiCond_Always);
            outline_inspector_open_ = ImGui::CollapsingHeader("Character outline preview");
            if (outline_inspector_open_)
            {
                const auto& active = *project.SelectedFidelity();
                auto style = edit_.ActorOutlinePreview() ? *edit_.ActorOutlinePreview() : active.actor_outline;
                ImGui::TextUnformatted("Session and Play only. Saved presets are unchanged.");
                ImGui::TextDisabled("Alt+[ / Alt+] trims both widths");
                const bool blocked = !active.outlines || drag_.has_value();
                bool changed = !blocked && !ImGui::IsAnyItemActive() && wider != narrower;
                if (changed)
                {
                    const auto step = wider ? 0.25F : -0.25F;
                    style.lit_pixels = std::clamp(style.lit_pixels+step,0.F,6.F);
                    style.shadow_pixels = std::clamp(style.shadow_pixels+step,0.F,6.F);
                }
                ImGui::BeginDisabled(blocked);
                changed |= ImGui::SliderFloat("Lit width (px)",&style.lit_pixels,0.F,6.F,"%.2f");
                changed |= ImGui::SliderFloat("Shadow width (px)",&style.shadow_pixels,0.F,6.F,"%.2f");
                changed |= ImGui::ColorEdit3("Ink (linear RGB)",style.linear_ink.data(),ImGuiColorEditFlags_Float);
                if (changed && edit_.PreviewActorOutline(style)) scene_->SetActorOutlinePreview(style);
                if (ImGui::Button("Reset to preset"))
                {
                    edit_.ResetActorOutlinePreview();
                    scene_->SetActorOutlinePreview(active.actor_outline);
                }
                ImGui::EndDisabled();
            }
        }
        if (const auto* active=project.SelectedFidelity(); active && project.character)
            DrawActorKeyPreview(*active);
        const auto resync = [&] {
            if (const auto selected = edit_.SelectedStep()) draft_ = project.bricks[*selected].position;
        };
#ifdef __APPLE__
        constexpr auto shortcut_modifier = ImGuiMod_Super;
#else
        constexpr auto shortcut_modifier = ImGuiMod_Ctrl;
#endif
        if (drag_ && (ImGui::IsKeyPressed(ImGuiKey_Escape) || !ImGui::IsWindowFocused() ||
                      edit_.SelectedStep() != drag_->step)) drag_.reset();
        const auto shortcut = [&](ImGuiKeyChord key) {
            // Register before the disabled group each frame, including on
            // mouse release, so the next frame can route an immediate undo.
            const bool pressed = ImGui::Shortcut(key, ImGuiInputFlags_RouteGlobal);
            return !drag_ && !ImGui::IsAnyItemActive() && pressed;
        };
        const bool undo = shortcut(shortcut_modifier | ImGuiKey_Z);
        const bool redo = shortcut(shortcut_modifier | ImGuiKey_Y);
        const bool save = shortcut(shortcut_modifier | ImGuiKey_S);
        const bool remove=shortcut(shortcut_modifier | ImGuiKey_Delete);
        const bool add_door=shortcut(shortcut_modifier | ImGuiMod_Shift | ImGuiKey_N);
        ImGui::BeginDisabled(drag_.has_value());
        if ((ImGui::Button("Undo") || undo) && edit_.Undo()) resync();
        ImGui::SameLine();
        if ((ImGui::Button("Redo") || redo) && edit_.Redo()) resync();
        ImGui::SameLine();
        if (ImGui::Button("Save") || save)
        {
            std::string error;
            status_ = edit_.Save(error) ? "Recipe saved." : error;
        }
        ImGui::SameLine();
        const bool invalid_route = project.character_route_goal && route_preview_.empty();
        ImGui::BeginDisabled(!CanPlay());
        if (ImGui::Button("Play")) play_ = true;
        ImGui::EndDisabled();
        if (project.character_route_goal)
        {
            ImGui::SameLine();
            if (invalid_route) ImGui::TextUnformatted("Route unreachable");
            else ImGui::Checkbox("Show static route",&show_route_);
        }
        ImGui::SameLine();
        if (ImGui::Button("Add door") || add_door)
        {
            const auto first = std::ranges::find(project.bricks, "fate.door.basic", &ProjectBrick::id);
            bool added=false;
            if (first!=project.bricks.end() && project.bricks.size()<64)
            {
                auto position=first->position;
                for (std::size_t slot=1;slot<=project.bricks.size();++slot)
                {
                    position[0]=first->position[0]-1.6F*static_cast<float>(slot);
                    if (!std::isfinite(position[0]) || position[0]==first->position[0]) break;
                    if (std::ranges::none_of(project.bricks,[&](const ProjectBrick& b) {
                        return b.id=="fate.door.basic" && std::abs(b.position[0]-position[0])<1.5F &&
                            std::abs(b.position[1]-position[1])<2.F &&
                            std::abs(b.position[2]-position[2])<1.5F;
                    }))
                    {
                        added=edit_.AddDoor(position);
                        break;
                    }
                }
            }
            if (added) resync();
            status_=added ? "New unlocked door added to the Recipe." : "Could not place a new door.";
        }
        editable_doors_.clear();
        for (std::size_t step = 0; step < project.bricks.size(); ++step)
            if (project.bricks[step].id == "fate.door.basic") editable_doors_.push_back(step);
        for (const auto step : editable_doors_)
        {
            const auto label = "Door Brick · step " + std::to_string(step + 1);
            if (ImGui::Selectable(label.c_str(),edit_.SelectedStep() == step) && edit_.SelectStep(step)) resync();
        }
        if (auto step = edit_.SelectedStep(); step && std::ranges::find(editable_doors_,*step) != editable_doors_.end())
        {
            ImGui::SetNextItemWidth(240);
            ImGui::InputFloat3("Position (m)",draft_.data());
            ImGui::SameLine();
            if (ImGui::Button("Apply"))
                status_ = edit_.MoveSelected(draft_) ? "" : "No supported position change.";
            ImGui::SameLine();
            if (ImGui::Button("Duplicate door"))
            {
                auto offset = project.bricks[*step].position;
                offset[0] += 1.6F;
                if (edit_.DuplicateSelectedDoor(offset))
                {
                    editable_doors_.push_back(*edit_.SelectedStep());
                    resync();
                    status_ = "Door duplicated. Save to write the appended Recipe step.";
                }
                else status_ = "Could not duplicate this door.";
            }
            const bool removable=edit_.CanRemoveSelectedDoor();
            ImGui::BeginDisabled(!removable);
            if (const bool button=ImGui::Button("Remove door"); removable && (button || remove) &&
                edit_.RemoveSelectedDoor())
            {
                editable_doors_.clear();
                for (std::size_t i=0;i<project.bricks.size();++i)
                    if (project.bricks[i].id=="fate.door.basic") editable_doors_.push_back(i);
                draft_={};
                status_="Door instance removed. Undo restores it; Save writes the Recipe.";
            }
            ImGui::EndDisabled();
            if (!removable && ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
                ImGui::SetTooltip("The primary room door and explicitly identified instances are protected.");
        }
        ImGui::EndDisabled();
        scene_->TrimDoorPoses(editable_doors_.size());
        for (std::size_t i = 0; i < editable_doors_.size(); ++i)
        {
            const auto step = editable_doors_[i];
            const auto& position = drag_ && drag_->step == step ? drag_->preview : project.bricks[step].position;
            if (!scene_->SetDoorPose(PoseFromDoorHinge(position,false),i)) status_ = "Door geometry upload failed.";
        }
        if (project.character && project.character_motion) DrawMotionPreview();
        if (!status_.empty()) ImGui::TextWrapped("%s", status_.c_str());
        const auto size = ImGui::GetContentRegionAvail();
        const auto scale = ImGui::GetIO().DisplayFramebufferScale;
        const auto limit = bgfx::getCaps()->limits.maxTextureSize;
        if (size.x > 1 && size.y > 1)
        {
            const auto w = static_cast<std::uint32_t>(std::clamp(size.x * scale.x, 1.0F, float(limit)));
            const auto h = static_cast<std::uint32_t>(std::clamp(size.y * scale.y, 1.0F, float(limit)));
            scene_->SetCamera(ObservationCamera());
            const auto texture = scene_->SubmitViewport(viewport_, w, h);
            if (bgfx::isValid(texture))
            {
                const bool flip = bgfx::getCaps()->originBottomLeft;
                // Claim this press as a viewport item; otherwise ImGui can
                // interpret a drag on the display-only image as window movement.
                ImGui::InvisibleButton("##FateViewport",size,ImGuiButtonFlags_MouseButtonLeft|ImGuiButtonFlags_MouseButtonRight);
                viewport_drawn=true;
                const auto mouse = ImGui::GetMousePos();
                const auto corner = ImGui::GetItemRectMin();
                const auto end = ImGui::GetItemRectMax();
                ImGui::GetWindowDrawList()->AddImage(ImTextureRef(EditorImguiRenderer::TextureId(texture,true)),
                    corner,end,{0, flip ? 1.0F : 0.0F},{1, flip ? 0.0F : 1.0F});
                const std::array panel{corner.x,corner.y,end.x,end.y};
                const bool inside = mouse.x >= corner.x && mouse.y >= corner.y &&
                    mouse.x < end.x && mouse.y < end.y;
                const bool focused=ImGui::IsWindowFocused();
                const bool hovered=inside && ImGui::IsItemHovered();
                const bool clicked=ImGui::IsItemClicked(ImGuiMouseButton_Left) &&
                    !(orbit_ && orbit_->grabbed_panel);
                if (orbit_)
                {
                    auto& o=*orbit_;
                    auto& io=ImGui::GetIO();
                    if (o.grabbed_panel && (!inside || *o.grabbed_panel!=panel || !focused ||
                            !ImGui::IsMouseDown(ImGuiMouseButton_Right) || ImGui::IsKeyPressed(ImGuiKey_Escape)))
                        o.grabbed_panel.reset();
                    if (!drag_ && hovered && focused && ImGui::IsItemClicked(ImGuiMouseButton_Right))
                        o.grabbed_panel=panel;
                    else if (o.grabbed_panel)
                    {
                        o.yaw=std::remainder(o.yaw-io.MouseDelta.x*0.009F,6.283185307F);
                        o.elevation=std::clamp(o.elevation+io.MouseDelta.y*0.009F,-0.10F,1.30F);
                    }
                    if (!drag_ && hovered && focused && io.MouseWheel!=0.F)
                        o.range=std::clamp(o.range*std::exp(-std::clamp(io.MouseWheel,-2.F,2.F)*0.14F),0.8F,18.F);
                    // Apply the update on the following draw so overlays and
                    // hit tests below still use the exact submitted matrices.
                }
                bool consumed = drag_.has_value();
                if (drag_)
                {
                    if (!inside || drag_->panel != panel)
                        drag_.reset(); // Leaving or resizing the viewport cancels without editing the Recipe.
                    else
                    {
                        const auto& d = *drag_;
                        const auto delta_x = mouse.x - d.mouse_start[0], delta_y = mouse.y - d.mouse_start[1];
                        const auto fx = d.pixels_per_metre[0], fy = d.pixels_per_metre[1];
                        drag_->preview[d.axis] = d.original[d.axis] + (delta_x*fx + delta_y*fy)/(fx*fx + fy*fy);
                        if (ImGui::IsMouseReleased(ImGuiMouseButton_Left))
                        {
                            if (edit_.MoveSelected(d.preview)) resync();
                            drag_.reset();
                        }
                        else if (!ImGui::IsMouseDown(ImGuiMouseButton_Left)) drag_.reset();
                    }
                }
                const auto project_to_screen = [&](const std::array<float,3>& point) -> std::optional<ImVec2> {
                    const auto p = scene_->ProjectViewport(viewport_.Width(),viewport_.Height(),point);
                    if (!p) return std::nullopt;
                    return ImVec2{corner.x + (*p)[0] * size.x, corner.y + (*p)[1] * size.y};
                };
                if (show_route_ && !route_preview_.empty())
                {
                    auto* draw = ImGui::GetWindowDrawList();
                    draw->PushClipRect(corner,end,true);
                    constexpr auto path_tint = IM_COL32(105,247,176,255);
                    std::optional<ImVec2> previous;
                    for (const auto& point : route_preview_)
                    {
                        const auto marker = project_to_screen(point);
                        if (previous && marker) draw->AddLine(*previous,*marker,path_tint,2.F);
                        if (marker) draw->AddCircleFilled(*marker,4.F,path_tint);
                        previous = marker;
                    }
                    draw->PopClipRect();
                }
                if (const auto step = edit_.SelectedStep(); step &&
                    std::ranges::find(editable_doors_,*step) != editable_doors_.end())
                {
                    const auto& authored = project.bricks[*step].position;
                    const auto& display = drag_ ? drag_->preview : authored;
                    const auto world = PoseFromDoorHinge(display,false).center;
                    if (const auto center = project_to_screen(world))
                    {
                        auto* draw = ImGui::GetWindowDrawList();
                        draw->PushClipRect(corner,end,true);
                        for (const auto axis : {std::size_t{0},std::size_t{2}})
                        {
                            auto point = world;
                            point[axis] += 1.F;
                            const auto tip = project_to_screen(point);
                            if (!tip) continue;
                            const auto dx = tip->x - center->x, dy = tip->y - center->y;
                            const float length = std::hypot(dx,dy);
                            if (length < 1.F) continue;
                            const ImVec2 handle{center->x + 36.F * dx/length,center->y + 36.F * dy/length};
                            const bool over = std::hypot(mouse.x-handle.x,mouse.y-handle.y) <= 9.F;
                            const auto tint = axis == 0 ? IM_COL32(250,119,112,255) : IM_COL32(133,190,255,255);
                            draw->AddLine(*center,handle,tint,2.F);
                            draw->AddCircleFilled(handle,over ? 8.F : 6.F,tint);
                            draw->AddText({handle.x+7.F,handle.y-8.F},tint,axis == 0 ? "X" : "Z");
                            if (!consumed && clicked && over)
                            {
                                drag_ = AxisDrag{*step,axis,authored,authored,{mouse.x,mouse.y},{dx,dy},panel};
                                consumed = true;
                            }
                        }
                        draw->PopClipRect();
                    }
                }
                if (clicked && !consumed)
                {
                    if (const auto slot = scene_->PickViewportDoor(project.geometry, viewport_.Width(),
                        viewport_.Height(), (mouse.x - corner.x) / size.x, (mouse.y - corner.y) / size.y);
                        slot && *slot < editable_doors_.size() && edit_.SelectStep(editable_doors_[*slot]))
                        resync();
                }
            }
            else ImGui::TextUnformatted("Scene viewport unavailable.");
        }
    }
    ImGui::End();
    if (!viewport_drawn && orbit_) orbit_->grabbed_panel.reset();
    if (close_requested_ && edit_.IsDirty()) ImGui::OpenPopup("Unsaved Recipe");
    close_requested_ = false;
    if (ImGui::BeginPopupModal("Unsaved Recipe", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
    {
        ImGui::TextUnformatted("Close without saving the changes?");
        if (ImGui::Button("Discard and close")) { discard_ = true; ImGui::CloseCurrentPopup(); }
        ImGui::SameLine();
        if (ImGui::Button("Keep editing")) ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }
}
