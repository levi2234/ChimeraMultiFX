#pragma once
#include "Effect.h"
#include "LightweightReverb.h"
#include <cstring>

class HallReverb : public Effect {
public:
    void Init(float sample_rate) override {
        const int combs[4] = {1557, 1619, 1769, 1907};
        const int allpasses[2] = {347, 113};
        reverb_.Init(sample_rate, combs, allpasses, 421, 997, 0.90f);
        reverb_.SetWetLowShelf(0.38f, 180.0f);
        decay_ = 3.3f;
        predelay_ = 0.016f;
        damping_ = 0.48f;
        mix_ = 0.25f;
        ApplyParameters();
        reverb_.SnapParameters();
    }

    float Process(float input) override { return reverb_.Process(input); }
    const char* GetName() const override { return "Hall Reverb"; }
    EffectCategory GetCategory() const override { return EffectCategory::Time; }
    void SetParam(const char* name, float value) override {
        if (strcmp(name, "decay") == 0) decay_ = Clamp(value, 1.2f, 7.0f);
        else if (strcmp(name, "predelay") == 0) predelay_ = Clamp(value, 0.0f, 0.08f);
        else if (strcmp(name, "damping") == 0) damping_ = Clamp(value, 0.0f, 1.0f);
        else if (strcmp(name, "mix") == 0) mix_ = Clamp(value, 0.0f, 1.0f);
        ApplyParameters();
    }
    float GetParam(const char* name) override {
        if (strcmp(name, "decay") == 0) return decay_;
        if (strcmp(name, "predelay") == 0) return predelay_;
        if (strcmp(name, "damping") == 0) return damping_;
        if (strcmp(name, "mix") == 0) return mix_;
        return 0.0f;
    }
    const char* GetParamList() const override { return "decay,predelay,damping,mix"; }
    int GetParamCount() const override { return 4; }
    bool GetParamInfo(int index, EffectParamInfo& info) const override {
        switch (index) {
            case 0: info = {"decay", "Decay", "s", "float", "linear", 1.2f, 7.0f, 3.3f, 0.1f}; return true;
            case 1: info = {"predelay", "Pre-delay", "s", "float", "linear", 0.0f, 0.08f, 0.016f, 0.001f}; return true;
            case 2: info = {"damping", "Damping", "", "float", "linear", 0.0f, 1.0f, 0.48f, 0.01f}; return true;
            case 3: info = {"mix", "Mix", "", "float", "linear", 0.0f, 1.0f, 0.25f, 0.01f}; return true;
            default: return false;
        }
    }

private:
    void ApplyParameters() {
        reverb_.SetDecay(decay_);
        reverb_.SetPredelay(predelay_);
        reverb_.SetDamping(9800.0f - damping_ * 8300.0f);
        reverb_.SetMix(mix_);
    }

    LightweightReverb<4096, 2048, 512> reverb_;
    float decay_ = 3.3f;
    float predelay_ = 0.016f;
    float damping_ = 0.48f;
    float mix_ = 0.25f;
};
