#pragma  once

#include <algorithm>
#include <string>

namespace algos{

// checker returns: -1 - go to left, 0 - found, 1 - go to right
inline constexpr int find_in_sorted(const auto& container, auto checker) {

    int low = 0;
    int high = std::ssize(container) - 1;

    while (low <= high) {
        int mid = low + (high - low) / 2;

        auto res = checker(container[mid]);

        if (res == 0) return mid;
        if (res < 0)  low = mid + 1;
        else                  high = mid - 1;
    }
    return -1;
}

// checker returns: -1 - go to left, 0 - found, 1 - go to right
inline constexpr bool contains_in_sorted(const auto& container, auto checker){
    return find_in_sorted(container, std::move(checker)) != -1;
}

// --- 1. Современный и быстрый 32-битный хэш (FNV-1a) ---
[[nodiscard]] constexpr uint32_t fnv1a_32(std::string_view str) noexcept {
    constexpr uint32_t prime = 0x01000193; // Специальное прайм-число для 32 бит
    uint32_t hash = 0x811C9DC5;            // Стартовое значение (offset basis)

    for (char c : str) {
        hash ^= static_cast<uint8_t>(c);
        hash *= prime;
    }
    return hash;
}

}