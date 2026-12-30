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

namespace libut_conts {

inline constexpr bool IS_DEBUG_POISON =
#ifndef NDEBUG  // debug
    true;
#else
    false;
#endif

// Uses std::realloc when !IS_DEBUG_POISON to grow the buffer for trivially copyable types.
// Safely handles self-referencing arguments in emplace_back / push_back (e.g., v.push_back(v[0]))
// by detecting aliasing against the current buffer and materializing the element on the stack.
// When IS_DEBUG_POISON != 0, every growth forces a new malloc and poisons old storage with 0xDD.
template <typename T, std::size_t INLINE_SIZE = 0>
class FastVectorRealloc {
    static_assert(alignof(T) <= __STDCPP_DEFAULT_NEW_ALIGNMENT__, "Over-aligned T is not supported");
    static_assert(std::is_nothrow_move_constructible_v<T> && std::is_nothrow_move_assignable_v<T>, "T must be nothrow movable");
    static_assert(INLINE_SIZE <= std::numeric_limits<uint32_t>::max(), "INLINE_SIZE exceeds uint32_t");

    template <std::size_t N, typename = void>
    struct InlineBuf {
        alignas(T) std::byte data[sizeof(T) * N];
    };
    template <typename Dummy>
    struct InlineBuf<0, Dummy> {};

    T* ptr = nullptr;
    uint32_t count = 0;
    uint32_t cap = 0;
#if defined(_MSC_VER)
    [[msvc::no_unique_address]] InlineBuf<INLINE_SIZE> buf;
#else
    [[no_unique_address]] InlineBuf<INLINE_SIZE> buf;
#endif

    static void poison_mem(void* p, std::size_t bytes) noexcept {
        if constexpr (IS_DEBUG_POISON) {
            if (p && bytes > 0)
                std::memset(p, 0xDD, bytes);
        }
    }

    static void relocate_elems(T* src, T* dst, uint32_t n) noexcept {
        if (n == 0)
            return;
        if constexpr (std::is_trivially_copyable_v<T>) {
            std::memcpy(dst, src, std::size_t(n) * sizeof(T));
        } else {
            std::uninitialized_move_n(src, n, dst);
            std::destroy_n(src, n);
        }
    }

    void reset_to_inline() noexcept {
        if constexpr (INLINE_SIZE > 0) {
            ptr = reinterpret_cast<T*>(buf.data);
            cap = static_cast<uint32_t>(INLINE_SIZE);
            poison_mem(ptr, sizeof(T) * INLINE_SIZE);
        } else {
            ptr = nullptr;
            cap = 0;
        }
        count = 0;
    }

    void release() noexcept {
        clear();
        if (ptr) {
            poison_mem(ptr, std::size_t(cap) * sizeof(T));
            if (!is_sbo())
                std::free(ptr);
        }
    }

    uint32_t grow_cap(uint32_t min_cap) const noexcept {
        constexpr uint32_t max_cap = std::numeric_limits<uint32_t>::max();
        if (cap == max_cap) [[unlikely]]
            std::abort();
        uint32_t doubled = cap == 0 ? 4 : (cap > (max_cap >> 1) ? max_cap : (cap << 1));
        return std::max(min_cap, doubled);
    }

    void reallocate(uint32_t new_cap) noexcept {
        const bool was_sbo = is_sbo();
        if constexpr (!IS_DEBUG_POISON) {
            if constexpr (std::is_trivially_copyable_v<T>) {
                if (!was_sbo) {
                    auto* new_ptr = static_cast<T*>(std::realloc(ptr, std::size_t(new_cap) * sizeof(T)));
                    if (!new_ptr) [[unlikely]]
                        std::abort();
                    ptr = new_ptr;
                    cap = new_cap;
                    return;
                }
            }
        }
        auto* new_ptr = static_cast<T*>(std::malloc(std::size_t(new_cap) * sizeof(T)));
        if (!new_ptr) [[unlikely]]
            std::abort();
        if (ptr) {
            relocate_elems(ptr, new_ptr, count);
            poison_mem(ptr, std::size_t(cap) * sizeof(T));
            if (!was_sbo)
                std::free(ptr);
        }
        ptr = new_ptr;
        cap = new_cap;
    }

    bool points_into_storage(const auto& arg) const noexcept {
        if (!ptr || count == 0)
            return false;
        const auto addr = reinterpret_cast<std::uintptr_t>(std::addressof(arg));
        return addr >= reinterpret_cast<std::uintptr_t>(ptr) && addr < reinterpret_cast<std::uintptr_t>(ptr + count);
    }

    template <typename... Args>
    T& emplace_back_slow(Args&&... args) noexcept {
        const uint32_t next_cap = grow_cap(0);
        if constexpr (sizeof...(Args) > 0) {
            if ((points_into_storage(args) || ...)) [[unlikely]] {
                T temp{std::forward<Args>(args)...};
                reallocate(next_cap);
                return *std::construct_at(ptr + count++, std::move(temp));
            }
        }
        reallocate(next_cap);
        return *std::construct_at(ptr + count++, std::forward<Args>(args)...);
    }

   public:
    FastVectorRealloc() noexcept { reset_to_inline(); }
    ~FastVectorRealloc() noexcept { release(); }

