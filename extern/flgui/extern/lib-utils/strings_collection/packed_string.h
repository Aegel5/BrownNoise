#pragma once

#include <algorithm>
#include <bit>
// #include <cstdint>
#include <cstring>
// #include <iostream>
#include <bit>
#include <cassert>
#include <format>
#include <string_view>

static_assert(std::endian::native == std::endian::little, "Only Little-Endian architectures are supported!");

template <size_t SSO_Len = 24, bool IsNullTerm = false, class CharT = char, class SizeT = size_t>
class _packed_string {
    struct Large {
        CharT* data;       // 8 байт
        SizeT size;       // 4 байта
        SizeT _capacity;  // 4 байта
    };

    constexpr static size_t TotalSize = SSO_Len * sizeof(CharT);
    static_assert(TotalSize >= sizeof(Large));

    static constexpr size_t SmallLen_Avaliable = SSO_Len - (IsNullTerm ? 2 : 1);
    static_assert(SmallLen_Avaliable < 0xFF);    

    struct Small {
        CharT data[SSO_Len];
    };

    union {
        Large large;
        Small small;
    };

    using SV = std::basic_string_view<CharT>;

    // read from this! to disable union active method rule
    uint8_t small_size() const { return reinterpret_cast<const uint8_t*>(this)[TotalSize - 1]; }
    void _set_small_size(uint8_t c) { reinterpret_cast<uint8_t*>(this)[TotalSize - 1] = c; }

    void set_small_size_with_z(uint8_t c) {
        _set_small_size(c);
        if constexpr (IsNullTerm) {
            small.data[c] = 0;
        }
    }
    void _set_large_size(size_t sz) { large.size = sz; }
    void set_large_size_with_z(size_t sz) {
        _set_large_size(sz);
        if constexpr (IsNullTerm) {
            large.data[sz] = 0;
        }
    }
    size_t get_large_size() const { return large.size; }

    bool is_large() const noexcept {
        return small_size() == 0xFF;
    }
    void set_large() noexcept { _set_small_size(0xFF); }    

    bool _is_empty_sso() const noexcept {  // optimized check emptyness
        return small_size() == 0;
    }
    void set_large_capacity(size_t cap) {
        if constexpr (sizeof(Large) == TotalSize) {
            large._capacity = cap | 0xFF00000000000000;
        } else {
            set_large();
            large._capacity = cap;
        }
    }
    size_t get_large_cap() const {
        if constexpr (sizeof(Large) == TotalSize) {
            return large._capacity & 0x00FFFFFFFFFFFFFF;
        } else {
            return large._capacity;
        }
    }

    CharT* raw() noexcept { return is_large() ? large.data : small.data; }
    const CharT* raw() const noexcept { return is_large() ? large.data : small.data; }

    void reset_to_empty_sso() noexcept { set_small_size_with_z(0); }

    void release() {
        if (is_large()) {
            delete[] large.data;
        }
    }

    void raw_copy_from(const _packed_string& other) {
        // memcpy disabled strict aliasing, but we must keed active member tracking corrent after it.
        std::memcpy(static_cast<void*>(this), static_cast<const void*>(&other), TotalSize);
    }

    size_t align_to_16(size_t size) { return (size + 15) & ~15; }

    CharT* create_new(const CharT* str, size_t len, size_t& cap) {
        assert(cap > 0);

        // align to 16 for be friendly to allocators
        if constexpr (IsNullTerm) {
            cap++;
        }
        cap = align_to_16(cap);
        auto res = new CharT[cap];
        if constexpr (IsNullTerm) {
            cap--;
        }        

        std::memcpy(res, str, len *sizeof(CharT) );
        if constexpr (IsNullTerm) {
            res[len] = 0;
        }

        return res;
    }

    void assign_large(CharT* s, size_t len, size_t cap) {
        large.data = s;
        _set_large_size(len);
        set_large_capacity(cap);
    }

    void create_large(const CharT* str, size_t len, size_t cap) {
        auto s = create_new(str, len, cap);
        assign_large(s, len, cap);
    }

    template <bool is_mem_move = false>
    void copy_small_from(int offset, const CharT* s, size_t len) {
        if constexpr (is_mem_move) {
            std::memmove(small.data + offset, s, len* sizeof(CharT));
        } else {
            std::memcpy(small.data + offset, s, len * sizeof(CharT));
        }

        len += offset;
        set_small_size_with_z(len);
    }

