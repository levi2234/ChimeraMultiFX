#pragma once

#include "PedalReverbModel.h"

class DigitechPolara : public PedalReverbModel {
private:
    static const PedalReverbParam* Params() {
        static const PedalReverbParam params[] = {
            Param("mode", "Mode", "", "enum", 0.0f, 6.0f, 0.0f, 1.0f,
                  "Room,Plate,Reverse,Modulated,Halo,Spring,Hall", PedalReverbControl::Mode),
            Param("decay", "Decay", "", "float", 0.0f, 1.0f, 0.5f, 0.01f,
                  "", PedalReverbControl::Time),
            Param("liveliness", "Liveliness", "", "float", 0.0f, 1.0f, 0.5f, 0.01f,
                  "", PedalReverbControl::Liveliness),
            Param("level", "Reverb Level", "", "float", 0.0f, 1.0f, 0.38f, 0.01f,
                  "", PedalReverbControl::Amount),
        };
        return params;
    }

    static const PedalReverbVoice* Voices() {
        static const PedalReverbVoice voices[] = {
            {1.25f, 0.60f, 10400.0f, 0.52f, 0.002f, PedalReverbTexture::Standard, 0.0f},
            {2.7f, 0.80f, 10800.0f, 0.77f, 0.007f, PedalReverbTexture::Standard, 0.0f},
            {3.0f, 0.90f, 7600.0f, 0.68f, 0.024f, PedalReverbTexture::ReverseSwell, 0.0f},
            {3.9f, 0.93f, 10100.0f, 0.72f, 0.013f, PedalReverbTexture::Modulated, 0.050f},
            {4.7f, 0.96f, 13200.0f, 0.76f, 0.017f, PedalReverbTexture::ShimmerLike, 0.54f},
            {2.2f, 0.67f, 8200.0f, 0.42f, 0.000f, PedalReverbTexture::Standard, 0.0f},
            {3.8f, 0.95f, 7100.0f, 0.70f, 0.018f, PedalReverbTexture::Standard, 0.0f},
        };
        return voices;
    }

public:
    DigitechPolara()
        : PedalReverbModel("digitech_polara", "mode,decay,liveliness,level", Params(), 4,
                           Voices(), 7, kCombs, kAllpasses, 157, 439) {}

private:
    static constexpr int kCombs[4] = {1451, 1571, 1699, 1871};
    static constexpr int kAllpasses[2] = {373, 167};
};

constexpr int DigitechPolara::kCombs[4];
constexpr int DigitechPolara::kAllpasses[2];
