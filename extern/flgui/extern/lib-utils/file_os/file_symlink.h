#pragma once

#include <filesystem>
#include <optional>
#include <string_view>
#include <system_error>

#include "file_os.h"

namespace file_os {

inline std::error_code create_symlink(std::string_view path_src,
                                      std::string_view path_dst,
                                      std::optional<bool> is_folder_hint = std::nullopt) {
    namespace fs = std::filesystem;

    const fs::path src(reinterpret_cast<const char8_t*>(path_src.data()),
                       reinterpret_cast<const char8_t*>(path_src.data() + path_src.size()));
    const fs::path dst(reinterpret_cast<const char8_t*>(path_dst.data()),
                       reinterpret_cast<const char8_t*>(path_dst.data() + path_dst.size()));

    const bool is_dir = is_folder_hint ? *is_folder_hint : is_directory(path_src);

    std::error_code ec;
    if (is_dir) {
        fs::create_directory_symlink(src, dst, ec);
    } else {
        fs::create_symlink(src, dst, ec);
    }

    return ec;
}

}  // namespace file_os
