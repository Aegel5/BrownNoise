#pragma once

#include <array>
#include <string_view>
#include <format>
#include <algorithm>
#include <stdexcept>

namespace libut_ns{

template <size_t SSO_Len = 64>
class static_string_buf {
    static_assert(SSO_Len > 0, "Capacity должен быть больше 0 для хранения нуль-терминатора.");

    constexpr static size_t AvailableLen = SSO_Len - 1;
    
    uint32_t m_length = 0;
    std::array<char, SSO_Len> m_data{};

    void setup_len_z(uint32_t len){
        m_length = len;
        m_data[m_length] = 0;
    }

public:
    // -------------------------- КОНСТРУКТОРЫ
    
    // По умолчанию: пустая строка
    constexpr static_string_buf() noexcept {
        m_data[0] = '\0';
    }

    // Инициализация из std::string_view или const char*
    explicit constexpr static_string_buf(std::string_view sv) noexcept {
        assign(sv);
    }

    // НОВЫЙ Конструктор: принимает строку формата и аргументы
    // Использует require/constraints (C++20), чтобы не конфликтовать с обычным конструктором
    template <typename... Args>
    requires (sizeof...(Args) > 0)
    explicit static_string_buf(std::format_string<Args...> fmt, Args&&... args) {
        format(fmt, std::forward<Args>(args)...);
    }    

    // ---------------------------- МЕТОДЫ УПРАВЛЕНИЯ СОДЕРЖИМЫМ (SET / ASSIGN)

    // Установка значения из string_view (копирование с безопасным обрезанием)
    constexpr void assign(std::string_view sv) noexcept {
        m_length = std::min(sv.size(), AvailableLen);
        std::copy_n(sv.data(), m_length, m_data.data());
        m_data[m_length] = '\0';
    }

    // Синоним assign для удобства (как вы просили в запросе)
    constexpr void set(std::string_view sv) noexcept {
        assign(sv);
    }

    // Форматирование с заменой старого содержимого (работает как set с форматированием)
    template <typename... Args>
    static_string_buf& format(std::format_string<Args...> fmt, Args&&... args) {
        auto result = std::format_to_n(m_data.data(), AvailableLen, fmt, std::forward<Args>(args)...);
        setup_len_z(std::min((size_t)result.size, AvailableLen));
        return *this;
    }


    // 3. МЕТОДЫ ДОБАВЛЕНИЯ (APPEND)

    // Добавление строки / символов в конец текущего буфера
    constexpr void append(std::string_view sv) noexcept {
        const std::size_t available = AvailableLen - m_length;
        const std::size_t to_copy = std::min(sv.size(), available);
        
        if (to_copy > 0) {
            std::copy_n(sv.data(), to_copy, m_data.data() + m_length);
            setup_len_z(m_length + to_copy);
        }
    }

    // Добавление форматированного текста в конец текущего буфера
    template <typename... Args>
    void append_format(std::format_string<Args...> fmt, Args&&... args) {
        const std::size_t available = AvailableLen - m_length;
        if (available > 0) {
            auto result = std::format_to_n(m_data.data() + m_length, available, fmt, std::forward<Args>(args)...);
            setup_len_z(m_length + std::min(result.size, available));
        }
    }


    // 4. ОПЕРАТОРЫ ДЛЯ УДОБСТВА

    // Оператор присваивания новой строки
    constexpr static_string_buf& operator=(std::string_view sv) noexcept {
        assign(sv);
        return *this;
    }

    // 5. ИНСПЕКЦИЯ И ИНТЕРФЕЙСЫ ОБЕРТКИ

    constexpr std::string_view to_string_view() const noexcept {
        return std::string_view(m_data.data(), m_length);
    }

    constexpr const char* c_str() const noexcept {
        return m_data.data();
    }

    constexpr std::size_t length() const noexcept {
        return m_length;
    }

    const char* data() const noexcept { return m_data.data(); }
    char* data() noexcept { return m_data.data(); }    

    size_t size() const noexcept { return m_length; }

    constexpr std::size_t capacity() const noexcept {
        return AvailableLen; 
    }

    constexpr bool empty() const noexcept {
        return m_length == 0;
    }

    void push_back(char c){
        if(m_length < AvailableLen){
            m_data[m_length++] = c;
            m_data[m_length] = 0;
        }
    }

    constexpr void clear() noexcept {
        setup_len_z(0);
    }

    constexpr operator std::string_view() const noexcept {
        return to_string_view();
    }

   // 1. Константный оператор (возвращает копию char)
    char operator[](size_t index) const noexcept { return m_data[index]; }

    // 2. Неконстантный оператор (ПРАВИЛЬНЫЙ ВАРИАНТ)
    char& operator[](size_t index) noexcept { return m_data[index]; }

    template <typename T>
        requires std::is_convertible_v<const T&, std::string_view>
    [[nodiscard]] friend bool operator==(const static_string_buf& lhs, const T& rhs) noexcept {
        return static_cast<std::string_view>(lhs) == static_cast<std::string_view>(rhs);
    }

    template <typename T>
        requires std::is_convertible_v<const T&, std::string_view>
    [[nodiscard]] friend auto operator<=>(const static_string_buf& lhs, const T& rhs) noexcept {
        return static_cast<std::string_view>(lhs) <=> static_cast<std::string_view>(rhs);
    }    
};

using static_string_buf_256 = static_string_buf<256>;
using static_string_buf_64 = static_string_buf<64>;
using static_string_buf_32 = static_string_buf<32>;

}