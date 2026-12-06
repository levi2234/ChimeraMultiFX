#pragma once

#include "Effect.h"
#include "LightweightOctaver.h"
#include <cstring>

class SubNUp : public Effect {
public:
    void Init(float sample_rate) override {
        octaver_.Init(sample_rate);
        dry_ = 0.55f;
        up_ = 0.0f;
        sub_ = 0.45f;
        sub2_ = 0.0f;
        ApplyParameters();
        octaver_.SnapParameters();
    }

    float Process(float input) override { return octaver_.Process(input); }
    const char* GetName() const override { return "Sub 'N' Up"; }
    EffectCategory GetCategory() const override { return EffectCategory::Modulation; }

    void SetParam(const char* name, float value) override {
        if (strcmp(name, "dry") == 0) dry_ = Clamp(value, 0.0f, 1.0f);
        else if (strcmp(name, "up") == 0) up_ = Clamp(value, 0.0f, 1.0f);
        else if (strcmp(name, "sub") == 0) sub_ = Clamp(value, 0.0f, 1.0f);
        else if (strcmp(name, "sub2") == 0) sub2_ = Clamp(value, 0.0f, 1.0f);
        ApplyParameters();
    }

    float GetParam(const char* name) override {
        if (strcmp(name, "dry") == 0) return dry_;
        if (strcmp(name, "up") == 0) return up_;
        if (strcmp(name, "sub") == 0) return sub_;
        if (strcmp(name, "sub2") == 0) return sub2_;
        return 0.0f;
    }

    const char* GetParamList() const override { return "dry,up,sub,sub2"; }
    int GetParamCount() const override { return 4; }
    bool GetParamInfo(int index, EffectParamInfo& info) const override {
        switch (index) {
            case 0: info = {"dry", "Dry", "", "float", "linear", 0.0f, 1.0f, 0.55f, 0.01f}; return true;
            case 1: info = {"up", "Octave Up", "", "float", "linear", 0.0f, 1.0f, 0.0f, 0.01f}; return true;
            case 2: info = {"sub", "Sub Octave", "", "float", "linear", 0.0f, 1.0f, 0.45f, 0.01f}; return true;
            case 3: info = {"sub2", "Two Octaves Down", "", "float", "linear", 0.0f, 1.0f, 0.0f, 0.01f}; return true;
            default: return false;
        }
    }

private:
    void ApplyParameters() { octaver_.SetLevels(dry_, up_, sub_, sub2_); }

    LightweightOctaver octaver_;
    float dry_ = 0.55f;
    float up_ = 0.0f;
    float sub_ = 0.45f;
    float sub2_ = 0.0f;
};