    template <bool is_mem_move = false>
    void construct_from_string_view(SV sv) {
        size_t len = sv.size();
        if (len <= SmallLen_Avaliable) {
            copy_small_from<is_mem_move>(0, sv.data(), len);
        } else {
            create_large(sv.data(), len, len);
        }
    }

    void reserve_on_large(size_t new_cap) {
        auto buf = create_new(large.data, get_large_size(), new_cap);
        delete[] large.data;
        large.data = buf;
        set_large_capacity(new_cap);
    }

    void small_to_large(size_t new_cap) {
        auto buf = create_new(small.data, small_size(), new_cap);
        _set_large_size(small_size());
        large.data = buf;
        set_large_capacity(new_cap);
    }

    void small_to_large_min_size(size_t sz) { small_to_large(std::max(sz, SmallLen_Avaliable * 2)); } // use avalilable, because we use align to 16, so to be no more then 2x

    void construct_from_other(const _packed_string& other) {
        if (other.is_large()) {
            construct_from_string_view(SV{other.large.data, other.get_large_size()});
        } else {
            raw_copy_from(other);
        }
    }

    void ensure_large_cap(size_t new_cap) {
        auto cap = get_large_cap();
        if (new_cap > cap) {
            reserve_on_large(std::max(new_cap, cap * 2));
        }
    }

   public:
    //  ----------------- CONSTRUCTORS

    // 1. Конструктор по умолчанию
    _packed_string() noexcept { reset_to_empty_sso(); }

    template <typename T>
        requires std::is_convertible_v<const T&, SV>
    _packed_string(const T& sv) {
        construct_from_string_view(sv);  // we can safely use memcpy because we know that we do not exists yet
    }

    // 2. Конструктор копирования (Copy Constructor)
    _packed_string(const _packed_string& other) { construct_from_other(other); }

    // 3. Конструктор перемещения (Move Constructor)
    _packed_string(_packed_string&& other) noexcept {
        // Копируем все 24 байта состояния (включая указатели или SSO-данные)
        raw_copy_from(other);
        // Зануляем старый объект, чтобы его деструктор ничего не удалил
        other.reset_to_empty_sso();
    }

    // ---------------- OPERATOR=

    // 4. Оператор копирующего присваивания (Copy Assignment)
    _packed_string& operator=(const _packed_string& other) noexcept {
        if (this == &other)
            return *this;
        release();
        construct_from_other(other);
        return *this;
    }

    template <typename T>
        requires std::is_convertible_v<const T&, SV>
    _packed_string& operator=(const T& sv) noexcept {
        // we need protection from self assign
        if (is_large()) {

            if (sv.empty()) {
                delete[] large.data;
                reset_to_empty_sso();
                return *this;
            }

            if (sv.size() > get_large_cap()) {
                auto to_del = large.data;  // we must hold
                create_large(sv.data(), sv.size(), sv.size());
                delete[] to_del;  // delete only after assign
            } else {
                std::memmove(large.data, sv.data(), sv.size() * sizeof(CharT));
                set_large_size_with_z(sv.size());
            }
            return *this;
        }

        // use memmove because we can assign from self
        construct_from_string_view<true>(sv);
        return *this;

    }

    // 5. Оператор перемещающего присваивания (Move Assignment)
    _packed_string& operator=(_packed_string&& other) noexcept {
        if (this == &other)
            return *this;

        // Освобождаем старые ресурсы
        release();

        // Забираем данные из другого объекта за один memcpy
        raw_copy_from(other);
        other.reset_to_empty_sso();
        return *this;
    }

    // Деструктор
    ~_packed_string() { release(); }

    // ---------------------- API

    CharT* begin() { return raw(); }
    const CharT* begin() const { return raw(); }
    CharT* end() { return raw() + size(); }
    const CharT* end() const { return raw() + size(); }

    bool empty() const noexcept {
        // not worked in common case. reserve on empty string. how?
        // return is_empty_sso();

        return size() == 0;
    }

    // optimized check empty
    bool is_empty_sso() const noexcept { return _is_empty_sso(); }

    size_t size() const noexcept { return is_large() ? get_large_size() : small_size(); }

    size_t capacity() const noexcept { return is_large() ? get_large_cap() : SmallLen_Avaliable; }

