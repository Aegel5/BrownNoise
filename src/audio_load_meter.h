#pragma once

#include <atomic>
#include <chrono>
#include <cstdint>

class AudioLoadMeter {
   public:
    struct Stats {
        uint64_t last_render_us = 0;  // Длительность последнего рендера (мкс)
        uint64_t max_render_us = 0;   // Пиковая длительность рендера (мкс)
        uint64_t budget_us = 0;       // Бюджет времени последнего блока (мкс)
        float last_load_pct = 0.0f;   // Текущая нагрузка DSP (%)
        float max_load_pct = 0.0f;    // Пиковая нагрузка DSP (%)
        uint32_t overloads = 0;       // Сколько раз рендер превысил бюджет (100%)
    };

    class ScopedMeasure {
       public:
        ScopedMeasure(AudioLoadMeter& meter, uint32_t frames, uint32_t sample_rate) noexcept
            : m_meter(meter), m_frames(frames), m_sample_rate(sample_rate) {
            m_meter.begin();
        }

        ~ScopedMeasure() noexcept {
            m_meter.end(m_frames, m_sample_rate);
        }

        ScopedMeasure(const ScopedMeasure&) = delete;
        ScopedMeasure& operator=(const ScopedMeasure&) = delete;
        ScopedMeasure(ScopedMeasure&&) = delete;
        ScopedMeasure& operator=(ScopedMeasure&&) = delete;

       private:
        AudioLoadMeter& m_meter;
        uint32_t m_frames;
        uint32_t m_sample_rate;
    };

    [[nodiscard]] ScopedMeasure measure(uint32_t frames, uint32_t sample_rate) noexcept {
        return ScopedMeasure(*this, frames, sample_rate);
    }

    // Вызывать в начале dataCallback
    void begin() noexcept {
        start_time = std::chrono::steady_clock::now();
    }

    // Вызывать в конце dataCallback
    void end(uint32_t frames, uint32_t sample_rate) noexcept {
        if (sample_rate == 0 || frames == 0) return;

        const auto now = std::chrono::steady_clock::now();
        const uint64_t dt_us = static_cast<uint64_t>(
            std::chrono::duration_cast<std::chrono::microseconds>(now - start_time).count()
        );
        const uint64_t budget = (static_cast<uint64_t>(frames) * 1'000'000ULL) / sample_rate;
        if (budget == 0) return;

        last_render_us.store(dt_us, std::memory_order_relaxed);
        budget_us.store(budget, std::memory_order_relaxed);

        // Обновляем пиковое время (lock-free)
        uint64_t prev_max = max_render_us.load(std::memory_order_relaxed);
        while (dt_us > prev_max &&
               !max_render_us.compare_exchange_weak(prev_max, dt_us, std::memory_order_relaxed)) {}

        // Обновляем пиковую нагрузку в тысячных долях процента (0.001% точности в uint32_t)
        const uint32_t load_milli_pct = static_cast<uint32_t>((dt_us * 100'000ULL) / budget);
        uint32_t prev_load = max_load_milli_pct.load(std::memory_order_relaxed);
        while (load_milli_pct > prev_load &&
               !max_load_milli_pct.compare_exchange_weak(prev_load, load_milli_pct, std::memory_order_relaxed)) {}

        if (dt_us > budget) {
            overload_cnt.fetch_add(1, std::memory_order_relaxed);
        }
    }

    // Вызывать из UI / основного потока (с опциональным сбросом пиков)
    Stats snapshot(bool reset_peaks = false) noexcept {
        Stats s{};
        s.last_render_us = last_render_us.load(std::memory_order_relaxed);
        s.budget_us = budget_us.load(std::memory_order_relaxed);
        s.overloads = overload_cnt.load(std::memory_order_relaxed);

        if (reset_peaks) {
            s.max_render_us = max_render_us.exchange(0, std::memory_order_relaxed);
            s.max_load_pct = max_load_milli_pct.exchange(0, std::memory_order_relaxed) * 0.001f;
        } else {
            s.max_render_us = max_render_us.load(std::memory_order_relaxed);
            s.max_load_pct = max_load_milli_pct.load(std::memory_order_relaxed) * 0.001f;
        }

        if (s.budget_us > 0) {
            s.last_load_pct = (static_cast<float>(s.last_render_us) * 100.0f) / static_cast<float>(s.budget_us);
        }
        return s;
    }

    void reset() noexcept {
        last_render_us.store(0, std::memory_order_relaxed);
        max_render_us.store(0, std::memory_order_relaxed);
        budget_us.store(0, std::memory_order_relaxed);
        max_load_milli_pct.store(0, std::memory_order_relaxed);
        overload_cnt.store(0, std::memory_order_relaxed);
    }

   private:
    std::chrono::steady_clock::time_point start_time{};

    std::atomic<uint64_t> last_render_us{0};
    std::atomic<uint64_t> max_render_us{0};
    std::atomic<uint64_t> budget_us{0};
    std::atomic<uint32_t> max_load_milli_pct{0};
    std::atomic<uint32_t> overload_cnt{0};
};
