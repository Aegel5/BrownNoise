#pragma once

#include <SDL3/SDL.h>
#include <SDL3_ttf/SDL_ttf.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <memory>

#include "../flgui/viewport.h"

namespace flgui {

class Font_SDL3 : public FontBase {

   public:
    struct CacheEntry {
        int size = 0;
        TTF_Font* font = nullptr;
        float height = 0.0f;
        TTF_Text* cache_txt = nullptr;

        void reset() noexcept {
            if (cache_txt) {
                TTF_DestroyText(cache_txt);
                cache_txt = nullptr;
            }
            if (font) {
                TTF_CloseFont(font);
                font = nullptr;
            }
            size = 0;
            height = 0.0f;
        }
    };

   private:
    std::unique_ptr<void, decltype(&SDL_free)> font_data{nullptr, SDL_free};
    size_t font_data_size = 0;

    std::array<CacheEntry, 2> cache{};
    size_t next_slot = 0;
    float base_size = 0.0f;

    void clear_cache() noexcept {
        for (auto& entry : cache) {
            entry.reset();
        }
        next_slot = 0;
    }

   public:
    Font_SDL3() = default;
    Font_SDL3(const Font_SDL3&) = delete;
    Font_SDL3& operator=(const Font_SDL3&) = delete;

    ~Font_SDL3() override { clear_cache(); }

    void bk_add_chain(FontSource font_source) override {
        if (font_data) {
            return;
        }

        void* raw_data = SDL_LoadFile(font_source.path.c_str(), &font_data_size);
        if (!raw_data) {
            return;
        }

        font_data.reset(raw_data);
        base_size = static_cast<float>(font_source.base_size);
        get_entry(1.0f);
    }

    CacheEntry* get_entry(float scale) {
        if (!font_data || scale <= 0.0f) {
            return nullptr;
        }

        int target_size = std::max(1, static_cast<int>(std::lround(base_size * scale)));

        // 1. Просто ищем готовый размер в массиве без перестановок
        for (auto& entry : cache) {
            if (entry.size == target_size && entry.font) {
                return &entry;
            }
        }

        // 2. Загружаем новый размер из памяти
        SDL_IOStream* io = SDL_IOFromConstMem(font_data.get(), font_data_size);
        if (!io) {
            return nullptr;
        }

        TTF_Font* new_font = TTF_OpenFontIO(io, true, static_cast<float>(target_size));
        if (!new_font) {
            return nullptr;
        }

        // 3. Перезаписываем следующий по кругу слот
        CacheEntry& slot = cache[next_slot];
        slot.reset();
        slot = CacheEntry{.size = target_size, .font = new_font, .height = static_cast<float>(TTF_GetFontHeight(new_font))};

        next_slot = (next_slot + 1) % cache.size();
        return &slot;
    }
};
}  // namespace flgui