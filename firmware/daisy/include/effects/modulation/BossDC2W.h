#pragma once

#include "Effect.h"
#include "ChorusDelayLine.h"
#include <cmath>
#include <cstring>

// DC-2W-inspired Dimension effect. Four preset voicings drive two short,
// quadrature delay taps. The current mono Effect API sums those taps, so this
// models the broad, low-motion character without claiming stereo output width.
class BossDC2W : public Effect {
public:
    void Init(float sample_rate) override {
        sample_rate_ = std::isfinite(sample_rate) && sample_rate >= 8000.0f ? sample_rate : 48000.0f;
        preset_ = preset_z_ = 1.0f;
        model_ = model_z_ = 0.0f;
        phase_ = low_a_ = low_b_ = 0.0f;
        smooth_ = Coeff(16.0f);
        wet_filter_coeff_ = Coeff(8200.0f);
        delay_.Init();
    }

    float Process(float input) override {
        if (!std::isfinite(input)) input = 0.0f;
        input = Clamp(input, -8.0f, 8.0f);
        Smooth(preset_z_, preset_);
        Smooth(model_z_, model_);
        phase_ += (0.31f + 0.025f * model_z_) / sample_rate_;
        if (phase_ >= 1.0f) phase_ -= 1.0f;

        const float preset = Clamp(preset_z_, 0.0f, 3.0f);
        const float model_width = 1.0f + 0.34f * model_z_;
        const float excursion = (0.00022f + 0.00025f * preset) * model_width;
        const float base_a = 0.0082f + 0.00055f * preset;
        const float base_b = 0.0126f + 0.00075f * preset;
        const float angle = phase_ * 6.28318531f;
        const float delay_a = (base_a + excursion * sinf(angle)) * sample_rate_;
        const float delay_b = (base_b + excursion * 1.12f * sinf(angle + 1.57079633f)) * sample_rate_;
        const float wet_a = delay_.Read(delay_a);
        const float wet_b = delay_.Read(delay_b);
        delay_.Write(input);

        low_a_ += wet_filter_coeff_ * (wet_a - low_a_);
        low_b_ += wet_filter_coeff_ * (wet_b - low_b_);
        const float wet_mix = 0.46f + 0.04f * model_z_ + 0.035f * preset / 3.0f;
        const float output = input * (1.0f - wet_mix) + 0.5f * wet_mix * (low_a_ + low_b_);
        return std::isfinite(output) ? Clamp(output, -20.0f, 20.0f) : 0.0f;
    }

    const char* GetName() const override { return "boss_dc2w"; }
    EffectCategory GetCategory() const override { return EffectCategory::Modulation; }
    const char* GetParamList() const override { return "preset,model"; }
    int GetParamCount() const override { return 2; }

    void SetParam(const char* name, float value) override {
        if (!std::isfinite(value)) return;
        if (strcmp(name, "preset") == 0) preset_ = Clamp(floorf(value + 0.5f), 0.0f, 3.0f);
        else if (strcmp(name, "model") == 0) model_ = Clamp(floorf(value + 0.5f), 0.0f, 1.0f);
    }

    float GetParam(const char* name) override {
        if (strcmp(name, "preset") == 0) return preset_;
        if (strcmp(name, "model") == 0) return model_;
        return 0.0f;
    }

    bool GetParamInfo(int index, EffectParamInfo& info) const override {
        switch (index) {
            case 0: info = {"preset", "Dimension Preset", "", "enum", "linear", 0.0f, 3.0f, 1.0f, 1.0f, "I,II,III,IV"}; return true;
            case 1: info = {"model", "Mode", "", "enum", "linear", 0.0f, 1.0f, 0.0f, 1.0f, "DC-2,SDD-320"}; return true;
            default: return false;
        }
    }

private:
    float Coeff(float hz) const { return 1.0f - expf(-6.28318531f * hz / sample_rate_); }
    void Smooth(float& current, float target) { current += smooth_ * (target - current); }

    ChorusDelayLine delay_;
    float sample_rate_ = 48000.0f;
    float preset_ = 1.0f, preset_z_ = 1.0f;
    float model_ = 0.0f, model_z_ = 0.0f;
    float phase_ = 0.0f, low_a_ = 0.0f, low_b_ = 0.0f;
    float smooth_ = 0.001f, wet_filter_coeff_ = 0.6f;
};
