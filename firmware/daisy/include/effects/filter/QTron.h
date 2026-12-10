#pragma once
#include "Effect.h"
#include <cmath>
#include <cstring>

// Circuit-inspired Q-Tron envelope filter. The paired optocoupler-controlled
// analog integrators are represented by one topology-preserving SVF.
class QTron : public Effect {
public:
    void Init(float sample_rate) override {
        sample_rate_ = sample_rate > 1000.0f ? sample_rate : 48000.0f;
        gain_ = 0.50f;
        peak_ = 0.55f;
        boost_ = 0.0f;
        range_ = 0.0f;
        drive_ = 0.0f;
        response_ = 0.0f;
        mode_ = 1.0f;
        smoothed_gain_ = gain_;
        smoothed_peak_ = peak_;
        envelope_ = integrator_one_ = integrator_two_ = 0.0f;
        update_counter_ = 0;
        smooth_coefficient_ = OnePoleCoefficient(30.0f);
        UpdateEnvelopeCoefficients();
        UpdateFilterCoefficients();
    }

    float Process(float input) override {
        smoothed_gain_ += smooth_coefficient_ * (gain_ - smoothed_gain_);
        smoothed_peak_ += smooth_coefficient_ * (peak_ - smoothed_peak_);

        const float boost_gain = boost_ >= 0.5f ? 2.0f : 1.0f;
        const float detector_gain = (0.5f + 7.5f * smoothed_gain_ * smoothed_gain_) * boost_gain;
        const float magnitude = fabsf(input) * detector_gain;
        const float detector_coefficient = magnitude > envelope_ ? attack_coefficient_ : release_coefficient_;
        envelope_ += (1.0f - detector_coefficient) * (magnitude - envelope_);

        if (++update_counter_ >= 8) {
            update_counter_ = 0;
            UpdateFilterCoefficients();
        }

        const float driven = input * (boost_ >= 0.5f ? 1.35f : 1.0f);
        const float v3 = driven - integrator_two_;
        const float band = filter_a1_ * integrator_one_ + filter_a2_ * v3;
        const float low = integrator_two_ + filter_a2_ * integrator_one_ + filter_a3_ * v3;
        integrator_one_ = 2.0f * band - integrator_one_;
        integrator_two_ = 2.0f * low - integrator_two_;
        const float high = driven - damping_ * band - low;

        float wet;
        const int mode = ClampInt(static_cast<int>(mode_ + 0.5f), 0, 3);
        if (mode == 0) wet = low;
        else if (mode == 1) wet = band * 1.6f;
        else if (mode == 2) wet = high;
        else wet = 0.55f * driven + 1.05f * band;

        return wet / (1.0f + 0.18f * fabsf(wet));
    }

    const char* GetName() const override { return "QTron"; }
    EffectCategory GetCategory() const override { return EffectCategory::Filter; }

    void SetParam(const char* name, float value) override {
        if (strcmp(name, "gain") == 0) gain_ = Clamp(value, 0.0f, 1.0f);
        else if (strcmp(name, "peak") == 0) peak_ = Clamp(value, 0.0f, 1.0f);
        else if (strcmp(name, "boost") == 0) boost_ = Clamp(value, 0.0f, 1.0f);
        else if (strcmp(name, "range") == 0) range_ = Clamp(value, 0.0f, 1.0f);
        else if (strcmp(name, "drive") == 0) drive_ = Clamp(value, 0.0f, 1.0f);
        else if (strcmp(name, "response") == 0) { response_ = Clamp(value, 0.0f, 1.0f); UpdateEnvelopeCoefficients(); }
        else if (strcmp(name, "mode") == 0) mode_ = Clamp(value, 0.0f, 3.0f);
    }

    float GetParam(const char* name) override {
        if (strcmp(name, "gain") == 0) return gain_;
        if (strcmp(name, "peak") == 0) return peak_;
        if (strcmp(name, "boost") == 0) return boost_;
        if (strcmp(name, "range") == 0) return range_;
        if (strcmp(name, "drive") == 0) return drive_;
        if (strcmp(name, "response") == 0) return response_;
        if (strcmp(name, "mode") == 0) return mode_;
        return 0.0f;
    }

