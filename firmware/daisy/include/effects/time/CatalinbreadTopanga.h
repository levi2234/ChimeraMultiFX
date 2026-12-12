#pragma once

#include "Effect.h"
#include "LightweightReverb.h"
#include <cmath>
#include <cstring>

// Catalinbread Topanga inspired spring reverb. Short, sparse tank paths and
// restrained diffusion give a metallic spring-style tail; this is not a
// mechanical spring or an exact model of the pedal's internal algorithm.
class CatalinbreadTopanga : public Effect {
public:
    void Init(float sample_rate) override {
        sample_rate_ = std::isfinite(sample_rate) && sample_rate >= 8000.0f ? sample_rate : 48000.0f;
        const int combs[4] = {1423, 1619, 1801, 1987};
        const int allpasses[2] = {127, 53};
        tank_.Init(sample_rate_, combs, allpasses, 61, 113, 0.90f);
        tank_.SetSize(0.78f);
        tank_.SetDiffusion(0.40f);

        dwell_ = 0.45f;
        tone_ = 0.55f;
        volume_ = 0.70f;
        dwell_z_ = dwell_;
        volume_z_ = volume_;
        smooth_coeff_ = Coeff(10.0f);
        ApplyTankParameters();
        tank_.SetMix(1.0f);
        tank_.SnapParameters();
    }

    float Process(float in) override {
        if (!std::isfinite(in)) in = 0.0f;
        in = Clamp(in, -8.0f, 8.0f);
        Smooth(dwell_z_, dwell_);
        Smooth(volume_z_, volume_);

        const float drive = 1.0f + 2.5f * dwell_z_;
        const float tank_input = tanhf(in * drive);
        const float wet = tank_.Process(tank_input);
        const float output = in + wet * volume_z_;
        return std::isfinite(output) ? FlushTiny(output) : 0.0f;
    }

    const char* GetName() const override { return "catalinbread_topanga"; }
    EffectCategory GetCategory() const override { return EffectCategory::Time; }

    void SetParam(const char* name, float value) override {
        if (!std::isfinite(value)) return;
        if (strcmp(name, "dwell") == 0) {
            dwell_ = Clamp(value, 0.0f, 1.0f);
            ApplyTankParameters();
        } else if (strcmp(name, "tone") == 0) {
            tone_ = Clamp(value, 0.0f, 1.0f);
            ApplyTankParameters();
        } else if (strcmp(name, "volume") == 0) {
            volume_ = Clamp(value, 0.0f, 2.0f);
        }
    }

    float GetParam(const char* name) override {
        if (strcmp(name, "dwell") == 0) return dwell_;
        if (strcmp(name, "tone") == 0) return tone_;
        if (strcmp(name, "volume") == 0) return volume_;
        return 0.0f;
    }

    const char* GetParamList() const override { return "dwell,tone,volume"; }
    int GetParamCount() const override { return 3; }

    bool GetParamInfo(int index, EffectParamInfo& info) const override {
        switch (index) {
            case 0: info = {"dwell", "Dwell", "", "float", "linear", 0.0f, 1.0f, 0.45f, 0.01f, ""}; return true;
            case 1: info = {"tone", "Tone", "", "float", "linear", 0.0f, 1.0f, 0.55f, 0.01f, ""}; return true;
            case 2: info = {"volume", "Volume", "", "float", "linear", 0.0f, 2.0f, 0.70f, 0.01f, ""}; return true;
            default: return false;
        }
    }

private:
    static float FlushTiny(float value) { return fabsf(value) < 1.0e-18f ? 0.0f : value; }

    float Coeff(float hz) const {
        return Clamp(1.0f - expf(-6.28318530718f * hz / sample_rate_), 0.0001f, 0.99f);
    }

    void Smooth(float& current, float target) { current += smooth_coeff_ * (target - current); }

    void ApplyTankParameters() {
        tank_.SetDecay(0.45f + dwell_ * 4.05f);
        const float cutoff = 900.0f * expf(2.407946f * tone_);
        tank_.SetDamping(cutoff);
    }

    float sample_rate_ = 48000.0f;
    LightweightReverb<2048, 2048, 512> tank_;
    float dwell_ = 0.45f;
    float tone_ = 0.55f;
    float volume_ = 0.70f;
    float dwell_z_ = 0.45f;
    float volume_z_ = 0.70f;
    float smooth_coeff_ = 0.001f;
};
