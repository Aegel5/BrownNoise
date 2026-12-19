#pragma once

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <exception>
#include <vector>

#include "../extern/miniaudio/miniaudio.h"
#include "Red1.h"
#include "Voss.h"
#include "flgui/extern/lib-utils/synchr/wait_value.h"
#include "sound_type.h"

class Player {
    // 1. Изолированный генератор для Voss с личным ФВЧ
    struct VossGenerator {
        Voss voss[2];
        ma_hpf hpf{};
        bool inited = false;

        void init(int channels, uint32_t sampleRate) {
            auto conf = ma_hpf_config_init(ma_format_f32, channels, sampleRate, 50, 2);
            if (ma_hpf_init(&conf, nullptr, &hpf) != MA_SUCCESS) std::terminate();
            inited = true;
        }
        ~VossGenerator() {
            if (inited) ma_hpf_uninit(&hpf, nullptr);
        }
        void render(float* out, ma_uint32 frames, int ch) {
            for (ma_uint32 i = 0; i < frames; ++i) {
                float left = voss[0].getNext();
                float right = voss[1].getNext();
                write_channels(out + i * ch, ch, left, right);
            }
            ma_hpf_process_pcm_frames(&hpf, out, out, frames);
        }
    };

    // 2. Изолированный генератор для BrownRibbon с личным ФВЧ
    struct RibbonGenerator {
        Red1 red1[2];
        ma_hpf hpf{};
        bool inited = false;

        void init(int channels, uint32_t sampleRate) {
            auto conf = ma_hpf_config_init(ma_format_f32, channels, sampleRate, 50, 2);
            if (ma_hpf_init(&conf, nullptr, &hpf) != MA_SUCCESS) std::terminate();
            inited = true;
        }
        ~RibbonGenerator() {
            if (inited) ma_hpf_uninit(&hpf, nullptr);
        }
        void render(float* out, ma_uint32 frames, int ch) {
            for (ma_uint32 i = 0; i < frames; ++i) {
                float left = red1[0].Next();
                float right = red1[1].Next();
                write_channels(out + i * ch, ch, left, right);
            }
            ma_hpf_process_pcm_frames(&hpf, out, out, frames);
        }
    };

    // 3. Изолированный двухкаскадный BrownStandart (ФВЧ встроен в затухание)
    struct StandardBrownGenerator {
        uint32_t rng_state = 0x12345678u;
        float brown_a[MA_MAX_CHANNELS]{};
        float brown_b[MA_MAX_CHANNELS]{};

        void render(float* out, ma_uint32 frames, int ch) {
            for (ma_uint32 i = 0; i < frames; ++i) {
                for (int c = 0; c < ch; ++c) {
                    uint32_t x = rng_state;
                    x ^= x << 13;
                    x ^= x >> 17;
                    x ^= x << 5;
                    rng_state = x;
                    const float white = static_cast<int32_t>(x) * (1.0f / 2147483648.0f);

                    brown_a[c] = (brown_a[c] + 0.05f * white) * 0.992f;
                    brown_b[c] = (brown_b[c] + 0.15f * white) * 0.960f;

                    const float sample = (brown_a[c] * 0.7f + brown_b[c] * 0.3f) * 0.75f;
                    out[i * ch + c] = std::clamp(sample, -0.99f, 0.99f);
                }
            }
        }
    };

    // Вспомогательная раскладка стерео по каналам (включая 5.1)
    static void write_channels(float* frame_out, int ch, float left, float right) {
        if (ch == 6) {
            frame_out[0] = left;                   // Front L
            frame_out[1] = right;                  // Front R
            frame_out[2] = (left + right) * 0.5f;  // Center
            frame_out[3] = (left + right) * 0.5f;  // LFE
            frame_out[4] = left;                   // Surround L
            frame_out[5] = right;                  // Surround R
        } else {
            for (int j = 0; j < ch; ++j) {
                frame_out[j] = (j & 1) ? right : left;
            }
        }
    }

    // Состояние плеера
    VossGenerator gen_voss;
    RibbonGenerator gen_ribbon;
    StandardBrownGenerator gen_brown;

    std::atomic<SoundType> target_mode{SND_Voss};
    SoundType active_mode{SND_Voss};
    SoundType prev_mode{SND_Voss};

    int fade_pos = 0;
    int fade_total = 0;
    std::vector<float> crossfade_buf;

    ma_device m_device{};
    ma_pcm_rb rb{};
    ma_gainer m_gainer{};

    int m_channels = 0;
    bool inited = false;
    bool playing = false;

    SValueRelaxed<float> m_volume{};
    SValueRelaxed<uint32_t> underflow_cnt{};

    int channels() const { return m_channels; }
    size_t bytes_per_frame() const { return sizeof(float) * channels(); }

    void render_mode(SoundType mode, float* out, ma_uint32 frames) {
        const int ch = channels();
        if (mode == SND_BrownStandart) {
            gen_brown.render(out, frames, ch);
        } else if (mode == SND_BrownRibbon) {
            gen_ribbon.render(out, frames, ch);
        } else {
            gen_voss.render(out, frames, ch);
        }
    }

