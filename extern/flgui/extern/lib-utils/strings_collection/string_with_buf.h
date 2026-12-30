#pragma once

#include <algorithm>
#include <cassert>
#include <cstring>
#include <format>
#include <memory>
#include <string_view>
#include <array>

template <size_t SSO_LEN, class CharT = char, class SizeT = uint32_t>
class _string_with_buf {

    static_assert(SSO_LEN >= 1, "SSO_LEN must be at least 1 for null-terminator");

    using SV = std::basic_string_view<CharT>;

    CharT* m_ptr;
    SizeT m_size;
    SizeT m_capacity;
    std::array<CharT, SSO_LEN> buffer;

    constexpr static size_t AVALIABLE_LEN = SSO_LEN - 1;  // zero terminated

    bool is_large() const noexcept { return m_ptr != buffer.data(); }

    void reset_to_empty_sso() noexcept {
        m_size = 0;
        m_ptr = buffer.data();
        buffer[0] = 0;
        m_capacity = AVALIABLE_LEN;
    }

    void release() {
        if (is_large()) {
            delete[] m_ptr;
        }
    }

    void setup_size_z(size_t size) {
        m_size = size;
        assert(m_size < capacity() + 1);
        data()[m_size] = 0;
    }

    void alloc_chunk_16(size_t min_len) {
        size_t req_bytes = (min_len + 1) * sizeof(CharT);
        size_t aligned_bytes = (req_bytes + 15) & ~size_t(15);
        size_t count = aligned_bytes / sizeof(CharT);

        m_ptr = new CharT[count];
        m_capacity = count - 1;
    }

    // set exact new capacity
    template <bool isRelease = true, bool isCopy = true>
    void grow_exact_no_check(size_t min_len) {
        auto old_ptr = m_ptr;
        alloc_chunk_16(min_len);
        if constexpr (isCopy) {
            std::memcpy(m_ptr, old_ptr, m_size * sizeof(CharT));
            m_ptr[m_size] = 0;
        }
        if constexpr (isRelease) {
            if (old_ptr != buffer.data())
                delete[] old_ptr;
        }
    }

    // set exact capacity
    template <bool isRelease = true, bool isCopy = true>
    void grow_exact(size_t new_cap) {
        if (new_cap <= capacity())
            return;
        grow_exact_no_check<isRelease, isCopy>(new_cap);
    }

    // double current capacity
    template <bool isRelease = true>
    void grow_exp(size_t new_cap) {
        if (new_cap <= capacity())
            return;
        return grow_exact_no_check<isRelease>(std::max(new_cap, capacity() * 2));
    }

    template <bool is_mem_move = false>
    auto assign_sv(SV sv) {
        // If sv points inside this buffer, sv.size() <= capacity(),
        // so grow_exact will never reallocate or free old_ptr.        
        grow_exact<true, false>(sv.size());
        if constexpr (is_mem_move) {
            std::memmove(m_ptr, sv.data(), sv.size() * sizeof(CharT));
        } else {
            std::memcpy(m_ptr, sv.data(), sv.size() * sizeof(CharT));
        }
        setup_size_z(sv.size());
    }

    CharT* init_old_holder() { return is_large() ? m_ptr : 0; }
    void delete_old_holder(CharT* holder) {
        if (holder != m_ptr)
            delete[] holder;  // delete zero - ok
    }

    void construct_from_sv(SV sv) {
        if (sv.size() > AVALIABLE_LEN) {
            alloc_chunk_16(sv.size());
        } else {
            m_capacity = AVALIABLE_LEN;
            m_ptr = buffer.data();
        }
        std::memcpy(m_ptr, sv.data(), sv.size() * sizeof(CharT));
        setup_size_z(sv.size());
    }

   public:
    //  ----------------- CONSTRUCTORS

    // 1. Конструктор по умолчанию
    _string_with_buf() noexcept { reset_to_empty_sso(); }

    template <typename T>
        requires std::is_convertible_v<const T&, SV>
    _string_with_buf(const T& other) {
        construct_from_sv(other);
    }

    _string_with_buf(const _string_with_buf& sv) { construct_from_sv(sv); }

    // 3. Конструктор перемещения (Move Constructor)
    _string_with_buf(_string_with_buf&& other) noexcept {
        if (other.is_large()) {
            m_ptr = other.m_ptr;
            m_capacity = other.m_capacity;
        } else {
            m_ptr = buffer.data();
            m_capacity = AVALIABLE_LEN;
            std::memcpy(m_ptr, other.data(), (other.size() + 1) * sizeof(CharT));  // +1 copy with zero
        }
        m_size = other.m_size;
        other.reset_to_empty_sso();
    }

