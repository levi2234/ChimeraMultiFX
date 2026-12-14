#pragma once

#include "Effect.h"
#include <cmath>
#include <cstring>

// Circuit-inspired Boss DS-1 model: transistor-like asymmetric boost, diode
// clipping, and a low/high passive tone blend with the characteristic middle
// scoop. It preserves the published circuit's response without a circuit
// solver in the audio callback.
class BossDS1 : public Effect {
public:
    void Init(float sample_rate) override {
        sample_rate_ = std::isfinite(sample_rate) && sample_rate >= 8000.0f
            ? sample_rate : 48000.0f;
        distortion_ = 0.55f;
        tone_ = 0.50f;
        level_ = 1.0f;
        distortion_z_ = distortion_;
        tone_z_ = tone_;
        level_z_ = level_;
        smooth_coeff_ = Coeff(18.0f);
        input_lp_ = coupling_lp_ = variable_hp_lp_ = post_clip_lp_ = 0.0f;
        tone_low_lp_ = tone_high_lp_ = dc_x1_ = dc_y1_ = 0.0f;
        scoop_x1_ = scoop_x2_ = scoop_y1_ = scoop_y2_ = 0.0f;
        gate_envelope_ = gate_gain_ = 0.0f;
        gate_detector_attack_coeff_ = expf(-1.0f / (0.0010f * sample_rate_));
        gate_detector_release_coeff_ = expf(-1.0f / (0.050f * sample_rate_));
        gate_open_coeff_ = Coeff(220.0f);
        gate_close_coeff_ = Coeff(18.0f);
        input_coeff_ = Coeff(7.2f);
        coupling_coeff_ = Coeff(33.0f);
        post_clip_coeff_ = Coeff(7200.0f);
        tone_low_coeff_ = Coeff(234.0f);
        tone_high_coeff_ = Coeff(1063.0f);
        dc_r_ = expf(-kTwoPi * 8.0f / sample_rate_);
        control_counter_ = 0;
        UpdateVariableHighpass();
        UpdateScoopCoefficients();
    }

    float Process(float in) override {
        if (!std::isfinite(in)) in = 0.0f;
        in = Clamp(in, -8.0f, 8.0f);

        Smooth(distortion_z_, distortion_);
        Smooth(tone_z_, tone_);
        Smooth(level_z_, level_);

        input_lp_ += input_coeff_ * (in - input_lp_);
        const float input_coupled = in - input_lp_;
        coupling_lp_ += coupling_coeff_ * (input_coupled - coupling_lp_);
        const float boosted = input_coupled - coupling_lp_;
        const float detector_level = fabsf(boosted);
        const float detector_coeff = detector_level > gate_envelope_
            ? gate_detector_attack_coeff_ : gate_detector_release_coeff_;
        gate_envelope_ = detector_coeff * gate_envelope_
                       + (1.0f - detector_coeff) * detector_level;
        const float gate_target = SoftGate(gate_envelope_, 0.00080f, 0.00180f);
        const float gate_coeff = gate_target > gate_gain_ ? gate_open_coeff_ : gate_close_coeff_;
        gate_gain_ += gate_coeff * (gate_target - gate_gain_);

        if (++control_counter_ >= kCoefficientInterval) {
            control_counter_ = 0;
            UpdateVariableHighpass();
            UpdateScoopCoefficients();
        }
        variable_hp_lp_ += variable_hp_coeff_ * (boosted - variable_hp_lp_);
        const float tightened = boosted - variable_hp_lp_;

        // Q2's fixed-gain common-emitter stage is compressed asymmetrically.
        const float transistor = AsymmetricClip(tightened * gate_gain_ * 56.0f, 1.22f, 0.94f);
        const float opamp_gain = 1.0f + 21.3f * distortion_z_;
        const float diode_input = transistor * opamp_gain;
        const float clipped = 0.70f * tanhf(diode_input / 0.70f);

        post_clip_lp_ += post_clip_coeff_ * (clipped - post_clip_lp_);
        tone_low_lp_ += tone_low_coeff_ * (post_clip_lp_ - tone_low_lp_);
        tone_high_lp_ += tone_high_coeff_ * (post_clip_lp_ - tone_high_lp_);
        const float low_branch = tone_low_lp_;
        const float high_branch = post_clip_lp_ - tone_high_lp_;
        const float blend = (1.0f - tone_z_) * low_branch + tone_z_ * high_branch;
        const float scooped = ProcessScoop(blend);

        // Q2's asymmetry creates a small DC offset; the output capacitor removes it.
        const float dc_blocked = scooped - dc_x1_ + dc_r_ * dc_y1_;
        dc_x1_ = scooped;
        dc_y1_ = FlushTiny(dc_blocked);
        const float output = dc_y1_ * level_z_ * level_z_;
        return std::isfinite(output) ? Clamp(output, -4.0f, 4.0f) : 0.0f;
    }

    const char* GetName() const override { return "boss_ds1"; }
    EffectCategory GetCategory() const override { return EffectCategory::Distortion; }

    void SetParam(const char* name, float value) override {
        if (!std::isfinite(value)) return;
        if (strcmp(name, "distortion") == 0) distortion_ = Clamp(value, 0.0f, 1.0f);
        else if (strcmp(name, "tone") == 0) tone_ = Clamp(value, 0.0f, 1.0f);
        else if (strcmp(name, "level") == 0) level_ = Clamp(value, 0.0f, 2.0f);
    }

