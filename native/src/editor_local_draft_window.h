#pragma once
#include "native_bounded_actor_draft.h"
#include <memory>
#include <filesystem>
#include <string>
#include <string_view>

// Separate optional Linux live companion. No renderer or world owner here.
class EditorLocalDraftWindow final
{
public:
    EditorLocalDraftWindow();
    ~EditorLocalDraftWindow();
    EditorLocalDraftWindow(const EditorLocalDraftWindow&)=delete;
    EditorLocalDraftWindow& operator=(const EditorLocalDraftWindow&)=delete;
    bool Start(const std::filesystem::path&,std::string_view,std::size_t,std::string&);
    void Poll(std::string&);
    void Stop(std::string&);
    bool Running()const noexcept;
private:
    struct State;
    std::unique_ptr<State> state_;
};
