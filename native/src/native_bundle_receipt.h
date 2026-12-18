#pragma once

#include "native_session.h"

#include <json.hpp>

#include <array>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <stdexcept>

struct NativeBundleReceipt
{
    enum Stage { FileIntegrity, ProjectClosure, WorldKernel, GraphicsSmoke, StageCount };
    enum class Status { NotRun, Failed, Passed };

    explicit NativeBundleReceipt(const std::filesystem::path& output, std::string_view invocation)
        : mode(invocation)
    {
        // Exclusive creation protects an older receipt, an existing input, and symlink targets.
#ifdef _WIN32
        file.reset(_wfopen(output.c_str(),L"wbx"));
#else
        file.reset(std::fopen(output.c_str(),"wbx"));
#endif
        if (!file) throw std::runtime_error("cannot create new receipt file (existing paths are not overwritten)");
    }

    void Begin(Stage stage, std::string_view failure)
    {
        stages[stage]=Status::Failed;
        diagnostic=failure;
    }

    void Pass(Stage stage)
    {
        stages[stage]=Status::Passed;
        diagnostic.clear();
    }

    int Finish(int exit_code)
    {
        using nlohmann::json;
        const auto nullable=[](const std::string& text) -> json {
            return text.empty() ? json(nullptr) : json(text);
        };
        json report{
            {"format",1}, {"mode",mode}, {"result",exit_code==EXIT_SUCCESS ? "passed" : "failed"},
            {"manifest_sha256",nullable(manifest_sha256)}, {"verified_file_count",file_count ? json(file_count) : json(nullptr)},
            {"recipe_id",nullable(recipe)}, {"asset_id",nullable(asset)},
            {"graphics",{{"backend",nullable(smoke.backend)}, {"submitted_frames",smoke.frames ? json(smoke.frames) : json(nullptr)},
                         {"desktop_swapchain_tested",false}}},
            {"art_acceptance","not_run"}, {"build_verification","not_run"}, {"diagnostic",nullable(diagnostic)}
        };
        constexpr std::array keys{"file_integrity","project_closure","world_kernel","offscreen_graphics_smoke"};
        for (std::size_t i=0;i<stages.size();++i)
            report["stages"][keys[i]]=stages[i]==Status::Passed ? "passed" : stages[i]==Status::Failed ? "failed" : "not_run";
        const auto bytes=report.dump(2,' ',false,json::error_handler_t::replace)+"\n";
        const bool written=std::fwrite(bytes.data(),1,bytes.size(),file.get())==bytes.size();
        const int closed=std::fclose(file.release());
        if (!written || closed!=0)
        {
            std::cerr << "Could not write complete bundle receipt; discard the output.\n";
            return EXIT_FAILURE;
        }
        return exit_code;
    }

    std::string mode, manifest_sha256, recipe, asset, diagnostic;
    std::size_t file_count{};
    NativeSmokeEvidence smoke;
    std::array<Status,StageCount> stages{};
    struct CloseFile { void operator()(std::FILE* handle) const { std::fclose(handle); } };
    std::unique_ptr<std::FILE,CloseFile> file;
};
