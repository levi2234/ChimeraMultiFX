#pragma once

#include "Effect.h"
#include "CompressorCore.h"
#include <cmath>
#include <cstring>

// BOSS CS-3 inspired VCA compressor. The official control descriptions are
// followed: clockwise Attack preserves more of the pick attack, Sustain adds
// compression, and Tone restores high frequencies. The proprietary circuit is
// represented by a low-cost envelope/gain model rather than component-level DSP.
class BossCS3 : public Effect {
public:
    void Init(float sample_rate) override {
        sample_rate_ = std::isfinite(sample_rate) && sample_rate >= 8000.0f
            ? sample_rate : 48000.0f;
        level_ = 0.86f;
        tone_ = 0.55f;
        attack_ = 0.42f;
        sustain_ = 0.48f;
        low_state_ = 0.0f;
        lowpass_coefficient_ = 1.0f - expf(-6.28318530718f * 1200.0f / sample_rate_);
        core_.Init(sample_rate_, AttackSeconds(), 0.18f);
        UpdateTiming();
        UpdateThreshold();
    }

    float Process(float in) override {
        if (!std::isfinite(in)) in = 0.0f;
        in = Clamp(in, -8.0f, 8.0f);
        const float output = in * core_.Process(in, 4.0f) * (1.0f + 0.28f * sustain_) * level_;
        low_state_ += lowpass_coefficient_ * (output - low_state_);
        const float high = output - low_state_;
        const float tone_gain = 0.58f + 0.88f * tone_;
        const float shaped = low_state_ + high * tone_gain;
        return std::isfinite(shaped) ? Clamp(shaped, -8.0f, 8.0f) : 0.0f;
    }

    const char* GetName() const override { return "boss_cs3"; }
    EffectCategory GetCategory() const override { return EffectCategory::Dynamics; }

    void SetParam(const char* name, float value) override {
        if (!std::isfinite(value)) return;
        if (strcmp(name, "level") == 0) level_ = Clamp(value, 0.0f, 2.0f);
        else if (strcmp(name, "tone") == 0) tone_ = Clamp(value, 0.0f, 1.0f);
        else if (strcmp(name, "attack") == 0) { attack_ = Clamp(value, 0.0f, 1.0f); UpdateTiming(); }
        else if (strcmp(name, "sustain") == 0) { sustain_ = Clamp(value, 0.0f, 1.0f); UpdateThreshold(); }
    }

    float GetParam(const char* name) override {
        if (strcmp(name, "level") == 0) return level_;
        if (strcmp(name, "tone") == 0) return tone_;
        if (strcmp(name, "attack") == 0) return attack_;
        if (strcmp(name, "sustain") == 0) return sustain_;
        return 0.0f;
    }

    const char* GetParamList() const override { return "level,tone,attack,sustain"; }
    int GetParamCount() const override { return 4; }
    bool GetParamInfo(int index, EffectParamInfo& info) const override {
        switch (index) {
            case 0: info = {"level", "Level", "", "float", "linear", 0.0f, 2.0f, 0.86f, 0.01f, ""}; return true;
            case 1: info = {"tone", "Tone", "", "float", "linear", 0.0f, 1.0f, 0.55f, 0.01f, ""}; return true;
            case 2: info = {"attack", "Attack", "", "float", "linear", 0.0f, 1.0f, 0.42f, 0.01f, ""}; return true;
            case 3: info = {"sustain", "Sustain", "", "float", "linear", 0.0f, 1.0f, 0.48f, 0.01f, ""}; return true;
            default: return false;
        }
    }

private:
    float AttackSeconds() const { return 0.001f + attack_ * 0.099f; }
    void UpdateTiming() { core_.SetTiming(AttackSeconds(), 0.18f); }
    void UpdateThreshold() { core_.SetThreshold(0.02f * powf(0.06f, sustain_)); }

    float sample_rate_ = 48000.0f;
    float level_ = 0.86f, tone_ = 0.55f, attack_ = 0.42f, sustain_ = 0.48f;
    float low_state_ = 0.0f, lowpass_coefficient_ = 0.0f;
    CompressorCore core_;
};
