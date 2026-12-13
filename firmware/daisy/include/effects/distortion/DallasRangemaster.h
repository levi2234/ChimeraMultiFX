#pragma once

#include "Effect.h"
#include "BoostModelUtils.h"
#include <cmath>
#include <cstring>

// Circuit-inspired Dallas Rangemaster. The OC44 PNP common-emitter stage uses
// a 5 nF input capacitor and low input impedance, which strongly emphasizes
// upper guitar harmonics (roughly a 2.6 kHz corner in the published analysis).
// A fixed first-order high-pass and asymmetric germanium-like transfer retain
// that signature with constant, low DSP cost. The original has one Boost knob.
class DallasRangemaster : public Effect {
public:
    void Init(float sample_rate) override {
        sample_rate_ = sample_rate > 1000.0f ? sample_rate : 48000.0f;
        boost_ = 0.62f;
        boost_db_ = 8.0f + boost_ * 30.0f;
        gain_target_ = BoostModel::DbToLinear(boost_db_);
        gain_smooth_ = gain_target_;
        hp_lp_ = dc_x1_ = dc_y1_ = 0.0f;
        hp_coeff_ = BoostModel::Coeff(2600.0f, sample_rate_);
        smooth_coeff_ = BoostModel::Coeff(25.0f, sample_rate_);
    }

    float Process(float input) override {
        if (!std::isfinite(input)) input = 0.0f;
        input = Clamp(input, -8.0f, 8.0f);
        gain_smooth_ += smooth_coeff_ * (gain_target_ - gain_smooth_);
        hp_lp_ += hp_coeff_ * (input - hp_lp_);
        const float treble = input - hp_lp_;
        const float transistor = BoostModel::SoftClip(treble * gain_smooth_, 0.64f, 0.44f, 1.35f);
        // Output coupling capacitor removes the small DC displacement created
        // by the asymmetrical PNP transfer.
        const float output = transistor - dc_x1_ + 0.9974f * dc_y1_;
        dc_x1_ = transistor;
        dc_y1_ = BoostModel::FlushTiny(output);
        return Clamp(dc_y1_, -2.0f, 2.0f);
    }

    const char* GetName() const override { return "dallas_rangemaster"; }
    EffectCategory GetCategory() const override { return EffectCategory::Distortion; }
    void SetParam(const char* name, float value) override {
        if (!std::isfinite(value)) return;
        if (strcmp(name, "boost") == 0) {
            boost_ = Clamp(value, 0.0f, 1.0f);
            boost_db_ = 8.0f + 30.0f * boost_;
            gain_target_ = BoostModel::DbToLinear(boost_db_);
        }
    }
    float GetParam(const char* name) override { return strcmp(name, "boost") == 0 ? boost_ : 0.0f; }
    const char* GetParamList() const override { return "boost"; }
    int GetParamCount() const override { return 1; }
    bool GetParamInfo(int index, EffectParamInfo& info) const override {
        if (index != 0) return false;
        info = {"boost", "Boost", "", "float", "linear", 0.0f, 1.0f, 0.62f, 0.01f};
        return true;
    }

private:
    float sample_rate_ = 48000.0f;
    float boost_ = 0.62f, boost_db_ = 26.6f, gain_target_ = 21.38f, gain_smooth_ = 21.38f;
    float hp_lp_ = 0.0f, dc_x1_ = 0.0f, dc_y1_ = 0.0f;
    float hp_coeff_ = 0.29f, smooth_coeff_ = 0.003f;
};
