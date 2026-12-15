#pragma once

#include "Effect.h"
#include <cmath>
#include <cstring>

// Static volume control with a short lookahead peak limiter. The control can
// boost up to 2x; the limiter only reduces gain when peaks would exceed -0.18
// dBFS, avoiding hard clipping while keeping the transfer linear below ceiling.
class VolumePedal : public Effect {
public:
    void Init(float sample_rate) override {
        const float safe_sample_rate =
            std::isfinite(sample_rate) && sample_rate >= 8000.0f
                ? sample_rate
                : 48000.0f;

        level_ = 100.0f;
        level_smoothed_ = 100.0f;
        level_smoothing_coeff_ =
            1.0f - expf(-1.0f / (safe_sample_rate * 0.01f));
        limiter_release_coeff_ =
            1.0f - expf(-1.0f / (safe_sample_rate * 0.06f));
        lookahead_samples_ = ClampInt(
            static_cast<int>(safe_sample_rate * 0.001f + 0.5f),
            1,
            kMaxLookaheadSamples);

        memset(delay_, 0, sizeof(delay_));
        write_index_ = 0;
        limiter_gain_ = 1.0f;
    }

    float Process(float in) override {
        if (!std::isfinite(in)) in = 0.0f;

        level_smoothed_ += level_smoothing_coeff_ * (level_ - level_smoothed_);
        // Internal audio is normally normalized. Bound exceptional values so
        // multiplying by 2x cannot overflow the lookahead buffer.
        const float boosted = Clamp(in, -8.0f, 8.0f) * (level_smoothed_ * 0.01f);
        delay_[write_index_] = boosted;

        // Inspect the delayed sample and the next 1 ms of audio. This lets the
        // gain fall before a peak reaches the output, with constant latency.
        float peak = 0.0f;
        int scan_index = write_index_;
        for (int sample = 0; sample <= lookahead_samples_; ++sample) {
            const float magnitude = fabsf(delay_[scan_index]);
            if (magnitude > peak) peak = magnitude;
            scan_index = (scan_index == 0) ? kMaxLookaheadSamples : scan_index - 1;
        }

        int read_index = write_index_ - lookahead_samples_;
        if (read_index < 0) read_index += kDelayBufferSize;
        const float delayed = delay_[read_index];

        const float target_gain = peak > kLimiterCeiling
            ? kLimiterCeiling / peak
            : 1.0f;
        if (target_gain < limiter_gain_) {
            // Immediate lookahead attack guarantees the output stays below
            // the ceiling. Gain recovers gradually to avoid pumping clicks.
            limiter_gain_ = target_gain;
        } else {
            limiter_gain_ += limiter_release_coeff_ * (target_gain - limiter_gain_);
        }

        const float output = delayed * limiter_gain_;
        ++write_index_;
        if (write_index_ >= kDelayBufferSize) write_index_ = 0;
        return std::isfinite(output) ? output : 0.0f;
    }

    const char* GetName() const override { return "volume_pedal"; }
    EffectCategory GetCategory() const override { return EffectCategory::Utility; }

    void SetParam(const char* name, float value) override {
        if (strcmp(name, "level") == 0 && std::isfinite(value)) {
            level_ = Clamp(value, 0.0f, 200.0f);
        }
    }

    float GetParam(const char* name) override {
        return strcmp(name, "level") == 0 ? level_ : 0.0f;
    }

    const char* GetParamList() const override { return "level"; }
    int GetParamCount() const override { return 1; }

    bool GetParamInfo(int index, EffectParamInfo& info) const override {
        if (index != 0) return false;
        info = {"level", "Volume", "%", "float", "linear", 0.0f, 200.0f, 100.0f, 1.0f, ""};
        return true;
    }

private:
    enum {
        kMaxLookaheadSamples = 96, // 1 ms at up to 96 kHz
        kDelayBufferSize = kMaxLookaheadSamples + 1,
    };
    static constexpr float kLimiterCeiling = 0.98f;

    float level_ = 100.0f;
    float level_smoothed_ = 100.0f;
    float level_smoothing_coeff_ = 1.0f;
    float limiter_release_coeff_ = 1.0f;
    float limiter_gain_ = 1.0f;
    float delay_[kDelayBufferSize] = {};
    int lookahead_samples_ = 48;
    int write_index_ = 0;
};
