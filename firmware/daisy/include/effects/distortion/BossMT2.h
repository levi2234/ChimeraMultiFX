#pragma once

#include "Effect.h"
#include <cmath>
#include <cstring>

// Boss MT-2 inspired high-gain model with independent low/high shelves and a
// sweepable peaking mid band. The filter topology and clipping are a DSP
// interpretation of the pedal's dual EQ, not a circuit-exact clone.
class BossMT2 : public Effect {
public:
    void Init(float sample_rate) override {
        sample_rate_ = std::isfinite(sample_rate) && sample_rate >= 8000.0f ? sample_rate : 48000.0f;
        distortion_ = 0.58f;
        level_ = 0.48f;
        low_ = 0.55f;
        high_ = 0.52f;
        mid_ = 0.50f;
        mid_freq_ = 700.0f;
        gate_ = 0.55f;
        low_gain_ = DbToGain((low_ - 0.5f) * 24.0f);
        high_gain_ = DbToGain((high_ - 0.5f) * 24.0f);
        distortion_z_ = distortion_;
        level_z_ = level_;
        low_gain_z_ = low_gain_;
        high_gain_z_ = high_gain_;
        mid_z_ = mid_;
        mid_freq_z_ = mid_freq_;
        gate_z_ = gate_;
        smooth_coeff_ = Coeff(28.0f);
        input_hp_coeff_ = Coeff(55.0f);
        low_shelf_coeff_ = Coeff(155.0f);
        high_shelf_coeff_ = Coeff(2200.0f);
        input_hp_ = low_shelf_lp_ = high_shelf_lp_ = dc_x1_ = dc_y1_ = 0.0f;
        gate_envelope_ = 0.0f;
        gate_gain_ = 0.0f;
        gate_detector_attack_coeff_ = expf(-1.0f / (0.0010f * sample_rate_));
        gate_detector_release_coeff_ = expf(-1.0f / (0.050f * sample_rate_));
        gate_open_coeff_ = Coeff(180.0f);
        gate_close_coeff_ = Coeff(24.0f);
        mid_x1_ = mid_x2_ = mid_y1_ = mid_y2_ = 0.0f;
        sample_counter_ = 0;
        UpdateMidCoefficients(mid_freq_, 0.0f);
    }

    float Process(float in) override {
        if (!std::isfinite(in)) in = 0.0f;
        in = Clamp(in, -8.0f, 8.0f);
        distortion_z_ += smooth_coeff_ * (distortion_ - distortion_z_);
        level_z_ += smooth_coeff_ * (level_ - level_z_);
        low_gain_z_ += smooth_coeff_ * (low_gain_ - low_gain_z_);
        high_gain_z_ += smooth_coeff_ * (high_gain_ - high_gain_z_);
        mid_z_ += smooth_coeff_ * (mid_ - mid_z_);
        mid_freq_z_ += smooth_coeff_ * (mid_freq_ - mid_freq_z_);
        gate_z_ += smooth_coeff_ * (gate_ - gate_z_);

        input_hp_ += input_hp_coeff_ * (in - input_hp_);
        const float tightened = in - input_hp_;
        const float detector_input = fabsf(tightened);
        const float detector_coeff = detector_input > gate_envelope_
            ? gate_detector_attack_coeff_ : gate_detector_release_coeff_;
        gate_envelope_ = detector_coeff * gate_envelope_
                       + (1.0f - detector_coeff) * detector_input;
        const float gate_target = GateTarget(gate_envelope_, gate_z_);
        const float gate_coeff = gate_target > gate_gain_ ? gate_open_coeff_ : gate_close_coeff_;
        gate_gain_ += gate_coeff * (gate_target - gate_gain_);
        const float drive = 1.0f + 76.0f * distortion_z_ * distortion_z_;
        const float first = AsymmetricClip(tightened * gate_gain_ * drive, 0.68f, 0.62f);
        const float second = AsymmetricClip(first * (1.2f + 0.55f * drive), 0.34f, 0.30f);
        const float gain_compensation = 1.0f / (1.0f + 2.25f * distortion_z_);
        float voiced = second * gain_compensation;

        low_shelf_lp_ += low_shelf_coeff_ * (voiced - low_shelf_lp_);
        voiced += low_shelf_lp_ * (low_gain_z_ - 1.0f);

        high_shelf_lp_ += high_shelf_coeff_ * (voiced - high_shelf_lp_);
        voiced += (voiced - high_shelf_lp_) * (high_gain_z_ - 1.0f);

        if (++sample_counter_ >= kCoefficientInterval) {
            sample_counter_ = 0;
            const float mid_gain_db = (mid_z_ - 0.5f) * 30.0f;
            UpdateMidCoefficients(mid_freq_z_, mid_gain_db);
        }
        const float mid_output = ProcessMid(voiced);
        const float dc_blocked = mid_output - dc_x1_ + dc_y1_ * 0.995f;
        dc_x1_ = mid_output;
        dc_y1_ = FlushTiny(dc_blocked);
        const float output = dc_y1_ * (0.12f + 2.4f * level_z_ * level_z_);
        return std::isfinite(output) ? Clamp(output, -8.0f, 8.0f) : 0.0f;
    }