   public:
    Player() {
        auto config = ma_device_config_init(ma_device_type_playback);
        config.playback.format = ma_format_f32;
        config.noFixedSizedCallback = true;
        config.periodSizeInFrames = 1024;
        config.periods = 4;
        config.noPreSilencedOutputBuffer = true;
        config.pUserData = this;

        config.dataCallback = [](ma_device* pD, void* pOut_, const void*, ma_uint32 fCount) {
            auto* self = static_cast<Player*>(pD->pUserData);
            auto* out = static_cast<uint8_t*>(pOut_);

            const float vol = self->m_volume.load();
            if (self->m_gainer.pNewGains && vol != self->m_gainer.pNewGains[0]) {
                ma_gainer_set_gain(&self->m_gainer, vol);
            }

            while (fCount > 0) {
                ma_uint32 frames_to_read = fCount;
                void* input = nullptr;
                ma_pcm_rb_acquire_read(&self->rb, &frames_to_read, &input);
                if (frames_to_read == 0) break;

                ma_gainer_process_pcm_frames(&self->m_gainer, out, input, frames_to_read);
                out += frames_to_read * self->bytes_per_frame();
                fCount -= frames_to_read;
                ma_pcm_rb_commit_read(&self->rb, frames_to_read);
            }

            if (fCount > 0) {
                self->underflow_cnt.increment();
                std::memset(out, 0, fCount * self->bytes_per_frame());
            }
        };

        if (ma_device_init(nullptr, &config, &m_device) != MA_SUCCESS) std::terminate();
        m_channels = m_device.playback.channels;

        // Инициализируем генераторы с их личными фильтрами
        gen_voss.init(channels(), m_device.sampleRate);
        gen_ribbon.init(channels(), m_device.sampleRate);

        if (ma_pcm_rb_init(ma_format_f32, channels(), m_device.sampleRate / 4, nullptr, nullptr, &rb) != MA_SUCCESS) {
            std::terminate();
        }

        auto gainer_cfg = ma_gainer_config_init(channels(), m_device.sampleRate / 4);
        if (ma_gainer_init(&gainer_cfg, nullptr, &m_gainer) != MA_SUCCESS) std::terminate();
        ma_gainer_set_master_volume(&m_gainer, 1.0f);
        ma_gainer_set_gain(&m_gainer, 0.0f);

        inited = true;
    }

    ~Player() {
        if (inited) {
            ma_device_uninit(&m_device);
            ma_gainer_uninit(&m_gainer, nullptr);
            ma_pcm_rb_uninit(&rb);
        }
    }

    Player(const Player&) = delete;
    Player& operator=(const Player&) = delete;
    Player(Player&&) = delete;
    Player& operator=(Player&&) = delete;

    uint32_t UnderflowCnt() const { return underflow_cnt.load(); }
    void set_volume(float vol) { m_volume.set(vol); }
    void SetMode(SoundType t) { target_mode.store(t, std::memory_order_relaxed); }

    void start() {
        step();
        if (ma_device_start(&m_device) == MA_SUCCESS) {
            playing = true;
        }
    }

    void step() {
        const int ch = channels();

        while (true) {
            const SoundType desired = target_mode.load(std::memory_order_relaxed);
            if (desired != active_mode) {
                prev_mode = active_mode;
                active_mode = desired;
                fade_total = m_device.sampleRate / 4;  // 250 мс плавного перетекания
                fade_pos = 0;
            }

            ma_uint32 framesCount = 1024;
            void* data_ = nullptr;
            ma_pcm_rb_acquire_write(&rb, &framesCount, &data_);
            if (framesCount == 0) break;
            auto* out = static_cast<float*>(data_);

            if (fade_pos < fade_total) {
                const size_t samples = static_cast<size_t>(framesCount) * ch;
                if (crossfade_buf.size() < samples) crossfade_buf.resize(samples);

                render_mode(prev_mode, crossfade_buf.data(), framesCount);
                render_mode(active_mode, out, framesCount);

                for (ma_uint32 i = 0; i < framesCount; ++i) {
                    const float t = (fade_pos < fade_total)
                                        ? (static_cast<float>(fade_pos++) / fade_total)
                                        : 1.0f;
                    const float gain_new = std::sqrt(t);
                    const float gain_old = std::sqrt(1.0f - t);

                    for (int c = 0; c < ch; ++c) {
                        const size_t idx = i * ch + c;
                        out[idx] = crossfade_buf[idx] * gain_old + out[idx] * gain_new;
                    }
                }
            } else {
                render_mode(active_mode, out, framesCount);
            }

#ifndef NDEBUG
            for (size_t i = 0; i < static_cast<size_t>(framesCount) * ch; ++i) {
                if (out[i] > 1.0f || out[i] < -1.0f) std::terminate();
            }
#endif
            ma_pcm_rb_commit_write(&rb, framesCount);
        }
    }
};
