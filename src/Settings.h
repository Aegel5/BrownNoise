#pragma once

#include "sound_type.h"
#include "flgui/extern/lib-utils/get_exe_dir.h"

#include <filesystem>

struct _Settings {
    float volume = 0.05;
    SoundType last_mode = SND_Voss;
};

namespace nlohmann {
    NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(
        _Settings,
        volume,
        last_mode
    )
}

namespace Settings {

    namespace fs = std::filesystem;

    inline _Settings data;
    inline float init_vol = 0;

    inline void Save() {
        fs::path path = fs::path(get_exe_dir()) / "BrownNoise.json";
        std::ofstream outp(path, std::ios::binary);
        json js = data;
        outp << std::setw(2) << js << std::endl;
    }

    inline void Load() {
        fs::path path = fs::path(get_exe_dir()) / "BrownNoise.json";
        if (!std::filesystem::is_regular_file(path)) {
            return;
        }
        std::ifstream ifs(path, std::ios::binary);
        json js = json::parse(ifs, nullptr, true, true);
        js.get_to(data);

        init_vol = data.volume;
    }
}