    const char* GetName() const override { return "boss_mt2"; }
    EffectCategory GetCategory() const override { return EffectCategory::Distortion; }

    void SetParam(const char* name, float value) override {
        if (!std::isfinite(value)) return;
        if (strcmp(name, "distortion") == 0) distortion_ = Clamp(value, 0.0f, 1.0f);
        else if (strcmp(name, "level") == 0) level_ = Clamp(value, 0.0f, 1.0f);
        else if (strcmp(name, "low") == 0) {
            low_ = Clamp(value, 0.0f, 1.0f);
            low_gain_ = DbToGain((low_ - 0.5f) * 24.0f);
        } else if (strcmp(name, "high") == 0) {
            high_ = Clamp(value, 0.0f, 1.0f);
            high_gain_ = DbToGain((high_ - 0.5f) * 24.0f);
        } else if (strcmp(name, "mid") == 0) mid_ = Clamp(value, 0.0f, 1.0f);
        else if (strcmp(name, "mid_freq") == 0) mid_freq_ = Clamp(value, 200.0f, 5000.0f);
        else if (strcmp(name, "gate") == 0) gate_ = Clamp(value, 0.0f, 1.0f);
    }

    float GetParam(const char* name) override {
        if (strcmp(name, "distortion") == 0) return distortion_;
        if (strcmp(name, "level") == 0) return level_;
        if (strcmp(name, "low") == 0) return low_;
        if (strcmp(name, "high") == 0) return high_;
        if (strcmp(name, "mid") == 0) return mid_;
        if (strcmp(name, "mid_freq") == 0) return mid_freq_;
        if (strcmp(name, "gate") == 0) return gate_;
        return 0.0f;
    }

    const char* GetParamList() const override { return "distortion,level,low,high,mid,mid_freq,gate"; }
    int GetParamCount() const override { return 7; }
    bool GetParamInfo(int index, EffectParamInfo& info) const override {
        switch (index) {
            case 0: info = {"distortion", "Distortion", "", "float", "linear", 0.0f, 1.0f, 0.58f, 0.01f, ""}; return true;
            case 1: info = {"level", "Level", "", "float", "linear", 0.0f, 1.0f, 0.48f, 0.01f, ""}; return true;
            case 2: info = {"low", "Low", "dB", "float", "linear", 0.0f, 1.0f, 0.55f, 0.01f, ""}; return true;
            case 3: info = {"high", "High", "dB", "float", "linear", 0.0f, 1.0f, 0.52f, 0.01f, ""}; return true;
            case 4: info = {"mid", "Middle", "dB", "float", "linear", 0.0f, 1.0f, 0.50f, 0.01f, ""}; return true;
            case 5: info = {"mid_freq", "Mid Frequency", "Hz", "float", "log", 200.0f, 5000.0f, 700.0f, 1.0f, ""}; return true;
            case 6: info = {"gate", "Gate", "", "float", "linear", 0.0f, 1.0f, 0.55f, 0.01f, ""}; return true;
            default: return false;
        }
    }

private:
    static constexpr int kCoefficientInterval = 16;
    static constexpr float kTwoPi = 6.28318531f;

