#pragma once

#include "Effect.h"
#include <cmath>
#include <cstring>

// Circuit-inspired four-stage Uni-Vibe model. The all-pass stages are swept by
// an asymmetric, smoothed LFO to approximate the lamp/photocell response. Chorus
// blends the phase network with the dry path; Vibrato uses the phase network
// alone. This is not a component-accurate model of a specific revision.
class Univibe : public Effect {
public:
    void Init(float sample_rate) override {
        sample_rate_ = std::isfinite(sample_rate) && sample_rate >= 8000.0f ? sample_rate : 48000.0f;
        speed_ = 1.2f;
        intensity_ = 0.8f;
        level_ = 1.0f;
        mode_ = 0.0f;
        speed_z_ = speed_;
        intensity_z_ = intensity_;
        level_z_ = level_;
        vibrato_z_ = mode_;
        phase_ = 0.0f;
        lamp_ = 0.5f;
        coeff_counter_ = 0;
        smooth_coeff_ = Coeff(8.0f);
        lamp_rise_coeff_ = Coeff(12.0f);
        lamp_fall_coeff_ = Coeff(4.0f);
        for (int stage = 0; stage < kStageCount; ++stage) {
            x1_[stage] = 0.0f;
            y1_[stage] = 0.0f;
            allpass_a_[stage] = AllpassCoefficient(CenterFrequency(stage));
        }
    }

    float Process(float in) override {
        // Bound abnormal finite inputs before they can contaminate filter state.
        if (!std::isfinite(in)) in = 0.0f;
        in = Clamp(in, -8.0f, 8.0f);

        Smooth(speed_z_, speed_);
        Smooth(intensity_z_, intensity_);
        Smooth(level_z_, level_);
        Smooth(vibrato_z_, mode_);

        const float lfo_target = 0.5f + 0.5f * sinf(phase_ * kTwoPi);
        const float lamp_coeff = lfo_target > lamp_ ? lamp_rise_coeff_ : lamp_fall_coeff_;
        lamp_ += lamp_coeff * (lfo_target - lamp_);

        phase_ += speed_z_ / sample_rate_;
        if (phase_ >= 1.0f) phase_ -= 1.0f;

        // Refresh expensive filter coefficients at 3 kHz (at a 48 kHz rate).
        // This remains far above the fastest supported 10 Hz LFO.
        if (++coeff_counter_ >= kCoefficientInterval) {
            coeff_counter_ = 0;
            UpdateCoefficients();
        }

        float shifted = in;
        for (int stage = 0; stage < kStageCount; ++stage) {
            const float a = allpass_a_[stage];
            const float output = FlushDenormal(a * shifted + x1_[stage] - a * y1_[stage]);
            x1_[stage] = FlushDenormal(shifted);
            y1_[stage] = output;
            shifted = Clamp(output, -32.0f, 32.0f);
        }

        // 0 = Chorus (equal dry/phase blend), 1 = Vibrato (phase path only).
        const float dry_gain = 0.5f * (1.0f - vibrato_z_);
        const float wet_gain = 0.5f + 0.5f * vibrato_z_;
        const float output = level_z_ * (dry_gain * in + wet_gain * shifted);
        return std::isfinite(output) ? output : 0.0f;
    }

    const char* GetName() const override { return "univibe"; }
    EffectCategory GetCategory() const override { return EffectCategory::Modulation; }

    void SetParam(const char* name, float value) override {
        if (!std::isfinite(value)) return;
        if (strcmp(name, "speed") == 0) speed_ = Clamp(value, 0.1f, 10.0f);
        else if (strcmp(name, "intensity") == 0) intensity_ = Clamp(value, 0.0f, 1.0f);
        else if (strcmp(name, "level") == 0) level_ = Clamp(value, 0.0f, 2.0f);
        else if (strcmp(name, "mode") == 0) mode_ = Clamp(value, 0.0f, 1.0f);
    }

    float GetParam(const char* name) override {
        if (strcmp(name, "speed") == 0) return speed_;
        if (strcmp(name, "intensity") == 0) return intensity_;
        if (strcmp(name, "level") == 0) return level_;
        if (strcmp(name, "mode") == 0) return mode_;
        return 0.0f;
    }

    const char* GetParamList() const override { return "speed,intensity,level,mode"; }
    int GetParamCount() const override { return 4; }

    bool GetParamInfo(int index, EffectParamInfo& info) const override {
        switch (index) {
            case 0: info = {"speed", "Speed", "Hz", "float", "linear", 0.1f, 10.0f, 1.2f, 0.01f, ""}; return true;
            case 1: info = {"intensity", "Intensity", "", "float", "linear", 0.0f, 1.0f, 0.8f, 0.01f, ""}; return true;
            case 2: info = {"level", "Level", "", "float", "linear", 0.0f, 2.0f, 1.0f, 0.01f, ""}; return true;
            case 3: info = {"mode", "Mode", "", "enum", "linear", 0.0f, 1.0f, 0.0f, 1.0f, "Chorus,Vibrato"}; return true;
            default: return false;
        }
    }

private:
    static constexpr int kStageCount = 4;
    static constexpr int kCoefficientInterval = 16;
    static constexpr float kTwoPi = 6.28318530718f;
    static constexpr float kPi = 3.14159265359f;
    float Coeff(float hz) const {
        return Clamp(1.0f - expf(-kTwoPi * hz / sample_rate_), 0.00001f, 0.99f);
    }

    float AllpassCoefficient(float frequency) const {
        const float max_hz = 0.4f * sample_rate_;
        const float hz = Clamp(frequency, 10.0f, max_hz);
        const float tangent = tanf(kPi * hz / sample_rate_);
        const float coefficient = (tangent - 1.0f) / (tangent + 1.0f);
        return Clamp(coefficient, -0.995f, 0.995f);
    }

    void Smooth(float& current, float target) { current += smooth_coeff_ * (target - current); }

    float FlushDenormal(float value) const { return fabsf(value) < 1.0e-20f ? 0.0f : value; }

    void UpdateCoefficients() {
        const float octaves = (2.0f * lamp_ - 1.0f) * intensity_z_ * 0.85f;
        const float frequency_ratio = exp2f(octaves);
        for (int stage = 0; stage < kStageCount; ++stage) {
            allpass_a_[stage] = AllpassCoefficient(CenterFrequency(stage) * frequency_ratio);
        }
    }

    float CenterFrequency(int stage) const {
        switch (stage) {
            case 0: return 180.0f;
            case 1: return 360.0f;
            case 2: return 720.0f;
            default: return 1440.0f;
        }
    }

    float sample_rate_ = 48000.0f;
    float speed_ = 1.2f;
    float intensity_ = 0.8f;
    float level_ = 1.0f;
    float mode_ = 0.0f;
    float speed_z_ = 1.2f;
    float intensity_z_ = 0.8f;
    float level_z_ = 1.0f;
    float vibrato_z_ = 0.0f;
    float phase_ = 0.0f;
    float lamp_ = 0.5f;
    float smooth_coeff_ = 0.001f;
    float lamp_rise_coeff_ = 0.001f;
    float lamp_fall_coeff_ = 0.001f;
    int coeff_counter_ = 0;
    float allpass_a_[kStageCount] = {};
    float x1_[kStageCount] = {};
    float y1_[kStageCount] = {};
};
