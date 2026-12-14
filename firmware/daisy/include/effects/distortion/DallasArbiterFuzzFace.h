#pragma once

#include "Effect.h"
#include <cmath>
#include <cstring>

// Circuit-inspired Fuzz Face model. It keeps the early two-stage, asymmetric
// germanium response and maps the Fuzz control to stage gain/feedback without
// solving the transistor loop at audio rate.
class DallasArbiterFuzzFace : public Effect {
public:
    void Init(float sample_rate) override {
        sample_rate_ = std::isfinite(sample_rate) && sample_rate >= 8000.0f
            ? sample_rate : 48000.0f;
        fuzz_ = 0.72f;
        volume_ = 0.70f;
        fuzz_z_ = fuzz_;
        volume_z_ = volume_;
        input_lp_ = 0.0f;
        input_coeff_ = Coeff(14.0f);
        gate_envelope_ = gate_gain_ = 0.0f;
        gate_detector_attack_coeff_ = expf(-1.0f / (0.0010f * sample_rate_));
        gate_detector_release_coeff_ = expf(-1.0f / (0.050f * sample_rate_));
        gate_open_coeff_ = Coeff(220.0f);
        gate_close_coeff_ = Coeff(18.0f);
        output_x1_ = output_y1_ = 0.0f;
        smooth_coeff_ = Coeff(18.0f);
        output_r_ = expf(-kTwoPi * OutputCutoff(volume_z_) / sample_rate_);
        control_counter_ = 0;
    }

    float Process(float in) override {
        if (!std::isfinite(in)) in = 0.0f;
        in = Clamp(in, -8.0f, 8.0f);

        fuzz_z_ += smooth_coeff_ * (fuzz_ - fuzz_z_);
        volume_z_ += smooth_coeff_ * (volume_ - volume_z_);

        input_lp_ += input_coeff_ * (in - input_lp_);
        const float guitar_band = in - input_lp_;
        const float magnitude = fabsf(guitar_band);
        const float detector_coeff = magnitude > gate_envelope_
            ? gate_detector_attack_coeff_ : gate_detector_release_coeff_;
        gate_envelope_ = detector_coeff * gate_envelope_
                       + (1.0f - detector_coeff) * magnitude;
        const float gate_target = SoftGate(gate_envelope_, 0.00065f, 0.00180f);
        const float gate_coeff = gate_target > gate_gain_ ? gate_open_coeff_ : gate_close_coeff_;
        gate_gain_ += gate_coeff * (gate_target - gate_gain_);

        // The 100k global loop restrains Q1 at low Fuzz; the emitter pot and
        // its 20uF bypass progressively let Q2 run with more gain clockwise.
        const float loop_release = 0.40f + 0.60f * fuzz_z_;
        const float q1_gain = (8.0f + 2.0f * fuzz_z_) * loop_release;
        const float q1 = AsymmetricClip(guitar_band * gate_gain_ * q1_gain, 0.42f, 0.25f);
        const float fuzz_squared = fuzz_z_ * fuzz_z_;
        const float q2_gain = 1.0f + 28.0f * fuzz_squared * fuzz_squared;
        const float q2 = AsymmetricClip(q1 * q2_gain, 0.28f, 0.20f);
        // The biased collector transfer leaves even-harmonic curvature after
        // Q2 clipping; this low-cost term avoids an audio-rate loop solver.
        const float q2_collector = q2 + 1.2f * q1 * q1;

        if (++control_counter_ >= kCoefficientInterval) {
            control_counter_ = 0;
            output_r_ = expf(-kTwoPi * OutputCutoff(volume_z_) / sample_rate_);
        }

        // The stock 10nF/500k output corner is about 31Hz at full volume;
        // lower pot settings increase the corner, as in the passive circuit.
        const float coupled = q2_collector - output_x1_ + output_r_ * output_y1_;
        output_x1_ = q2_collector;
        output_y1_ = FlushTiny(coupled);
        const float audio_taper = volume_z_ * volume_z_;
        const float output = output_y1_ * audio_taper;
        return std::isfinite(output) ? Clamp(output, -2.0f, 2.0f) : 0.0f;
    }

    const char* GetName() const override { return "dallas_arbiter_fuzz_face"; }
    EffectCategory GetCategory() const override { return EffectCategory::Distortion; }

    void SetParam(const char* name, float value) override {
        if (!std::isfinite(value)) return;
        if (strcmp(name, "fuzz") == 0) fuzz_ = Clamp(value, 0.0f, 1.0f);
        else if (strcmp(name, "volume") == 0) volume_ = Clamp(value, 0.0f, 1.0f);
    }

    float GetParam(const char* name) override {
        if (strcmp(name, "fuzz") == 0) return fuzz_;
        if (strcmp(name, "volume") == 0) return volume_;
        return 0.0f;
    }

    const char* GetParamList() const override { return "fuzz,volume"; }
    int GetParamCount() const override { return 2; }
    bool GetParamInfo(int index, EffectParamInfo& info) const override {
        switch (index) {
            case 0: info = {"fuzz", "Fuzz", "", "float", "linear", 0.0f, 1.0f, 0.72f, 0.01f, ""}; return true;
            case 1: info = {"volume", "Volume", "", "float", "linear", 0.0f, 1.0f, 0.70f, 0.01f, ""}; return true;
            default: return false;
        }
    }

private:
    static constexpr float kTwoPi = 6.28318530718f;
    static constexpr int kCoefficientInterval = 16;

    float Coeff(float hz) const {
        return Clamp(1.0f - expf(-kTwoPi * hz / sample_rate_), 0.0001f, 0.99f);
    }

    float OutputCutoff(float volume) const {
        const float closed = 1.0f - volume;
        return 31.0f + 129.0f * closed * closed;
    }

    static float SoftGate(float envelope, float floor, float open) {
        if (envelope <= floor) return 0.0f;
        if (envelope >= open) return 1.0f;
        const float position = (envelope - floor) / (open - floor);
        return position * position * (3.0f - 2.0f * position);
    }

    static float AsymmetricClip(float sample, float positive_knee, float negative_knee) {
        const float knee = sample >= 0.0f ? positive_knee : negative_knee;
        return knee * tanhf(sample / knee);
    }

    static float FlushTiny(float value) {
        return fabsf(value) < 1.0e-20f ? 0.0f : value;
    }

    float sample_rate_ = 48000.0f;
    float fuzz_ = 0.72f;
    float volume_ = 0.70f;
    float fuzz_z_ = 0.72f;
    float volume_z_ = 0.70f;
    float input_lp_ = 0.0f;
    float input_coeff_ = 0.001f;
    float gate_envelope_ = 0.0f, gate_gain_ = 0.0f;
    float gate_detector_attack_coeff_ = 0.98f, gate_detector_release_coeff_ = 0.999f;
    float gate_open_coeff_ = 0.02f, gate_close_coeff_ = 0.002f;
    float output_x1_ = 0.0f;
    float output_y1_ = 0.0f;
    float output_r_ = 0.99f;
    float smooth_coeff_ = 0.001f;
    int control_counter_ = 0;
};
