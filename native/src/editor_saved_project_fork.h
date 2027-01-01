#pragma once
#include "native_edit_session.h"

// CPU-only editor action shared by File-menu UI and headless acceptance.
// This deliberately does not replace the active editor session. Panel-local
// drafts do not have a unified dirty registry; a separate explicit Open
// action is required to switch after the owner resolves those drafts.
inline std::string SavedProjectForkBlockReason(const NativeEditSession& source,bool busy)
{
    if(busy)return "Finish the active editor operation before forking.";
    if(!source.HasSource()||source.IsDirty())return "Save and reopen the source Project before forking its bound revision.";
    if(source.Project().SelectedFidelity()!=source.SavedFidelity()||source.ActorOutlinePreview()||
       !source.PresentationMoodPreview().empty()||source.SceneKeyLightPreview()||source.SceneWindPreview()||
       source.SceneShadowPreview()||source.ActorKeyLightPreview()||source.ActorKeySpacePreview()||source.FaceKeyPreview())
        return "Apply or discard active presentation previews before forking the saved revision.";
    return {};
}
inline std::optional<NativeEditSession> PrepareSavedProjectFork(const NativeEditSession& source,
    const std::filesystem::path& destination,bool acknowledged_saved_only,bool busy,std::string& error)
{
    error=SavedProjectForkBlockReason(source,busy);
    if(!error.empty())return std::nullopt;
    if(!acknowledged_saved_only){
        error="Acknowledge that the fork contains saved bound assets only, not local drafts or a full backup.";
        return std::nullopt;
    }
    return source.ForkSavedProjectRevision(destination,error);
}


// Optional direct catalog path, never inferred from a descriptor or used
// as fallback for the default bound-only action.
inline std::optional<NativeEditSession::SavedHairCatalogReview> ReviewSavedHairCatalogForFork(
    const NativeEditSession& source,bool include_explicitly,bool busy,std::string& error)
{
    error=SavedProjectForkBlockReason(source,busy);
    if(!error.empty())return std::nullopt;
    if(!include_explicitly){
        error="Explicitly select Include reviewed hair catalog before reviewing.";
        return std::nullopt;
    }
    return source.ReviewSavedHairCatalogClosure(error);
}
inline std::optional<NativeEditSession> PrepareSavedProjectForkWithReviewedHairCatalog(
    const NativeEditSession& source,const std::filesystem::path& destination,
    bool include_explicitly,bool acknowledged_saved_only,bool busy,
    const NativeEditSession::SavedHairCatalogReview* reviewed,std::string& error)
{
    error=SavedProjectForkBlockReason(source,busy);
    if(!error.empty())return std::nullopt;
    if(!include_explicitly||!acknowledged_saved_only){
        error="Explicitly select and acknowledge the reviewed hair catalog fork scope.";
        return std::nullopt;
    }
    if(!reviewed){
        error="Review the actual complete hair catalog closure before creating this fork.";
        return std::nullopt;
    }
    return source.ForkSavedProjectRevisionWithReviewedHairCatalog(destination,*reviewed,error);
}
