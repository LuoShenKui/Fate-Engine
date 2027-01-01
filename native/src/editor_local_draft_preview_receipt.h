#pragma once
#include <cstddef>
#include <string_view>
namespace fate::editor_local_draft_detail {
// Value-only protocol validation; never confers source or runtime authority.
bool ReceiptMatches(std::string_view bytes,std::string_view sha,std::size_t actors);
}