    FastVectorRealloc(const FastVectorRealloc&) = delete;
    FastVectorRealloc& operator=(const FastVectorRealloc&) = delete;

    FastVectorRealloc(FastVectorRealloc&& o) noexcept {
        if constexpr (INLINE_SIZE > 0) {
            if (o.is_sbo()) {
                reset_to_inline();
                relocate_elems(o.ptr, ptr, o.count);
                poison_mem(o.ptr, std::size_t(o.count) * sizeof(T));
                count = std::exchange(o.count, 0);
                return;
            }
        }
        ptr = o.ptr;
        count = o.count;
        cap = o.cap;
        o.reset_to_inline();
    }

    FastVectorRealloc& operator=(FastVectorRealloc&& o) noexcept {
        if (this != &o) {
            if constexpr (INLINE_SIZE > 0) {
                if (o.is_sbo()) {
                    clear();
                    relocate_elems(o.ptr, ptr, o.count);
                    poison_mem(o.ptr, std::size_t(o.count) * sizeof(T));
                    count = std::exchange(o.count, 0);
                    return *this;
                }
            }
            release();
            ptr = o.ptr;
            count = o.count;
            cap = o.cap;
            o.reset_to_inline();
        }
        return *this;
    }

    bool is_sbo() const noexcept {
        if constexpr (INLINE_SIZE == 0)
            return false;
        else
            return ptr == reinterpret_cast<const T*>(buf.data);
    }

    void reserve(uint32_t new_cap) noexcept {
        if (new_cap > cap) [[unlikely]]
            reallocate(new_cap);
    }

    void resize(uint32_t new_size) noexcept {
        if (new_size > count) {
            if (new_size > cap) [[unlikely]]
                reallocate(grow_cap(new_size));
            std::uninitialized_value_construct_n(ptr + count, new_size - count);
        } else if (new_size < count) {
            std::destroy_n(ptr + new_size, count - new_size);
            poison_mem(ptr + new_size, std::size_t(count - new_size) * sizeof(T));
        }
        count = new_size;
    }

    void resize_trivial_uninitialized(uint32_t new_size) noexcept
        requires(std::is_trivially_default_constructible_v<T> && std::is_trivially_destructible_v<T>)
    {
        if (new_size > cap) [[unlikely]]
            reallocate(grow_cap(new_size));
        if (new_size < count)
            poison_mem(ptr + new_size, std::size_t(count - new_size) * sizeof(T));
        count = new_size;
    }

    template <typename... Args>
    T& emplace_back(Args&&... args) noexcept {
        if (count == cap) [[unlikely]]
            return emplace_back_slow(std::forward<Args>(args)...);
        return *std::construct_at(ptr + count++, std::forward<Args>(args)...);
    }

    void push_back(const T& v) noexcept { emplace_back(v); }
    void push_back(T&& v) noexcept { emplace_back(std::move(v)); }

    void pop_back() noexcept {
        assert(count > 0);
        --count;
        std::destroy_at(ptr + count);
        poison_mem(ptr + count, sizeof(T));
    }

    void remove_at(uint32_t i) noexcept {
        assert(i < count);
        uint32_t tail = count - i - 1;
        if constexpr (std::is_trivially_copyable_v<T>) {
            if (tail)
                std::memmove(ptr + i, ptr + i + 1, std::size_t(tail) * sizeof(T));
        } else {
            for (uint32_t j = i; j < count - 1; ++j)
                ptr[j] = std::move(ptr[j + 1]);
            std::destroy_at(ptr + count - 1);
        }
        --count;
        poison_mem(ptr + count, sizeof(T));
    }

    void remove_at_unordered(uint32_t index) {
        assert(index < count);

        const uint32_t last = count - 1;

        if (index != last) {
            ptr[index] = std::move(ptr[last]);
        }

        if constexpr (!std::is_trivially_destructible_v<T>) {
            ptr[last].~T();
        }

        if constexpr (IS_DEBUG_POISON) {
            std::memset(ptr + last, 0xDD, sizeof(T));
        }

        --count;
    }

    void clear() noexcept {
        if (count > 0) {
            std::destroy_n(ptr, count);
            poison_mem(ptr, std::size_t(count) * sizeof(T));
            count = 0;
        }
    }

    auto&& operator[](this auto&& s, uint32_t i) noexcept {
        assert(i < s.count);
        return s.ptr[i];
    }
    auto&& front(this auto&& s) noexcept {
        assert(s.count > 0);
        return s.ptr[0];
    }
    auto&& back(this auto&& s) noexcept {
        assert(s.count > 0);
        return s.ptr[s.count - 1];
    }
    auto* data(this auto&& s) noexcept { return s.ptr; }
    auto* begin(this auto&& s) noexcept { return s.ptr; }
    auto* end(this auto&& s) noexcept { return s.ptr + s.count; }

    uint32_t size() const noexcept { return count; }
    uint32_t capacity() const noexcept { return cap; }
    bool empty() const noexcept { return count == 0; }
};

static_assert(sizeof(FastVectorRealloc<int, 0>) == sizeof(void*) + 2 * sizeof(uint32_t));

}  // namespace libut_conts
