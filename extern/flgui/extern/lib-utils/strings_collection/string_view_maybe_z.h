#pragma once

#include <cassert>
#include <compare>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <string>
#include <string_view>

template <std::size_t StackSize = 256>
class string_stack_ensure_z;

class string_view_maybe_z {
private:
    const char* data_;
    uint32_t    size_;
    bool        is_null_term_;

    static constexpr uint32_t clamp_size(std::size_t len) noexcept {
        assert(len <= std::numeric_limits<uint32_t>::max() && "String length exceeds uint32_t");
        return static_cast<uint32_t>(len);
    }

public:
    using value_type      = char;
    using pointer         = const char*;
    using const_pointer   = const char*;
    using reference       = const char&;
    using const_reference = const char&;
    using const_iterator  = const char*;
    using iterator        = const_iterator;
    using size_type       = uint32_t;

    static constexpr size_type npos = std::numeric_limits<uint32_t>::max();

    // 1. Конструкторы
    constexpr string_view_maybe_z() noexcept
    : data_("")
    , size_(0)
    , is_null_term_(true) {}

    constexpr string_view_maybe_z(const std::string& str) noexcept
    : data_(str.data())
    , size_(clamp_size(str.size()))
    , is_null_term_(true) {}

    constexpr string_view_maybe_z(std::string_view sv) noexcept
    : data_(sv.data())
    , size_(clamp_size(sv.size()))
    , is_null_term_(false) {}

    string_view_maybe_z(std::nullptr_t) = delete;

    [[nodiscard]] static constexpr string_view_maybe_z from_z(const char* str, size_type len) noexcept {
        assert(str != nullptr && str[len] == '\0' && "Buffer must be null-terminated at len");
        string_view_maybe_z res;
        res.data_ = str;
        res.size_ = len;
        res.is_null_term_ = true;
        return res;
    }

    template <std::size_t StackSize = 256>
    [[nodiscard]] string_stack_ensure_z<StackSize> ensure_z() const;

    // 2. Проверки и доступ к данным
    [[nodiscard]] constexpr bool is_null_terminated() const noexcept { return is_null_term_; }
    [[nodiscard]] constexpr std::string_view to_string_view() const noexcept { return {data_, size_}; }
    constexpr operator std::string_view() const noexcept { return to_string_view(); }

    [[nodiscard]] constexpr const char* c_str() const noexcept {
        assert(is_null_term_ && "c_str() called on non-null-terminated string_view_maybe_z");
        return data_;
    }

    [[nodiscard]] constexpr const char* data() const noexcept { return data_; }
    [[nodiscard]] constexpr size_type size() const noexcept { return size_; }
    [[nodiscard]] constexpr size_type length() const noexcept { return size_; }
    [[nodiscard]] constexpr bool empty() const noexcept { return size_ == 0; }

    [[nodiscard]] constexpr const_reference operator[](size_type pos) const noexcept {
        assert(pos < size_);
        return data_[pos];
    }

    [[nodiscard]] constexpr const_reference front() const noexcept {
        assert(size_ > 0);
        return data_[0];
    }

    [[nodiscard]] constexpr const_reference back() const noexcept {
        assert(size_ > 0);
        return data_[size_ - 1];
    }

    [[nodiscard]] constexpr const_iterator begin() const noexcept { return data_; }
    [[nodiscard]] constexpr const_iterator end() const noexcept { return data_ + size_; }
    [[nodiscard]] constexpr const_iterator cbegin() const noexcept { return data_; }
    [[nodiscard]] constexpr const_iterator cend() const noexcept { return data_ + size_; }

    // 3. Поиск и проверки
    [[nodiscard]] constexpr bool starts_with(std::string_view sv) const noexcept { return to_string_view().starts_with(sv); }
    [[nodiscard]] constexpr bool starts_with(char c) const noexcept { return to_string_view().starts_with(c); }
    [[nodiscard]] constexpr bool ends_with(std::string_view sv) const noexcept { return to_string_view().ends_with(sv); }
    [[nodiscard]] constexpr bool ends_with(char c) const noexcept { return to_string_view().ends_with(c); }
    [[nodiscard]] constexpr bool contains(std::string_view sv) const noexcept { return to_string_view().contains(sv); }
    [[nodiscard]] constexpr bool contains(char c) const noexcept { return to_string_view().contains(c); }

