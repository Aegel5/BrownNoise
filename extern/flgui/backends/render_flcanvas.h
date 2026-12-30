#pragma once

#include <array>

#include "../fl_font_raster/font_raster.h"
#include "../flcanvas/flcanvas.h"
#include "../flgui/flgui.h"

namespace flgui {

class FlCanvas_FontFace : public FontFaceBase {
   public:
    fl_font_raster::TFontFace face;

    fl_font_raster::TFontFace* get_face() { return &face; }

   public:
};

class FlCanvas_Font : public FontBase {
   public:
    fl_font_raster::Font<FlCanvas_FontFace> font;

   public:
    virtual void bk_append_face(FontFaceShared fontface) override {
        font.add_face(std::static_pointer_cast<FlCanvas_FontFace>(fontface));
    }
};

struct alignas(16) TextureData {
    int w = 0;
    int h = 0;

    TextureData(const TextureData&) = delete;
    TextureData& operator=(const TextureData&) = delete;

    static TextureData* create(const void* data, int w, int h) {
        if (!data || w <= 0 || h <= 0) {
            return nullptr;
        }

        const size_t pixel_bytes = static_cast<size_t>(w) * static_cast<size_t>(h) * sizeof(uint32_t);
        const size_t total_bytes = sizeof(TextureData) + pixel_bytes;

        void* raw_mem = ::operator new(total_bytes, std::align_val_t{alignof(TextureData)});
        TextureData* tex = new (raw_mem) TextureData{w, h};

        std::memcpy(tex->pixels(), data, pixel_bytes);
        return tex;
    }

    static void destroy(TextureData* tex) noexcept {
        if (!tex)
            return;
        ::operator delete(tex, std::align_val_t{alignof(TextureData)});
    }

    uint32_t* pixels() noexcept { return reinterpret_cast<uint32_t*>(this + 1); }

    const uint32_t* pixels() const noexcept { return reinterpret_cast<const uint32_t*>(this + 1); }

   private:
    TextureData(int width, int height) noexcept : w(width), h(height) {}
};

template <class T_BK>
class Render_FlCanvas_Backend : public T_BK {
    bool init_face(FlCanvas_FontFace* f, const FontSource& src) {
        if (src.is_file())
            return f->face.initialize_from_file(src.as_path(), src.base_size);
        else {
            return f->face.initialize_from_memory(src.as_memory().data, src.base_size, src.as_memory().need_copy);
        }
    }

   public:
    virtual FontBasePtr bk_font_create() override {
        auto res = std::make_unique<FlCanvas_Font>();
        return res;
    }
    virtual FontFaceShared bk_font_face_create(const FontSource& src) override {
        auto face = std::make_shared<FlCanvas_FontFace>();
        if(!init_face(face.get(), src)){
            return {};
        }
        return face;
    }

    virtual TextureHandle bk_load_texture_from_prgb32(const void* data, int w, int h) override {
        return TextureData::create(data, w, h);
    }

    virtual void bk_release_texture(TextureHandle texture) { return TextureData::destroy((TextureData*)texture); }
};

template <class T_VP, class T_BK>
class Render_FlCanvas_Viewport : public T_VP {
    VecF text_last_size{};
    std::vector<fl_font_raster::GlyphInfo> glyphs;

   protected:
    flcanv::FlCanvasPRGB canvas;

   public:
    Render_FlCanvas_Viewport() {
        glyphs.reserve(16);  // some base glyphs space
    }
    virtual void _bk_fill_color(const RectF& rect, Color color, float round_corner) override {
        
        // round w and h, not edges! So all similar rects will have same sizes.
        // Having margin around elements will protect from overlap elements on each other.
        // auto [x0, y0, w, h] = fl_round_4_to_int(rect);
        // int x1 = x0 + w;
        // int y1 = y0 + h;
        auto [x0, y0, x1, y1] = fl_round_4_to_int(rect.x, rect.y, rect.x_end(), rect.y_end());

        const auto argb = color.to_argb32();
        canvas.fill_color(x0, y0, x1, y1, argb, round_corner);
    }
    virtual float bk_text_measure_h() override {
        auto* font_ptr = font_get_current_cast<FlCanvas_Font>();
        return font_ptr->font.get_prime_face()->face.get_text_height(this->get_scale());
        // return font_ptr->raster.get_text_height(this->get_scale());
    }
    virtual VecF _bk_text_draw_and_measure(VecF pos_, std::string_view text, Color color, bool use_last_cache) override {
        auto* font_ptr = font_get_current_cast<FlCanvas_Font>();
        if (!use_last_cache) {
            glyphs.clear();
            auto [x, y] = font_ptr->font.rasterize(text, this->get_scale(),
                                                   [&](const fl_font_raster::GlyphInfo& glyph, float pen_x, int text_indx) {
                                                       glyphs.push_back(glyph);
                                                       // currently max_w = canvas.width. but! need new scissor model for more
                                                       // optimal.
                                                       if (pen_x > canvas.get_width())
                                                           return false;
                                                       return true;
                                                   });
            text_last_size = VecF{x, y};
        }

        if (!color.is_invisible()) {
            auto [pos_x, pos_y] = fl_round_2_to_int(pos_);
            for (auto& g : glyphs) {
                auto* data = font_ptr->font.get_raw_image(g);
                if (g.format == fl_font_raster::GlyphFormat::A8)
                    canvas.fill_glyph_a8_w_stride(data, g.width, g.height, pos_x + g.x, pos_y + g.y, color.to_argb32());
                else
                    canvas.fill_image_prgb(data, g.width, g.height, pos_x + g.x, pos_y + g.y);
            }
        }

        return text_last_size;
    }

    virtual int bk_text_nearest_byte_offset_to_x(std::string_view text, float x_pos) override {
        if (text.empty() || x_pos <= 0.0f) {
            return 0;
        }
        auto* font_ptr = font_get_current_cast<FlCanvas_Font>();

        int res = 0;
        float prev_pen_x = 0.0f;

        font_ptr->font.rasterize(text, this->get_scale(),
                                 [&](const fl_font_raster::GlyphInfo& glyph, float pen_x, int text_indx) {
                                     float center = (prev_pen_x + pen_x) * 0.5f;
                                     if (x_pos >= center) {
                                         res = text_indx;
                                         prev_pen_x = pen_x;
                                         return true;
                                     }
                                     return false;
                                 });

        return res;
    }

    virtual void _bk_draw_texture(TextureHandle texture, VecF pos) override {
        auto [pos_x, pos_y] = fl_round_2_to_int(pos);
        TextureData* t = (TextureData*)texture;
        canvas.fill_image_prgb(t->pixels(), t->w, t->h, pos_x, pos_y);
    }
    virtual void _bk_set_scissor(const BoxF& rect) override {

        // to convert scissor float to integer, we will use the same round_edges strategi
        // if it will produce some artifacts, we can move to ROUND SHRINK strategi instread

        auto [x0, y0, x1, y1] = fl_round_4_to_int(rect);
        canvas.setup_clip_area(x0, y0, x1, y1);
    }
    virtual void _bk_clear_scissor() override { canvas.clear_clipper(); }
    virtual void _bk_clear_canvas(Color color) { canvas.fill_all_opaque(color.to_argb32()); }
};
}  // namespace flgui
