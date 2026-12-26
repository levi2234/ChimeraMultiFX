#pragma once

#include "Effect.h"
#include <cmath>
#include <cstring>

// Expression-controlled feedback hold. Toe reduces new input, raises loop
// feedback close to unity, and blends into a diffused sustained tail.
class FreezeBloom : public Effect {
public:
    void Init(float sample_rate) override {
        sample_rate_ = sample_rate > 1000.0f ? sample_rate : 48000.0f;
        freeze_ = smoothed_freeze_ = 0.0f;
        bloom_ = smoothed_bloom_ = 0.62f;
        level_ = smoothed_level_ = 1.0f;
        memset(delay_, 0, sizeof(delay_));
        memset(diffuser_, 0, sizeof(diffuser_));
        delay_index_ = diffuser_index_ = 0;
        feedback_tone_ = 0.0f;
        smooth_coefficient_ = 1.0f - expf(-1.0f / (0.035f * sample_rate_));
        update_counter_ = 0;
        UpdateCoefficients();
    }

    float Process(float input) override {
        if (!std::isfinite(input)) input = 0.0f;
        input = Clamp(input, -8.0f, 8.0f);
        smoothed_freeze_ += smooth_coefficient_ * (freeze_ - smoothed_freeze_);
        smoothed_bloom_ += smooth_coefficient_ * (bloom_ - smoothed_bloom_);
        smoothed_level_ += smooth_coefficient_ * (level_ - smoothed_level_);
        if (++update_counter_ >= 8) {
            update_counter_ = 0;
            UpdateCoefficients();
        }

        const float delayed = delay_[delay_index_];
        feedback_tone_ += damping_coefficient_ * (delayed - feedback_tone_);
        const float diffused_delay = diffuser_[diffuser_index_];
        const float diffused = diffused_delay - allpass_coefficient_ * feedback_tone_;
        diffuser_[diffuser_index_] = feedback_tone_ + allpass_coefficient_ * diffused;

        const float input_gain = 1.0f - 0.97f * smoothed_freeze_;
        const float feedback = 0.55f + 0.4485f * smoothed_freeze_;
        const float loop_input = input * input_gain + diffused * feedback;
        delay_[delay_index_] = loop_input / (1.0f + 0.08f * fabsf(loop_input));
        Advance(delay_index_, DelayLength);
        Advance(diffuser_index_, DiffuserLength);

        const float dry_gain = 1.0f - 0.85f * smoothed_freeze_;
        const float wet_gain = 0.16f + 0.72f * smoothed_freeze_;
        return (dry_gain * input + wet_gain * diffused) * smoothed_level_;
    }

    const char* GetName() const override { return "freeze_bloom"; }
    EffectCategory GetCategory() const override { return EffectCategory::Time; }

    void SetParam(const char* name, float value) override {
        if (!name || !std::isfinite(value)) return;
        if (strcmp(name, "freeze") == 0) freeze_ = Clamp(value, 0.0f, 1.0f);
        else if (strcmp(name, "bloom") == 0) bloom_ = Clamp(value, 0.0f, 1.0f);
        else if (strcmp(name, "level") == 0) level_ = Clamp(value, 0.0f, 2.0f);
    }

    float GetParam(const char* name) override {
        if (!name) return 0.0f;
        if (strcmp(name, "freeze") == 0) return freeze_;
        if (strcmp(name, "bloom") == 0) return bloom_;
        if (strcmp(name, "level") == 0) return level_;
        return 0.0f;
    }

    const char* GetParamList() const override { return "freeze,bloom,level"; }
    int GetParamCount() const override { return 3; }
    bool GetParamInfo(int index, EffectParamInfo& info) const override {
        switch (index) {
            case 0: info = {"freeze", "Freeze", "", "float", "linear", 0.0f, 1.0f, 0.0f, 0.001f}; return true;
            case 1: info = {"bloom", "Bloom", "", "float", "linear", 0.0f, 1.0f, 0.62f, 0.01f}; return true;
            case 2: info = {"level", "Level", "", "float", "linear", 0.0f, 2.0f, 1.0f, 0.01f}; return true;
            default: return false;
        }
    }

private:
    static constexpr int DelayLength = 2048;
    static constexpr int DiffuserLength = 257;

    static void Advance(int& index, int length) {
        if (++index >= length) index = 0;
    }

    void UpdateCoefficients() {
        constexpr float pi = 3.14159265358979323846f;
        const float cutoff = 2600.0f + 7000.0f * (1.0f - smoothed_bloom_);
        damping_coefficient_ = 1.0f - expf(-2.0f * pi * cutoff / sample_rate_);
        allpass_coefficient_ = 0.25f + 0.55f * smoothed_bloom_;
    }

    float sample_rate_ = 48000.0f;
    float freeze_ = 0.0f;
    float smoothed_freeze_ = 0.0f;
    float bloom_ = 0.62f;
    float smoothed_bloom_ = 0.62f;
    float level_ = 1.0f;
    float smoothed_level_ = 1.0f;
    float smooth_coefficient_ = 0.01f;
    float damping_coefficient_ = 0.2f;
    float allpass_coefficient_ = 0.6f;
    float delay_[DelayLength] = {};
    float diffuser_[DiffuserLength] = {};
    float feedback_tone_ = 0.0f;
    int delay_index_ = 0;
    int diffuser_index_ = 0;
    int update_counter_ = 0;
};