    float GetParam(const char* name) override {
        if (strcmp(name, "distortion") == 0) return distortion_;
        if (strcmp(name, "tone") == 0) return tone_;
        if (strcmp(name, "level") == 0) return level_;
        return 0.0f;
    }

    const char* GetParamList() const override { return "distortion,tone,level"; }
    int GetParamCount() const override { return 3; }
    bool GetParamInfo(int index, EffectParamInfo& info) const override {
        switch (index) {
            case 0: info = {"distortion", "Distortion", "", "float", "linear", 0.0f, 1.0f, 0.55f, 0.01f, ""}; return true;
            case 1: info = {"tone", "Tone", "", "float", "linear", 0.0f, 1.0f, 0.50f, 0.01f, ""}; return true;
            case 2: info = {"level", "Level", "", "float", "linear", 0.0f, 2.0f, 1.0f, 0.01f, ""}; return true;
            default: return false;
        }
    }

private:
    static constexpr float kTwoPi = 6.28318530718f;
    static constexpr int kCoefficientInterval = 16;

    float Coeff(float hz) const {
        const float bounded = Clamp(hz, 5.0f, sample_rate_ * 0.40f);
        return Clamp(1.0f - expf(-kTwoPi * bounded / sample_rate_), 0.0001f, 0.98f);
    }

    void Smooth(float& current, float target) { current += smooth_coeff_ * (target - current); }

    void UpdateVariableHighpass() {
        const float corner = 72.0f + (3.2f - 72.0f) * distortion_z_;
        variable_hp_coeff_ = Coeff(corner);
    }

    void UpdateScoopCoefficients() {
        // The DS-1's passive Tone network develops a broad midrange trough.
        // Model the variable trough as an RBJ peaking cut centered near 500 Hz.
        const float center_weight = 1.0f - fabsf(2.0f * tone_z_ - 1.0f);
        const float cut_db = -5.0f * center_weight * center_weight;
        const float frequency = 500.0f;
        const float q = 0.72f;
        const float omega = kTwoPi * frequency / sample_rate_;
        const float cosine = cosf(omega);
        const float alpha = sinf(omega) / (2.0f * q);
        const float amplitude = powf(10.0f, cut_db / 40.0f);
        const float a0 = 1.0f + alpha / amplitude;
        scoop_b0_ = (1.0f + alpha * amplitude) / a0;
        scoop_b1_ = (-2.0f * cosine) / a0;
        scoop_b2_ = (1.0f - alpha * amplitude) / a0;
        scoop_a1_ = scoop_b1_;
        scoop_a2_ = (1.0f - alpha / amplitude) / a0;
    }

    float ProcessScoop(float sample) {
        const float output = scoop_b0_ * sample + scoop_b1_ * scoop_x1_ + scoop_b2_ * scoop_x2_
                           - scoop_a1_ * scoop_y1_ - scoop_a2_ * scoop_y2_;
        scoop_x2_ = scoop_x1_;
        scoop_x1_ = sample;
        scoop_y2_ = scoop_y1_;
        scoop_y1_ = FlushTiny(output);
        return scoop_y1_;
    }

    static float AsymmetricClip(float sample, float positive_knee, float negative_knee) {
        const float knee = sample >= 0.0f ? positive_knee : negative_knee;
        return knee * tanhf(sample / knee);
    }

    static float SoftGate(float envelope, float floor, float open) {
        if (envelope <= floor) return 0.0f;
        if (envelope >= open) return 1.0f;
        const float position = (envelope - floor) / (open - floor);
        return position * position * (3.0f - 2.0f * position);
    }

    static float FlushTiny(float value) { return fabsf(value) < 1.0e-18f ? 0.0f : value; }

    float sample_rate_ = 48000.0f;
    float distortion_ = 0.55f, tone_ = 0.50f, level_ = 1.0f;
    float distortion_z_ = 0.55f, tone_z_ = 0.50f, level_z_ = 1.0f;
    float smooth_coeff_ = 0.002f;
    float input_lp_ = 0.0f, coupling_lp_ = 0.0f, variable_hp_lp_ = 0.0f;
    float post_clip_lp_ = 0.0f, tone_low_lp_ = 0.0f, tone_high_lp_ = 0.0f;
    float input_coeff_ = 0.001f, coupling_coeff_ = 0.01f, variable_hp_coeff_ = 0.01f;
    float post_clip_coeff_ = 0.5f, tone_low_coeff_ = 0.03f, tone_high_coeff_ = 0.1f;
    float dc_x1_ = 0.0f, dc_y1_ = 0.0f, dc_r_ = 0.999f;
    float gate_envelope_ = 0.0f, gate_gain_ = 0.0f;
    float gate_detector_attack_coeff_ = 0.98f, gate_detector_release_coeff_ = 0.999f;
    float gate_open_coeff_ = 0.02f, gate_close_coeff_ = 0.002f;
    float scoop_x1_ = 0.0f, scoop_x2_ = 0.0f, scoop_y1_ = 0.0f, scoop_y2_ = 0.0f;
    float scoop_b0_ = 1.0f, scoop_b1_ = 0.0f, scoop_b2_ = 0.0f;
    float scoop_a1_ = 0.0f, scoop_a2_ = 0.0f;
    int control_counter_ = 0;
};
