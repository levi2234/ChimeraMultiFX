#pragma once

#include "Effect.h"
#include "BoostModelUtils.h"
#include <cmath>
#include <cstring>

// Circuit-inspired Xotic EP Booster (V2 trace). The traced circuit is a compact
// JFET preamp inspired by the Echoplex front end, with a Volume control up to
// about 20 dB plus internal +3 dB and Bright switches. The low-pass, gentle JFET
// curvature, and optional treble lift are inexpensive behavioral equivalents,
// not a transistor-by-transistor simulation.
class XoticEPBooster : public Effect {
public:
    void Init(float sample_rate) override {
        sample_rate_ = sample_rate > 1000.0f ? sample_rate : 48000.0f;
        volume_db_ = 6.0f;
        boost_ = 0.0f;
        bright_ = 0.0f;
        gain_target_ = BoostModel::DbToLinear(volume_db_);
        gain_smooth_ = gain_target_;
        boost_smooth_ = boost_;
        bright_smooth_ = bright_;
        input_lp_ = low_state_ = high_state_ = 0.0f;
        low_coeff_ = BoostModel::Coeff(260.0f, sample_rate_);
        high_coeff_ = BoostModel::Coeff(2800.0f, sample_rate_);
        input_coeff_ = BoostModel::Coeff(11500.0f, sample_rate_);
        smooth_coeff_ = BoostModel::Coeff(25.0f, sample_rate_);
    }

    float Process(float input) override {
        if (!std::isfinite(input)) input = 0.0f;
        input = Clamp(input, -8.0f, 8.0f);
        gain_smooth_ += smooth_coeff_ * (gain_target_ - gain_smooth_);
        boost_smooth_ += smooth_coeff_ * (boost_ - boost_smooth_);
        bright_smooth_ += smooth_coeff_ * (bright_ - bright_smooth_);

        input_lp_ += input_coeff_ * (input - input_lp_);
        low_state_ += low_coeff_ * (input_lp_ - low_state_);
        high_state_ += high_coeff_ * (input_lp_ - high_state_);
        const float low = low_state_;
        const float mid = high_state_ - low_state_;
        const float high = input_lp_ - high_state_;
        const float voiced = low * 1.08f + mid + high * (1.0f + 0.24f * bright_smooth_);
        const float preamp = voiced * gain_smooth_ * (1.0f + 0.4125f * boost_smooth_);
        return BoostModel::SoftClip(preamp, 1.12f, 1.02f, 0.72f);
    }

    const char* GetName() const override { return "xotic_ep_booster"; }
    EffectCategory GetCategory() const override { return EffectCategory::Distortion; }
    void SetParam(const char* name, float value) override {
        if (!std::isfinite(value)) return;
        if (strcmp(name, "volume") == 0) {
            volume_db_ = Clamp(value, 0.0f, 20.0f);
            gain_target_ = BoostModel::DbToLinear(volume_db_);
        } else if (strcmp(name, "boost") == 0) boost_ = Clamp(value, 0.0f, 1.0f);
        else if (strcmp(name, "bright") == 0) bright_ = Clamp(value, 0.0f, 1.0f);
    }
    float GetParam(const char* name) override {
        if (strcmp(name, "volume") == 0) return volume_db_;
        if (strcmp(name, "boost") == 0) return boost_;
        if (strcmp(name, "bright") == 0) return bright_;
        return 0.0f;
    }
    const char* GetParamList() const override { return "volume,boost,bright"; }
    int GetParamCount() const override { return 3; }
    bool GetParamInfo(int index, EffectParamInfo& info) const override {
        switch (index) {
            case 0: info = {"volume", "Volume", "dB", "float", "linear", 0.0f, 20.0f, 6.0f, 0.1f}; return true;
            case 1: info = {"boost", "+3 dB Boost", "", "enum", "linear", 0.0f, 1.0f, 0.0f, 1.0f, "Off,On"}; return true;
            case 2: info = {"bright", "Bright", "", "enum", "linear", 0.0f, 1.0f, 0.0f, 1.0f, "Off,On"}; return true;
            default: return false;
        }
    }

private:
    float sample_rate_ = 48000.0f;
    float volume_db_ = 6.0f, boost_ = 0.0f, bright_ = 0.0f;
    float gain_target_ = 1.995f, gain_smooth_ = 1.995f, boost_smooth_ = 0.0f, bright_smooth_ = 0.0f;
    float input_lp_ = 0.0f, low_state_ = 0.0f, high_state_ = 0.0f;
    float input_coeff_ = 0.75f, low_coeff_ = 0.03f, high_coeff_ = 0.2f, smooth_coeff_ = 0.003f;
};
