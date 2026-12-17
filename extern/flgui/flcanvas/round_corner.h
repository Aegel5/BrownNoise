#include <array>
#include <cassert>
#include <cstdint>
#include <cstdlib>
#include <memory>

namespace flcanv {

// struct FlRoundCorners {
//     struct Deleter {
//         void operator()(FlRoundCorners* ptr) const noexcept {
//             destroy(ptr);
//         }
//     };

//     using TUniquePtr = std::unique_ptr<FlRoundCorners, Deleter>;

//     int r = 0;

//     static FlRoundCorners* create(int radius) noexcept {
//         if (radius <= 0) return nullptr;

//         size_t corner_pixels = static_cast<size_t>(radius) * static_cast<size_t>(radius);
//         size_t total_bytes = sizeof(FlRoundCorners) + corner_pixels * 4 * sizeof(uint32_t);

//         auto* raw = new (std::nothrow) uint8_t[total_bytes];
//         if (!raw) return nullptr;

//         auto* obj = new (raw) FlRoundCorners();
//         obj->r = radius;
//         return obj;
//     }

//     static TUniquePtr create_unique(int radius) noexcept {
//         return TUniquePtr(create(radius));
//     }

//     static void destroy(FlRoundCorners* ptr) noexcept {
//         if (!ptr) return;
//         ptr->~FlRoundCorners();
//         delete[] reinterpret_cast<uint8_t*>(ptr);
//     }

//     uint32_t* tl() noexcept { return base() + step() * 0; }
//     uint32_t* tr() noexcept { return base() + step() * 1; }
//     uint32_t* bl() noexcept { return base() + step() * 2; }
//     uint32_t* br() noexcept { return base() + step() * 3; }

//     const uint32_t* tl() const noexcept { return base() + step() * 0; }
//     const uint32_t* tr() const noexcept { return base() + step() * 1; }
//     const uint32_t* bl() const noexcept { return base() + step() * 2; }
//     const uint32_t* br() const noexcept { return base() + step() * 3; }

// private:
//     size_t step() const noexcept {
//         return static_cast<size_t>(r) * static_cast<size_t>(r);
//     }

//     uint32_t* base() noexcept {
//         return reinterpret_cast<uint32_t*>(reinterpret_cast<uint8_t*>(this) + sizeof(FlRoundCorners));
//     }

//     const uint32_t* base() const noexcept {
//         return reinterpret_cast<const uint32_t*>(reinterpret_cast<const uint8_t*>(this) + sizeof(FlRoundCorners));
//     }
// };

// Use A8 format for optimization

struct FlRoundCorners_A8 {
    struct Deleter {
        void operator()(FlRoundCorners_A8* ptr) const noexcept { destroy(ptr); }
    };

    using TUniquePtr = std::unique_ptr<FlRoundCorners_A8, Deleter>;

    int r = 0;

    static FlRoundCorners_A8* create(int radius) noexcept {
        if (radius <= 0)
            return nullptr;

        size_t corner_pixels = static_cast<size_t>(radius) * static_cast<size_t>(radius);
        size_t total_bytes = sizeof(FlRoundCorners_A8) + corner_pixels * 4 * sizeof(uint8_t);

        auto* raw = new (std::nothrow) uint8_t[total_bytes];
        if (!raw)
            return nullptr;

        auto* obj = new (raw) FlRoundCorners_A8();
        obj->r = radius;
        return obj;
    }

    static TUniquePtr create_unique(int radius) noexcept { return TUniquePtr(create(radius)); }

    static void destroy(FlRoundCorners_A8* ptr) noexcept {
        if (!ptr)
            return;
        ptr->~FlRoundCorners_A8();
        delete[] reinterpret_cast<uint8_t*>(ptr);
    }

    uint8_t* tl() noexcept { return base() + step() * 0; }
    uint8_t* tr() noexcept { return base() + step() * 1; }
    uint8_t* bl() noexcept { return base() + step() * 2; }
    uint8_t* br() noexcept { return base() + step() * 3; }

    const uint8_t* tl() const noexcept { return base() + step() * 0; }
    const uint8_t* tr() const noexcept { return base() + step() * 1; }
    const uint8_t* bl() const noexcept { return base() + step() * 2; }
    const uint8_t* br() const noexcept { return base() + step() * 3; }

   private:
    size_t step() const noexcept { return static_cast<size_t>(r) * static_cast<size_t>(r); }

    uint8_t* base() noexcept { return reinterpret_cast<uint8_t*>(this) + sizeof(FlRoundCorners_A8); }

