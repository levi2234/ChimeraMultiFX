#pragma once

#include "Effect.h"
#include "BoostModelUtils.h"
#include <cmath>
#include <cstring>

// Circuit-inspired TC Electronic Spark Booster (full-size). The published
// Arsonist trace shows OPA2134 gain stages, a six-diode clipping branch, and
// active bass/treble EQ. This model uses bounded diode-like curvature and
// efficient split-band shelving; Fat/Mid/Clean select the broad voicing rather
// than pretending to reproduce undocumented part-level switch interactions.
class TCSparkBooster : public Effect {
public:
    void Init(float sample_rate) override {
        sample_rate_ = sample_rate > 1000.0f ? sample_rate : 48000.0f;
        gain_ = 0.20f;
        level_ = 0.57f;
        bass_ = treble_ = 0.50f;
        mode_ = 0.0f;
        gain_smooth_ = gain_target_ = 1.0f + 7.0f * gain_ * gain_;
        level_smooth_ = level_target_ = LevelGain(level_);
        bass_smooth_ = bass_;
        treble_smooth_ = treble_;
        mode_smooth_ = mode_;
        low_state_ = mid_low_state_ = mid_high_state_ = high_state_ = 0.0f;
        low_coeff_ = BoostModel::Coeff(180.0f, sample_rate_);
        mid_low_coeff_ = BoostModel::Coeff(650.0f, sample_rate_);
        mid_high_coeff_ = BoostModel::Coeff(1800.0f, sample_rate_);
        high_coeff_ = BoostModel::Coeff(2600.0f, sample_rate_);
        smooth_coeff_ = BoostModel::Coeff(26.0f, sample_rate_);
    }

    float Process(float input) override {
        if (!std::isfinite(input)) input = 0.0f;
        input = Clamp(input, -8.0f, 8.0f);
        gain_smooth_ += smooth_coeff_ * (gain_target_ - gain_smooth_);
        level_smooth_ += smooth_coeff_ * (level_target_ - level_smooth_);
        bass_smooth_ += smooth_coeff_ * (bass_ - bass_smooth_);
        treble_smooth_ += smooth_coeff_ * (treble_ - treble_smooth_);
        mode_smooth_ += smooth_coeff_ * (mode_ - mode_smooth_);

        const float mode = mode_smooth_;
        const float driven = input * gain_smooth_;
        const float knee = mode < 0.5f ? 1.28f : 0.92f;
        const float clipped = BoostModel::SoftClip(driven, knee, knee, mode < 0.5f ? 0.45f : 1.15f);

        low_state_ += low_coeff_ * (clipped - low_state_);
        mid_low_state_ += mid_low_coeff_ * (clipped - mid_low_state_);
        mid_high_state_ += mid_high_coeff_ * (clipped - mid_high_state_);
        high_state_ += high_coeff_ * (clipped - high_state_);
        const float low = low_state_;
        const float mid = mid_high_state_ - mid_low_state_;
        const float high = clipped - high_state_;
        const float bass_db = (bass_smooth_ - 0.5f) * 18.0f + (mode > 0.5f && mode < 1.5f ? 4.0f : 0.0f);
        const float treble_db = (treble_smooth_ - 0.5f) * 18.0f - (mode > 0.5f && mode < 1.5f ? 1.5f : 0.0f);
        const float mid_lift = mode > 1.5f ? 0.58f : 0.0f;
        const float voiced = low * BoostModel::DbToLinear(bass_db)
            + mid * (1.0f + mid_lift) + high * BoostModel::DbToLinear(treble_db);
        return Clamp(voiced * level_smooth_, -2.0f, 2.0f);
    }

    const char* GetName() const override { return "tc_spark_booster"; }
    EffectCategory GetCategory() const override { return EffectCategory::Distortion; }
    void SetParam(const char* name, float value) override {
        if (!std::isfinite(value)) return;
        if (strcmp(name, "gain") == 0) {
            gain_ = Clamp(value, 0.0f, 1.0f);
            gain_target_ = 1.0f + 7.0f * gain_ * gain_;
        } else if (strcmp(name, "level") == 0) {
            level_ = Clamp(value, 0.0f, 1.0f);
            level_target_ = LevelGain(level_);
        } else if (strcmp(name, "bass") == 0) bass_ = Clamp(value, 0.0f, 1.0f);
        else if (strcmp(name, "treble") == 0) treble_ = Clamp(value, 0.0f, 1.0f);
        else if (strcmp(name, "mode") == 0) mode_ = Clamp(value, 0.0f, 2.0f);
    }
    float GetParam(const char* name) override {
        if (strcmp(name, "gain") == 0) return gain_;
        if (strcmp(name, "level") == 0) return level_;
        if (strcmp(name, "bass") == 0) return bass_;
        if (strcmp(name, "treble") == 0) return treble_;
        if (strcmp(name, "mode") == 0) return mode_;
        return 0.0f;
    }
    const char* GetParamList() const override { return "gain,level,bass,treble,mode"; }
    int GetParamCount() const override { return 5; }
    bool GetParamInfo(int index, EffectParamInfo& info) const override {
        switch (index) {
            case 0: info = {"gain", "Gain", "", "float", "linear", 0.0f, 1.0f, 0.20f, 0.01f}; return true;
            case 1: info = {"level", "Level", "", "float", "linear", 0.0f, 1.0f, 0.57f, 0.01f}; return true;
            case 2: info = {"bass", "Bass", "", "float", "linear", 0.0f, 1.0f, 0.50f, 0.01f}; return true;
            case 3: info = {"treble", "Treble", "", "float", "linear", 0.0f, 1.0f, 0.50f, 0.01f}; return true;
            case 4: info = {"mode", "Mode", "", "enum", "linear", 0.0f, 2.0f, 0.0f, 1.0f, "Clean,Fat,Mid"}; return true;
            default: return false;
        }
    }

private:
    static float LevelGain(float value) { return 0.20f + 2.50f * value * value; }

    float sample_rate_ = 48000.0f;
    float gain_ = 0.20f, level_ = 0.57f, bass_ = 0.50f, treble_ = 0.50f, mode_ = 0.0f;
    float gain_target_ = 1.28f, gain_smooth_ = 1.28f, level_target_ = 1.01f, level_smooth_ = 1.01f;
    float bass_smooth_ = 0.50f, treble_smooth_ = 0.50f, mode_smooth_ = 0.0f;
    float low_state_ = 0.0f, mid_low_state_ = 0.0f, mid_high_state_ = 0.0f, high_state_ = 0.0f;
    float low_coeff_ = 0.023f, mid_low_coeff_ = 0.082f, mid_high_coeff_ = 0.21f, high_coeff_ = 0.29f;
    float smooth_coeff_ = 0.003f;
};
