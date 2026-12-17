
#include <limits>
#include <random>

namespace Random {
// Внутренний генератор, инициализируемый один раз для каждого потока
namespace details {
inline std::mt19937& get_engine() {
    thread_local std::mt19937 engine(std::random_device{}());
    return engine;
}
}  // namespace details

inline void reset(int seed = 123) {
    details::get_engine().seed(seed);
}

template <typename T = int>
inline T Int(T min, T max) {
    std::uniform_int_distribution<T> dis(min, max);
    return dis(details::get_engine());
}

}  // namespace Random
