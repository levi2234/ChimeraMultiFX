#pragma once

#include "Effect.h"
#include <cmath>
#include <cstring>

// Hum Debugger inspired mains-hum extractor. EHX does not publish a DSP
// schematic, so this lightweight approximation uses a fixed 50 Hz harmonic
// notch bank (European mains) with Normal/Strong suppression depth. It is not a
// broadband noise gate; narrow notches can still affect notes that coincide
// with a mains harmonic.
class EHXHumDebugger : public Effect {
public:
    void Init(float sample_rate) override {
        sample_rate_ = std::isfinite(sample_rate) && sample_rate >= 8000.0f
            ? sample_rate : 48000.0f;
        mode_ = 0.0f;
        wet_ = target_wet_ = 0.72f;
        wet_smoothing_ = 1.0f - expf(-6.28318530718f * 30.0f / sample_rate_);
        for (int index = 0; index < kHarmonics; ++index) {
            ResetSection(sections_[index]);
            UpdateSection(sections_[index], 50.0f * static_cast<float>(index + 1), 42.0f);
        }
    }

    float Process(float in) override {
        if (!std::isfinite(in)) in = 0.0f;
        in = Clamp(in, -8.0f, 8.0f);
        wet_ += wet_smoothing_ * (target_wet_ - wet_);
        float filtered = in;
        for (int index = 0; index < kHarmonics; ++index) {
            filtered = ProcessSection(sections_[index], filtered);
        }
        const float output = in * (1.0f - wet_) + filtered * wet_;
        return std::isfinite(output) ? Clamp(output, -8.0f, 8.0f) : 0.0f;
    }

    const char* GetName() const override { return "ehx_hum_debugger"; }
    EffectCategory GetCategory() const override { return EffectCategory::Dynamics; }

    void SetParam(const char* name, float value) override {
        if (strcmp(name, "mode") != 0 || !std::isfinite(value)) return;
        mode_ = value < 0.5f ? 0.0f : 1.0f;
        target_wet_ = mode_ < 0.5f ? 0.72f : 1.0f;
    }

    float GetParam(const char* name) override {
        return strcmp(name, "mode") == 0 ? mode_ : 0.0f;
    }

    const char* GetParamList() const override { return "mode"; }
    int GetParamCount() const override { return 1; }
    bool GetParamInfo(int index, EffectParamInfo& info) const override {
        if (index != 0) return false;
        info = {"mode", "Mode", "", "enum", "linear", 0.0f, 1.0f, 0.0f, 1.0f, "Normal,Strong"};
        return true;
    }

private:
    static constexpr int kHarmonics = 8;
    struct NotchSection {
        float b0 = 1.0f, b1 = 0.0f, b2 = 0.0f, a1 = 0.0f, a2 = 0.0f;
        float x1 = 0.0f, x2 = 0.0f, y1 = 0.0f, y2 = 0.0f;
    };

    static float Clamp(float value, float minimum, float maximum) {
        return value < minimum ? minimum : (value > maximum ? maximum : value);
    }

    static void ResetSection(NotchSection& section) {
        section.x1 = section.x2 = section.y1 = section.y2 = 0.0f;
    }

    void UpdateSection(NotchSection& section, float frequency, float q) {
        const float omega = 6.28318530718f * frequency / sample_rate_;
        const float cosine = cosf(omega);
        const float alpha = sinf(omega) / (2.0f * q);
        const float inverse_a0 = 1.0f / (1.0f + alpha);
        section.b0 = inverse_a0;
        section.b1 = -2.0f * cosine * inverse_a0;
        section.b2 = inverse_a0;
        section.a1 = section.b1;
        section.a2 = (1.0f - alpha) * inverse_a0;
    }

    static float ProcessSection(NotchSection& section, float input) {
        const float output = section.b0 * input + section.b1 * section.x1
                           + section.b2 * section.x2 - section.a1 * section.y1
                           - section.a2 * section.y2;
        section.x2 = section.x1;
        section.x1 = input;
        section.y2 = section.y1;
        section.y1 = output;
        return output;
    }

    float sample_rate_ = 48000.0f;
    float mode_ = 0.0f, wet_ = 0.72f, target_wet_ = 0.72f, wet_smoothing_ = 0.0f;
    NotchSection sections_[kHarmonics];
};
