#pragma once

#include "Effect.h"
#include "LightweightDelay.h"
#include <cmath>
#include <cstring>

// Electro-Harmonix Deluxe Memory Man inspired BBD delay. It uses the project's
// bandwidth-limited, quantized delay primitive; Chorus/Vibrato select different
// modulation depths. It is not a literal model of a specific BBD revision.
class EHXDeluxeMemoryMan : public Effect {
public:
    void Init(float sample_rate) override {
        sample_rate_ = std::isfinite(sample_rate) && sample_rate >= 8000.0f ? sample_rate : 48000.0f;
        delay_.Init(sample_rate_, 0.32f, true);
        delay_time_ = 0.320f;
        feedback_ = 0.42f;
        blend_ = 0.35f;
        level_ = 0.9f;
        mode_ = 0.0f;
        level_z_ = level_;
        smooth_coeff_ = Coeff(10.0f);
        ApplyParameters();
        delay_.SnapParameters();
    }

    float Process(float input) override {
        if (!std::isfinite(input)) input = 0.0f;
        input = Clamp(input, -8.0f, 8.0f);
        Smooth(level_z_, level_);
        const float delayed = delay_.Process(input);
        const float output = delayed * level_z_;
        return std::isfinite(output) ? output : 0.0f;
    }

    const char* GetName() const override { return "ehx_deluxe_memory_man"; }
    EffectCategory GetCategory() const override { return EffectCategory::Time; }

    void SetParam(const char* name, float value) override {
        if (!std::isfinite(value)) return;
        if (strcmp(name, "delay") == 0) delay_time_ = Clamp(value, 0.040f, 0.550f);
        else if (strcmp(name, "feedback") == 0) feedback_ = Clamp(value, 0.0f, 0.92f);
        else if (strcmp(name, "blend") == 0) blend_ = Clamp(value, 0.0f, 1.0f);
        else if (strcmp(name, "level") == 0) level_ = Clamp(value, 0.0f, 2.0f);
        else if (strcmp(name, "mode") == 0) mode_ = Clamp(value, 0.0f, 1.0f);
        else return;
        ApplyParameters();
    }

    float GetParam(const char* name) override {
        if (strcmp(name, "delay") == 0) return delay_time_;
        if (strcmp(name, "feedback") == 0) return feedback_;
        if (strcmp(name, "blend") == 0) return blend_;
        if (strcmp(name, "level") == 0) return level_;
        if (strcmp(name, "mode") == 0) return mode_;
        return 0.0f;
    }

    const char* GetParamList() const override { return "delay,feedback,blend,level,mode"; }
    int GetParamCount() const override { return 5; }

    bool GetParamInfo(int index, EffectParamInfo& info) const override {
        switch (index) {
            case 0: info = {"delay", "Delay", "s", "float", "linear", 0.040f, 0.550f, 0.320f, 0.001f, ""}; return true;
            case 1: info = {"feedback", "Feedback", "", "float", "linear", 0.0f, 0.92f, 0.42f, 0.01f, ""}; return true;
            case 2: info = {"blend", "Blend", "", "float", "linear", 0.0f, 1.0f, 0.35f, 0.01f, ""}; return true;
            case 3: info = {"level", "Level", "", "float", "linear", 0.0f, 2.0f, 0.9f, 0.01f, ""}; return true;
            case 4: info = {"mode", "Mode", "", "enum", "linear", 0.0f, 1.0f, 0.0f, 1.0f, "Chorus,Vibrato"}; return true;
            default: return false;
        }
    }

private:
    void ApplyParameters() {
        delay_.SetTime(delay_time_);
        delay_.SetFeedback(feedback_);
        delay_.SetMix(blend_);
        const float modulation_depth = mode_ < 0.5f ? 0.0012f : 0.0050f;
        delay_.SetModulation(modulation_depth, 0.65f);
    }

    float Coeff(float hz) const {
        return Clamp(1.0f - expf(-6.28318530718f * hz / sample_rate_), 0.0001f, 0.99f);
    }

    void Smooth(float& current, float target) { current += smooth_coeff_ * (target - current); }

    float sample_rate_ = 48000.0f;
    LightweightDelay<30000> delay_;
    float delay_time_ = 0.320f;
    float feedback_ = 0.42f;
    float blend_ = 0.35f;
    float level_ = 0.9f;
    float mode_ = 0.0f;
    float level_z_ = 0.9f;
    float smooth_coeff_ = 0.001f;
};