    float Coeff(float hz) const {
        const float bounded = Clamp(hz, 10.0f, sample_rate_ * 0.40f);
        return Clamp(1.0f - expf(-kTwoPi * bounded / sample_rate_), 0.0001f, 0.98f);
    }

    float AsymmetricClip(float sample, float positive_knee, float negative_knee) const {
        const float knee = sample >= 0.0f ? positive_knee : negative_knee;
        return knee * tanhf(sample / knee);
    }

    float DbToGain(float db) const { return powf(10.0f, db / 20.0f); }

    float GateTarget(float envelope, float amount) const {
        if (amount <= 0.001f) return 1.0f;
        const float floor = 0.00030f + 0.00070f * amount;
        const float open = 0.00100f + 0.00200f * amount;
        if (envelope <= floor) return 0.0f;
        if (envelope >= open) return 1.0f;
        const float position = (envelope - floor) / (open - floor);
        return position * position * (3.0f - 2.0f * position);
    }

    void UpdateMidCoefficients(float frequency, float gain_db) {
        const float center = Clamp(frequency, 40.0f, sample_rate_ * 0.40f);
        const float amplitude = DbToGain(gain_db * 0.5f);
        const float omega = kTwoPi * center / sample_rate_;
        const float alpha = sinf(omega) / 2.0f; // Q = 1.0
        const float a0 = 1.0f + alpha / amplitude;
        mid_b0_ = (1.0f + alpha * amplitude) / a0;
        mid_b1_ = (-2.0f * cosf(omega)) / a0;
        mid_b2_ = (1.0f - alpha * amplitude) / a0;
        mid_a1_ = mid_b1_;
        mid_a2_ = (1.0f - alpha / amplitude) / a0;
    }

    float ProcessMid(float sample) {
        const float output = mid_b0_ * sample + mid_b1_ * mid_x1_ + mid_b2_ * mid_x2_
                           - mid_a1_ * mid_y1_ - mid_a2_ * mid_y2_;
        mid_x2_ = mid_x1_;
        mid_x1_ = sample;
        mid_y2_ = mid_y1_;
        mid_y1_ = FlushTiny(output);
        return mid_y1_;
    }

    float FlushTiny(float value) const { return fabsf(value) < 1.0e-18f ? 0.0f : value; }

    float sample_rate_ = 48000.0f;
    float distortion_ = 0.58f, level_ = 0.48f, low_ = 0.55f;
    float high_ = 0.52f, mid_ = 0.50f, mid_freq_ = 700.0f, gate_ = 0.55f;
    float distortion_z_ = 0.58f, level_z_ = 0.48f;
    float low_gain_ = 1.0f, high_gain_ = 1.0f;
    float low_gain_z_ = 1.0f, high_gain_z_ = 1.0f;
    float gate_envelope_ = 0.0f, gate_gain_ = 0.0f;
    float gate_detector_attack_coeff_ = 0.98f, gate_detector_release_coeff_ = 0.999f;
    float gate_open_coeff_ = 0.02f, gate_close_coeff_ = 0.002f;
    float mid_z_ = 0.50f, mid_freq_z_ = 700.0f, gate_z_ = 0.55f;
    float smooth_coeff_ = 0.01f, input_hp_coeff_ = 0.01f;
    float low_shelf_coeff_ = 0.02f, high_shelf_coeff_ = 0.2f;
    float input_hp_ = 0.0f, low_shelf_lp_ = 0.0f, high_shelf_lp_ = 0.0f;
    float dc_x1_ = 0.0f, dc_y1_ = 0.0f;
    float mid_x1_ = 0.0f, mid_x2_ = 0.0f, mid_y1_ = 0.0f, mid_y2_ = 0.0f;
    float mid_b0_ = 1.0f, mid_b1_ = 0.0f, mid_b2_ = 0.0f;
    float mid_a1_ = 0.0f, mid_a2_ = 0.0f;
    int sample_counter_ = 0;
};
