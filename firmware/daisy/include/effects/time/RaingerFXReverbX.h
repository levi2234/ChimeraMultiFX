#pragma once

#include "Effect.h"
#include "LightweightReverb.h"
#include <cmath>
#include <cstring>

// Rainger FX Reverb-X inspired model. The FV-1's exact program is not public;
// this keeps its documented signal order: clean dry path, reverb, wet-only
// overdrive blend, and a selectable pre/post gate.
class RaingerFXReverbX : public Effect {
public:
    void Init(float sample_rate) override {
        sample_rate_ = std::isfinite(sample_rate) && sample_rate >= 8000.0f
            ? sample_rate : 48000.0f;
        const int combs[4] = {1493, 1601, 1747, 1879};
        const int allpasses[2] = {347, 113};
        reverb_.Init(sample_rate_, combs, allpasses, 149, 397, 0.82f);

        size_ = size_z_ = 0.55f;
        level_ = level_z_ = 0.45f;
        distn_ = distn_z_ = 0.15f;
        input_ = input_z_ = 1.0f;
        output_ = output_z_ = 1.0f;
        dark_ = 0.0f;
        gate_ = 0.0f;
        smooth_coeff_ = Coeff(18.0f);
        gate_attack_coeff_ = expf(-1.0f / (0.001f * sample_rate_));
        gate_release_coeff_ = expf(-1.0f / (0.008f * sample_rate_));
        gate_open_coeff_ = Coeff(250.0f);
        gate_close_coeff_ = Coeff(80.0f);
        gate_envelope_ = 0.0f;
        pre_gate_gain_ = post_gate_gain_ = 0.0f;

        ApplyReverbParameters();
        reverb_.SnapParameters();
    }

    float Process(float in) override {
        if (!std::isfinite(in)) in = 0.0f;
        in = Clamp(in, -8.0f, 8.0f);
        Smooth(size_z_, size_);
        Smooth(level_z_, level_);
        Smooth(distn_z_, distn_);
        Smooth(input_z_, input_);
        Smooth(output_z_, output_);

        const float detector = fabsf(in * input_z_);
        const float detector_coeff = detector > gate_envelope_
            ? gate_attack_coeff_ : gate_release_coeff_;
        gate_envelope_ = detector_coeff * gate_envelope_
                       + (1.0f - detector_coeff) * detector;

        const float threshold = 0.00015f + 0.00055f * (input_z_ * 0.5f);
        const float pre_target = gate_envelope_ > threshold * 0.12f ? 1.0f : 0.0f;
        const float post_target = gate_envelope_ > threshold ? 1.0f : 0.0f;
        pre_gate_gain_ += (pre_target - pre_gate_gain_)
            * (pre_target > pre_gate_gain_ ? gate_open_coeff_ : gate_close_coeff_);
        post_gate_gain_ += (post_target - post_gate_gain_)
            * (post_target > post_gate_gain_ ? gate_open_coeff_ : gate_close_coeff_);

        const float send_gain = gate_ > 0.5f ? 1.0f : pre_gate_gain_;
        const float reverb_input = Clamp(in * input_z_ * send_gain, -2.0f, 2.0f);
        const float wet = reverb_.Process(reverb_input);

        // Distn blends the Reverb-X's fixed-gain overdrive into wet reverb only.
        const float overdrive = FastTanh(wet * (6.0f + 2.0f * input_z_));
        const float colored_wet = wet + distn_z_ * (overdrive - wet);
        float output = (in + level_z_ * colored_wet) * output_z_;
        if (gate_ > 0.5f) output *= post_gate_gain_;
        return std::isfinite(output) ? Clamp(output, -8.0f, 8.0f) : 0.0f;
    }

    const char* GetName() const override { return "rainger_fx_reverb_x"; }
    EffectCategory GetCategory() const override { return EffectCategory::Time; }

    void SetParam(const char* name, float value) override {
        if (!std::isfinite(value)) return;
        if (strcmp(name, "size") == 0) {
            size_ = Clamp(value, 0.0f, 1.0f);
            ApplyReverbParameters();
        } else if (strcmp(name, "level") == 0) level_ = Clamp(value, 0.0f, 1.0f);
        else if (strcmp(name, "distn") == 0) distn_ = Clamp(value, 0.0f, 1.0f);
        else if (strcmp(name, "input") == 0) input_ = Clamp(value, 0.25f, 2.0f);
        else if (strcmp(name, "output") == 0) output_ = Clamp(value, 0.0f, 2.0f);
        else if (strcmp(name, "dark") == 0) {
            dark_ = value >= 0.5f ? 1.0f : 0.0f;
            ApplyReverbParameters();
        } else if (strcmp(name, "gate") == 0) gate_ = value >= 0.5f ? 1.0f : 0.0f;
    }

