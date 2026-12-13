#pragma once

#include "Effect.h"
#include "ChorusDelayLine.h"
#include <cmath>
#include <cstring>

// M234-inspired analog chorus with independent wet-path bass/high cuts and a
// level control. The mono engine sums the modulated path with the dry signal.
class MXRAnalogChorus : public Effect {
public:
    void Init(float sample_rate) override {
        sample_rate_ = std::isfinite(sample_rate) && sample_rate >= 8000.0f ? sample_rate : 48000.0f;
        rate_ = rate_z_ = 0.8f;
        depth_ = depth_z_ = 0.5f;
        low_ = low_z_ = 0.18f;
        high_ = high_z_ = 0.18f;
        level_ = level_z_ = 1.0f;
        phase_ = low_state_ = high_state_ = 0.0f;
        smooth_ = Coeff(18.0f);
        UpdateToneTargets();
        low_alpha_z_ = low_alpha_;
        high_alpha_z_ = high_alpha_;
        delay_.Init();
    }

    float Process(float input) override {
        if (!std::isfinite(input)) input = 0.0f;
        input = Clamp(input, -8.0f, 8.0f);
        Smooth(rate_z_, rate_);
        Smooth(depth_z_, depth_);
        Smooth(level_z_, level_);
        Smooth(low_z_, low_);
        Smooth(high_z_, high_);
        Smooth(low_alpha_z_, low_alpha_);
        Smooth(high_alpha_z_, high_alpha_);

        phase_ += rate_z_ / sample_rate_;
        if (phase_ >= 1.0f) phase_ -= 1.0f;
        const float angle = phase_ * 6.28318531f;
        const float delay_samples = (0.014f + 0.0038f * depth_z_ * sinf(angle)) * sample_rate_;
        float wet = delay_.Read(delay_samples);
        delay_.Write(input);

        low_state_ += low_alpha_z_ * (wet - low_state_);
        wet -= low_state_ * low_z_;
        high_state_ += high_alpha_z_ * (wet - high_state_);
        wet = high_state_;

        const float output = level_z_ * (0.5f * input + 0.5f * wet);
        return std::isfinite(output) ? Clamp(output, -24.0f, 24.0f) : 0.0f;
    }

    const char* GetName() const override { return "mxr_analog_chorus"; }
    EffectCategory GetCategory() const override { return EffectCategory::Modulation; }
    const char* GetParamList() const override { return "rate,depth,low,high,level"; }
    int GetParamCount() const override { return 5; }

    void SetParam(const char* name, float value) override {
        if (!std::isfinite(value)) return;
        if (strcmp(name, "rate") == 0) rate_ = Clamp(value, 0.05f, 10.0f);
        else if (strcmp(name, "depth") == 0) depth_ = Clamp(value, 0.0f, 1.0f);
        else if (strcmp(name, "low") == 0) { low_ = Clamp(value, 0.0f, 1.0f); UpdateToneTargets(); }
        else if (strcmp(name, "high") == 0) { high_ = Clamp(value, 0.0f, 1.0f); UpdateToneTargets(); }
        else if (strcmp(name, "level") == 0) level_ = Clamp(value, 0.0f, 1.5f);
    }

    float GetParam(const char* name) override {
        if (strcmp(name, "rate") == 0) return rate_;
        if (strcmp(name, "depth") == 0) return depth_;
        if (strcmp(name, "low") == 0) return low_;
        if (strcmp(name, "high") == 0) return high_;
        if (strcmp(name, "level") == 0) return level_;
        return 0.0f;
    }

    bool GetParamInfo(int index, EffectParamInfo& info) const override {
        switch (index) {
            case 0: info = {"rate", "Rate", "Hz", "float", "linear", 0.05f, 10.0f, 0.8f, 0.01f, ""}; return true;
            case 1: info = {"depth", "Depth", "", "float", "linear", 0.0f, 1.0f, 0.5f, 0.01f, ""}; return true;
            case 2: info = {"low", "Low", "", "float", "linear", 0.0f, 1.0f, 0.18f, 0.01f, ""}; return true;
            case 3: info = {"high", "High", "", "float", "linear", 0.0f, 1.0f, 0.18f, 0.01f, ""}; return true;
            case 4: info = {"level", "Level", "", "float", "linear", 0.0f, 1.5f, 1.0f, 0.01f, ""}; return true;
            default: return false;
        }
    }

private:
    float Coeff(float hz) const { return 1.0f - expf(-6.28318531f * hz / sample_rate_); }
    void Smooth(float& current, float target) { current += smooth_ * (target - current); }
    void UpdateToneTargets() {
        const float low_cut_hz = 30.0f + low_ * 470.0f;
        const float high_cut_hz = 14000.0f - high_ * 11800.0f;
        low_alpha_ = Coeff(fminf(low_cut_hz, sample_rate_ * 0.4f));
        high_alpha_ = Coeff(fminf(high_cut_hz, sample_rate_ * 0.45f));
    }

    ChorusDelayLine delay_;
    float sample_rate_ = 48000.0f;
    float rate_ = 0.8f, rate_z_ = 0.8f;
    float depth_ = 0.5f, depth_z_ = 0.5f;
    float low_ = 0.18f, low_z_ = 0.18f, high_ = 0.18f, high_z_ = 0.18f;
    float level_ = 1.0f, level_z_ = 1.0f;
    float phase_ = 0.0f, low_state_ = 0.0f, high_state_ = 0.0f;
    float smooth_ = 0.001f, low_alpha_ = 0.01f, low_alpha_z_ = 0.01f;
    float high_alpha_ = 0.6f, high_alpha_z_ = 0.6f;
};
