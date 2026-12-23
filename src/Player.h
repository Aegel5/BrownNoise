#pragma once

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <exception>
#include <vector>

#include "../extern/miniaudio/miniaudio.h"
#include "Voss.h"
#include "flgui/extern/lib-utils/synchr/wait_value.h"
#include "sound_type.h"

#include "audio_load_meter.h"

class Player {
    AudioLoadMeter m_load_meter;
    struct VossGenerator {
        Voss voss[2];
        ma_hpf hpf{};
        bool inited = false;

        void init(int channels, uint32_t sampleRate) {
            auto conf = ma_hpf_config_init(ma_format_f32, channels, sampleRate, 50, 2);
            if (ma_hpf_init(&conf, nullptr, &hpf) != MA_SUCCESS)
                std::terminate();
            inited = true;
        }

        ~VossGenerator() {
            if (inited)
                ma_hpf_uninit(&hpf, nullptr);
        }

        void render(float* out, ma_uint32 frames, int ch) {
            for (ma_uint32 i = 0; i < frames; ++i) {
                const float left = voss[0].getNext();
                const float right = voss[1].getNext();
                write_channels(out + i * ch, ch, left, right);
            }
            ma_hpf_process_pcm_frames(&hpf, out, out, frames);
        }
    };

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

    static void write_channels(float* frame_out, int ch, float left, float right) {
        if (ch == 6) {
            frame_out[0] = left;
            frame_out[1] = right;
            frame_out[2] = (left + right) * 0.5f;
            frame_out[3] = (left + right) * 0.5f;
            frame_out[4] = left;
            frame_out[5] = right;
        } else {
            for (int j = 0; j < ch; ++j) {
                frame_out[j] = (j & 1) ? right : left;
            }
        }
    }

    static constexpr ma_uint32 kCrossfadeChunkFrames = 1024;

    VossGenerator gen_voss;
    StandardBrownGenerator gen_brown;

    std::atomic<SoundType> target_mode{SND_Voss};
    SoundType active_mode{SND_Voss};
    SoundType prev_mode{SND_Voss};

    ma_uint32 fade_pos = 0;
    ma_uint32 fade_total = 0;
    std::vector<float> crossfade_buf;

    ma_device m_device{};
    ma_gainer m_gainer{};

    int m_channels = 0;
    bool inited = false;

    SValueRelaxed<float> m_volume{};

    void render_mode(SoundType mode, float* out, ma_uint32 frames) {
        if (mode == SND_BrownStandart) {
            gen_brown.render(out, frames, m_channels);
        } else {
            gen_voss.render(out, frames, m_channels);
        }
    }

    void render_chunk(float* out, ma_uint32 frames) {
        if (fade_pos < fade_total) {
            render_mode(prev_mode, crossfade_buf.data(), frames);
            render_mode(active_mode, out, frames);

            for (ma_uint32 i = 0; i < frames; ++i) {
                const float t =
                    (fade_pos < fade_total) ? (static_cast<float>(fade_pos++) / static_cast<float>(fade_total)) : 1.0f;
                const float gain_new = std::sqrt(t);
                const float gain_old = std::sqrt(1.0f - t);

                for (int c = 0; c < m_channels; ++c) {
                    const size_t idx = static_cast<size_t>(i) * m_channels + c;
                    out[idx] = crossfade_buf[idx] * gain_old + out[idx] * gain_new;
                }
            }
        } else {
            render_mode(active_mode, out, frames);
        }

#ifndef NDEBUG
        const size_t total_samples = static_cast<size_t>(frames) * m_channels;
        for (size_t i = 0; i < total_samples; ++i) {
            if (out[i] > 1.0f || out[i] < -1.0f)
                std::terminate();
        }
#endif
    }

    void on_audio(float* out, ma_uint32 frames) {
#ifndef NDEBUG        
        const auto scoped = m_load_meter.measure(frames, m_device.sampleRate);
#endif        

        const float vol = m_volume.load();
        if (m_gainer.pNewGains && vol != m_gainer.pNewGains[0]) {
            ma_gainer_set_gain(&m_gainer, vol);
        }

        const SoundType desired = target_mode.load(std::memory_order_relaxed);
        if (desired != active_mode) {
            prev_mode = active_mode;
            active_mode = desired;
            fade_total = m_device.sampleRate / 4;  // 250 мс плавного перетекания
            fade_pos = 0;
        }

        while (frames > 0) {
            const ma_uint32 chunk = std::min(frames, kCrossfadeChunkFrames);
            render_chunk(out, chunk);
            ma_gainer_process_pcm_frames(&m_gainer, out, out, chunk);

            out += static_cast<size_t>(chunk) * m_channels;
            frames -= chunk;
        }
    }

   public:
    AudioLoadMeter::Stats load_stats(bool reset_peaks = false) noexcept { return m_load_meter.snapshot(reset_peaks); }   
    Player() {
        auto config = ma_device_config_init(ma_device_type_playback);
        config.playback.format = ma_format_f32;
        config.noFixedSizedCallback = true;
        config.periodSizeInFrames = kCrossfadeChunkFrames;
        config.periods = 4;
        config.noPreSilencedOutputBuffer = true;
        config.pUserData = this;

        config.dataCallback = [](ma_device* pDevice, void* pOutput, const void*, ma_uint32 frameCount) {
            static_cast<Player*>(pDevice->pUserData)->on_audio(static_cast<float*>(pOutput), frameCount);
        };

        if (ma_device_init(nullptr, &config, &m_device) != MA_SUCCESS)
            std::terminate();
        m_channels = static_cast<int>(m_device.playback.channels);

        gen_voss.init(m_channels, m_device.sampleRate);

        crossfade_buf.resize(static_cast<size_t>(kCrossfadeChunkFrames) * m_channels);

        auto gainer_cfg = ma_gainer_config_init(m_channels, m_device.sampleRate / 4);
        if (ma_gainer_init(&gainer_cfg, nullptr, &m_gainer) != MA_SUCCESS)
            std::terminate();
        ma_gainer_set_master_volume(&m_gainer, 1.0f);
        ma_gainer_set_gain(&m_gainer, 0.0f);

        inited = true;
    }

    ~Player() {
        if (inited) {
            ma_device_uninit(&m_device);
            ma_gainer_uninit(&m_gainer, nullptr);
        }
    }

    Player(const Player&) = delete;
    Player& operator=(const Player&) = delete;
    Player(Player&&) = delete;
    Player& operator=(Player&&) = delete;

    void set_volume(float vol) { m_volume.set(vol); }
    void SetMode(SoundType t) { target_mode.store(t, std::memory_order_relaxed); }

    void start() { ma_device_start(&m_device); }
};