    float GetParam(const char* name) override {
        if (strcmp(name, "size") == 0) return size_;
        if (strcmp(name, "level") == 0) return level_;
        if (strcmp(name, "distn") == 0) return distn_;
        if (strcmp(name, "input") == 0) return input_;
        if (strcmp(name, "output") == 0) return output_;
        if (strcmp(name, "dark") == 0) return dark_;
        if (strcmp(name, "gate") == 0) return gate_;
        return 0.0f;
    }

    const char* GetParamList() const override {
        return "size,level,distn,input,output,dark,gate";
    }
    int GetParamCount() const override { return 7; }
    bool GetParamInfo(int index, EffectParamInfo& info) const override {
        switch (index) {
            case 0: info = {"size", "Size", "", "float", "linear", 0.0f, 1.0f, 0.55f, 0.01f, ""}; return true;
            case 1: info = {"level", "Reverb Level", "", "float", "linear", 0.0f, 1.0f, 0.45f, 0.01f, ""}; return true;
            case 2: info = {"distn", "Distn", "", "float", "linear", 0.0f, 1.0f, 0.15f, 0.01f, ""}; return true;
            case 3: info = {"input", "Input", "", "float", "linear", 0.25f, 2.0f, 1.0f, 0.01f, ""}; return true;
            case 4: info = {"output", "Out", "", "float", "linear", 0.0f, 2.0f, 1.0f, 0.01f, ""}; return true;
            case 5: info = {"dark", "Voicing", "", "enum", "linear", 0.0f, 1.0f, 0.0f, 1.0f, "Bright,Dark"}; return true;
            case 6: info = {"gate", "Gate", "", "enum", "linear", 0.0f, 1.0f, 0.0f, 1.0f, "Pre,Post"}; return true;
            default: return false;
        }
    }

private:
    static constexpr float kTwoPi = 6.28318530718f;

    float Coeff(float hz) const {
        const float bounded = Clamp(hz, 5.0f, sample_rate_ * 0.40f);
        return Clamp(1.0f - expf(-kTwoPi * bounded / sample_rate_), 0.0001f, 0.98f);
    }

    void Smooth(float& current, float target) { current += smooth_coeff_ * (target - current); }

    void ApplyReverbParameters() {
        // Size controls both room scale and a feedback decay reaching 6 seconds.
        reverb_.SetSize(0.62f + 0.38f * size_);
        reverb_.SetDecay(0.35f + 5.65f * size_ * size_);
        reverb_.SetPredelay(dark_ > 0.5f ? 0.035f : 0.0f);
        reverb_.SetDamping(dark_ > 0.5f ? 3300.0f : 11000.0f);
        reverb_.SetDiffusion(dark_ > 0.5f ? 0.74f : 0.58f);
        reverb_.SetMix(1.0f);
    }

    static float FastTanh(float sample) {
        const float x = Clamp(sample, -3.0f, 3.0f);
        const float x2 = x * x;
        return x * (27.0f + x2) / (27.0f + 9.0f * x2);
    }

    float sample_rate_ = 48000.0f;
    float size_ = 0.55f, level_ = 0.45f, distn_ = 0.15f;
    float input_ = 1.0f, output_ = 1.0f, dark_ = 0.0f, gate_ = 0.0f;
    float size_z_ = 0.55f, level_z_ = 0.45f, distn_z_ = 0.15f;
    float input_z_ = 1.0f, output_z_ = 1.0f;
    float smooth_coeff_ = 0.002f;
    float gate_envelope_ = 0.0f, pre_gate_gain_ = 0.0f, post_gate_gain_ = 0.0f;
    float gate_attack_coeff_ = 0.98f, gate_release_coeff_ = 0.997f;
    float gate_open_coeff_ = 0.03f, gate_close_coeff_ = 0.01f;
    LightweightReverb<2048, 2048, 512> reverb_;
};