    const uint8_t* base() const noexcept { return reinterpret_cast<const uint8_t*>(this) + sizeof(FlRoundCorners_A8); }
};

template <bool only_border = false>
static FlRoundCorners_A8::TUniquePtr CreatePerfectRoundCorners_A8(int R, int border_size = 1) {
    assert(R > 0 && R <= 256);

    constexpr int sampler = 4;
    constexpr int sampler_plane = sampler * 2;

    int RC = R * sampler_plane;
    int R_SQR = RC * RC;
    int inner_r = (R - border_size) > 0 ? (R - border_size) : 0;
    int R_inner_scaled = inner_r * sampler_plane;
    int R_SQR_border_start = R_inner_scaled * R_inner_scaled;

    auto res = FlRoundCorners_A8::create_unique(R);
    if (!res)
        return nullptr;

    uint8_t* ptr_tl = res->tl();
    uint8_t* ptr_tr = res->tr();
    uint8_t* ptr_bl = res->bl();
    uint8_t* ptr_br = res->br();

    for (int y = 0; y < R; ++y) {
        int y_mirrored = (R - 1) - y;

        uint8_t* row_tl = ptr_tl + y * R;
        uint8_t* row_tr = ptr_tr + y * R;
        uint8_t* row_bl = ptr_bl + y_mirrored * R;
        uint8_t* row_br = ptr_br + y_mirrored * R;

        for (int x = 0; x < R; ++x) {
            int inside_count = 0;

            for (int sx = 0; sx < sampler; ++sx) {
                for (int sy = 0; sy < sampler; ++sy) {
                    int center_x = x * sampler_plane + 1 + sx * 2;
                    int center_y = y * sampler_plane + 1 + sy * 2;
                    int dx = RC - center_x;
                    int dy = RC - center_y;
                    int dist_sqr = dx * dx + dy * dy;

                    if constexpr (only_border) {
                        inside_count += (dist_sqr <= R_SQR && dist_sqr >= R_SQR_border_start);
                    } else {
                        inside_count += (dist_sqr <= R_SQR);
                    }
                }
            }

            uint8_t alpha = static_cast<uint8_t>((inside_count * 255) / (sampler * sampler));

            int x_mirrored = (R - 1) - x;

            row_tl[x] = alpha;
            row_tr[x_mirrored] = alpha;
            row_bl[x] = alpha;
            row_br[x_mirrored] = alpha;
        }
    }

    return res;
}

// template <bool only_border = false>
// static FlRoundCorners::TUniquePtr CreatePerfectRoundCorners(int R, int border_size = 1) {
//     assert(R > 0 && R <= 256);

//     constexpr int sampler = 4;
//     constexpr int sampler_plane = sampler * 2;

//     int RC = R * sampler_plane;
//     int R_SQR = RC * RC;
//     int inner_r = (R - border_size) > 0 ? (R - border_size) : 0;
//     int R_inner_scaled = inner_r * sampler_plane;
//     int R_SQR_border_start = R_inner_scaled * R_inner_scaled;

//     auto res = FlRoundCorners::create_unique(R);

//     uint32_t* ptr_tl = res->tl();
//     uint32_t* ptr_tr = res->tr();
//     uint32_t* ptr_bl = res->bl();
//     uint32_t* ptr_br = res->br();

//     for (int y = 0; y < R; ++y) {
//         int y_mirrored = (R - 1) - y;

//         uint32_t* row_tl = ptr_tl + y * R;
//         uint32_t* row_tr = ptr_tr + y * R;
//         uint32_t* row_bl = ptr_bl + y_mirrored * R;
//         uint32_t* row_br = ptr_br + y_mirrored * R;

//         for (int x = 0; x < R; ++x) {
//             int inside_count = 0;

//             for (int sx = 0; sx < sampler; ++sx) {
//                 for (int sy = 0; sy < sampler; ++sy) {
//                     int center_x = x * sampler_plane + 1 + sx * 2;
//                     int center_y = y * sampler_plane + 1 + sy * 2;
//                     int dx = RC - center_x;
//                     int dy = RC - center_y;
//                     int dist_sqr = dx * dx + dy * dy;

//                     if constexpr (only_border) {
//                         inside_count += (dist_sqr <= R_SQR && dist_sqr >= R_SQR_border_start);
//                     } else {
//                         inside_count += (dist_sqr <= R_SQR);
//                     }
//                 }
//             }

//             uint32_t a = static_cast<uint32_t>((inside_count * 255) / (sampler * sampler));
//             uint32_t pixel = a * 0x01010101u;

//             int x_mirrored = (R - 1) - x;

//             row_tl[x]          = pixel;
//             row_tr[x_mirrored] = pixel;
//             row_bl[x]          = pixel;
//             row_br[x_mirrored] = pixel;
//         }
//     }

//     return res;
// }

template <bool OnlyBorder = false>
class FlCornerCache {
   private:
    static constexpr size_t MAX_ENTRIES = 5;

    struct CacheEntry {
        int radius = 0;
        int border_size = 0;
        FlRoundCorners_A8::TUniquePtr corners{};
    };

    std::array<CacheEntry, MAX_ENTRIES> entries{};
    size_t next_slot = 0;

   public:
    void clear() {
        entries = {};
        next_slot = 0;
    }

    const FlRoundCorners_A8* get_corner_images(int radius, int border_size = 1) {
        if constexpr (!OnlyBorder) {
            border_size = 0;
        }

        for (const auto& entry : entries) {
            if (entry.radius == radius && entry.border_size == border_size) {
                return entry.corners.get();
            }
        }

        CacheEntry& slot = entries[next_slot];
        slot.radius = radius;
        slot.border_size = border_size;
        slot.corners = CreatePerfectRoundCorners_A8<OnlyBorder>(radius, border_size);

        next_slot = (next_slot + 1) % MAX_ENTRIES;
        return slot.corners.get();
    }
};
}  // namespace flcanv