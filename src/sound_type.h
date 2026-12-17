#pragma once

enum SoundType {
    SND_Voss,
    SND_BrownStandart,
    SND_PinkStandart,
    SND_BrownRibbon
};
inline const char* SoundTypeName(SoundType t) {
    if (t == SND_Voss) return "SND_Voss";
    if (t == SND_BrownStandart) return "SND_BrownStandart";
    if (t == SND_PinkStandart) return "SND_PinkStandart";
    if (t == SND_BrownRibbon) return "SND_BrownRibbon";
    return "ERR";
}