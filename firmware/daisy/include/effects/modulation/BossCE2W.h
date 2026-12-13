#pragma once

#include "Effect.h"
#include "ChorusDelayLine.h"
#include <cmath>
#include <cstring>

// Circuit-inspired CE-2W: short BBD-style delay, triangular clock sweep, and
// the CE-2 / CE-1 chorus / CE-1 vibrato voicings.
class BossCE2W : public Effect {
public:
    void Init(float sample_rate) override {
        sample_rate_ = std::isfinite(sample_rate) && sample_rate >= 8000.0f ? sample_rate : 48000.0f;
        rate_ = rate_z_ = 1.25f;
        depth_ = depth_z_ = 0.55f;
        level_ = level_z_ = 1.0f;
        mode_ = mode_z_ = 0.0f;
        phase_ = wet_filter_ = 0.0f;
        smooth_ = Coeff(18.0f);
        wet_filter_coeff_ = Coeff(8200.0f);
        delay_.Init();
    }

    float Process(float input) override {
        if (!std::isfinite(input)) input = 0.0f;
        input = Clamp(input, -8.0f, 8.0f);
        Smooth(rate_z_, rate_);
        Smooth(depth_z_, depth_);
        Smooth(level_z_, level_);
        Smooth(mode_z_, mode_);

        phase_ += rate_z_ / sample_rate_;
        if (phase_ >= 1.0f) phase_ -= 1.0f;
        const float ce1 = Clamp(mode_z_, 0.0f, 1.0f);
        const float vibrato = Clamp(mode_z_ - 1.0f, 0.0f, 1.0f);
        const float base_seconds = 0.016f - 0.002f * ce1 - 0.001f * vibrato;
        const float excursion = depth_z_ * (0.0014f + 0.0034f * ce1);
        const float delay_samples = (base_seconds + Triangle(phase_) * excursion) * sample_rate_;
        const float wet = delay_.Read(delay_samples);
        delay_.Write(input);
        wet_filter_ += wet_filter_coeff_ * (wet - wet_filter_);

        const float dry_mix = (0.55f - 0.09f * ce1) * (1.0f - vibrato);
        const float wet_mix = 1.0f - dry_mix;
        const float output = level_z_ * (input * dry_mix + wet_filter_ * wet_mix);
        return std::isfinite(output) ? Clamp(output, -24.0f, 24.0f) : 0.0f;
    }

    const char* GetName() const override { return "boss_ce2w"; }
    EffectCategory GetCategory() const override { return EffectCategory::Modulation; }
    const char* GetParamList() const override { return "rate,depth,mode,level"; }
    int GetParamCount() const override { return 4; }

    void SetParam(const char* name, float value) override {
        if (!std::isfinite(value)) return;
        if (strcmp(name, "rate") == 0) rate_ = Clamp(value, 0.1f, 8.0f);
        else if (strcmp(name, "depth") == 0) depth_ = Clamp(value, 0.0f, 1.0f);
        else if (strcmp(name, "mode") == 0) mode_ = Clamp(floorf(value + 0.5f), 0.0f, 2.0f);
        else if (strcmp(name, "level") == 0) level_ = Clamp(value, 0.0f, 1.5f);
    }

    float GetParam(const char* name) override {
        if (strcmp(name, "rate") == 0) return rate_;
        if (strcmp(name, "depth") == 0) return depth_;
        if (strcmp(name, "mode") == 0) return mode_;
        if (strcmp(name, "level") == 0) return level_;
        return 0.0f;
    }

    bool GetParamInfo(int index, EffectParamInfo& info) const override {
        switch (index) {
            case 0: info = {"rate", "Rate", "Hz", "float", "linear", 0.1f, 8.0f, 1.25f, 0.01f, ""}; return true;
            case 1: info = {"depth", "Depth", "", "float", "linear", 0.0f, 1.0f, 0.55f, 0.01f, ""}; return true;
            case 2: info = {"mode", "Mode", "", "enum", "linear", 0.0f, 2.0f, 0.0f, 1.0f, "CE-2,CE-1 Chorus,CE-1 Vibrato"}; return true;
            case 3: info = {"level", "Level", "", "float", "linear", 0.0f, 1.5f, 1.0f, 0.01f, ""}; return true;
            default: return false;
        }
    }

private:
    float Coeff(float hz) const { return 1.0f - expf(-6.28318531f * hz / sample_rate_); }
    void Smooth(float& current, float target) { current += smooth_ * (target - current); }
    static float Triangle(float phase) { return 1.0f - 4.0f * fabsf(phase - 0.5f); }

    ChorusDelayLine delay_;
    float sample_rate_ = 48000.0f;
    float rate_ = 1.25f, rate_z_ = 1.25f;
    float depth_ = 0.55f, depth_z_ = 0.55f;
    float level_ = 1.0f, level_z_ = 1.0f;
    float mode_ = 0.0f, mode_z_ = 0.0f;
    float phase_ = 0.0f, wet_filter_ = 0.0f;
    float smooth_ = 0.001f, wet_filter_coeff_ = 0.6f;
};
