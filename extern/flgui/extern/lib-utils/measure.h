#pragma once

#include <chrono>
#include <cstdint>
#include <fstream>
#include <filesystem>
#include <iomanip>

class Measure {
    using Clock = std::chrono::steady_clock;

    struct Entry {
        const char* name = nullptr;
        double total_ms = 0.0;
        int count = 0;
    };

    static constexpr size_t kCapacity = 64;
    static inline Entry table_[kCapacity]{};
    static inline Clock::time_point last_flush_{};

    const char* name_;
    Clock::time_point start_;

public:
    explicit Measure(const char* name) noexcept : name_(name), start_(Clock::now()) {
        if (last_flush_.time_since_epoch().count() == 0) {
            last_flush_ = start_;
        }
    }

    ~Measure() noexcept {
        auto end = Clock::now();
        double ms = std::chrono::duration<double, std::milli>(end - start_).count();

        size_t idx = (reinterpret_cast<uintptr_t>(name_) >> 4) & (kCapacity - 1);
        for (size_t step = 0; step < kCapacity; ++step) {
            Entry& e = table_[(idx + step) & (kCapacity - 1)];
            if (e.name == name_) {
                e.total_ms += ms;
                e.count++;
                break;
            }
            if (e.name == nullptr) {
                e.name = name_;
                e.total_ms = ms;
                e.count = 1;
                break;
            }
        }

        double elapsed_ms = std::chrono::duration<double, std::milli>(end - last_flush_).count();
        if (elapsed_ms >= 5000.0) {
            static const auto log_path = std::filesystem::temp_directory_path() / "performance.txt";
            if (std::ofstream f(log_path, std::ios::app); f.is_open()) {
                f << "--- " << std::fixed << std::setprecision(1) << (elapsed_ms / 1000.0) << " sec ---\n";
                f << std::setprecision(3);
                for (auto& e : table_) {
                    if (e.name != nullptr && e.count > 0) {
                        f << std::left << std::setw(16) << e.name << ": "
                          << (e.total_ms / e.count) << " ms (calls: " << e.count << ")\n";
                        e.total_ms = 0.0;
                        e.count = 0;
                    }
                }
            }
            last_flush_ = end;
        }
    }
};