    // ---------------- OPERATOR=

    // 4. Оператор копирующего присваивания (Copy Assignment)
    _string_with_buf& operator=(const _string_with_buf& other) noexcept {
        if (this == &other)
            return *this;
        assign_sv(other);
        return *this;
    }

    template <typename T>
        requires std::is_convertible_v<const T&, SV>
    _string_with_buf& operator=(const T& other) noexcept {
        // when assign string_view we do not need free-protection (because self-assign never free), but need memmove
        assign_sv<true>(other);  // protect from self assign
        return *this;
    }

    // 5. Оператор перемещающего присваивания (Move Assignment)
    _string_with_buf& operator=(_string_with_buf&& other) noexcept {
        if (this == &other)
            return *this;

        if (other.is_large()) {
            release();
            m_ptr = other.m_ptr;
            m_capacity = other.m_capacity;
            m_size = other.m_size;
        } else {
            assign_sv(other);
        }

        other.reset_to_empty_sso();
        return *this;
    }

    // Деструктор
    ~_string_with_buf() { release(); }

    // ---------------------- API

    const CharT* data() const noexcept { return m_ptr; }
    CharT* data() noexcept { return m_ptr; }
    size_t size() const noexcept { return m_size; }
    CharT* begin() { return data(); }
    const CharT* begin() const { return data(); }
    CharT* end() { return data() + size(); }
    const CharT* end() const { return data() + size(); }
    bool empty() const noexcept { return size() == 0; }
    size_t capacity() const noexcept { return m_capacity; }
    const CharT* c_str() const noexcept { return data(); }
    CharT back() const noexcept { return data()[size() - 1]; }
    CharT operator[](size_t index) const noexcept { return data()[index]; }
    CharT& operator[](size_t index) noexcept { return data()[index]; }
    operator SV() const noexcept { return SV(data(), size()); }
    SV to_string_view() const { return (SV)(*this); }

    void clear() {
        release();
        reset_to_empty_sso();
    }

    void push_back(CharT c) {
        grow_exp(size() + 1);
        data()[m_size] = c;
        setup_size_z(m_size + 1);
    }

    void resize_uninitialized(size_t new_size) {
        if (new_size == 0) {
            clear();
            return;
        }
        grow_exp(new_size);
        setup_size_z(new_size);
    }

    void resize(size_t new_size, CharT ch = CharT{}) {
        if (new_size == 0) {
            clear();
            return;
        }
        size_t old_size = size();
        grow_exp(new_size);
        if (new_size > old_size) {
            std::fill_n(data() + old_size, new_size - old_size, ch);
        }
        setup_size_z(new_size);
    }

    template <typename T>
        requires std::is_convertible_v<const T&, SV>
    _string_with_buf& append(const T& obj) {
        // we need protection from self append
        auto holder = init_old_holder();

        auto sv = (SV)obj;
        auto new_size = size() + sv.size();
        grow_exp<false>(new_size);  // do not free old data!
        std::memcpy(m_ptr + m_size, sv.data(),
                    sv.size() * sizeof(CharT));  // memcpy is ok, even on self append, because memory do no intersect
        setup_size_z(new_size);

        delete_old_holder(holder);
        return *this;
    }

    _string_with_buf& append(const CharT* s) { return append((SV)s); }

    void reserve(size_t new_cap) { grow_exact(new_cap); }

    template <typename... Args>
    void format(std::format_string<Args...> fmt, Args&&... args) {
        auto result = std::format_to_n(data(), capacity(), fmt, FORWARD(args)...);
        if (static_cast<size_t>(result.size) > capacity()) {
            reserve(result.size);
            result = std::format_to_n(data(), capacity(), fmt, FORWARD(args)...);
        }
        setup_size_z(result.size);
    }

    template <typename T>
        requires std::is_convertible_v<const T&, SV>
    [[nodiscard]] friend bool operator==(const _string_with_buf& lhs, const T& rhs) noexcept {
        return static_cast<SV>(lhs) == static_cast<SV>(rhs);
    }

    template <typename T>
        requires std::is_convertible_v<const T&, SV>
    [[nodiscard]] friend auto operator<=>(const _string_with_buf& lhs, const T& rhs) noexcept {
        return static_cast<SV>(lhs) <=> static_cast<SV>(rhs);
    }
};
