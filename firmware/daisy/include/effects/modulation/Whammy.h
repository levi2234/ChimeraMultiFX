#pragma once

#include "Effect.h"
#include "../utility/GranularPitchCore.h"
#include <cmath>
#include <cstring>

// Dual-head expression pitch shifter. The treadle spans one octave down
// through unison to one octave up; a small direct blend keeps the center
// position clean and predictable.
class Whammy : public Effect {
public:
    void Init(float sample_rate) override {
        sample_rate_ = sample_rate > 1000.0f ? sample_rate : 48000.0f;
        shift_ = smoothed_shift_ = 0.5f;
        level_ = smoothed_level_ = 1.0f;
        smooth_coefficient_ = 1.0f - expf(-1.0f / (0.025f * sample_rate_));
        pitch_core_.Init();
        update_counter_ = 0;
        UpdateRatio();
    }

    float Process(float input) override {
        if (!std::isfinite(input)) input = 0.0f;
        smoothed_shift_ += smooth_coefficient_ * (shift_ - smoothed_shift_);
        smoothed_level_ += smooth_coefficient_ * (level_ - smoothed_level_);
        if (++update_counter_ >= 8) {
            update_counter_ = 0;
            UpdateRatio();
        }
        return pitch_core_.Process(input, ratio_) * smoothed_level_;
    }

    const char* GetName() const override { return "whammy"; }
    EffectCategory GetCategory() const override { return EffectCategory::Modulation; }

    void SetParam(const char* name, float value) override {
        if (!name || !std::isfinite(value)) return;
        if (strcmp(name, "shift") == 0) shift_ = Clamp(value, 0.0f, 1.0f);
        else if (strcmp(name, "level") == 0) level_ = Clamp(value, 0.0f, 2.0f);
    }

    float GetParam(const char* name) override {
        if (!name) return 0.0f;
        if (strcmp(name, "shift") == 0) return shift_;
        if (strcmp(name, "level") == 0) return level_;
        return 0.0f;
    }

    const char* GetParamList() const override { return "shift,level"; }
    int GetParamCount() const override { return 2; }
    bool GetParamInfo(int index, EffectParamInfo& info) const override {
        switch (index) {
            case 0: info = {"shift", "Pitch Sweep", "", "float", "linear", 0.0f, 1.0f, 0.5f, 0.001f}; return true;
            case 1: info = {"level", "Level", "", "float", "linear", 0.0f, 2.0f, 1.0f, 0.01f}; return true;
            default: return false;
        }
    }

private:
    void UpdateRatio() {
        const float semitones = (smoothed_shift_ - 0.5f) * 24.0f;
        ratio_ = powf(2.0f, semitones / 12.0f);
    }

    float sample_rate_ = 48000.0f;
    float shift_ = 0.5f;
    float smoothed_shift_ = 0.5f;
    float level_ = 1.0f;
    float smoothed_level_ = 1.0f;
    float smooth_coefficient_ = 0.01f;
    float ratio_ = 1.0f;
    int update_counter_ = 0;
    GranularPitchCore pitch_core_;
};
