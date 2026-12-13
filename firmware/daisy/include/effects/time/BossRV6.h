#pragma once

#include "PedalReverbModel.h"

class BossRV6 : public PedalReverbModel {
private:
    static const PedalReverbParam* Params() {
        static const PedalReverbParam params[] = {
            Param("mode", "Mode", "", "enum", 0.0f, 7.0f, 0.0f, 1.0f,
                  "Hall,Plate,Room,Spring,Modulate,+Delay,Shimmer,Dynamic", PedalReverbControl::Mode),
            Param("time", "Time", "", "float", 0.0f, 1.0f, 0.5f, 0.01f,
                  "", PedalReverbControl::Time),
            Param("tone", "Tone", "", "float", 0.0f, 1.0f, 0.5f, 0.01f,
                  "", PedalReverbControl::Tone),
            Param("level", "Effect Level", "", "float", 0.0f, 1.0f, 0.36f, 0.01f,
                  "", PedalReverbControl::Amount),
        };
        return params;
    }

    static const PedalReverbVoice* Voices() {
        static const PedalReverbVoice voices[] = {
            {3.6f, 0.94f, 7600.0f, 0.70f, 0.015f, PedalReverbTexture::Standard, 0.0f},
            {2.5f, 0.78f, 11200.0f, 0.76f, 0.006f, PedalReverbTexture::Standard, 0.0f},
            {1.25f, 0.60f, 9200.0f, 0.54f, 0.002f, PedalReverbTexture::Standard, 0.0f},
            {2.1f, 0.66f, 7800.0f, 0.40f, 0.000f, PedalReverbTexture::Standard, 0.0f},
            {3.7f, 0.91f, 9900.0f, 0.68f, 0.011f, PedalReverbTexture::Modulated, 0.045f},
            {2.5f, 0.82f, 8700.0f, 0.62f, 0.036f, PedalReverbTexture::Standard, 0.0f},
            {4.8f, 0.96f, 13900.0f, 0.72f, 0.018f, PedalReverbTexture::ShimmerLike, 0.48f},
            {3.1f, 0.88f, 8300.0f, 0.65f, 0.008f, PedalReverbTexture::Dynamic, 0.0f},
        };
        return voices;
    }

public:
    BossRV6()
        : PedalReverbModel("boss_rv6", "mode,time,tone,level", Params(), 4,
                           Voices(), 8, kCombs, kAllpasses, 223, 613) {}

private:
    static constexpr int kCombs[4] = {1493, 1601, 1747, 1879};
    static constexpr int kAllpasses[2] = {337, 149};
};

constexpr int BossRV6::kCombs[4];
constexpr int BossRV6::kAllpasses[2];
