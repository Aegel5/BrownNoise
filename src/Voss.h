#pragma once

#include <algorithm>
#include <cmath>
#include <random>
#include <vector>

class Voss {
    struct Generator {
        float currentVal = 0.0f;
        float targetVal = 0.0f;
        float step = 0.0f;
        float invPeriod = 0.0f;
        int period = 1;
        int timer = 0;
    };

    static constexpr int kSkip = 3;
    static constexpr float kMaxAmp = 0.5f;  // Ваше "окно" громкости

    std::vector<Generator> gens;
    std::mt19937 engine;
    std::uniform_real_distribution<float> dist{-1.0f, 1.0f};
    float normFactor = 1.0f;

    float nextRandom() { return dist(engine); }

    // Тот самый soft limiter: до 95% от maxAmp звук линеен, выше — плавно поджимается
    static float softLimit(float x) {
        constexpr float threshold = 0.95f;
        constexpr float margin = 1.0f - threshold;  // 0.05

        const float absX = std::abs(x);
        if (absX <= threshold) {
            return x;
        }

        // Считаем лимит: к порогу добавляем сжатый остаток
        const float soft = threshold + margin * std::tanh((absX - threshold) / margin);
        return std::copysign(soft, x);
    }

   public:
    explicit Voss(int numGens = 15)
        : engine(std::random_device{}()) {
        const int count = std::max(0, numGens - kSkip);
        gens.reserve(count);

        int lastPeriod = 0;
        for (int i = kSkip; i < numGens; ++i) {
            Generator g;
            g.period = std::max(lastPeriod + 1, static_cast<int>(std::round(std::pow(1.6f, static_cast<float>(i)))));
            lastPeriod = g.period;

            g.invPeriod = 1.0f / static_cast<float>(g.period);
            g.timer = std::uniform_int_distribution<int>(0, g.period - 1)(engine);

            const float startVal = nextRandom();
            g.targetVal = nextRandom();
            g.step = (g.targetVal - startVal) * g.invPeriod;
            // Ставим currentVal в точку отрезка, соответствующую начальной фазе timer
            g.currentVal = startVal + g.step * static_cast<float>(g.timer);

            gens.push_back(g);
        }

        // Статистическая нормализация (3 сигмы = 1.73 * sqrt(n). Возьмем с запасом + softLimit для страховки)
        if (!gens.empty()) {
            const auto cnt = static_cast<float>(gens.size());
            normFactor = 1.0f / std::min(std::sqrt(cnt) * 2.4f, cnt);
        } else {
            normFactor = 0.0f;
        }
    }

    float getNext() {
        float rawSum = 0.0f;

        for (auto& g : gens) {
            g.currentVal += g.step;
            rawSum += g.currentVal;

            if (++g.timer >= g.period) {
                g.timer = 0;
                g.currentVal = g.targetVal;
                g.targetVal = nextRandom();
                g.step = (g.targetVal - g.currentVal) * g.invPeriod;
            }
        }

        // 1. Приводим к базовой амплитуде
        float output = rawSum * normFactor;

        // 2. Страхуем лимитером от редких случайных всплесков
        output = softLimit(output);

        // 3. Масштабируем под ваше "окно" 0.5
        return output * kMaxAmp;
    }
};
