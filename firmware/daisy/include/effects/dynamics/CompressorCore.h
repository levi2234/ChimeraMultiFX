#pragma once

#include <cmath>

// Shared low-cost envelope and gain computer for the analog-style compressors.
// The three supported ratios use square roots (hardware FPU on Daisy Seed)
// rather than log/power calls in the audio loop. 10:1 is approximated by a
// short interpolation between x^-0.875 and x^-0.9375.
class CompressorCore {
public:
    void Init(float sample_rate, float attack_seconds, float release_seconds) {
        sample_rate_ = std::isfinite(sample_rate) && sample_rate >= 8000.0f
            ? sample_rate : 48000.0f;
        envelope_ = 0.0f;
        gain_ = 1.0f;
        threshold_ = 0.12f;
        threshold_smooth_ = threshold_;
        threshold_smoothing_ = Coeff(35.0f);
        gain_smoothing_ = Coeff(220.0f);
        SetTiming(attack_seconds, release_seconds);
    }

    void SetTiming(float attack_seconds, float release_seconds) {
        attack_seconds = Clamp(attack_seconds, 0.0005f, 1.0f);
        release_seconds = Clamp(release_seconds, 0.005f, 2.0f);
        attack_coefficient_ = expf(-1.0f / (attack_seconds * sample_rate_));
        release_coefficient_ = expf(-1.0f / (release_seconds * sample_rate_));
    }

    void SetThreshold(float threshold) {
        // Instrument level signals can sit below -46 dBFS at the detector.
        // Keep the shared core's floor low enough for the Sustain controls to
        // reach that range instead of flattening their lower threshold values.
        threshold_ = Clamp(threshold, 0.0001f, 1.0f);
    }

    float Process(float detector, float ratio) {
        if (!std::isfinite(detector)) detector = 0.0f;
        const float level = Clamp(fabsf(detector), 0.0f, 8.0f);
        const float envelope_coefficient = level > envelope_
            ? attack_coefficient_ : release_coefficient_;
        envelope_ = envelope_coefficient * envelope_
                  + (1.0f - envelope_coefficient) * level;

        threshold_smooth_ += threshold_smoothing_ * (threshold_ - threshold_smooth_);
        float target_gain = 1.0f;
        if (envelope_ > threshold_smooth_) {
            const float above_threshold = Clamp(envelope_ / threshold_smooth_, 1.0f, 1024.0f);
            target_gain = GainForRatio(above_threshold, ratio);
        }
        gain_ += gain_smoothing_ * (target_gain - gain_);
        return gain_;
    }

private:
    static float Clamp(float value, float minimum, float maximum) {
        return value < minimum ? minimum : (value > maximum ? maximum : value);
    }

    float Coeff(float frequency_hz) const {
        return 1.0f - expf(-6.28318530718f * frequency_hz / sample_rate_);
    }

    static float GainForRatio(float over, float ratio) {
        if (ratio < 3.0f) return 1.0f / sqrtf(over);
        if (ratio < 7.0f) return 1.0f / sqrtf(sqrtf(over));

        const float root1 = sqrtf(over);
        const float root2 = sqrtf(root1);
        const float root3 = sqrtf(root2);
        const float root4 = sqrtf(root3);
        const float gain_0875 = 1.0f / (root1 * root2 * root3);
        const float gain_09375 = gain_0875 / root4;
        return 0.6f * gain_0875 + 0.4f * gain_09375;
    }

    float sample_rate_ = 48000.0f;
    float envelope_ = 0.0f;
    float gain_ = 1.0f;
    float threshold_ = 0.12f;
    float threshold_smooth_ = 0.12f;
    float threshold_smoothing_ = 0.0f;
    float gain_smoothing_ = 0.0f;
    float attack_coefficient_ = 0.0f;
    float release_coefficient_ = 0.0f;
};
