#pragma once

#include "Effect.h"
#include <cmath>
#include <cstring>

// MXR Dyna Comp inspired OTA-style envelope compressor with fixed fast attack,
// smooth release, a high-ratio gain computer, and Sensitivity-dependent makeup.
// Circuit tolerances and the original CA3080 implementation are not modeled.
class MXRDynaComp : public Effect {
public:
    void Init(float sample_rate) override {
        sample_rate_ = std::isfinite(sample_rate) && sample_rate >= 8000.0f ? sample_rate : 48000.0f;
        sensitivity_ = 0.55f;
        output_ = 0.82f;
        sensitivity_z_ = sensitivity_;
        output_z_ = output_;
        envelope_ = 0.0f;
        gain_ = 1.0f;
        attack_coeff_ = expf(-1.0f / (0.007f * sample_rate_));
        release_coeff_ = expf(-1.0f / (0.145f * sample_rate_));
        smooth_coeff_ = Coeff(42.0f);
        threshold_ = ThresholdFor(sensitivity_);
        threshold_z_ = threshold_;
    }

    float Process(float in) override {
        if (!std::isfinite(in)) in = 0.0f;
        in = Clamp(in, -8.0f, 8.0f);
        sensitivity_z_ += smooth_coeff_ * (sensitivity_ - sensitivity_z_);
        output_z_ += smooth_coeff_ * (output_ - output_z_);
        threshold_z_ += smooth_coeff_ * (threshold_ - threshold_z_);

        const float magnitude = fabsf(in);
        const float detector_coeff = magnitude > envelope_ ? attack_coeff_ : release_coeff_;
        envelope_ = detector_coeff * envelope_ + (1.0f - detector_coeff) * magnitude;

        float target_gain = 1.0f;
        if (envelope_ > threshold_z_) {
            const float ratio = envelope_ / threshold_z_;
            target_gain = powf(ratio, -0.82f);
        }
        gain_ += smooth_coeff_ * (target_gain - gain_);
        const float makeup = 1.0f + 1.15f * sensitivity_z_;
        const float result = in * gain_ * makeup * output_z_;
        return std::isfinite(result) ? Clamp(result, -8.0f, 8.0f) : 0.0f;
    }

    const char* GetName() const override { return "mxr_dyna_comp"; }
    EffectCategory GetCategory() const override { return EffectCategory::Dynamics; }

    void SetParam(const char* name, float value) override {
        if (!std::isfinite(value)) return;
        if (strcmp(name, "sensitivity") == 0) {
            sensitivity_ = Clamp(value, 0.0f, 1.0f);
            threshold_ = ThresholdFor(sensitivity_);
        } else if (strcmp(name, "output") == 0) {
            output_ = Clamp(value, 0.0f, 2.0f);
        }
    }

    float GetParam(const char* name) override {
        if (strcmp(name, "sensitivity") == 0) return sensitivity_;
        if (strcmp(name, "output") == 0) return output_;
        return 0.0f;
    }

    const char* GetParamList() const override { return "sensitivity,output"; }
    int GetParamCount() const override { return 2; }
    bool GetParamInfo(int index, EffectParamInfo& info) const override {
        switch (index) {
            case 0: info = {"sensitivity", "Sensitivity", "", "float", "linear", 0.0f, 1.0f, 0.55f, 0.01f, ""}; return true;
            case 1: info = {"output", "Output", "", "float", "linear", 0.0f, 2.0f, 0.82f, 0.01f, ""}; return true;
            default: return false;
        }
    }

private:
    float Coeff(float hz) const {
        return Clamp(1.0f - expf(-6.28318531f * hz / sample_rate_), 0.0001f, 0.99f);
    }

    float ThresholdFor(float sensitivity) const {
        // Map Sensitivity into the range measured at the guitar input rather
        // than leaving the detector above normal playing peaks.
        return 0.45f * powf(0.001f, sensitivity);
    }

    float sample_rate_ = 48000.0f;
    float sensitivity_ = 0.55f, output_ = 0.82f;
    float sensitivity_z_ = 0.55f, output_z_ = 0.82f;
    float envelope_ = 0.0f, gain_ = 1.0f;
    float threshold_ = 0.1f, threshold_z_ = 0.1f;
    float attack_coeff_ = 0.997f, release_coeff_ = 0.999f, smooth_coeff_ = 0.01f;
};
