#pragma once

#include <atomic>
#include <cstring>
#include <vector>
#include "../extern/miniaudio/miniaudio.h"
#include "Analizer.h"
#include "Red1.h"
#include "SinGenerate.h"
#include "Voss.h"

#include "flgui/extern/lib-utils/synchr/wait_value.h"
#include "sound_type.h"

class Player {

    SoundType sound_mode{SND_Voss};
    ma_device m_device;
    SValueRelaxed<float> m_volume{};
    Red1 red1[2];
    int m_channels;
    int channels() const { return m_channels; }
    size_t bytes_per_frame() const { return sizeof(float) * channels(); }
    ma_hpf hpf;
    Voss voss[2];
    ma_pcm_rb rb;
    uint32_t rng_state = 0x12345678u;
    float brown_state[MA_MAX_CHANNELS] = {0};
    ma_gainer m_gainer;  // проходим через барьер памяти, синхронизации не требуется.
    bool inited = false;
    SValueRelaxed<uint32_t> underflow_cnt{};

   public:
    int UnderflowCnt() { return underflow_cnt.load(); }

    void reinit() {
        if (inited) {
            ma_hpf_uninit(&hpf, 0);
        }
        {
            auto conf = ma_hpf_config_init(ma_format_f32, channels(), m_device.sampleRate, 50, 2);
            if (ma_hpf_init(&conf, 0, &hpf)) {
                std::terminate();
            }
        }

        if (!inited) {
            ma_pcm_rb_init(ma_format_f32, channels(), m_device.sampleRate * 2, 0, 0, &rb);
        }
        ma_pcm_rb_reset(&rb);
    }
    void SetMode(SoundType t) {
        sound_mode = t;
        reinit();
        step();
    }
    void start() {
        step();  // забиваем буфер
        ma_device_start(&m_device);
    }
    Player() {
        // device
        {
            auto config = ma_device_config_init(ma_device_type_playback);

            config.playback.format = ma_format_f32;
            config.noFixedSizedCallback = true;
            config.periodSizeInFrames = 1024;
            config.periods = 8;
            config.noPreSilencedOutputBuffer = true;

            config.dataCallback = [](ma_device* pD, void* pOut_, const void*, ma_uint32 fCount) {
                auto* self = (Player*)pD->pUserData;
                uint8_t* out = (uint8_t*)pOut_;

                // громоксть - самая частая операция, делаем прямо в audio-потоке, чтобы не перегенеривать весь буфер.
                {
                    auto vol = self->m_volume.load();
                    if (vol != self->m_gainer.pNewGains[0]) {
                        ma_gainer_set_gain(&self->m_gainer, vol);
                    }
                }

                while (fCount > 0) {
                    auto frames_to_read = fCount;
                    void* input;
                    auto res = ma_pcm_rb_acquire_read(&self->rb, &frames_to_read, &input);
                    if (frames_to_read == 0)
                        break;
                    ma_gainer_process_pcm_frames(&self->m_gainer, out, input, frames_to_read);
                    out += frames_to_read * self->bytes_per_frame();
                    fCount -= frames_to_read;
                    ma_pcm_rb_commit_read(&self->rb, frames_to_read);
                }

                if (fCount > 0) {
                    self->underflow_cnt.increment();
                    memset(out, 0, fCount * self->bytes_per_frame());
                }
            };
            config.pUserData = this;
            ma_device_init(NULL, &config, &m_device);
            m_channels = m_device.playback.channels;
        }

        reinit();

        // Плавная громкость.
        {
            auto cfg = ma_gainer_config_init(channels(), m_device.sampleRate / 4);
            ma_gainer_init(&cfg, NULL, &m_gainer);
            ma_gainer_set_master_volume(&m_gainer, 1.0f);
            ma_gainer_set_gain(&m_gainer, 0.0f);
        }

        inited = true;
    }

    ~Player() { ma_device_uninit(&m_device); }

    void set_volume(float vol) {
        m_volume.set(vol);
    }

    void step() {
        auto ch = channels();
        while (true) {
            ma_uint32 framesCount = 1024;
            float* out = nullptr;
            {
                void* data_;
                ma_pcm_rb_acquire_write(&rb, &framesCount, &data_);
                if (framesCount == 0)
                    break;
                out = (float*)data_;
            }

            if (sound_mode == SND_BrownStandart) {
                for (ma_uint32 i = 0; i < framesCount; ++i) {
                    for (ma_uint32 c = 0; c < ch; ++c) {
                        uint32_t x = rng_state;
                        x ^= x << 13;
                        x ^= x >> 17;
                        x ^= x << 5;
                        rng_state = x;
                        float white = (int32_t)x * (1.0f / 2147483648.0f);

                        // 0.995f — быстрая стабилизация вокруг 0 без медленного дрейфа
                        brown_state[c] = (brown_state[c] + 0.05f * white) * 0.995f;

                        // Умеренный множитель (0.8f): сигнал остается в линейной зоне tanh,
                        // поэтому нет эффекта «качелей» от компрессии пиков
                        out[i * ch + c] = std::tanh(brown_state[c] * 0.8f);
                    }
                }
            }
            else {
                for (int64_t i = 0; i < framesCount; i++) {
                    float left = 0, right = 0;

                    if (sound_mode == SND_BrownRibbon) {
                        left = red1[0].Next();
                        right = red1[1].Next();
                    }

                    if (sound_mode == SND_Voss) {
                        left = voss[0].getNext();
                        right = voss[1].getNext();
                    }

                    if (ch == 6) {                                // Спец-обработка для 5.1
                        out[i * ch + 0] = left;                   // Front L
                        out[i * ch + 1] = right;                  // Front R
                        out[i * ch + 2] = (left + right) * 0.5f;  // Center
                        out[i * ch + 3] = (left + right) * 0.5f;  // LFE (Саб)
                        out[i * ch + 4] = left;                   // Surround L
                        out[i * ch + 5] = right;                  // Surround R
                    } else {
                        for (int64_t j = 0; j < ch; j++) {
                            out[i * ch + j] = (j & 1) ? right : left;
                        }
                    }
                }
            }

            if (sound_mode != SND_BrownStandart) {
                //  накладываем ФВЧ: централизуем график возле 0 (нормализуем мембрану), а также убираем весь неслышимый
                //  инфра-мусор (звук меньше 10 ГЦ).
                ma_hpf_process_pcm_frames(&hpf, out, out, framesCount);
            }

            // ma_gainer_process_pcm_frames(&gainer, &chunk[0], &chunk[0], CHUNK_SIZE);

#ifndef NDEBUG
            for (int64_t i = 0; i < framesCount * channels(); i++) {
                if (out[i] > 1.0 || out[i] < -1.0) {
                    auto bad = out[i];
                    std::terminate();
                }
            }
#endif
            ma_pcm_rb_commit_write(&rb, framesCount);
            // stepcalled = true;
        }
    }
};