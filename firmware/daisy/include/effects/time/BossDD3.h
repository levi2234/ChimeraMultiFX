#pragma once

#include "Effect.h"
#include "LightweightDelay.h"
#include <cstring>

class BossDD3 : public Effect {
public:
    void Init(float sample_rate) override {
        delay_.Init(sample_rate, 0.68f, false);
        time_ = 0.320f;
        feedback_ = 0.34f;
        mix_ = 0.32f;
        ApplyParameters();
        delay_.SnapParameters();
    }

    float Process(float input) override { return delay_.Process(input); }
    const char* GetName() const override { return "Boss DD-3"; }
    EffectCategory GetCategory() const override { return EffectCategory::Time; }

    void SetParam(const char* name, float value) override {
        if (strcmp(name, "time") == 0) time_ = Clamp(value, 0.0125f, 0.8f);
        else if (strcmp(name, "feedback") == 0) feedback_ = Clamp(value, 0.0f, 0.94f);
        else if (strcmp(name, "mix") == 0) mix_ = Clamp(value, 0.0f, 1.0f);
        ApplyParameters();
    }

    float GetParam(const char* name) override {
        if (strcmp(name, "time") == 0) return time_;
        if (strcmp(name, "feedback") == 0) return feedback_;
        if (strcmp(name, "mix") == 0) return mix_;
        return 0.0f;
    }

    const char* GetParamList() const override { return "time,feedback,mix"; }
    int GetParamCount() const override { return 3; }
    bool GetParamInfo(int index, EffectParamInfo& info) const override {
        switch (index) {
            case 0: info = {"time", "Delay Time", "s", "float", "linear", 0.0125f, 0.8f, 0.320f, 0.001f}; return true;
            case 1: info = {"feedback", "Feedback", "", "float", "linear", 0.0f, 0.94f, 0.34f, 0.01f}; return true;
            case 2: info = {"mix", "Effect Level", "", "float", "linear", 0.0f, 1.0f, 0.32f, 0.01f}; return true;
            default: return false;
        }
    }

private:
    void ApplyParameters() {
        delay_.SetTime(time_);
        delay_.SetFeedback(feedback_);
        delay_.SetMix(mix_);
        delay_.SetModulation(0.0f, 0.3f);
    }

    LightweightDelay<40000> delay_;
    float time_ = 0.320f;
    float feedback_ = 0.34f;
    float mix_ = 0.32f;
};