    const CharT* data() const noexcept { return raw(); }

    CharT* data() noexcept { return raw(); }

    const CharT* c_str() const noexcept
        requires(IsNullTerm == true)
    {
        return raw();
    }

    CharT back() const noexcept { return data()[size() - 1]; }

    void clear() {
        // large string can't have 0 size in our rules! so we always go to sso
        release();
        reset_to_empty_sso();
    }

    SV to_string_view() const { return (SV)(*this); }

    void push_back(CharT c) {
        if (!is_large()) {
            if (small_size() < SmallLen_Avaliable) {
                small.data[small_size()] = c;
                set_small_size_with_z(small_size()+1);
                return;
            }
            small_to_large(SmallLen_Avaliable * 2); // use Avaliable, not sso len to be no more 2x after align
        } else {
            ensure_large_cap(large.size + 1);
        }

        large.data[large.size] = c;
        set_large_size_with_z(large.size + 1);
    }

    void reserve(size_t new_cap) {
        if (new_cap <= capacity())
            return;

        if (is_large()) {
            reserve_on_large(new_cap);
        } else {
            small_to_large(new_cap);
        }
    }

    // DO NOT ASSIGN 0 IF GROW
    void resize(size_t new_size) {
        if (new_size == 0) {
            clear();
            return;
        }
        if (is_large()) {
            ensure_large_cap(new_size);
            set_large_size_with_z(new_size);
            return;
        }

        // on small
        if (new_size <= SmallLen_Avaliable) {
            set_small_size_with_z(new_size);
            return;
        }

        // go to large
        small_to_large_min_size(new_size);
        set_large_size_with_z(new_size);
        // large.size = new_size;
    }

    _packed_string& append(SV sv) {
        size_t len = sv.size();
        size_t current_size = size();
        size_t new_size = current_size + len;

        if (!is_large()) {
            if (new_size <= SmallLen_Avaliable) {
                copy_small_from<false>(current_size, sv.data(), len);  // memcpy is ok
                return *this;
            }
            small_to_large_min_size(new_size);
        } else {
            ensure_large_cap(new_size);
        }

        std::memcpy(large.data + current_size, sv.data(), len * sizeof(CharT));
        set_large_size_with_z(new_size);

        return *this;
    }

    template <typename... Args>
    void format(std::format_string<Args...> fmt, Args&&... args) {
        // std::format_to(std::back_inserter(*this), fmt, std::forward<Args>(args)...);
        auto result = std::format_to_n(data(), capacity(), fmt, FORWARD(args)...);  // args here still not moved
        if (result.size > capacity()) {
            reserve(result.size);
            result = std::format_to_n(data(), capacity(), fmt, FORWARD(args)...);  // args here still not moved
        }

        resize(std::min((size_t)result.size, capacity()));
    }

    _packed_string& append(const CharT* str) { return append(SV(str)); }

    // 1. Константный оператор (возвращает копию char)
    CharT operator[](size_t index) const noexcept { return raw()[index]; }

    // 2. Неконстантный оператор (ПРАВИЛЬНЫЙ ВАРИАНТ)
    CharT& operator[](size_t index) noexcept { return const_cast<CharT&>(raw()[index]); }

    operator SV() const noexcept { return SV(raw(), size()); }

    template <typename T>
        requires std::is_convertible_v<const T&, SV>
    [[nodiscard]] friend bool operator==(const _packed_string& lhs, const T& rhs) noexcept {
        return static_cast<SV>(lhs) == static_cast<SV>(rhs);
    }

    template <typename T>
        requires std::is_convertible_v<const T&, SV>
    [[nodiscard]] friend auto operator<=>(const _packed_string& lhs, const T& rhs) noexcept {
        return static_cast<SV>(lhs) <=> static_cast<SV>(rhs);
    }

    size_t _packed_string_get_hash() const noexcept { return std::hash<SV>{}(to_string_view()); }
};

namespace std {
// Специализируем std::hash для любого типа T, у которого есть метод _get_hash()
template <typename T>
    requires requires(const T& obj) {
        { obj._packed_string_get_hash() } -> std::same_as<size_t>;
    }
struct hash<T> {
    [[nodiscard]] size_t operator()(const T& obj) const noexcept { return obj._packed_string_get_hash(); }
};
}  // namespace std
