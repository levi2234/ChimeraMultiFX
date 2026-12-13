#pragma once

#include "Effect.h"
#include "BoostModelUtils.h"
#include <cmath>
#include <cstring>

// Circuit-inspired Keeley Katana. The available tracing/documentation describes
// two cascaded Class-A JFET stages and an 18 V charge-pump rail; revision-specific
// component values differ. Two low-cost asymmetric stage curves reproduce the
// rising clean gain and the extra push/pull-style Boost voicing without solving
// the JFET operating point sample by sample.
class KeeleyKatana : public Effect {
public:
    void Init(float sample_rate) override {
        sample_rate_ = sample_rate > 1000.0f ? sample_rate : 48000.0f;
        volume_db_ = 12.0f;
        mode_ = 0.0f;
        gain_target_ = BoostModel::DbToLinear(volume_db_);
        gain_smooth_ = gain_target_;
        mode_smooth_ = mode_;
        smooth_coeff_ = BoostModel::Coeff(24.0f, sample_rate_);
    }

    float Process(float input) override {
        if (!std::isfinite(input)) input = 0.0f;
        input = Clamp(input, -8.0f, 8.0f);
        gain_smooth_ += smooth_coeff_ * (gain_target_ - gain_smooth_);
        mode_smooth_ += smooth_coeff_ * (mode_ - mode_smooth_);
        const float boost = mode_smooth_;
        const float first = BoostModel::SoftClip(input * gain_smooth_, 1.75f - 0.25f * boost,
            1.52f - 0.20f * boost, 0.62f + 0.30f * boost);
        const float second_drive = first * (1.0f + 0.10f * boost);
        return BoostModel::SoftClip(second_drive, 1.50f - 0.28f * boost,
            1.22f - 0.22f * boost, 0.75f + 0.35f * boost);
    }

    const char* GetName() const override { return "keeley_katana"; }
    EffectCategory GetCategory() const override { return EffectCategory::Distortion; }
    void SetParam(const char* name, float value) override {
        if (!std::isfinite(value)) return;
        if (strcmp(name, "volume") == 0) {
            volume_db_ = Clamp(value, 0.0f, 35.0f);
            gain_target_ = BoostModel::DbToLinear(volume_db_);
        } else if (strcmp(name, "mode") == 0) mode_ = Clamp(value, 0.0f, 1.0f);
    }
    float GetParam(const char* name) override {
        if (strcmp(name, "volume") == 0) return volume_db_;
        if (strcmp(name, "mode") == 0) return mode_;
        return 0.0f;
    }
    const char* GetParamList() const override { return "volume,mode"; }
    int GetParamCount() const override { return 2; }
    bool GetParamInfo(int index, EffectParamInfo& info) const override {
        switch (index) {
            case 0: info = {"volume", "Volume", "dB", "float", "linear", 0.0f, 35.0f, 12.0f, 0.1f}; return true;
            case 1: info = {"mode", "Mode", "", "enum", "linear", 0.0f, 1.0f, 0.0f, 1.0f, "Clean,Boost"}; return true;
            default: return false;
        }
    }

private:
    float sample_rate_ = 48000.0f;
    float volume_db_ = 12.0f, mode_ = 0.0f;
    float gain_target_ = 3.981f, gain_smooth_ = 3.981f, mode_smooth_ = 0.0f, smooth_coeff_ = 0.003f;
};
