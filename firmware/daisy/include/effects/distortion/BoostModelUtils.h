#pragma once

#include <cmath>

namespace BoostModel {
constexpr float kTwoPi = 6.28318530718f;

inline float Coeff(float hz, float sample_rate) {
    return 1.0f - expf(-kTwoPi * hz / sample_rate);
}

inline float SoftClip(float sample, float positive_knee, float negative_knee, float slope) {
    const float magnitude = fabsf(sample);
    const float knee = sample >= 0.0f ? positive_knee : negative_knee;
    if (magnitude <= knee) return sample;
    const float excess = magnitude - knee;
    const float clipped = knee + excess / (1.0f + slope * excess);
    return sample >= 0.0f ? clipped : -clipped;
}

inline float DbToLinear(float db) {
    return powf(10.0f, db * 0.05f);
}

inline float FlushTiny(float value) {
    return fabsf(value) < 1.0e-18f ? 0.0f : value;
}
}
