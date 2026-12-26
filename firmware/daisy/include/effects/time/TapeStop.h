#pragma once

#include "Effect.h"
#include "../utility/GranularPitchCore.h"
#include <cmath>
#include <cstring>

// Expression-operated tape brake. The treadle continuously slows a short
// dual-head playback grain and darkens its output, creating a controlled
// pitch-down stop without a button trigger.
class TapeStop : public Effect {
public:
    void Init(float sample_rate) override {
        sample_rate_ = sample_rate > 1000.0f ? sample_rate : 48000.0f;
        stop_ = smoothed_stop_ = 0.0f;
        level_ = smoothed_level_ = 1.0f;
        tone_state_ = 0.0f;
        smooth_coefficient_ = 1.0f - expf(-1.0f / (0.035f * sample_rate_));
        pitch_core_.Init();
        update_counter_ = 0;
        UpdateCoefficients();
    }

    float Process(float input) override {
        if (!std::isfinite(input)) input = 0.0f;
        smoothed_stop_ += smooth_coefficient_ * (stop_ - smoothed_stop_);
        smoothed_level_ += smooth_coefficient_ * (level_ - smoothed_level_);
        if (++update_counter_ >= 8) {
            update_counter_ = 0;
            UpdateCoefficients();
        }
        const float slowed = pitch_core_.Process(input, ratio_);
        tone_state_ += tone_coefficient_ * (slowed - tone_state_);
        const float darkening = smoothed_stop_ * smoothed_stop_;
        const float output = slowed + darkening * (tone_state_ - slowed);
        return output * smoothed_level_;
    }

    const char* GetName() const override { return "tape_stop"; }
    EffectCategory GetCategory() const override { return EffectCategory::Time; }

    void SetParam(const char* name, float value) override {
        if (!name || !std::isfinite(value)) return;
        if (strcmp(name, "stop") == 0) stop_ = Clamp(value, 0.0f, 1.0f);
        else if (strcmp(name, "level") == 0) level_ = Clamp(value, 0.0f, 2.0f);
    }

    float GetParam(const char* name) override {
        if (!name) return 0.0f;
        if (strcmp(name, "stop") == 0) return stop_;
        if (strcmp(name, "level") == 0) return level_;
        return 0.0f;
    }

    const char* GetParamList() const override { return "stop,level"; }
    int GetParamCount() const override { return 2; }
    bool GetParamInfo(int index, EffectParamInfo& info) const override {
        switch (index) {
            case 0: info = {"stop", "Tape Stop", "", "float", "linear", 0.0f, 1.0f, 0.0f, 0.001f}; return true;
            case 1: info = {"level", "Level", "", "float", "linear", 0.0f, 2.0f, 1.0f, 0.01f}; return true;
            default: return false;
        }
    }

private:
    void UpdateCoefficients() {
        ratio_ = powf(0.025f, smoothed_stop_);
        constexpr float pi = 3.14159265358979323846f;
        const float cutoff = 14000.0f * powf(900.0f / 14000.0f, smoothed_stop_);
        tone_coefficient_ = 1.0f - expf(-2.0f * pi * cutoff / sample_rate_);
    }

    float sample_rate_ = 48000.0f;
    float stop_ = 0.0f;
    float smoothed_stop_ = 0.0f;
    float level_ = 1.0f;
    float smoothed_level_ = 1.0f;
    float smooth_coefficient_ = 0.01f;
    float ratio_ = 1.0f;
    float tone_coefficient_ = 0.8f;
    float tone_state_ = 0.0f;
    int update_counter_ = 0;
    GranularPitchCore pitch_core_;
};
