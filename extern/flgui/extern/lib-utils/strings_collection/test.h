

#ifdef _WIN32
#define _CRTDBG_MAP_ALLOC
#include <stdlib.h>
#include <crtdbg.h>
#endif


#include "strings_collection.h"

#include <algorithm>
#include <iostream>
#include <random>
#include <string>
#include <vector>
#include <array>

#include "../TimePoint.h"
#include "../random.h"
#include "../basic_cpp.h"

#ifdef NDEBUG
static constexpr int cmd_cnt =  10000000;
static constexpr int elem_cnt = 1000000;
#else
static constexpr int cmd_cnt =  100000;
static constexpr int elem_cnt = 100000;
#endif

static constexpr size_t min_len = 0;
static constexpr size_t max_len = 100;

template <typename CharT, std::size_t N>
struct CompileTimeStr {
    std::array<CharT, N> data{};
    
    // Возвращает указатель на Си-строку (включая \0)
    constexpr const CharT* c_str() const noexcept { 
        return data.data(); 
    }

    // Возвращает string_view (исключая терминальный \0)
    constexpr std::basic_string_view<CharT> view() const noexcept {
        // Если строка пустая (N == 0), размер view равен 0, иначе N - 1
        return std::basic_string_view<CharT>(data.data(), N > 0 ? N - 1 : 0);
    }

    // Сохраняем оператор неявного приведения для удобства
    constexpr operator const CharT*() const noexcept { 
        return data.data(); 
    }
};

// Функция преобразования
template<class CharT, std::size_t N>
constexpr auto _convert(const char (&s)[N]) {
    CompileTimeStr<CharT, N> result{};
    for (std::size_t i = 0; i < N; ++i) {
        result.data[i] = static_cast<CharT>(s[i]);
    }
    return result;
}

template <class T, bool isNullTerm = true, class CharT = char>
struct TestString {

    using SV = std::basic_string_view<CharT>;

    constexpr auto convert(const auto& a) {return _convert<CharT>(a);}

    std::vector<T> data;

    void check_null_term(auto& s) {
        if constexpr (isNullTerm) {
            if (s.data()[s.size()] != 0) {
                int k = 0;
            }
            assert(s.data()[s.size()] == 0);
        }
    }

    // Вспомогательный метод для генерации случайной строки
    T generate_random_string() {
        size_t length = Random::Int(min_len, max_len);
        T str;
        str.reserve(length);

        for (size_t i = 0; i < length; ++i) {
            str.push_back(static_cast<CharT>(Random::Int((int)'A', (int)'z')));
        }
        check_null_term(str);
        return str;
    }
    int rnd_indx() { return Random::Int(0, (int)data.size() - 1); }

