#pragma once
#include "Effect.h"
#include "PhaserCore.h"
#include <cmath>
#include <cstring>

// Circuit-inspired two-stage FET phaser with the Phase 45's single Rate control.
class MXRPhase45 : public Effect {
public:
    void Init(float sample_rate) override {
        sample_rate_ = SafeRate(sample_rate); core_.Init(sample_rate_);
        rate_ = rate_z_ = 0.8f; phase_ = 0.0f;
        smooth_ = 1.0f - expf(-6.2831853f * 18.0f / sample_rate_);
    }
    float Process(float in) override {
        if (!std::isfinite(in)) in = 0.0f;
        rate_z_ += smooth_ * (rate_ - rate_z_);
        const float lfo = 0.5f + 0.5f * sinf(phase_ * 6.2831853f);
        const float shifted = core_.Process(in, 2, 0.15f + 0.70f * lfo, 0.10f);
        phase_ = Wrap(phase_ + rate_z_ / sample_rate_);
        return 0.52f * in + 0.48f * shifted;
    }
    const char* GetName() const override { return "mxr_phase45"; }
    EffectCategory GetCategory() const override { return EffectCategory::Modulation; }
    void SetParam(const char* n, float v) override { if (!std::isfinite(v)) return; if (!strcmp(n,"rate")) rate_=Clamp(v,0.05f,8.0f); }
    float GetParam(const char* n) override { return !strcmp(n,"rate") ? rate_ : 0.0f; }
    const char* GetParamList() const override { return "rate"; }
    int GetParamCount() const override { return 1; }
    bool GetParamInfo(int i, EffectParamInfo& p) const override {
        if (i != 0) return false;
        p={"rate","Speed","Hz","float","linear",0.05f,8.0f,0.8f,0.01f,""}; return true;
    }
private:
    static float SafeRate(float r){return std::isfinite(r)&&r>=8000.0f?r:48000.0f;}
    static float Wrap(float x){return x>=1.0f?x-1.0f:x;}
    float sample_rate_=48000.0f,rate_=0.8f,rate_z_=0.8f,phase_=0.0f,smooth_=0.01f;
    PhaserCore core_;
};
