#pragma once

#include "Effect.h"
#include <cmath>
#include <cstring>

// Circuit-inspired Tone Bender MkII model. The three nonlinear transistor
// stages retain the model's touch-sensitive cleanup; this is not a measured
// germanium transistor or component-tolerance simulation.
class SolaSoundToneBenderMkII : public Effect {
public:
    void Init(float sample_rate) override {
        sample_rate_ = std::isfinite(sample_rate) && sample_rate >= 8000.0f ? sample_rate : 48000.0f;
        attack_ = 0.68f;
        volume_ = 0.78f;
        attack_z_ = attack_;
        volume_z_ = volume_;
        smooth_coeff_ = Coeff(24.0f);
        input_lp_coeff_ = Coeff(82.0f);
        interstage_coeff_ = Coeff(38.0f);
        output_coeff_ = Coeff(7600.0f);
        gate_detector_attack_coeff_ = expf(-1.0f / (0.0010f * sample_rate_));
        gate_detector_release_coeff_ = expf(-1.0f / (0.050f * sample_rate_));
        gate_open_coeff_ = Coeff(220.0f);
        gate_close_coeff_ = Coeff(18.0f);
        input_lp_ = interstage_lp_ = output_lp_ = dc_x1_ = dc_y1_ = 0.0f;
        gate_envelope_ = 0.0f;
        gate_gain_ = 0.0f;
    }

    float Process(float in) override {
        if (!std::isfinite(in)) in = 0.0f;
        in = Clamp(in, -8.0f, 8.0f);
        attack_z_ += smooth_coeff_ * (attack_ - attack_z_);
        volume_z_ += smooth_coeff_ * (volume_ - volume_z_);

        input_lp_ += input_lp_coeff_ * (in - input_lp_);
        const float coupled = in - input_lp_;
        const float input_magnitude = fabsf(coupled);
        const float detector_coeff = input_magnitude > gate_envelope_
            ? gate_detector_attack_coeff_ : gate_detector_release_coeff_;
        gate_envelope_ = detector_coeff * gate_envelope_
                       + (1.0f - detector_coeff) * input_magnitude;
        const float gate_target = SoftGate(gate_envelope_, 0.00065f, 0.00180f);
        const float gate_coeff = gate_target > gate_gain_ ? gate_open_coeff_ : gate_close_coeff_;
        gate_gain_ += gate_coeff * (gate_target - gate_gain_);
        const float first_gain = 3.0f + 9.0f * attack_z_;
        const float first = AsymmetricClip(coupled * gate_gain_ * first_gain, 0.70f, 0.54f);

        interstage_lp_ += interstage_coeff_ * (first - interstage_lp_);
        const float stage_two_input = first - interstage_lp_;
        const float second_gain = 2.0f + 7.0f * attack_z_;
        const float second = AsymmetricClip(stage_two_input * second_gain, 0.46f, 0.34f);

        const float third_gain = 1.0f + 3.8f * attack_z_;
        const float third = AsymmetricClip(second * third_gain, 0.38f, 0.30f);
        output_lp_ += output_coeff_ * (third - output_lp_);
        const float coupled_out = output_lp_ - dc_x1_ + dc_y1_ * 0.995f;
        dc_x1_ = output_lp_;
        dc_y1_ = FlushTiny(coupled_out);

        const float output = dc_y1_ * volume_z_ * 1.35f;
        return std::isfinite(output) ? Clamp(output, -8.0f, 8.0f) : 0.0f;
    }

    const char* GetName() const override { return "sola_sound_tone_bender_mk2"; }
    EffectCategory GetCategory() const override { return EffectCategory::Distortion; }

    void SetParam(const char* name, float value) override {
        if (!std::isfinite(value)) return;
        if (strcmp(name, "attack") == 0) attack_ = Clamp(value, 0.0f, 1.0f);
        else if (strcmp(name, "volume") == 0) volume_ = Clamp(value, 0.0f, 2.0f);
    }

    float GetParam(const char* name) override {
        if (strcmp(name, "attack") == 0) return attack_;
        if (strcmp(name, "volume") == 0) return volume_;
        return 0.0f;
    }

    const char* GetParamList() const override { return "attack,volume"; }
    int GetParamCount() const override { return 2; }
    bool GetParamInfo(int index, EffectParamInfo& info) const override {
        switch (index) {
            case 0: info = {"attack", "Attack", "", "float", "linear", 0.0f, 1.0f, 0.68f, 0.01f, ""}; return true;
            case 1: info = {"volume", "Volume", "", "float", "linear", 0.0f, 2.0f, 0.78f, 0.01f, ""}; return true;
            default: return false;
        }
    }

private:
    float Coeff(float hz) const {
        return Clamp(1.0f - expf(-6.28318531f * hz / sample_rate_), 0.0001f, 0.98f);
    }

    float AsymmetricClip(float sample, float positive_knee, float negative_knee) const {
        const float knee = sample >= 0.0f ? positive_knee : negative_knee;
        return knee * tanhf(sample / knee);
    }

    float SoftGate(float envelope, float floor, float open) const {
        if (envelope <= floor) return 0.0f;
        if (envelope >= open) return 1.0f;
        const float position = (envelope - floor) / (open - floor);
        return position * position * (3.0f - 2.0f * position);
    }

    float FlushTiny(float value) const { return fabsf(value) < 1.0e-18f ? 0.0f : value; }

    float sample_rate_ = 48000.0f;
    float attack_ = 0.68f, volume_ = 0.78f;
    float attack_z_ = 0.68f, volume_z_ = 0.78f;
    float smooth_coeff_ = 0.01f, input_lp_coeff_ = 0.01f;
    float interstage_coeff_ = 0.01f, output_coeff_ = 0.5f;
    float input_lp_ = 0.0f, interstage_lp_ = 0.0f, output_lp_ = 0.0f;
    float dc_x1_ = 0.0f, dc_y1_ = 0.0f;
    float gate_envelope_ = 0.0f, gate_gain_ = 0.0f;
    float gate_detector_attack_coeff_ = 0.98f, gate_detector_release_coeff_ = 0.999f;
    float gate_open_coeff_ = 0.02f, gate_close_coeff_ = 0.002f;
};
