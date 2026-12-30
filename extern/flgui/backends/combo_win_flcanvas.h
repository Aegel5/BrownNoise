#include "render_flcanvas.h"
#include "window_winapi.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

namespace flgui {

class Win_FlCanvas_Viewport : public Render_FlCanvas_Viewport<Window_Winapi_Viewport, Window_Winapi_Backend> {
   public:
    virtual void bk_end_frame() override { copy_memdc_to_windc(); }

    virtual void bk_start_frame() override {
        // // syncronize image size

        auto size = this->bk_get_viewport_size();

        // // 1. Защита от свёрнутого окна (когда ширина или высота == 0)
        if (size.x <= 0 || size.y <= 0)
            return;

        if (canvas.get_width() == size.x && canvas.get_height() == size.y)
            return;

        mem_dc.cleanup();
        auto* pixelData = mem_dc.recreate(hwnd, size.x, size.y);

        canvas.recreate_from_exist(pixelData, size.x, size.y, size.x);
    }
};
class Win_FlCanvas_Backend : public Render_FlCanvas_Backend<Window_Winapi_Backend> {
   public:
    virtual ViewportBasePtr bk_create_viewport() override { return std::make_unique<Win_FlCanvas_Viewport>(); }
};

}  // namespace flgui