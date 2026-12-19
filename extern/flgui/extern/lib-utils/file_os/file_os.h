#pragma once

#include <expected>
#include <functional>
#include <string>
#include <string_view>
#include <system_error>

#include "../strings_collection/strings_collection.h"
#include "file.h"
#include "../function_ref.h"

namespace file_os {

#ifdef _WIN32
using TFilePath = std::string_view; // for windows we always must copy becuase we are using wchar_t api (for win7 support)
#else
using TFilePath = string_view_maybe_z; // optimization for linux for not copy if source - null terminated
#endif    

bool is_exists(std::string_view path, std::error_code& ec);
bool is_exists(std::string_view path);

bool is_exists_exact_name(std::string_view path);

// fix CASE, fix separators
void fix_path_case_on_win(string256z& path);

bool is_directory(TFilePath);



std::error_code create_directory(std::string_view path);

using CopyProgressCallback = FunctionRef<bool(uint64_t, uint64_t)>; // current bytes + total bytes
std::error_code copy_file(std::string_view from,
                          std::string_view to,
                          bool allow_rewrite,
                          bool forceReadOnly,
                          CopyProgressCallback callback);

std::error_code move_file_or_folder(std::string_view path, std::string_view dest_path, bool allow_rewrite = false);

std::error_code remove_file_or_folder(std::string_view path, std::optional<bool> is_folder_hint = std::nullopt);
}  // namespace file_os