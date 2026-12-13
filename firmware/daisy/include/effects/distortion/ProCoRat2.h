#pragma once

#include "Effect.h"
#include <cmath>
#include <cstring>

// ProCo RAT 2 inspired distortion: a tapered op-amp gain stage into a fixed
// symmetric diode-like clip level, followed by the pedal's clockwise-darker
// Filter response. Output uses an audio-style level taper. This is a
// circuit-inspired model, not a component-accurate clone.
class ProCoRat2 : public Effect {
public:
    void Init(float sample_rate) override {
        sample_rate_ = std::isfinite(sample_rate) && sample_rate >= 8000.0f ? sample_rate : 48000.0f;
        distortion_ = 0.55f;
        filter_ = 0.35f;
        volume_ = 0.9f;
        distortion_z_ = distortion_;
        filter_z_ = filter_;
        volume_z_ = volume_;
        pre_lp_ = hp_x1_ = hp_y1_ = tone_lp_ = 0.0f;
        hp_r_ = expf(-kTwoPi * 25.0f / sample_rate_);
        pre_coeff_ = Coeff(11000.0f);
        tone_coeff_ = FilterCoefficient(filter_);
        coeff_counter_ = 0;
        smooth_coeff_ = Coeff(10.0f);
    }

    float Process(float in) override {
        if (!std::isfinite(in)) in = 0.0f;
        in = Clamp(in, -8.0f, 8.0f);

        Smooth(distortion_z_, distortion_);
        Smooth(filter_z_, filter_);
        Smooth(volume_z_, volume_);

        pre_lp_ += pre_coeff_ * (in - pre_lp_);
        const float highpassed = pre_lp_ - hp_x1_ + hp_r_ * hp_y1_;
        hp_x1_ = pre_lp_;
        hp_y1_ = FlushTiny(highpassed);

        const float distortion_squared = distortion_z_ * distortion_z_;
        const float drive_curve = distortion_squared * distortion_squared * distortion_squared;
        const float drive = 1.0f + 180.0f * drive_curve;
        const float clipped = kDiodeLevel * tanhf((highpassed * drive) / kDiodeLevel);

        if (++coeff_counter_ >= kCoefficientInterval) {
            coeff_counter_ = 0;
            tone_coeff_ = FilterCoefficient(filter_z_);
        }
        tone_lp_ += tone_coeff_ * (clipped - tone_lp_);

        const float output_gain = kVolumeGainScale * volume_z_ * volume_z_;
        const float output = tone_lp_ * output_gain;
        return std::isfinite(output) ? Clamp(output, -8.0f, 8.0f) : 0.0f;
    }

    const char* GetName() const override { return "proco_rat2"; }
    EffectCategory GetCategory() const override { return EffectCategory::Distortion; }

    void SetParam(const char* name, float value) override {
        if (!std::isfinite(value)) return;
        if (strcmp(name, "distortion") == 0) distortion_ = Clamp(value, 0.0f, 1.0f);
        else if (strcmp(name, "filter") == 0) filter_ = Clamp(value, 0.0f, 1.0f);
        else if (strcmp(name, "volume") == 0) volume_ = Clamp(value, 0.0f, 2.0f);
    }

    float GetParam(const char* name) override {
        if (strcmp(name, "distortion") == 0) return distortion_;
        if (strcmp(name, "filter") == 0) return filter_;
        if (strcmp(name, "volume") == 0) return volume_;
        return 0.0f;
    }

    const char* GetParamList() const override { return "distortion,filter,volume"; }
    int GetParamCount() const override { return 3; }

    bool GetParamInfo(int index, EffectParamInfo& info) const override {
        switch (index) {
            case 0: info = {"distortion", "Distortion", "", "float", "linear", 0.0f, 1.0f, 0.55f, 0.01f, ""}; return true;
            case 1: info = {"filter", "Filter", "", "float", "linear", 0.0f, 1.0f, 0.35f, 0.01f, ""}; return true;
            case 2: info = {"volume", "Volume", "", "float", "linear", 0.0f, 2.0f, 0.9f, 0.01f, ""}; return true;
            default: return false;
        }
    }

private:
    static constexpr int kCoefficientInterval = 16;
    static constexpr float kTwoPi = 6.28318530718f;
    static constexpr float kDiodeLevel = 0.42f;
    // With Volume at its default (0.9), this keeps the hotter RAT-style gain
    // stage near a practical multi-effect level. The squared pot taper gives
    // the Volume control a broader, more useful audible sweep.
    static constexpr float kVolumeGainScale = 0.09f / (0.9f * 0.9f);

    float Coeff(float hz) const {
        return Clamp(1.0f - expf(-kTwoPi * hz / sample_rate_), 0.0001f, 0.99f);
    }

    float FilterCoefficient(float control) const {
        const float cutoff = 14000.0f * expf(-3.2f * control);
        return Coeff(Clamp(cutoff, 550.0f, 14000.0f));
    }

    void Smooth(float& current, float target) { current += smooth_coeff_ * (target - current); }
    static float FlushTiny(float value) { return fabsf(value) < 1.0e-20f ? 0.0f : value; }

    float sample_rate_ = 48000.0f;
    float distortion_ = 0.55f;
    float filter_ = 0.35f;
    float volume_ = 0.9f;
    float distortion_z_ = 0.55f;
    float filter_z_ = 0.35f;
    float volume_z_ = 0.9f;
    float pre_lp_ = 0.0f;
    float hp_x1_ = 0.0f;
    float hp_y1_ = 0.0f;
    float tone_lp_ = 0.0f;
    float hp_r_ = 0.996f;
    float pre_coeff_ = 0.75f;
    float tone_coeff_ = 0.1f;
    float smooth_coeff_ = 0.001f;
    int coeff_counter_ = 0;
};
