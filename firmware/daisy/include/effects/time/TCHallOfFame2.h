#pragma once

#include "PedalReverbModel.h"

class TCHallOfFame2 : public PedalReverbModel {
private:
    static const PedalReverbParam* Params() {
        static const PedalReverbParam params[] = {
            Param("mode", "Type", "", "enum", 0.0f, 7.0f, 0.0f, 1.0f,
                  "Room,Hall,Spring,Plate,Church,Mod,Lo-Fi,Shimmer", PedalReverbControl::Mode),
            Param("decay", "Decay", "", "float", 0.0f, 1.0f, 0.5f, 0.01f,
                  "", PedalReverbControl::Time),
            Param("tone", "Tone", "", "float", 0.0f, 1.0f, 0.5f, 0.01f,
                  "", PedalReverbControl::Tone),
            Param("level", "Effect Level", "", "float", 0.0f, 1.0f, 0.35f, 0.01f,
                  "", PedalReverbControl::Amount),
        };
        return params;
    }

    static const PedalReverbVoice* Voices() {
        static const PedalReverbVoice voices[] = {
            {1.35f, 0.61f, 10500.0f, 0.54f, 0.003f, PedalReverbTexture::Standard, 0.0f},
            {3.8f, 0.95f, 7500.0f, 0.70f, 0.018f, PedalReverbTexture::Standard, 0.0f},
            {2.2f, 0.67f, 8000.0f, 0.43f, 0.000f, PedalReverbTexture::Standard, 0.0f},
            {2.6f, 0.81f, 11500.0f, 0.77f, 0.006f, PedalReverbTexture::Standard, 0.0f},
            {4.5f, 0.98f, 6900.0f, 0.76f, 0.023f, PedalReverbTexture::Standard, 0.0f},
            {3.7f, 0.91f, 10200.0f, 0.70f, 0.012f, PedalReverbTexture::Modulated, 0.044f},
            {2.8f, 0.81f, 4000.0f, 0.66f, 0.004f, PedalReverbTexture::LoFiVoicing, 0.0f},
            {4.9f, 0.97f, 13900.0f, 0.74f, 0.017f, PedalReverbTexture::ShimmerLike, 0.45f},
        };
        return voices;
    }

public:
    TCHallOfFame2()
        : PedalReverbModel("tc_hall_of_fame_2", "mode,decay,tone,level", Params(), 4,
                           Voices(), 8, kCombs, kAllpasses, 251, 557) {}

private:
    static constexpr int kCombs[4] = {1399, 1523, 1723, 1901};
    static constexpr int kAllpasses[2] = {353, 131};
};

constexpr int TCHallOfFame2::kCombs[4];
constexpr int TCHallOfFame2::kAllpasses[2];
