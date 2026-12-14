#pragma once

#include "Effect.h"
#include "CompressorCore.h"
#include <cmath>
#include <cstring>

// Empress Compressor MkII control model: FET-style compression with selectable
// ratio, attack/release, parallel mix, a 500 Hz tilt EQ, and its selectable
// internal detector high-pass filter. The external sidechain jack and meters
// are hardware features and are not represented in this mono effect interface.
class EmpressCompressorMkII : public Effect {
public:
    void Init(float sample_rate) override {
        sample_rate_ = std::isfinite(sample_rate) && sample_rate >= 8000.0f
            ? sample_rate : 48000.0f;
        input_ = 0.82f;
        output_ = 0.88f;
        attack_ms_ = 12.0f;
        release_ms_ = 120.0f;
        ratio_mode_ = 1.0f;
        mix_ = 1.0f;
        tone_ = 1.0f;
        sidechain_filter_ = 1.0f;
        detector_low_ = 0.0f;
        tone_low_ = 0.0f;
        tone_coefficient_ = 1.0f - expf(-6.28318530718f * 500.0f / sample_rate_);
        UpdateDetectorCoefficient();
        core_.Init(sample_rate_, attack_ms_ * 0.001f, release_ms_ * 0.001f);
        UpdateTiming();
        // The interface-level loop feeds a lower normalized level than the
        // previous threshold allowed, leaving the ratio and timing controls
        // dormant at their defaults. Set the threshold for an instrument input.
        core_.SetThreshold(0.0015f);
    }

    float Process(float in) override {
        if (!std::isfinite(in)) in = 0.0f;
        in = Clamp(in, -8.0f, 8.0f);
        const float driven = Clamp(in * input_, -8.0f, 8.0f);
        const float detector_hz = sidechain_filter_ < 0.5f ? 0.0f
            : (sidechain_filter_ < 1.5f ? 120.0f : 240.0f);
        float detector = driven;
        if (detector_hz > 0.0f) {
            detector_low_ += detector_coefficient_ * (driven - detector_low_);
            detector = driven - detector_low_;
        } else {
            detector_low_ = driven;
        }

        const float compressed = driven * core_.Process(detector, Ratio()) * output_;
        const float parallel = driven * (1.0f - mix_) + compressed * mix_;
        tone_low_ += tone_coefficient_ * (parallel - tone_low_);
        const float tone_high = parallel - tone_low_;
        const float tilt = tone_ - 1.0f;
        const float shaped = tone_low_ * (1.0f - 0.30f * tilt)
                           + tone_high * (1.0f + 0.30f * tilt);
        return std::isfinite(shaped) ? Clamp(shaped, -8.0f, 8.0f) : 0.0f;
    }

    const char* GetName() const override { return "empress_compressor_mkii"; }
    EffectCategory GetCategory() const override { return EffectCategory::Dynamics; }

    void SetParam(const char* name, float value) override {
        if (!std::isfinite(value)) return;
        if (strcmp(name, "input") == 0) input_ = Clamp(value, 0.0f, 2.0f);
        else if (strcmp(name, "output") == 0) output_ = Clamp(value, 0.0f, 2.0f);
        else if (strcmp(name, "attack") == 0) { attack_ms_ = Clamp(value, 1.0f, 100.0f); UpdateTiming(); }
        else if (strcmp(name, "release") == 0) { release_ms_ = Clamp(value, 10.0f, 1000.0f); UpdateTiming(); }
        else if (strcmp(name, "ratio") == 0) ratio_mode_ = Clamp(roundf(value), 0.0f, 2.0f);
        else if (strcmp(name, "mix") == 0) mix_ = Clamp(value, 0.0f, 1.0f);
        else if (strcmp(name, "tone") == 0) tone_ = Clamp(roundf(value), 0.0f, 2.0f);
        else if (strcmp(name, "sidechain_filter") == 0) {
            sidechain_filter_ = Clamp(roundf(value), 0.0f, 2.0f);
            UpdateDetectorCoefficient();
        }
    }

    float GetParam(const char* name) override {
        if (strcmp(name, "input") == 0) return input_;
        if (strcmp(name, "output") == 0) return output_;
        if (strcmp(name, "attack") == 0) return attack_ms_;
        if (strcmp(name, "release") == 0) return release_ms_;
        if (strcmp(name, "ratio") == 0) return ratio_mode_;
        if (strcmp(name, "mix") == 0) return mix_;
        if (strcmp(name, "tone") == 0) return tone_;
        if (strcmp(name, "sidechain_filter") == 0) return sidechain_filter_;
        return 0.0f;
    }

    const char* GetParamList() const override {
        return "input,output,attack,release,ratio,mix,tone,sidechain_filter";
    }
    int GetParamCount() const override { return 8; }
    bool GetParamInfo(int index, EffectParamInfo& info) const override {
        switch (index) {
            case 0: info = {"input", "Input", "", "float", "linear", 0.0f, 2.0f, 0.82f, 0.01f, ""}; return true;
            case 1: info = {"output", "Output", "", "float", "linear", 0.0f, 2.0f, 0.88f, 0.01f, ""}; return true;
            case 2: info = {"attack", "Attack", "ms", "float", "log", 1.0f, 100.0f, 12.0f, 0.1f, ""}; return true;
            case 3: info = {"release", "Release", "ms", "float", "log", 10.0f, 1000.0f, 120.0f, 1.0f, ""}; return true;
            case 4: info = {"ratio", "Ratio", "", "enum", "linear", 0.0f, 2.0f, 1.0f, 1.0f, "2:1,4:1,10:1"}; return true;
            case 5: info = {"mix", "Mix", "", "float", "linear", 0.0f, 1.0f, 1.0f, 0.01f, ""}; return true;
            case 6: info = {"tone", "Tilt EQ", "", "enum", "linear", 0.0f, 2.0f, 1.0f, 1.0f, "Dark,Neutral,Bright"}; return true;
            case 7: info = {"sidechain_filter", "Sidechain HPF", "", "enum", "linear", 0.0f, 2.0f, 1.0f, 1.0f, "Off,120 Hz,240 Hz"}; return true;
            default: return false;
        }
    }

private:
    float Ratio() const {
        return ratio_mode_ < 0.5f ? 2.0f : (ratio_mode_ < 1.5f ? 4.0f : 10.0f);
    }

    void UpdateTiming() { core_.SetTiming(attack_ms_ * 0.001f, release_ms_ * 0.001f); }

    void UpdateDetectorCoefficient() {
        const float frequency = sidechain_filter_ < 0.5f ? 120.0f
            : (sidechain_filter_ < 1.5f ? 120.0f : 240.0f);
        detector_coefficient_ = 1.0f - expf(-6.28318530718f * frequency / sample_rate_);
    }

    float sample_rate_ = 48000.0f;
    float input_ = 0.82f, output_ = 0.88f, attack_ms_ = 12.0f, release_ms_ = 120.0f;
    float ratio_mode_ = 1.0f, mix_ = 1.0f, tone_ = 1.0f, sidechain_filter_ = 1.0f;
    float detector_low_ = 0.0f, detector_coefficient_ = 0.0f;
    float tone_low_ = 0.0f, tone_coefficient_ = 0.0f;
    CompressorCore core_;
};
