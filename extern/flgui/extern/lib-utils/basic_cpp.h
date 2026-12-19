#pragma once
#include <utility>

#define FORWARD(x) static_cast<decltype(x)&&>(x)
#define TYPE_OF(x) std::remove_cvref_t<decltype(x)>

inline bool is_in(auto&& first, auto&&... t) {
    return ((first == t) || ...);
}
inline void toggle_bool(bool& v) {
    v = !v;
}

#define MAKE_MOVE_DEFAULT(TypeName) \
    TypeName(TypeName&&) = default; \
    TypeName& operator=(TypeName&&) = default

#define DISALLOW_COPY_AND_ASSIGN(TypeName) \
    TypeName(const TypeName&) = delete;    \
    TypeName& operator=(const TypeName&) = delete;

#define DISALLOW_COPY_MOVE_AND_ASSIGN(TypeName)    \
    TypeName(const TypeName&) = delete;            \
    TypeName& operator=(const TypeName&) = delete; \
    TypeName(TypeName&&) = delete;                 \
    TypeName& operator=(TypeName&&) = delete

template <typename T>
constexpr std::remove_reference_t<T>&& s_move(T&& val) noexcept {
    static_assert(!std::is_const_v<std::remove_reference_t<T>>, "ERROR: Попытка переместить const объект!");
    return static_cast<std::remove_reference_t<T>&&>(val);
}

inline constexpr bool _is_debug() noexcept {
#ifdef NDEBUG
    return false;  // Если макрос NDEBUG определен, это Release
#else
    return true;  // Если NDEBUG нет, это Debug
#endif
}

inline void ASSERT_STRING_NULL_TERMINATED(std::string_view sv) {
    const auto* ptr = reinterpret_cast<const uint8_t*>(sv.data());
    if (ptr[sv.size()] != 0) [[unlikely]] {
        std::fprintf(stderr, "FATAL: string is NOT null-terminated! (size=%zu, data=%p)\n",
                     sv.size(), static_cast<const void*>(ptr));
        std::fflush(stderr);
#if defined(_MSC_VER)
        __debugbreak();
        __fastfail(7);
#elif defined(__clang__) || defined(__GNUC__)
        __builtin_trap();
#endif
        std::abort();
    }
}

// adequate value getter
constexpr decltype(auto) value_raw(auto&& obj) noexcept
    requires requires { obj.value(); }
{
    return *std::forward<decltype(obj)>(obj);
}

// namespace std {
//     // Специализируем std::hash для любого типа T, у которого есть метод _get_hash()
//     template <typename T>
//     requires requires(const T& obj) { { obj._get_hash() } -> std::same_as<size_t>; }
//     struct hash<T> {
//         [[nodiscard]] size_t operator()(const T& obj) const noexcept {
//             return obj._get_hash();
//         }
//     };
// }