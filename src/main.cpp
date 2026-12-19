#include "flgui/flgui/_fl_base.h"
#include "flgui/flgui/widgets.h"
#include "sound_type.h"

#ifdef _WIN32
#pragma comment(linker, "/SUBSYSTEM:windows /ENTRY:mainCRTStartup")
#endif

#ifdef FL_EXAMPLE_USE_SDL3
#include "flgui/backends/combo_sdl3_flcanvas.h"
using T_BK = flgui::SDL3_Flcanvas_Backend;
#else
#include "flgui/backends/combo_win_flcanvas.h"
using T_BK = flgui::Win_FlCanvas_Backend;
#endif

#include <charconv>  // std::from_chars для float
#include <cmath>
#include <cstdint>

#include <format>
#include <fstream>
#include <future>
#include <iostream>
#include <map>
#include <memory>
#include <numbers>
#include <random>
#include <vector>

#include <simple_enum/simple_enum.hpp>

#include "json.hpp"
using json = nlohmann::json;

#include "Player.h"
#include "Rand.h"
#include "Settings.h"

// #include "extern/"

Player player;
bool save_request = false;

class MainWindow : public flgui::BaseWnd {
    flgui::NumSliderStatic<float, 0.0f, 2.0f> slider;

   public:
    void on_create() override { set_fullscreen_no_decor(); }
    void draw() override {
        using namespace flgui;
        //flgui::text_format("Current: {}", SoundTypeName(Settings::data.last_mode));
        auto btn = [&](auto type) {
            flgui::ColorPop pop (flgui::ClButtonBg);
            if(Settings::data.last_mode == type){
                pop.setup(Color::from_argb32(0xff6496cc));
            }
            if (button(SoundTypeName(type))) {
                if (Settings::data.last_mode != type) {
                    Settings::data.last_mode = type;
                    Settings::Save();
                    player.SetMode(type);
                }
            }
        };
        btn(SND_Voss);
        btn(SND_BrownStandart);
        //btn(SND_PinkStandart);
        //btn(SND_BrownRibbon);
        if (slider.draw(Settings::data.volume)) {
            save_request = true;
            player.set_volume(Settings::data.volume);
        }
        if (flgui::button("Restore")) {
            Settings::data.volume = Settings::init_vol;
            Settings::Save();
            player.set_volume(Settings::data.volume);
        }        
        auto underflow = player.UnderflowCnt();
        if (underflow) {
            flgui::text_format("underflow: {}", underflow);
        }
    }
};

int main() {
    setlocale(LC_ALL, "en_US.utf8");
    std::locale::global(std::locale("en_US.utf8"));

    // create context in global section
    auto _ctx_guard = flgui::ctx_create_global_scoped();

    // create backend data on stack
    T_BK backend{};
    if (!backend.bk_init())
        return 1;    
    backend.setup_as_current();

    Settings::Load();
    player.set_volume(Settings::data.volume);
    player.SetMode(Settings::data.last_mode);
    player.start();

    // load font
    {
#ifdef _WIN32
        auto* font = flgui::font_create_add_to_manager(flgui::FontSource{"C:/Windows/Fonts/segoeui.ttf", 24});
        auto emoji_face = flgui::font_face_create_shared(flgui::FontSource{"C:/Windows/Fonts/seguiemj.ttf", 20});
        font->bk_append_face(emoji_face);
#else
        auto* font = flgui::font_create_add_to_manager(flgui::FontSource{"/usr/share/fonts/noto/NotoSans-Regular.ttf", 24});
#endif
        if (!font) {
            // add embeded
        }
        if (!font) {
            return 1;
        }
    }

    // create viewport & main window
    {
        if (!flgui::vp_create_add_to_manager("Brown noise", 600, 400))
            return 1;
        if (!flgui::wnd_create_new<MainWindow>())
            return 1;
    }

    backend.bk_add_timer(100, [&]() { player.step(); });
    backend.bk_add_timer(1000, [&]() { 
        if(save_request){
            save_request = false;
            Settings::Save();
        }
    });

    // start cycle
    flgui::backend_main_cycle();

    return 0;
}