    [[nodiscard]] constexpr size_type find(std::string_view sv, size_type pos = 0) const noexcept {
        auto res = to_string_view().find(sv, pos);
        return res == std::string_view::npos ? npos : static_cast<size_type>(res);
    }
    [[nodiscard]] constexpr size_type find(char c, size_type pos = 0) const noexcept {
        auto res = to_string_view().find(c, pos);
        return res == std::string_view::npos ? npos : static_cast<size_type>(res);
    }
    [[nodiscard]] constexpr size_type rfind(std::string_view sv, size_type pos = npos) const noexcept {
        std::size_t p = (pos == npos) ? std::string_view::npos : pos;
        auto res = to_string_view().rfind(sv, p);
        return res == std::string_view::npos ? npos : static_cast<size_type>(res);
    }
    [[nodiscard]] constexpr size_type rfind(char c, size_type pos = npos) const noexcept {
        std::size_t p = (pos == npos) ? std::string_view::npos : pos;
        auto res = to_string_view().rfind(c, p);
        return res == std::string_view::npos ? npos : static_cast<size_type>(res);
    }

    // 4. Модификаторы границ
    constexpr void remove_prefix(size_type n) noexcept {
        assert(n <= size_);
        data_ += n;
        size_ -= n;
    }

    constexpr void remove_suffix(size_type n) noexcept {
        assert(n <= size_);
        size_ -= n;
        if (n > 0) {
            is_null_term_ = false;
        }
    }

    [[nodiscard]] constexpr string_view_maybe_z substr(size_type pos = 0, size_type count = npos) const noexcept {
        assert(pos <= size_);
        size_type actual_count = (count > size_ - pos) ? (size_ - pos) : count;
        bool keeps_z = is_null_term_ && (pos + actual_count == size_);
        string_view_maybe_z res;
        res.data_ = data_ + pos;
        res.size_ = actual_count;
        res.is_null_term_ = keeps_z;
        return res;
    }

    constexpr void swap(string_view_maybe_z& other) noexcept {
        std::swap(data_, other.data_);
        std::swap(size_, other.size_);
        std::swap(is_null_term_, other.is_null_term_);
    }

    // 5. Операторы сравнения
    friend constexpr bool operator==(string_view_maybe_z lhs, string_view_maybe_z rhs) noexcept {
        return lhs.to_string_view() == rhs.to_string_view();
    }
    friend constexpr auto operator<=>(string_view_maybe_z lhs, string_view_maybe_z rhs) noexcept {
        return lhs.to_string_view() <=> rhs.to_string_view();
    }
    friend constexpr bool operator==(string_view_maybe_z lhs, std::string_view rhs) noexcept {
        return lhs.to_string_view() == rhs;
    }
    friend constexpr auto operator<=>(string_view_maybe_z lhs, std::string_view rhs) noexcept {
        return lhs.to_string_view() <=> rhs;
    }
};

static_assert(sizeof(string_view_maybe_z) == 16);
static_assert(std::is_trivially_copyable_v<string_view_maybe_z>);

// RAII-буфер для гарантированного получения \0 на стеке или в куче
template <std::size_t StackSize>
class string_stack_ensure_z {
private:
    const char* ptr_;
    char*       heap_buf_ = nullptr;
    uint32_t    size_;
    char        stack_buf_[StackSize];

public:
    explicit string_stack_ensure_z(string_view_maybe_z sv)
    : size_(sv.size()) {
        if (sv.is_null_terminated()) {
            ptr_ = sv.data();
            return;
        }

        if (size_ < StackSize) {
            if (size_ > 0) {
                std::memcpy(stack_buf_, sv.data(), size_);
            }
            stack_buf_[size_] = '\0';
            ptr_ = stack_buf_;
        } else {
            heap_buf_ = new char[size_ + 1];
            std::memcpy(heap_buf_, sv.data(), size_);
            heap_buf_[size_] = '\0';
            ptr_ = heap_buf_;
        }
    }

    ~string_stack_ensure_z() noexcept {
        delete[] heap_buf_;
    }

    string_stack_ensure_z(const string_stack_ensure_z&) = delete;
    string_stack_ensure_z& operator=(const string_stack_ensure_z&) = delete;

    [[nodiscard]] const char* c_str() const noexcept { return ptr_; }
    [[nodiscard]] operator const char*() const noexcept { return ptr_; }

    // Возвращает гарантированно нуль-терминированный string_view_maybe_z (is_null_term_ = true)
    [[nodiscard]] string_view_maybe_z as_maybe_z() const noexcept {
        return string_view_maybe_z::from_z(ptr_, size_);
    }
};

template <std::size_t StackSize>
[[nodiscard]] inline string_stack_ensure_z<StackSize> string_view_maybe_z::ensure_z() const {
    return string_stack_ensure_z<StackSize>(*this);
}

// Пользовательский литерал для compile-time строковых литералов с гарантией \0
[[nodiscard]] constexpr string_view_maybe_z operator""_sv_mz(const char* str, std::size_t len) noexcept {
    assert(len <= std::numeric_limits<uint32_t>::max() && "String literal exceeds uint32_t");
    return string_view_maybe_z::from_z(str, static_cast<uint32_t>(len));
}
