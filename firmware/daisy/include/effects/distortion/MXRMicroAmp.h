#pragma once

#include "Effect.h"
#include "BoostModelUtils.h"
#include <cmath>
#include <cstring>

// Circuit-inspired MXR Micro Amp. The original is a single, non-inverting
// TL061 gain stage with a flat response and a reverse-log gain pot. This model
// keeps that clean, broadband behavior and approximates op-amp rail recovery
// with a low-cost soft knee; it does not model TL061 noise or exact slew rate.
class MXRMicroAmp : public Effect {
public:
    void Init(float sample_rate) override {
        sample_rate_ = sample_rate > 1000.0f ? sample_rate : 48000.0f;
        gain_db_ = 6.0f;
        gain_target_ = BoostModel::DbToLinear(gain_db_);
        gain_smooth_ = gain_target_;
        smooth_coeff_ = BoostModel::Coeff(28.0f, sample_rate_);
    }

    float Process(float input) override {
        if (!std::isfinite(input)) input = 0.0f;
        input = Clamp(input, -8.0f, 8.0f);
        gain_smooth_ += smooth_coeff_ * (gain_target_ - gain_smooth_);
        return BoostModel::SoftClip(input * gain_smooth_, 0.96f, 0.96f, 1.45f);
    }

    const char* GetName() const override { return "mxr_micro_amp"; }
    EffectCategory GetCategory() const override { return EffectCategory::Distortion; }
    void SetParam(const char* name, float value) override {
        if (!std::isfinite(value)) return;
        if (strcmp(name, "gain") == 0) {
            gain_db_ = Clamp(value, 0.0f, 26.0f);
            gain_target_ = BoostModel::DbToLinear(gain_db_);
        }
    }
    float GetParam(const char* name) override { return strcmp(name, "gain") == 0 ? gain_db_ : 0.0f; }
    const char* GetParamList() const override { return "gain"; }
    int GetParamCount() const override { return 1; }
    bool GetParamInfo(int index, EffectParamInfo& info) const override {
        if (index != 0) return false;
        info = {"gain", "Gain", "dB", "float", "linear", 0.0f, 26.0f, 6.0f, 0.1f};
        return true;
    }

private:
    float sample_rate_ = 48000.0f;
    float gain_db_ = 6.0f, gain_target_ = 1.995f, gain_smooth_ = 1.995f;
    float smooth_coeff_ = 0.01f;
};
