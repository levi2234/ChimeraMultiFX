#pragma once
#include "Effect.h"
#include "LightweightReverb.h"
#include <cstring>

class RoomReverb : public Effect {
public:
    void Init(float sample_rate) override {
        const int combs[4] = {733, 811, 947, 1039};
        const int allpasses[2] = {211, 73};
        reverb_.Init(sample_rate, combs, allpasses, 149, 397, 0.82f);
        reverb_.SetDiffusion(0.58f);
        size_ = 0.48f;
        decay_ = 0.93f;
        damping_ = 0.45f;
        mix_ = 0.22f;
        ApplyParameters();
        reverb_.SnapParameters();
    }

    float Process(float input) override { return reverb_.Process(input); }
    const char* GetName() const override { return "Room Reverb"; }
    EffectCategory GetCategory() const override { return EffectCategory::Time; }
    void SetParam(const char* name, float value) override {
        if (strcmp(name, "size") == 0) size_ = Clamp(value, 0.0f, 1.0f);
        else if (strcmp(name, "decay") == 0) decay_ = Clamp(value, 0.25f, 2.5f);
        else if (strcmp(name, "damping") == 0) damping_ = Clamp(value, 0.0f, 1.0f);
        else if (strcmp(name, "mix") == 0) mix_ = Clamp(value, 0.0f, 1.0f);
        ApplyParameters();
    }
    float GetParam(const char* name) override {
        if (strcmp(name, "size") == 0) return size_;
        if (strcmp(name, "decay") == 0) return decay_;
        if (strcmp(name, "damping") == 0) return damping_;
        if (strcmp(name, "mix") == 0) return mix_;
        return 0.0f;
    }
    const char* GetParamList() const override { return "size,decay,damping,mix"; }
    int GetParamCount() const override { return 4; }
    bool GetParamInfo(int index, EffectParamInfo& info) const override {
        switch (index) {
            case 0: info = {"size", "Size", "", "float", "linear", 0.0f, 1.0f, 0.48f, 0.01f}; return true;
            case 1: info = {"decay", "Decay", "s", "float", "linear", 0.25f, 2.5f, 0.93f, 0.05f}; return true;
            case 2: info = {"damping", "Damping", "", "float", "linear", 0.0f, 1.0f, 0.45f, 0.01f}; return true;
            case 3: info = {"mix", "Mix", "", "float", "linear", 0.0f, 1.0f, 0.22f, 0.01f}; return true;
            default: return false;
        }
    }

private:
    void ApplyParameters() {
        reverb_.SetSize(0.60f + size_ * 0.40f);
        reverb_.SetDecay(decay_);
        reverb_.SetDamping(10500.0f - damping_ * 9000.0f);
        reverb_.SetMix(mix_);
    }

    LightweightReverb<2048, 2048, 512> reverb_;
    float size_ = 0.48f;
    float decay_ = 0.93f;
    float damping_ = 0.45f;
    float mix_ = 0.22f;
};
