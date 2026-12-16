#include "app_paths.h"
#include "native_bundle.h"
#include "native_session.h"
#include "look_capture.h"
#include "native_window.h"
#include "scene_geometry.h"
#include "physics_world.h"

#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <string_view>
#include <utility>

#ifdef FATE_NATIVE_EDITOR
#include "editor_play.h"
int RunNativeEditor(const char* path);
#endif

int main(int argc, char** argv)
{
    std::cout << std::unitbuf;
    std::cerr << std::unitbuf;
    std::string_view mode = argc > 1 ? argv[1] : "";
    if (mode == "--edit-project" && argc == 3)
    {
#ifdef FATE_NATIVE_EDITOR
        return RunNativeEditor(argv[2]);
#else
        std::cerr << "The native editor has no shader backend on this platform.\n";
        return EXIT_FAILURE;
#endif
    }
#ifdef FATE_NATIVE_EDITOR
    if (mode == "--smoke-editor-play" && argc == 3)
        return GetRequestedRenderer() == bgfx::RendererType::Vulkan ? VerifyEditorPlay(argv[2]) : EXIT_FAILURE;
#endif
    std::string bundled_project;
    std::unique_ptr<NativeBundle> bundle;
    const char* project_file = argc >= 3 ? argv[2] : nullptr;
    const bool bundle_headless=argc==2 && mode=="--smoke-bundle-headless";
    const bool explicit_bundle = argc == 2 && (mode == "--check-bundle" || mode == "--smoke-bundle" || bundle_headless);
    if (argc == 1 || explicit_bundle)
    {
        const auto root=PortableBundleRoot();
        if (!root.empty())
        {
            try
            {
                bundle=std::make_unique<NativeBundle>(std::filesystem::u8path(root));
                const auto u=bundle->ProjectPath().u8string();
                bundled_project.assign(u.begin(),u.end());
            }
            catch (const std::exception& failure)
            {
                std::cerr << "Bundle integrity check failed: " << failure.what() << '\n';
                return EXIT_FAILURE;
            }
        }
        else bundled_project=BundledProjectPath(); // Legacy macOS Resources layout.
        if (!bundled_project.empty())
        {
            project_file=bundled_project.c_str();
            mode=mode=="--check-bundle" ? "--check-world" :
                bundle_headless ? "--smoke-project-headless" :
                mode=="--smoke-bundle" ? "--smoke-project" : "--view-project";
        }
        else if (explicit_bundle)
        {
            std::cerr << "No packaged project was found beside this runtime.\n";
            return EXIT_FAILURE;
        }
    }

    const bool headless_smoke = (argc == 3 || bundle_headless) && mode == "--smoke-project-headless";
    if (headless_smoke && GetRequestedRenderer() != bgfx::RendererType::Vulkan)
    {
        std::cerr << "Headless project smoke requires the Vulkan backend.\n";
        return EXIT_FAILURE;
    }
    if (argc == 4 && (mode == "--capture-looks" || mode == "--capture-look-motion" || mode == "--capture-look-orbit"))
    {
        if (GetRequestedRenderer() != bgfx::RendererType::Vulkan)
        {
            std::cerr << "Look review currently requires the offscreen Vulkan build.\n";
            return EXIT_FAILURE;
        }
        std::string error;
        const auto review = LoadNativeProject(project_file,error);
        if (!review) { std::cerr << error << '\n'; return EXIT_FAILURE; }
        const auto capture=mode=="--capture-look-orbit" ? NativeLookCapture::Orbit :
            mode=="--capture-look-motion" ? NativeLookCapture::Motion : NativeLookCapture::Still;
        return CaptureNativeLooks(*review,argv[3],capture);
    }
    const bool check_save = argc == 4 && mode == "--check-save";
    const bool project_mode = headless_smoke || check_save || (project_file != nullptr &&
        (mode == "--check-project" || mode == "--check-world" || mode == "--check-navigator" || mode == "--view-project" || mode == "--smoke-project"));
    const bool check_world = project_mode && mode == "--check-world";
    const bool view = (argc == 3 && mode == "--view-glb") || (project_mode && mode == "--view-project");
    const bool inspect = argc == 3 && mode == "--inspect-glb";
    const bool smoke_test = headless_smoke || ((argc == 2 || argc == 3) && mode == "--smoke-test") ||
        (project_mode && mode == "--smoke-project");
    std::optional<SceneGeometry> geometry;
    std::optional<NativeProject> project;
    if (project_mode)
    {
        std::string error;
        project = bundle ? LoadNativeProjectWithFileAccess(project_file,error,*bundle) :
            LoadNativeProject(project_file,error);
        if (!project)
        {
            std::cerr << project_file << ": " << error << '\n';
            return EXIT_FAILURE;
        }
        if (bundle)
        {
            try { bundle->CheckProjectClosure(); }
            catch (const std::exception& failure)
            {
                std::cerr << "Bundle verification failed: " << failure.what() << '\n';
                return EXIT_FAILURE;
            }
            std::cout << "Fate bundle verified " << bundle->FileCount()
                << " file hashes and the exact project dependency closure.\n";
        }
        std::cout << "Fate Recipe " << project->recipe_id << " loaded asset " << project->asset_id
                  << " and " << project->bricks.size() << " verified Brick instance(s).\n";
        for (const auto& brick : project->bricks)
        {
            std::cout << "Brick " << brick.id << '@' << brick.version;
            if (brick.locked)
            {
                std::cout << " locked=" << std::boolalpha << *brick.locked;
            }
            std::cout << '\n';
        }
        if (mode == "--check-navigator")
        {
            if (VerifyNavigatorDoorCollision(project->geometry)) return EXIT_SUCCESS;
            std::cerr << "Native navigation obstacle acceptance failed.\n";
            return EXIT_FAILURE;
        }
        if (mode == "--check-project")
        {
            return EXIT_SUCCESS;
        }
    }
    else if (inspect || view || (smoke_test && argc == 3))
    {
        std::string error;
        geometry = LoadGlbGeometry(argv[2], error);
        if (!geometry)
        {
            std::cerr << argv[2] << ": " << error << '\n';
            return EXIT_FAILURE;
        }
        std::cout << "GLB loaded: " << geometry->positions.size() / 3 << " vertices, "
                  << geometry->triangles.size() / 3 << " triangles.\n";
        if (inspect)
        {
            return EXIT_SUCCESS;
        }
    }
    if (argc != 1 && !smoke_test && !view && !check_world && !check_save)
    {
        std::cerr << "Usage: fate_native_room [--smoke-test [navigation-fixture.glb] | --inspect-glb FILE.glb | --view-glb FILE.glb]\n"
                     "       fate_native_room [--check-project | --check-world | --check-navigator | --view-project | --smoke-project] PROJECT.json\n"
                     "       fate_native_room --smoke-project-headless PROJECT.json  (Vulkan)\n"
                     "       fate_native_room --edit-project PROJECT.json\n"
                     "       fate_native_room --check-save PROJECT.json SNAPSHOT.json\n"
                     "       fate_native_room [--check-bundle | --smoke-bundle | --smoke-bundle-headless]\n"
                     "       fate_native_room [--capture-looks | --capture-look-motion | --capture-look-orbit] PROJECT.json NEW_DIRECTORY (Vulkan)\n";
        return EXIT_FAILURE;
    }

    std::unique_ptr<WorldKernel> world_kernel;
    const ProjectBrick* door_brick = nullptr;
    if (project)
    {
        const auto first_door = std::ranges::find_if(project->bricks,
            [](const auto& brick) { return brick.locked.has_value(); });
        if (first_door != project->bricks.end())
        {
            door_brick = &*first_door;
            if (check_save)
            {
                if (!VerifyWorldSave(*project, std::filesystem::u8path(argv[3]), *door_brick->locked))
                {
                    std::cerr << "Rust World Kernel disk snapshot could not be restored across processes.\n";
                    return EXIT_FAILURE;
                }
                std::cout << "Rust World Kernel restored a disk snapshot in a new process.\n";
                return EXIT_SUCCESS;
            }
            world_kernel = std::make_unique<WorldKernel>();
            if (!world_kernel->Start(*project))
            {
                return EXIT_FAILURE;
            }
            if (smoke_test || check_world)
            {
                if (!VerifyWorldKernel(*world_kernel, *first_door->locked))
                {
                    std::cerr << "Rust World Kernel door or snapshot verification failed.\n";
                    return EXIT_FAILURE;
                }
                std::cout << "Rust World Kernel verified denial, unlock, interaction, and snapshot replay.\n";
            }
        }
        if (check_world || check_save)
        {
            return world_kernel ? EXIT_SUCCESS : EXIT_FAILURE;
        }
    }

    if (project) geometry = std::move(project->geometry);
    return RunNativeSession(project, geometry, door_brick, std::move(world_kernel),
        project_mode ? project_file : nullptr, smoke_test, headless_smoke);
}