   public:
    int64_t sig = 0;
    // Конструктор инициализирует вектор заданным количеством случайных строк
    TestString() {
        data.reserve(elem_cnt);
        for (size_t i = 0; i < elem_cnt; ++i) {
            data.push_back(generate_random_string());
        }
        run_random_commands();
    }
    // Метод, запускающий случайные команды
    void run_random_commands() {
        data.emplace_back(data.back());
        data.emplace_back(std::move(data.back()));
        data.emplace_back(data.front());
        for (size_t i = 0; i < cmd_cnt; ++i) {
            if(i == 9){
                int k = 0;
            }
            // for (auto& it : data) {
            //     check_null_term(it);
            //     //sig += it.empty();
            // }
            size_t i1 = rnd_indx();
            size_t i2 = rnd_indx();
            size_t i3 = rnd_indx();
            size_t i4 = rnd_indx();
            int cmd = Random::Int(0, 22);
            T cpy = data[i4];
            cpy.append(convert("h"));
            sig += cpy.size();
            if (Random::Int(0, 50) == 0) {
                for (int i = 0; i < 300; i++) {
                    data[i1].push_back((int)'a');
                }
            }
            switch (cmd) {
                case 22:
                    {
                        auto nz = Random::Int(0, 500);
                        data[i1].resize(nz);
                        for(int i = 0; i < nz; i++){
                            data[i1][i] = '9';
                        }
                        break;
                    }
                case 20: {
                    if (data.size() > 10) {
                        data.pop_back();
                    }
                    break;
                }
                case 21: {
                    data.push_back(generate_random_string());
                    break;
                }
                case 19: {
                    if constexpr (isNullTerm) {
                        auto ch = [&](int i) {
                            auto& s = data[i];
                            auto cur = s[s.size()];
                            sig += cur;  // zero
                        };
                        ch(i1);
                        ch(i2);
                        ch(i3);
                        ch(i4);
                    }
                    break;
                }
                case 0: {
                    // Команда 0: Чтение (просто узнаем длину или берем символ, чтобы компилятор не оптимизировал)
                    sig += data[i1].size();
                    break;
                }
                case 1: {
                    // Команда 1: Модификация (переворачиваем строку)
                    std::reverse(data[i1].begin(), data[i1].end());
                    break;
                }
                case 2: {
                    // Команда 2: Замена на новую случайную строку
                    data[i1] = generate_random_string();
                    break;
                }
                case 3: {
                    // Команда 3: Конкатенация (добавляем символ в конец)
                    data[i1].append(convert("!").c_str());
                    break;
                }
                case 4: {
                    data[i1] = std::move(data[i2]);
                    break;
                }
                case 5: {
                    data[i1] = data[i2];
                    break;
                }
                case 6: {
                    data[i1].clear();
                    break;
                }
                case 7: {
                    sig += data[i1] != data[i2];
                    break;
                }
                case 8: {
                    data[i1].reserve(Random::Int(0, 50));
                    break;
                }
                case 9: {
                    sig += data[i1].size() == 0;
                    sig += data[i1].empty();
                    break;
                }
                case 10: {
                    auto& cur = data[i1];
                    if (!cur.empty()) {
                        auto j1 = Random::Int(0, (int)cur.size() - 1);
                        auto j2 = Random::Int(j1, (int)cur.size() - 1);
                        SV s = cur;
                        s = s.substr(0, j2 - j1 + 1);
                        auto rr = Random::Int(0, 5);
                        if (rr == 0) {
                            cur = s; // self assign
                        } else {
                            data[i2] = s;
                        }
                    }
                    break;
                }
                case 11: {
                    data[i1] = SV{};
                    break;
                }
                case 12: {
                    // Команда 3: Конкатенация (добавляем символ в конец 4 символа)
                    data[i1].append(convert("__AA"));
                    break;
                }
                case 13: {
                    // Команда 3: Конкатенация (добавляем символ в конец 4 символа)
                    data[i1].push_back((int)'y');
                    break;
                }
                case 14: {
                    sig += (data[i1] == (SV)data[i2]);
                    break;
                }
                case 15: {
                    sig += (data[i1] == convert("y").c_str());
                    break;
                }
                case 16: {
                    sig += (data[i1] != convert("yyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyy").c_str());
                    break;
                }
                case 17: {
                    data[i1].clear();
                    data[i1].append(convert("__FDFDFDF"));
                    sig += (data[i1] == convert("__FDFDFDF").c_str());
                    data[i1].append(convert("__FDFDFDF"));
                    sig += (data[i1] > convert("__FDFDFDF").c_str());
                    break;
                }
                case 18: {
                    auto oldsize = data[i1].size();
                    check_null_term(data[i1]);
                    data[i1].resize(Random::Int(0, 50));
                    check_null_term(data[i1]);
                    for (int i = oldsize; i < data[i1].size(); i++) {
                        data[i1][i] = (int)'q';
                    }
                    break;
                }
            }
        }
        for (auto& it : data) {
            for (int i = 1; auto& u : it) {
                sig += u * i++;
            }
            if constexpr (isNullTerm) {
                sig += it[it.size()];
            }
        }
    }
};

template<class T>
int calc_sso_len(){
    T test;
    test.push_back('a');
    auto prev = test.data();
    int len = 0;
    while(test.data() == prev){
        len++;
        test.push_back('a');
    }
    return len;
}

template <class T, bool isNullT = true, class CharT = char>
void t(int seed, const char* name) {
    Random::reset(seed);
    TimePoint t1 = TimePoint::Now();

    int64_t sig = 0;
    {
        TestString<T, isNullT, CharT> tester;
        sig = tester.sig;
    }

    std::cout << std::format("{}: sizeof:{}, sso: {}, time: {}, sig: {}", name, sizeof(T), calc_sso_len<T>(), t1.DeltToNowMs(), sig) << std::endl;
}

using wstring256z_2 = _packed_string<256, true, wchar_t>;
using string32_alalog = _string_with_buf<16>;

inline int test() {
    std::cout << (_is_debug() ? "DEBUG" : "RELEASE") << std::endl;
#ifdef _WIN32
    _CrtSetDbgFlag(_CRTDBG_ALLOC_MEM_DF | _CRTDBG_LEAK_CHECK_DF);
    // Ваш код
    int* leak = new int[2]; // Специально забыли удалить для подтверждения работы в логе (must be 8 byte)
#endif    
    int seed = 9;
    for (int i = 0; i < 3; i++) {
        seed++;
        std::cout << "--------------------" << std::endl;
        t<string2, false>(seed, "string2");        
        t<std::string, true>(seed, "std::string");
        t<string32_alalog, true>(seed, "string32_alalog");
        t<wstring256z, true, wchar_t>(seed, "wstring256z");        
        t<wstring256z_2, true, wchar_t>(seed, "wstring256z_2");        
        t<string256z, true>(seed, "string256z");        
        t<string64z, true>(seed, "string64z");        
        t<string2z, true>(seed, "string2z");
        t<std::wstring, true, wchar_t>(seed, "wstring");
    }

    return 0;
}