    const char* GetParamList() const override { return "gain,peak,boost,range,drive,response,mode"; }
    int GetParamCount() const override { return 7; }
    bool GetParamInfo(int index, EffectParamInfo& info) const override {
        switch (index) {
            case 0: info = {"gain", "Q-Tron Gain", "", "float", "linear", 0.0f, 1.0f, 0.50f, 0.01f}; return true;
            case 1: info = {"peak", "Q-Tron Peak", "", "float", "linear", 0.0f, 1.0f, 0.55f, 0.01f}; return true;
            case 2: info = {"boost", "Q-Tron Boost", "", "switch", "linear", 0.0f, 1.0f, 0.0f, 1.0f, "NORMAL,BOOST"}; return true;
            case 3: info = {"range", "Q-Tron Range", "", "switch", "linear", 0.0f, 1.0f, 0.0f, 1.0f, "LO,HI"}; return true;
            case 4: info = {"drive", "Q-Tron Drive", "", "switch", "linear", 0.0f, 1.0f, 0.0f, 1.0f, "UP,DOWN"}; return true;
            case 5: info = {"response", "Q-Tron Response", "", "switch", "linear", 0.0f, 1.0f, 0.0f, 1.0f, "FAST,SLOW"}; return true;
            case 6: info = {"mode", "Q-Tron Mode", "", "enum", "linear", 0.0f, 3.0f, 1.0f, 1.0f, "LP,BP,HP,MIX"}; return true;
            default: return false;
        }
    }

private:
    float OnePoleCoefficient(float frequency) const {
        return Clamp(1.0f - expf(-6.28318531f * frequency / sample_rate_), 0.00001f, 0.99f);
    }

    void UpdateEnvelopeCoefficients() {
        const bool slow = response_ >= 0.5f;
        const float attack_ms = slow ? 32.0f : 4.0f;
        const float release_ms = slow ? 420.0f : 140.0f;
        attack_coefficient_ = expf(-1.0f / (0.001f * attack_ms * sample_rate_));
        release_coefficient_ = expf(-1.0f / (0.001f * release_ms * sample_rate_));
    }

    void UpdateFilterCoefficients() {
        const float normalized_envelope = envelope_ / (envelope_ + 0.10f);
        const float sweep = Clamp(normalized_envelope, 0.0f, 1.0f);
        const bool high_range = range_ >= 0.5f;
        const float minimum = high_range ? 280.0f : 90.0f;
        const float maximum = high_range ? 4800.0f : 1200.0f;
        const float position = drive_ >= 0.5f ? 1.0f - sweep : sweep;
        const float cutoff = minimum * powf(maximum / minimum, position);
        const float q = 0.70f + 6.8f * smoothed_peak_ * smoothed_peak_;
        damping_ = 1.0f / q;
        const float g = tanf(3.14159265f * cutoff / sample_rate_);
        filter_a1_ = 1.0f / (1.0f + g * (g + damping_));
        filter_a2_ = g * filter_a1_;
        filter_a3_ = g * filter_a2_;
    }

    float sample_rate_ = 48000.0f;
    float gain_ = 0.50f, peak_ = 0.55f;
    float boost_ = 0.0f, range_ = 0.0f, drive_ = 0.0f, response_ = 0.0f, mode_ = 1.0f;
    float smoothed_gain_ = 0.50f, smoothed_peak_ = 0.55f;
    float smooth_coefficient_ = 0.01f;
    float attack_coefficient_ = 0.99f, release_coefficient_ = 0.999f, envelope_ = 0.0f;
    float filter_a1_ = 1.0f, filter_a2_ = 0.0f, filter_a3_ = 0.0f, damping_ = 1.0f;
    float integrator_one_ = 0.0f, integrator_two_ = 0.0f;
    int update_counter_ = 0;
};