#pragma once

#include <cstdint>
#include <string_view>

#include "../containers/fast_vector.h"
#include "../strings_collection/string_with_buf.h"

namespace native_process {

class ProcessArgs {
    static constexpr size_t INLINE_ARGS = 8;

    struct Span {
        uint32_t offset;
        uint32_t size;
    };

    _string_with_buf<256> buf_;
    libut_conts::FastVectorRealloc<Span, INLINE_ARGS> spans_;

   public:
    ProcessArgs() = default;

    void add(std::string_view arg) {
        const auto offset = static_cast<uint32_t>(buf_.size());
        const auto size = static_cast<uint32_t>(arg.size());

        buf_.append(arg);
        buf_.push_back('\0');  // Гарантируем null-termination в буфере

        spans_.emplace_back(offset, size);
    }

    // Собирает и возвращает вектор null-terminated string_view (без аллокаций до INLINE_ARGS штук)
    auto get_all_sv_z() const {
        libut_conts::FastVectorRealloc<std::string_view, INLINE_ARGS> res;
        res.reserve(spans_.size());

        const char* base = buf_.data();
        for (const auto& s : spans_) {
            res.emplace_back(base + s.offset, s.size);
        }
        return res;
    }

    // Собирает массив указателей const char* с завершающим nullptr для POSIX (execv / posix_spawn)

    auto get_all_argv() const {
        libut_conts::FastVectorRealloc<char*, INLINE_ARGS> res;
        const size_t total = spans_.size() + 1;
        res.reserve(total);

        char* base = const_cast<char*>(buf_.data());
        for (const auto& s : spans_) {
            res.emplace_back(base + s.offset);
        }
        res.emplace_back(nullptr);
        return res;
    }

    void clear() noexcept {
        buf_.clear();
        spans_.clear();
    }

    bool empty() const noexcept { return spans_.empty(); }
    size_t size() const noexcept { return spans_.size(); }

    void reserve_elements(uint32_t elements_count){
        spans_.reserve(elements_count);
    }
};
}  // namespace native_process
