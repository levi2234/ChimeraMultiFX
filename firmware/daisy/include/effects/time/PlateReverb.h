#pragma once
#include "Effect.h"
#include "LightweightReverb.h"
#include <cstring>

class PlateReverb : public Effect {
public:
    void Init(float sample_rate) override {
        const int combs[4] = {1213, 1301, 1459, 1597};
        const int allpasses[2] = {419, 179};
        reverb_.Init(sample_rate, combs, allpasses, 277, 719, 0.84f);
        reverb_.SetDiffusion(0.76f);
        decay_ = 2.3f;
        predelay_ = 0.007f;
        brightness_ = 0.68f;
        mix_ = 0.24f;
        ApplyParameters();
        reverb_.SnapParameters();
    }

    float Process(float input) override { return reverb_.Process(input); }
    const char* GetName() const override { return "Plate Reverb"; }
    EffectCategory GetCategory() const override { return EffectCategory::Time; }
    void SetParam(const char* name, float value) override {
        if (strcmp(name, "decay") == 0) decay_ = Clamp(value, 0.8f, 5.5f);
        else if (strcmp(name, "predelay") == 0) predelay_ = Clamp(value, 0.0f, 0.06f);
        else if (strcmp(name, "brightness") == 0) brightness_ = Clamp(value, 0.0f, 1.0f);
        else if (strcmp(name, "mix") == 0) mix_ = Clamp(value, 0.0f, 1.0f);
        ApplyParameters();
    }
    float GetParam(const char* name) override {
        if (strcmp(name, "decay") == 0) return decay_;
        if (strcmp(name, "predelay") == 0) return predelay_;
        if (strcmp(name, "brightness") == 0) return brightness_;
        if (strcmp(name, "mix") == 0) return mix_;
        return 0.0f;
    }
    const char* GetParamList() const override { return "decay,predelay,brightness,mix"; }
    int GetParamCount() const override { return 4; }
    bool GetParamInfo(int index, EffectParamInfo& info) const override {
        switch (index) {
            case 0: info = {"decay", "Decay", "s", "float", "linear", 0.8f, 5.5f, 2.3f, 0.1f}; return true;
            case 1: info = {"predelay", "Pre-delay", "s", "float", "linear", 0.0f, 0.06f, 0.007f, 0.001f}; return true;
            case 2: info = {"brightness", "Brightness", "", "float", "linear", 0.0f, 1.0f, 0.68f, 0.01f}; return true;
            case 3: info = {"mix", "Mix", "", "float", "linear", 0.0f, 1.0f, 0.24f, 0.01f}; return true;
            default: return false;
        }
    }

private:
    void ApplyParameters() {
        reverb_.SetDecay(decay_);
        reverb_.SetPredelay(predelay_);
        reverb_.SetDamping(2500.0f + brightness_ * 13500.0f);
        reverb_.SetMix(mix_);
    }

    LightweightReverb<4096, 2048, 512> reverb_;
    float decay_ = 2.3f;
    float predelay_ = 0.007f;
    float brightness_ = 0.68f;
    float mix_ = 0.24f;
};
