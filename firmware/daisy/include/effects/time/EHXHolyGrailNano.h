#pragma once

#include "PedalReverbModel.h"

class EHXHolyGrailNano : public PedalReverbModel {
private:
    static const PedalReverbParam* Params() {
        static const PedalReverbParam params[] = {
            Param("mode", "Mode", "", "enum", 0.0f, 2.0f, 1.0f, 1.0f,
                  "Spring,Hall,Flerb", PedalReverbControl::Mode),
            Param("reverb", "Reverb", "", "float", 0.0f, 1.0f, 0.34f, 0.01f,
                  "", PedalReverbControl::Amount),
        };
        return params;
    }

    static const PedalReverbVoice* Voices() {
        static const PedalReverbVoice voices[] = {
            {1.8f, 0.66f, 7600.0f, 0.42f, 0.000f, PedalReverbTexture::Standard, 0.0f},
            {3.3f, 0.94f, 6900.0f, 0.70f, 0.016f, PedalReverbTexture::Standard, 0.0f},
            {2.6f, 0.78f, 7900.0f, 0.72f, 0.009f, PedalReverbTexture::Modulated, 0.055f},
        };
        return voices;
    }

public:
    EHXHolyGrailNano()
        : PedalReverbModel("ehx_holy_grail_nano", "mode,reverb", Params(), 2,
                           Voices(), 3, kCombs, kAllpasses, 181, 487) {}

private:
    static constexpr int kCombs[4] = {1423, 1559, 1741, 1877};
    static constexpr int kAllpasses[2] = {293, 127};
};

constexpr int EHXHolyGrailNano::kCombs[4];
constexpr int EHXHolyGrailNano::kAllpasses[2];
