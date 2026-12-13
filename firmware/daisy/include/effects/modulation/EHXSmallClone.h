#pragma once

#include "Effect.h"
#include "ChorusDelayLine.h"
#include <cmath>
#include <cstring>

// Small Clone's single rate control and two-position depth switch, modeled as
// a deep, slightly asymmetric short-delay sweep with BBD-style bandwidth.
class EHXSmallClone : public Effect {
public:
    void Init(float sample_rate) override {
        sample_rate_ = std::isfinite(sample_rate) && sample_rate >= 8000.0f ? sample_rate : 48000.0f;
        rate_ = rate_z_ = 0.85f;
        depth_ = depth_z_ = 1.0f;
        phase_ = wet_filter_ = 0.0f;
        smooth_ = Coeff(16.0f);
        wet_filter_coeff_ = Coeff(7600.0f);
        delay_.Init();
    }

    float Process(float input) override {
        if (!std::isfinite(input)) input = 0.0f;
        input = Clamp(input, -8.0f, 8.0f);
        Smooth(rate_z_, rate_);
        Smooth(depth_z_, depth_);
        phase_ += rate_z_ / sample_rate_;
        if (phase_ >= 1.0f) phase_ -= 1.0f;

        const float angle = phase_ * 6.28318531f;
        const float sweep = 0.88f * sinf(angle) + 0.12f * sinf(2.0f * angle);
        const float base = depth_z_ < 0.5f ? 0.0125f : 0.0160f;
        const float excursion = depth_z_ < 0.5f ? 0.0015f : 0.0047f;
        const float wet = delay_.Read((base + sweep * excursion) * sample_rate_);
        delay_.Write(input);
        wet_filter_ += wet_filter_coeff_ * (wet - wet_filter_);

        const float output = 0.55f * input + 0.45f * wet_filter_;
        return std::isfinite(output) ? Clamp(output, -16.0f, 16.0f) : 0.0f;
    }

    const char* GetName() const override { return "ehx_small_clone"; }
    EffectCategory GetCategory() const override { return EffectCategory::Modulation; }
    const char* GetParamList() const override { return "rate,depth"; }
    int GetParamCount() const override { return 2; }

    void SetParam(const char* name, float value) override {
        if (!std::isfinite(value)) return;
        if (strcmp(name, "rate") == 0) rate_ = Clamp(value, 0.05f, 9.0f);
        else if (strcmp(name, "depth") == 0) depth_ = Clamp(floorf(value + 0.5f), 0.0f, 1.0f);
    }

    float GetParam(const char* name) override {
        if (strcmp(name, "rate") == 0) return rate_;
        if (strcmp(name, "depth") == 0) return depth_;
        return 0.0f;
    }

    bool GetParamInfo(int index, EffectParamInfo& info) const override {
        switch (index) {
            case 0: info = {"rate", "Rate", "Hz", "float", "linear", 0.05f, 9.0f, 0.85f, 0.01f, ""}; return true;
            case 1: info = {"depth", "Depth", "", "enum", "linear", 0.0f, 1.0f, 1.0f, 1.0f, "Shallow,Deep"}; return true;
            default: return false;
        }
    }

private:
    float Coeff(float hz) const { return 1.0f - expf(-6.28318531f * hz / sample_rate_); }
    void Smooth(float& current, float target) { current += smooth_ * (target - current); }

    ChorusDelayLine delay_;
    float sample_rate_ = 48000.0f;
    float rate_ = 0.85f, rate_z_ = 0.85f;
    float depth_ = 1.0f, depth_z_ = 1.0f;
    float phase_ = 0.0f, wet_filter_ = 0.0f;
    float smooth_ = 0.001f, wet_filter_coeff_ = 0.6f;
};
