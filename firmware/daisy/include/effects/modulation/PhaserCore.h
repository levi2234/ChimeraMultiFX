#pragma once

#include <cmath>

// Shared low-cost swept all-pass network for the analog phaser interpretations.
// Coefficients are recalculated at 3 kHz instead of using tanf/exp2f per sample.
class PhaserCore {
public:
    void Init(float sample_rate) {
        sample_rate_ = std::isfinite(sample_rate) && sample_rate >= 8000.0f ? sample_rate : 48000.0f;
        stage_count_ = 0;
        counter_ = 0;
        feedback_state_ = 0.0f;
        for (int i = 0; i < kMaxStages; ++i) x1_[i] = y1_[i] = a_[i] = 0.0f;
    }

    float Process(float input, int stages, float sweep, float regeneration) {
        if (!std::isfinite(input)) input = 0.0f;
        input = Clamp(input, -8.0f, 8.0f);
        stages = ClampInt(stages, 2, kMaxStages);
        if (stage_count_ != stages) {
            for (int i = 0; i < kMaxStages; ++i) x1_[i] = y1_[i] = 0.0f;
            stage_count_ = stages;
            counter_ = 0;
        }
        if (counter_ == 0) Update(sweep);
        counter_ = (counter_ + 1) & 15;

        float value = Clamp(input + feedback_state_ * Clamp(regeneration, -0.78f, 0.78f), -8.0f, 8.0f);
        for (int i = 0; i < stages; ++i) {
            // a_ uses the conventional first-order all-pass coefficient
            // (tan(w0/2) - 1) / (tan(w0/2) + 1). Keep the recurrence signs
            // paired with that convention; the inverted form makes the pole
            // nearly cancel the zero and leaves the network almost flat.
            const float output = a_[i] * value + x1_[i] - a_[i] * y1_[i];
            x1_[i] = value;
            y1_[i] = FlushDenormal(output);
            value = Clamp(output, -16.0f, 16.0f);
        }
        feedback_state_ = value;
        return std::isfinite(value) ? value : 0.0f;
    }

private:
    static constexpr int kMaxStages = 12;
    static constexpr float kPi = 3.14159265359f;
    static float Clamp(float value, float low, float high) {
        return value < low ? low : (value > high ? high : value);
    }
    static int ClampInt(int value, int low, int high) {
        return value < low ? low : (value > high ? high : value);
    }
    static float FlushDenormal(float value) { return fabsf(value) < 1.0e-20f ? 0.0f : value; }

    void Update(float sweep) {
        const float octaves = (Clamp(sweep, 0.0f, 1.0f) * 2.0f - 1.0f) * 1.8f;
        const float multiplier = exp2f(octaves);
        for (int i = 0; i < stage_count_; ++i) {
            const float position = static_cast<float>(i + 1) / static_cast<float>(stage_count_ + 1);
            const float base_hz = 95.0f + 1350.0f * position * position;
            const float hz = Clamp(base_hz * multiplier, 24.0f, 0.32f * sample_rate_);
            const float tangent = tanf(kPi * hz / sample_rate_);
            a_[i] = Clamp((tangent - 1.0f) / (tangent + 1.0f), -0.995f, 0.995f);
        }
    }

    float sample_rate_ = 48000.0f;
    float feedback_state_ = 0.0f;
    int stage_count_ = 0;
    int counter_ = 0;
    float a_[kMaxStages] = {};
    float x1_[kMaxStages] = {};
    float y1_[kMaxStages] = {};
};
