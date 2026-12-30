#pragma once

#include <algorithm>
#include <memory>
#include <span>
#include <string>
#include <variant>
#include <algorithm>

#include "../extern/lib-utils/containers/fast_vector.h"

namespace flgui {
struct FontSource {
    struct Memory {
        std::span<const uint8_t> data;
        bool need_copy = false;
    };

    using Data = std::variant<std::string, Memory>;

    Data source;
    int base_size = 0;

    bool is_file() const { return std::holds_alternative<std::string>(source); }
    bool is_memory() const { return std::holds_alternative<Memory>(source); }

    std::string_view as_path() const { return std::get<std::string>(source); }
    Memory as_memory() const { return std::get<Memory>(source); }

    FontSource(std::string_view path, int size = 0) : source((std::string)path), base_size(size) {}

    // Конструктор для памяти
    FontSource(std::span<const uint8_t> data, int size = 0, bool copy = false) : source(Memory{data, copy}), base_size(size) {}
};

class FontFaceBase {  // Immutable, shared.
   public:
    virtual ~FontFaceBase() = default;
    template <class T>
    T* cast() {
        return static_cast<T*>(this);
    }
};
using FontFaceShared = std::shared_ptr<FontFaceBase>;

class FontBase {  // Actual chain of faces + glyph cache
   public:
    virtual ~FontBase() = default;
    virtual void bk_append_face(FontFaceShared fontface) {}
    template <class T>
    T* cast() {
        return static_cast<T*>(this);
    }
};
using FontBasePtr = std::unique_ptr<FontBase>;

struct FontManager {
    libut_conts::FastVectorRealloc<FontBasePtr> fonts;  // use fast vector to minimize memory in context
    FontBase* _current = nullptr;

    bool is_exists(const FontBase* font) const {
        return std::any_of(fonts.begin(), fonts.end(), [font](const FontBasePtr& p) { return p.get() == font; });
    }

    FontBase* add(FontBasePtr ptr) {
        if (!ptr) {
            return nullptr;
        }
        FontBase* raw = ptr.get();
        fonts.push_back(std::move(ptr));
        if (!_current) {
            _current = raw;
        }
        return raw;
    }

    FontBase* get_by_index(size_t i) const { return (i < fonts.size()) ? fonts[i].get() : nullptr; }

    void destroy(FontBase* font) {
        if (!font || fonts.empty() || font == fonts.front().get()) {
            return;
        }
        if (_current == font) {
            _current = fonts.front().get();
        }
        for (uint32_t i = 1; i < fonts.size(); ++i) {
            if (fonts[i].get() == font) {
                fonts.remove_at_unordered(i);
                break;
            }
        }
    }
};
}  // namespace flgui