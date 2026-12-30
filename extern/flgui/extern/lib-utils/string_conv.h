#pragma once

// TODO - REFACTOR THIS WITH HEAVY SIMPLIFICATION.
// 1) FULL GET RID FROM OS API CALL
// 2) MOVE TO STRING_VIEW + POSITION PARADIGM ON EACH LEVEL INSTEAD OF const char*

#include <cstdint>
#include <cwctype>
#include <span>
#include <string>

#if defined(_WIN32)

extern "C" __declspec(dllimport) int __stdcall WideCharToMultiByte(unsigned int CodePage,
                                                                   unsigned long dwFlags,
                                                                   const wchar_t* lpWideCharStr,
                                                                   int cchWideChar,
                                                                   char* lpMultiByteStr,
                                                                   int cbMultiByte,
                                                                   const char* lpDefaultChar,
                                                                   int* lpUsedDefaultChar);

extern "C" __declspec(dllimport) int __stdcall MultiByteToWideChar(unsigned int CodePage,
                                                                   unsigned long dwFlags,
                                                                   const char* lpMultiByteStr,
                                                                   int cbMultiByte,
                                                                   wchar_t* lpWideCharStr,
                                                                   int cchWideChar);

#else
#include <cwchar>
#endif

namespace string_conv {

// OS API STRING CONVERTER
// ---------------------------

#if defined(_WIN32)

inline size_t utfw_calc_size(std::wstring_view s) {
    // 1. Узнаем размер буфера, который потребуется для UTF-8 строки
    int size_needed = WideCharToMultiByte(65001, 0, s.data(), static_cast<int>(s.size()), nullptr, 0, nullptr, nullptr);
    return size_needed < 0 ? 0 : size_needed;
}
inline size_t utfw_to_span(std::wstring_view s, std::span<char> span) {
    int size = WideCharToMultiByte(65001, 0, s.data(), static_cast<int>(s.size()), span.data(), span.size(), nullptr, nullptr);
    return size < 0 ? 0 : size;
}

inline size_t utf8_calc_w_size(std::string_view s) {
    int size_needed = MultiByteToWideChar(65001, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
    return size_needed < 0 ? 0 : size_needed;
}
inline size_t utf8_to_w_span(std::string_view s, std::span<wchar_t> span) {
    int size = MultiByteToWideChar(65001, 0, s.data(), static_cast<int>(s.size()), span.data(), span.size());
    return size < 0 ? 0 : size;
}

#else
inline size_t utfw_calc_size(std::wstring_view s) {
    return {};
}
inline size_t utfw_to_span(std::wstring_view s, std::span<char> span) {
    return {};
}
inline size_t utf8_calc_w_size(std::string_view s) {
    const char* src = s.data();
    size_t src_len = s.size();
    mbstate_t state = {};
    int size_needed = mbsnrtowcs(nullptr, &src, src_len, 0, &state);
    return size_needed < 0 ? 0 : size_needed;
}
inline size_t utf8_to_w_span(std::string_view s, std::span<wchar_t> span) {
    const char* src = s.data();
    size_t src_len = s.size();
    mbstate_t state = {};
    int size_needed = mbsnrtowcs(span.data(), &src, src_len, span.size(), &state);
    return size_needed < 0 ? 0 : size_needed;
}
#endif

inline void wstr_to_utf8(std::wstring_view str, auto& receiver) {
    auto size = utfw_calc_size(str);
    if constexpr (requires { receiver.resize_uninitialized(size); }) {
        receiver.resize_uninitialized(size);
    } else {
        receiver.resize(size);
    }
    utfw_to_span(str, receiver);
}
inline std::string wstr_to_utf8(std::wstring_view str) {
    std::string res;
    wstr_to_utf8(str, res);
    return res;
}

void utf8_to_wstring(std::string_view str, auto& receiver) {
    auto size = utf8_calc_w_size(str);
    if constexpr (requires { receiver.resize_uninitialized(size); }) {
        receiver.resize_uninitialized(size);
    } else {
        receiver.resize(size);
    }
    utf8_to_w_span(str, receiver);
}

template <class T = std::wstring>
T utf8_to_wstring(std::string_view str) {
    T res;
    utf8_to_wstring(str, res);
    return res;
}

// FLY CHARS CONVERTER (based on imgui code)
// -----------------------------------------------

using UChar32 = uint32_t;

constexpr uint32_t __IM_UNICODE_CODEPOINT_MAX = 0x10FFFF;
constexpr uint32_t __IM_UNICODE_CODEPOINT_INVALID = 0xFFFD;

// Convert UTF-8 to 32-bit character, process single character input.
// A nearly-branchless UTF-8 decoder, based on work of Christopher Wellons (https://github.com/skeeto/branchless-utf8).
// We handle UTF-8 decoding error by skipping forward.
inline int __ImTextCharFromUtf8(unsigned int* out_char, const char* in_text, const char* in_text_end) {
    // predefines from imgui code (we use 4 bytes always)

    auto ImMin = [](auto lhs, auto rhs) { return lhs < rhs ? lhs : rhs; };

    // ------------------------

    static const char lengths[32] = {1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
                                     0, 0, 0, 0, 0, 0, 0, 0, 2, 2, 2, 2, 3, 3, 4, 0};
    static const int masks[] = {0x00, 0x7f, 0x1f, 0x0f, 0x07};
    static const uint32_t mins[] = {0x400000, 0, 0x80, 0x800, 0x10000};
    static const int shiftc[] = {0, 18, 12, 6, 0};
    static const int shifte[] = {0, 6, 4, 2, 0};
    int len = lengths[*(const unsigned char*)in_text >> 3];
    int wanted = len + (len ? 0 : 1);

    // IMPORTANT: if in_text_end == NULL it assume we have enough space!
    if (in_text_end == NULL)
        in_text_end = in_text + wanted;  // Max length, nulls will be taken into account.

    // Copy at most 'len' bytes, stop copying at 0 or past in_text_end. Branch predictor does a good job here,
    // so it is fast even with excessive branching.
    unsigned char s[4];
    s[0] = in_text + 0 < in_text_end ? in_text[0] : 0;
    s[1] = in_text + 1 < in_text_end ? in_text[1] : 0;
    s[2] = in_text + 2 < in_text_end ? in_text[2] : 0;
    s[3] = in_text + 3 < in_text_end ? in_text[3] : 0;

    // Assume a four-byte character and load four bytes. Unused bits are shifted out.
    *out_char = (uint32_t)(s[0] & masks[len]) << 18;
    *out_char |= (uint32_t)(s[1] & 0x3f) << 12;
    *out_char |= (uint32_t)(s[2] & 0x3f) << 6;
    *out_char |= (uint32_t)(s[3] & 0x3f) << 0;
    *out_char >>= shiftc[len];

    // Accumulate the various error conditions.
    int e = 0;
    e = (*out_char < mins[len]) << 6;                    // non-canonical encoding
    e |= ((*out_char >> 11) == 0x1b) << 7;               // surrogate half?
    e |= (*out_char > __IM_UNICODE_CODEPOINT_MAX) << 8;  // out of range we can store in ImWchar (FIXME: May evolve)
    e |= (s[1] & 0xc0) >> 2;
    e |= (s[2] & 0xc0) >> 4;
    e |= (s[3]) >> 6;
    e ^= 0x2a;  // top two bits of each tail byte correct?
    e >>= shifte[len];

    if (e) {
        // No bytes are consumed when *in_text == 0 || in_text == in_text_end.
        // One byte is consumed in case of invalid first byte of in_text.
        // All available bytes (at most `len` bytes) are consumed on incomplete/invalid second to last bytes.
        // Invalid or incomplete input may consume less bytes than wanted, therefore every byte has to be inspected in s.
        wanted = ImMin(wanted, !!s[0] + !!s[1] + !!s[2] + !!s[3]);
        *out_char = __IM_UNICODE_CODEPOINT_INVALID;
    }

    return wanted;
}

// Based on stb_to_utf8() from github.com/nothings/stb/
inline int __ImTextCharToUtf8_inline(char* buf, int buf_size, unsigned int c) {
    if (c < 0x80) {
        buf[0] = (char)c;
        return 1;
    }
    if (c < 0x800) {
        if (buf_size < 2)
            return 0;
        buf[0] = (char)(0xc0 + (c >> 6));
        buf[1] = (char)(0x80 + (c & 0x3f));
        return 2;
    }
    if (c < 0x10000) {
        if (buf_size < 3)
            return 0;
        buf[0] = (char)(0xe0 + (c >> 12));
        buf[1] = (char)(0x80 + ((c >> 6) & 0x3f));
        buf[2] = (char)(0x80 + ((c) & 0x3f));
        return 3;
    }
    if (c <= 0x10FFFF) {
        if (buf_size < 4)
            return 0;
        buf[0] = (char)(0xf0 + (c >> 18));
        buf[1] = (char)(0x80 + ((c >> 12) & 0x3f));
        buf[2] = (char)(0x80 + ((c >> 6) & 0x3f));
        buf[3] = (char)(0x80 + ((c) & 0x3f));
        return 4;
    }
    // Invalid code point, the max unicode is 0x10FFFF
    return 0;
}

// !! must be the same as __ImTextCharToUtf8_inline !!
inline int uchar32_writer(unsigned int c, auto&& f) {
    if (c < 0x80) {
        f((char)c);
        return 1;
    }
    if (c < 0x800) {
        f((char)(0xc0 + (c >> 6)));
        f((char)(0x80 + (c & 0x3f)));
        return 2;
    }
    if (c < 0x10000) {
        f((char)(0xe0 + (c >> 12)));
        f((char)(0x80 + ((c >> 6) & 0x3f)));
        f((char)(0x80 + (c & 0x3f)));
        return 3;
    }
    if (c <= 0x10FFFF) {
        f((char)(0xf0 + (c >> 18)));
        f((char)(0x80 + ((c >> 12) & 0x3f)));
        f((char)(0x80 + ((c >> 6) & 0x3f)));
        f((char)(0x80 + (c & 0x3f)));
        return 4;
    }
    // Invalid code point, the max unicode is 0x10FFFF
    return 0;
}

// !! must be the same sizes as __ImTextCharToUtf8_inline !!
[[nodiscard]] inline constexpr int GetUtf8CharLength(UChar32 c) noexcept {
    if (c < 0x80) {
        return 1;
    }
    if (c < 0x800) {
        return 2;
    }
    if (c < 0x10000) {
        return 3;
    }
    if (c <= 0x10FFFF) {
        return 4;
    }
    return 0;
}


inline bool get_next_char(std::string_view s, UChar32& c, int& pos) {
    if(pos >= s.length()) 
        return false;
    auto p = s.data() + pos;
    auto end = s.data() + s.size();
    int bytes_consumed = __ImTextCharFromUtf8(&c, p, end);
    if (!bytes_consumed)
        return false;
    pos += bytes_consumed;
    return true;
}

// simple scaner that on the fly convert utf8 -> utf32.
inline void scan_char32(std::string_view s, auto&& receiver) {
    const char* src = s.data();
    const char* src_end = s.data() + s.length();
    while (src < src_end) {
        UChar32 c = 0;
        int bytes_consumed = __ImTextCharFromUtf8(&c, src, src_end);
        if (bytes_consumed <= 0) [[unlikely]]
            break;  // Защита от битых байт

        // Передаем символ клиенту. Если клиент вернул false — прерываемся.
        if (!receiver(c))
            break;

        src += bytes_consumed;  // Шагаем к следующему символу
    }
}

// Принимает одно 32-битное число (кодпоинт) и переводит его в нижний регистр.
// Полностью поддерживает латиницу и расширенную кириллицу СНГ (Қ, Ї, Ў, Ё и др.).
inline UChar32 CharToLower_CIS(UChar32 c) {
#ifdef _WIN32
    // На Windows (MSVC) wchar_t — это 2 байта (UTF-16). Проверяем, что верхние байты пусты.
    if ((c & 0xFFFF0000) == 0) {
        return static_cast<UChar32>(std::towlower(static_cast<wchar_t>(c)));
    }
    // TODO: переделать на что-то другое например (функция системная to_lower)
    // Символ выходит за рамки 16 бит (редкие иероглифы/эмодзи). Пропускаем без изменений.
    return c;
#else
    // На POSIX (Linux/macOS) wchar_t — это 4 байта (UTF-32), кастим и переводим напрямую
    return static_cast<UChar32>(std::towlower(static_cast<wchar_t>(c)));
#endif
}

// can reduce count of symbos!! need do resize!
inline size_t _to_lower_reduce(std::span<char> s) {
    char* src = s.data();
    char* src_end = s.data() + s.size();
    size_t offset_writer = 0;

    while (src < src_end) {
        UChar32 c = 0;
        int bytes_consumed = __ImTextCharFromUtf8(&c, src, src_end);

        if (bytes_consumed <= 0) [[unlikely]]
            break;

        if (c == __IM_UNICODE_CODEPOINT_INVALID) [[unlikely]]
            break;

        auto c_lower = CharToLower_CIS(c);

        if (c != c_lower) {
            int bytes_needed = GetUtf8CharLength(c_lower);
            // Проверяем размер ДО того, как трогать буфер строки
            if (bytes_needed > bytes_consumed) [[unlikely]] {
                // after lower char is growind. it imposible in utf8, but we check
                // writer pointer stay the same.
            } else {
                auto writted = __ImTextCharToUtf8_inline(src - offset_writer, bytes_needed, c_lower);
                offset_writer += bytes_consumed - writted;  // adjust offset. if after lower size is decresed.
            }
        }

        src += bytes_consumed;  // Шагаем к следующему символу
    }

    return s.size() - offset_writer;
}

inline void to_lower(auto& s) {
    s.resize(_to_lower_reduce(s));
}

inline void AppendUChar32ToWstring(auto& str, UChar32 cp) {
    // Проверка на общую валидность Unicode и исключение диапазона суррогатов [0xD800; 0xDFFF]
    // if (cp < 0 || cp > 0x10FFFF || (cp >= 0xD800 && cp <= 0xDFFF)) {
    //     // Здесь можно вставить символ замены (Unicode Replacement Character)
    //     cp = 0xFFFD;
    // }

    if constexpr (sizeof(wchar_t) == 4) {
        // Для Linux / macOS (UTF-32)
        if (cp <= 0x10FFFF) {
            str.push_back(static_cast<wchar_t>(cp));
        }
    } else {
        // Для Windows (UTF-16)
        if (cp <= 0xFFFF) {
            str.push_back(static_cast<wchar_t>(cp));
        } else if (cp <= 0x10FFFF) {
            cp -= 0x10000;
            str.push_back(static_cast<wchar_t>((cp >> 10) + 0xD800));
            str.push_back(static_cast<wchar_t>((cp & 0x3FF) + 0xDC00));
        }
    }
}

inline void utf8_to_wstr_fly_pushback(std::string_view s, auto& receiver) {
    const char* src = s.data();
    const char* src_end = s.data() + s.length();
    while (src < src_end) {
        UChar32 c = 0;
        int bytes_consumed = __ImTextCharFromUtf8(&c, src, src_end);
        if (bytes_consumed <= 0) [[unlikely]]
            break;  // Защита от битых байт
        AppendUChar32ToWstring(receiver, c);
        src += bytes_consumed;  // Шагаем к следующему символу
    }
}

// template <class T = std::string>
// inline T to_lower(std::string_view s){
//     T res;
//     string_conv::scan_char32(s, [&res](UChar32 c32){
//         if(c32 == __IM_UNICODE_CODEPOINT_INVALID) [[unlikely]]{
//             return false;
//         }
//         string_conv::uchar32_writer(string_conv::CharToLower_CIS(c32), [&res](char c){res.push_back(c);});
//         return true;
//     });
//     return res;
// }

}  // namespace string_conv
