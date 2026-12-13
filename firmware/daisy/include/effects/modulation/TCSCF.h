#pragma once

#include "Effect.h"
#include "ChorusDelayLine.h"
#include <cmath>
#include <cstring>

// SCF-inspired three-mode BBD effect: classic chorus, regenerative flanger,
// and near-wet pitch modulation. A smoothed control maps each mode's delay span.
class TCSCF : public Effect {
public:
    void Init(float sample_rate) override {
        sample_rate_ = std::isfinite(sample_rate) && sample_rate >= 8000.0f ? sample_rate : 48000.0f;
        speed_ = speed_z_ = 0.75f;
        depth_ = depth_z_ = 0.48f;
        level_ = level_z_ = 1.0f;
        mode_ = mode_z_ = 0.0f;
        phase_ = wet_filter_ = 0.0f;
        smooth_ = Coeff(18.0f);
        wet_filter_coeff_ = Coeff(7800.0f);
        delay_.Init();
    }

    float Process(float input) override {
        if (!std::isfinite(input)) input = 0.0f;
        input = Clamp(input, -8.0f, 8.0f);
        Smooth(speed_z_, speed_);
        Smooth(depth_z_, depth_);
        Smooth(level_z_, level_);
        Smooth(mode_z_, mode_);
        phase_ += speed_z_ / sample_rate_;
        if (phase_ >= 1.0f) phase_ -= 1.0f;

        const float base = Lerp3(0.014f, 0.0036f, 0.010f, mode_z_);
        const float excursion = depth_z_ * Lerp3(0.0040f, 0.0024f, 0.0055f, mode_z_);
        const float mix = Lerp3(0.48f, 0.52f, 0.94f, mode_z_);
        const float feedback = Lerp3(0.0f, 0.30f, 0.0f, mode_z_);
        const float lfo = sinf(phase_ * 6.28318531f);
        const float wet = delay_.Read((base + excursion * lfo) * sample_rate_);
        wet_filter_ += wet_filter_coeff_ * (wet - wet_filter_);
        delay_.Write(input + Clamp(feedback, 0.0f, 0.38f) * wet_filter_);
        const float output = level_z_ * (input * (1.0f - mix) + wet_filter_ * mix);
        return std::isfinite(output) ? Clamp(output, -24.0f, 24.0f) : 0.0f;
    }

    const char* GetName() const override { return "tc_scf"; }
    EffectCategory GetCategory() const override { return EffectCategory::Modulation; }
    const char* GetParamList() const override { return "speed,depth,level,mode"; }
    int GetParamCount() const override { return 4; }

    void SetParam(const char* name, float value) override {
        if (!std::isfinite(value)) return;
        if (strcmp(name, "speed") == 0) speed_ = Clamp(value, 0.05f, 10.0f);
        else if (strcmp(name, "depth") == 0) depth_ = Clamp(value, 0.0f, 1.0f);
        else if (strcmp(name, "level") == 0) level_ = Clamp(value, 0.0f, 1.5f);
        else if (strcmp(name, "mode") == 0) mode_ = Clamp(floorf(value + 0.5f), 0.0f, 2.0f);
    }

    float GetParam(const char* name) override {
        if (strcmp(name, "speed") == 0) return speed_;
        if (strcmp(name, "depth") == 0) return depth_;
        if (strcmp(name, "level") == 0) return level_;
        if (strcmp(name, "mode") == 0) return mode_;
        return 0.0f;
    }

    bool GetParamInfo(int index, EffectParamInfo& info) const override {
        switch (index) {
            case 0: info = {"speed", "Speed", "Hz", "float", "linear", 0.05f, 10.0f, 0.75f, 0.01f, ""}; return true;
            case 1: info = {"depth", "Depth", "", "float", "linear", 0.0f, 1.0f, 0.48f, 0.01f, ""}; return true;
            case 2: info = {"level", "Level", "", "float", "linear", 0.0f, 1.5f, 1.0f, 0.01f, ""}; return true;
            case 3: info = {"mode", "Mode", "", "enum", "linear", 0.0f, 2.0f, 0.0f, 1.0f, "Chorus,Flanger,Pitch Mod"}; return true;
            default: return false;
        }
    }

private:
    float Coeff(float hz) const { return 1.0f - expf(-6.28318531f * hz / sample_rate_); }
    void Smooth(float& current, float target) { current += smooth_ * (target - current); }
    static float Lerp3(float first, float second, float third, float position) {
        return position < 1.0f ? first + (second - first) * position
                               : second + (third - second) * (position - 1.0f);
    }

    ChorusDelayLine delay_;
    float sample_rate_ = 48000.0f;
    float speed_ = 0.75f, speed_z_ = 0.75f;
    float depth_ = 0.48f, depth_z_ = 0.48f;
    float level_ = 1.0f, level_z_ = 1.0f;
    float mode_ = 0.0f, mode_z_ = 0.0f;
    float phase_ = 0.0f, wet_filter_ = 0.0f;
    float smooth_ = 0.001f, wet_filter_coeff_ = 0.6f;
};
