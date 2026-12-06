#pragma once

#include "Effect.h"
#include "LightweightDelay.h"
#include <cstring>

class CarbonCopy : public Effect {
public:
    void Init(float sample_rate) override {
        delay_.Init(sample_rate, 0.24f, true);
        time_ = 0.360f;
        regen_ = 0.40f;
        mix_ = 0.32f;
        mod_depth_ = 0.35f;
        mod_rate_ = 0.35f;
        ApplyParameters();
        delay_.SnapParameters();
    }

    float Process(float input) override { return delay_.Process(input); }
    const char* GetName() const override { return "MXR Carbon Copy"; }
    EffectCategory GetCategory() const override { return EffectCategory::Time; }

    void SetParam(const char* name, float value) override {
        if (strcmp(name, "time") == 0) time_ = Clamp(value, 0.020f, 0.600f);
        else if (strcmp(name, "regen") == 0) regen_ = Clamp(value, 0.0f, 0.94f);
        else if (strcmp(name, "mix") == 0) mix_ = Clamp(value, 0.0f, 1.0f);
        else if (strcmp(name, "mod_depth") == 0) mod_depth_ = Clamp(value, 0.0f, 1.0f);
        else if (strcmp(name, "mod_rate") == 0) mod_rate_ = Clamp(value, 0.10f, 2.0f);
        ApplyParameters();
    }

    float GetParam(const char* name) override {
        if (strcmp(name, "time") == 0) return time_;
        if (strcmp(name, "regen") == 0) return regen_;
        if (strcmp(name, "mix") == 0) return mix_;
        if (strcmp(name, "mod_depth") == 0) return mod_depth_;
        if (strcmp(name, "mod_rate") == 0) return mod_rate_;
        return 0.0f;
    }

    const char* GetParamList() const override { return "time,regen,mix,mod_depth,mod_rate"; }
    int GetParamCount() const override { return 5; }
    bool GetParamInfo(int index, EffectParamInfo& info) const override {
        switch (index) {
            case 0: info = {"time", "Delay", "s", "float", "linear", 0.020f, 0.600f, 0.360f, 0.001f}; return true;
            case 1: info = {"regen", "Regen", "", "float", "linear", 0.0f, 0.94f, 0.40f, 0.01f}; return true;
            case 2: info = {"mix", "Mix", "", "float", "linear", 0.0f, 1.0f, 0.32f, 0.01f}; return true;
            case 3: info = {"mod_depth", "Mod Width", "", "float", "linear", 0.0f, 1.0f, 0.35f, 0.01f}; return true;
            case 4: info = {"mod_rate", "Mod Rate", "Hz", "float", "linear", 0.10f, 2.0f, 0.35f, 0.01f}; return true;
            default: return false;
        }
    }

private:
    void ApplyParameters() {
        delay_.SetTime(time_);
        delay_.SetFeedback(regen_);
        delay_.SetMix(mix_);
        delay_.SetModulation(mod_depth_ * 0.006f, mod_rate_);
    }

    LightweightDelay<30000> delay_;
    float time_ = 0.360f;
    float regen_ = 0.40f;
    float mix_ = 0.32f;
    float mod_depth_ = 0.35f;
    float mod_rate_ = 0.35f;
};
