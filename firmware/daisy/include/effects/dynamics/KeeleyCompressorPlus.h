#pragma once

#include "Effect.h"
#include "CompressorCore.h"
#include <cmath>
#include <cstring>

// Compressor Plus behavior model: blendable compression, a tone restoration
// control, and the documented single-coil/humbucker release selection. Keeley
// does not publish a complete schematic for this revision, so the detector and
// gain stage are behavior-inspired rather than a claimed circuit clone.
class KeeleyCompressorPlus : public Effect {
public:
    void Init(float sample_rate) override {
        sample_rate_ = std::isfinite(sample_rate) && sample_rate >= 8000.0f
            ? sample_rate : 48000.0f;
        sustain_ = 0.48f;
        level_ = 0.82f;
        blend_ = 0.72f;
        tone_ = 0.52f;
        pickup_ = 0.0f;
        low_state_ = 0.0f;
        lowpass_coefficient_ = 1.0f - expf(-6.28318530718f * 900.0f / sample_rate_);
        core_.Init(sample_rate_, 0.008f, 0.16f);
        UpdatePickupTiming();
        UpdateThreshold();
    }

    float Process(float in) override {
        if (!std::isfinite(in)) in = 0.0f;
        in = Clamp(in, -8.0f, 8.0f);
        const float compressed = in * core_.Process(in, 4.0f) * (1.0f + 0.45f * sustain_);
        const float blended = in * (1.0f - blend_) + compressed * blend_;
        low_state_ += lowpass_coefficient_ * (blended - low_state_);
        const float high = blended - low_state_;
        const float tone_gain = 0.45f + tone_ * 1.1f;
        const float output = (low_state_ + high * tone_gain) * level_;
        return std::isfinite(output) ? Clamp(output, -8.0f, 8.0f) : 0.0f;
    }

    const char* GetName() const override { return "keeley_compressor_plus"; }
    EffectCategory GetCategory() const override { return EffectCategory::Dynamics; }

    void SetParam(const char* name, float value) override {
        if (!std::isfinite(value)) return;
        if (strcmp(name, "sustain") == 0) { sustain_ = Clamp(value, 0.0f, 1.0f); UpdateThreshold(); }
        else if (strcmp(name, "level") == 0) level_ = Clamp(value, 0.0f, 2.0f);
        else if (strcmp(name, "blend") == 0) blend_ = Clamp(value, 0.0f, 1.0f);
        else if (strcmp(name, "tone") == 0) tone_ = Clamp(value, 0.0f, 1.0f);
        else if (strcmp(name, "pickup") == 0) {
            pickup_ = value < 0.5f ? 0.0f : 1.0f;
            UpdatePickupTiming();
        }
    }

    float GetParam(const char* name) override {
        if (strcmp(name, "sustain") == 0) return sustain_;
        if (strcmp(name, "level") == 0) return level_;
        if (strcmp(name, "blend") == 0) return blend_;
        if (strcmp(name, "tone") == 0) return tone_;
        if (strcmp(name, "pickup") == 0) return pickup_;
        return 0.0f;
    }

    const char* GetParamList() const override { return "sustain,level,blend,tone,pickup"; }
    int GetParamCount() const override { return 5; }
    bool GetParamInfo(int index, EffectParamInfo& info) const override {
        switch (index) {
            case 0: info = {"sustain", "Sustain", "", "float", "linear", 0.0f, 1.0f, 0.48f, 0.01f, ""}; return true;
            case 1: info = {"level", "Level", "", "float", "linear", 0.0f, 2.0f, 0.82f, 0.01f, ""}; return true;
            case 2: info = {"blend", "Blend", "", "float", "linear", 0.0f, 1.0f, 0.72f, 0.01f, ""}; return true;
            case 3: info = {"tone", "Tone", "", "float", "linear", 0.0f, 1.0f, 0.52f, 0.01f, ""}; return true;
            case 4: info = {"pickup", "Pickup", "", "enum", "linear", 0.0f, 1.0f, 0.0f, 1.0f, "Single Coil,Humbucker"}; return true;
            default: return false;
        }
    }

private:
    void UpdateThreshold() { core_.SetThreshold(0.045f * powf(0.04f, sustain_)); }
    void UpdatePickupTiming() { core_.SetTiming(0.008f, pickup_ < 0.5f ? 0.16f : 0.075f); }

    float sample_rate_ = 48000.0f;
    float sustain_ = 0.48f, level_ = 0.82f, blend_ = 0.72f, tone_ = 0.52f, pickup_ = 0.0f;
    float low_state_ = 0.0f, lowpass_coefficient_ = 0.0f;
    CompressorCore core_;
};
