#pragma once

#include <algorithm>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <memory>
#include <type_traits>
#include <utility>

namespace libut_cnts {

// Uses std::realloc in Release builds to grow the buffer for trivially copyable types.
// RESTRICTION: Do NOT pass references to elements or sub-fields residing inside this vector
// into emplace_back / push_back (e.g., v.push_back(v[0])). Reallocation frees the old buffer
// before constructing the new element, resulting in a dangling reference (UB).
// DEBUG PROTECTION: In Debug builds (!NDEBUG), every growth forces a new malloc allocation
// and poisons the old buffer with 0xDD before freeing to expose dangling references early.
template <typename T>
class FastVectorRealloc {
    static_assert(alignof(T) <= __STDCPP_DEFAULT_NEW_ALIGNMENT__, "Over-aligned T is not supported");
    static_assert(std::is_nothrow_move_constructible_v<T> && std::is_nothrow_move_assignable_v<T>, "T must be nothrow movable");

    T* ptr = nullptr;
    uint32_t count = 0;
    uint32_t cap = 0;

    void release() noexcept {
        clear();
        std::free(ptr);
    }

    uint32_t grow_cap(uint32_t min_cap) const noexcept {
        constexpr uint32_t max_cap = std::numeric_limits<uint32_t>::max();
        if (cap == max_cap) [[unlikely]] std::abort();
        uint32_t doubled = cap == 0 ? 4 : (cap > (max_cap >> 1) ? max_cap : (cap << 1));
        return std::max(min_cap, doubled);
    }

    void reallocate(uint32_t new_cap) noexcept {
#ifdef NDEBUG
        if constexpr (std::is_trivially_copyable_v<T>) {
            auto* new_ptr = static_cast<T*>(std::realloc(ptr, std::size_t(new_cap) * sizeof(T)));
            if (!new_ptr) [[unlikely]] std::abort();
            ptr = new_ptr;
            cap = new_cap;
            return;
        }
#endif
        auto* new_ptr = static_cast<T*>(std::malloc(std::size_t(new_cap) * sizeof(T)));
        if (!new_ptr) [[unlikely]] std::abort();

        if (ptr) {
            if (count > 0) {
                if constexpr (std::is_trivially_copyable_v<T>) {
                    std::memcpy(new_ptr, ptr, std::size_t(count) * sizeof(T));
                } else {
                    std::uninitialized_move_n(ptr, count, new_ptr);
                    std::destroy_n(ptr, count);
                }
            }
#ifndef NDEBUG
            std::memset(static_cast<void*>(ptr), 0xDD, std::size_t(cap) * sizeof(T));
#endif
            std::free(ptr);
        }
        ptr = new_ptr;
        cap = new_cap;
    }

public:
    FastVectorRealloc() noexcept = default;
    ~FastVectorRealloc() noexcept { release(); }

    FastVectorRealloc(const FastVectorRealloc&) = delete;
    FastVectorRealloc& operator=(const FastVectorRealloc&) = delete;

    FastVectorRealloc(FastVectorRealloc&& o) noexcept
        : ptr(std::exchange(o.ptr, nullptr)), count(std::exchange(o.count, 0)), cap(std::exchange(o.cap, 0)) {}

    FastVectorRealloc& operator=(FastVectorRealloc&& o) noexcept {
        if (this != &o) {
            release();
            ptr = std::exchange(o.ptr, nullptr);
            count = std::exchange(o.count, 0);
            cap = std::exchange(o.cap, 0);
        }
        return *this;
    }

    void reserve(uint32_t new_cap) noexcept {
        if (new_cap > cap) [[unlikely]] reallocate(new_cap);
    }

    void resize(uint32_t new_size) noexcept {
        if (new_size > count) {
            if (new_size > cap) [[unlikely]] reallocate(grow_cap(new_size));
            std::uninitialized_value_construct_n(ptr + count, new_size - count);
        } else if (new_size < count) {
            std::destroy_n(ptr + new_size, count - new_size);
        }
        count = new_size;
    }

    void resize_trivial_uninitialized(uint32_t new_size) noexcept
        requires (std::is_trivially_default_constructible_v<T> && std::is_trivially_destructible_v<T>) {
        if (new_size > cap) [[unlikely]] reallocate(grow_cap(new_size));
        count = new_size;
    }

    T& emplace_back(auto&&... args) noexcept {
        if (count == cap) [[unlikely]] {
            reallocate(grow_cap(0));
        }
        return *std::construct_at(ptr + count++, std::forward<decltype(args)>(args)...);
    }

    void push_back(const T& v) noexcept { emplace_back(v); }
    void push_back(T&& v) noexcept { emplace_back(std::move(v)); }

    void pop_back() noexcept {
        assert(count > 0);
        std::destroy_at(ptr + --count);
    }

    void remove_at(uint32_t i) noexcept {
        assert(i < count);
        uint32_t tail = count - i - 1;
        if constexpr (std::is_trivially_copyable_v<T>) {
            if (tail) std::memmove(ptr + i, ptr + i + 1, std::size_t(tail) * sizeof(T));
        } else {
            for (uint32_t j = i; j < count - 1; ++j) ptr[j] = std::move(ptr[j + 1]);
            std::destroy_at(ptr + count - 1);
        }
        --count;
    }

    void clear() noexcept {
        if (count > 0) {
            std::destroy_n(ptr, count);
            count = 0;
        }
    }

    auto&& operator[](this auto&& s, uint32_t i) noexcept { assert(i < s.count); return s.ptr[i]; }
    auto&& front(this auto&& s) noexcept { assert(s.count > 0); return s.ptr[0]; }
    auto&& back(this auto&& s) noexcept { assert(s.count > 0); return s.ptr[s.count - 1]; }
    auto* data(this auto&& s) noexcept { return s.ptr; }
    auto* begin(this auto&& s) noexcept { return s.ptr; }
    auto* end(this auto&& s) noexcept { return s.ptr + s.count; }

    uint32_t size() const noexcept { return count; }
    uint32_t capacity() const noexcept { return cap; }
    bool empty() const noexcept { return count == 0; }
};

} // namespace libut_cnts
