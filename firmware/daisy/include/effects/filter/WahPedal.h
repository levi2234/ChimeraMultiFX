#pragma once

#include "Effect.h"
#include <cmath>
#include <cstring>

// Expression-controlled wah built from a resonant, topology-preserving
// state-variable band-pass. Position sweeps the resonant peak; unlike AutoWah,
// it has no envelope detector and responds only to its explicit control.
class WahPedal : public Effect {
public:
    void Init(float sample_rate) override {
        sample_rate_ = sample_rate > 1000.0f ? sample_rate : 48000.0f;
        position_ = smoothed_position_ = 0.28f;
        resonance_ = smoothed_resonance_ = 0.68f;
        level_ = smoothed_level_ = 1.0f;
        integrator_one_ = integrator_two_ = 0.0f;
        update_counter_ = 0;
        smooth_coefficient_ = 1.0f - expf(-1.0f / (0.012f * sample_rate_));
        UpdateFilterCoefficients();
    }

    float Process(float input) override {
        if (!std::isfinite(input)) input = 0.0f;
        input = Clamp(input, -8.0f, 8.0f);
        smoothed_position_ += smooth_coefficient_ * (position_ - smoothed_position_);
        smoothed_resonance_ += smooth_coefficient_ * (resonance_ - smoothed_resonance_);
        smoothed_level_ += smooth_coefficient_ * (level_ - smoothed_level_);

        if (++update_counter_ >= 8) {
            update_counter_ = 0;
            UpdateFilterCoefficients();
        }

        const float v3 = input - integrator_two_;
        const float band = filter_a1_ * integrator_one_ + filter_a2_ * v3;
        const float low = integrator_two_ + filter_a2_ * integrator_one_ + filter_a3_ * v3;
        integrator_one_ = 2.0f * band - integrator_one_;
        integrator_two_ = 2.0f * low - integrator_two_;
        if (fabsf(integrator_one_) < 1.0e-20f) integrator_one_ = 0.0f;
        if (fabsf(integrator_two_) < 1.0e-20f) integrator_two_ = 0.0f;

        // Blend a little unfiltered signal into the resonant peak, as in a
        // conventional wah circuit, and keep the output gain easy to trim.
        const float wet = 0.18f * input + 0.52f * band;
        return wet * smoothed_level_;
    }

    const char* GetName() const override { return "wah_pedal"; }
    EffectCategory GetCategory() const override { return EffectCategory::Filter; }

    void SetParam(const char* name, float value) override {
        if (!name || !std::isfinite(value)) return;
        if (strcmp(name, "position") == 0) position_ = Clamp(value, 0.0f, 1.0f);
        else if (strcmp(name, "resonance") == 0) resonance_ = Clamp(value, 0.0f, 1.0f);
        else if (strcmp(name, "level") == 0) level_ = Clamp(value, 0.0f, 2.0f);
    }

    float GetParam(const char* name) override {
        if (!name) return 0.0f;
        if (strcmp(name, "position") == 0) return position_;
        if (strcmp(name, "resonance") == 0) return resonance_;
        if (strcmp(name, "level") == 0) return level_;
        return 0.0f;
    }

    const char* GetParamList() const override { return "position,resonance,level"; }
    int GetParamCount() const override { return 3; }
    bool GetParamInfo(int index, EffectParamInfo& info) const override {
        switch (index) {
            case 0: info = {"position", "Wah Position", "", "float", "linear", 0.0f, 1.0f, 0.28f, 0.001f}; return true;
            case 1: info = {"resonance", "Resonance", "", "float", "linear", 0.0f, 1.0f, 0.68f, 0.01f}; return true;
            case 2: info = {"level", "Level", "", "float", "linear", 0.0f, 2.0f, 1.0f, 0.01f}; return true;
            default: return false;
        }
    }

private:
    void UpdateFilterCoefficients() {
        constexpr float pi = 3.14159265358979323846f;
        const float cutoff = 330.0f * powf(2100.0f / 330.0f, smoothed_position_);
        const float q = 1.2f + 3.8f * smoothed_resonance_;
        const float damping = 1.0f / q;
        const float g = tanf(pi * cutoff / sample_rate_);
        filter_a1_ = 1.0f / (1.0f + g * (g + damping));
        filter_a2_ = g * filter_a1_;
        filter_a3_ = g * filter_a2_;
    }

    float sample_rate_ = 48000.0f;
    float position_ = 0.28f;
    float smoothed_position_ = 0.28f;
    float resonance_ = 0.68f;
    float smoothed_resonance_ = 0.68f;
    float level_ = 1.0f;
    float smoothed_level_ = 1.0f;
    float smooth_coefficient_ = 0.01f;
    float filter_a1_ = 1.0f;
    float filter_a2_ = 0.0f;
    float filter_a3_ = 0.0f;
    float integrator_one_ = 0.0f;
    float integrator_two_ = 0.0f;
    int update_counter_ = 0;
};
