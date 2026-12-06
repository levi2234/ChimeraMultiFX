#pragma once

#include <cstddef>
#include <cstdint>

class TempoClock {
public:
    static constexpr float kDefaultBpm = 120.0f;
    static constexpr float kMinBpm = 30.0f;
    static constexpr float kMaxBpm = 300.0f;
    static constexpr uint32_t kTapTimeoutMs = 2000;

    void Init(float sample_rate, float bpm = kDefaultBpm) {
        sample_rate_ = sample_rate > 0.0f ? sample_rate : 48000.0f;
        bpm_ = ClampBpm(bpm);
        phase_samples_ = 0.0f;
        beat_count_ = 0;
        last_tap_ms_ = 0;
        interval_count_ = 0;
        interval_write_ = 0;
        tap_count_ = 0;
    }

    void Advance(size_t samples) {
        const float samples_per_beat = SamplesPerBeat();
        if (samples_per_beat <= 0.0f) return;

        float phase = phase_samples_ + static_cast<float>(samples);
        while (phase >= samples_per_beat) {
            phase -= samples_per_beat;
            ++beat_count_;
        }
        phase_samples_ = phase;
    }

    void SetBpm(float bpm) {
        bpm_ = ClampBpm(bpm);
        last_tap_ms_ = 0;
        interval_count_ = 0;
        interval_write_ = 0;
        tap_count_ = 0;
    }

    bool Tap(uint32_t now_ms) {
        phase_samples_ = 0.0f;
        const uint32_t interval = now_ms - last_tap_ms_;
        last_tap_ms_ = now_ms;

        if (tap_count_ == 0 || interval < MinIntervalMs() || interval > kTapTimeoutMs) {
            interval_count_ = 0;
            interval_write_ = 0;
            tap_count_ = 1;
            return false;
        }

        intervals_ms_[interval_write_] = interval;
        interval_write_ = (interval_write_ + 1) % kIntervalHistory;
        if (interval_count_ < kIntervalHistory) ++interval_count_;
        if (tap_count_ < 0xff) ++tap_count_;

        uint32_t total = 0;
        for (uint8_t i = 0; i < interval_count_; ++i) total += intervals_ms_[i];
        const float average_ms = static_cast<float>(total) / interval_count_;
        bpm_ = ClampBpm(60000.0f / average_ms);
        return true;
    }

    float Bpm() const { return bpm_; }
    float SamplesPerBeat() const { return sample_rate_ * 60.0f / bpm_; }
    float BeatDurationSeconds() const { return 60.0f / bpm_; }
    float SubdivisionSamples(float beats) const { return SamplesPerBeat() * beats; }
    float BeatPhase() const {
        const float samples_per_beat = SamplesPerBeat();
        return samples_per_beat > 0.0f ? phase_samples_ / samples_per_beat : 0.0f;
    }
    uint32_t BeatCount() const { return beat_count_; }
    uint8_t TapCount() const { return tap_count_; }

private:
    static constexpr uint8_t kIntervalHistory = 4;

    static float ClampBpm(float bpm) {
        if (bpm < kMinBpm) return kMinBpm;
        if (bpm > kMaxBpm) return kMaxBpm;
        return bpm;
    }

    static constexpr uint32_t MinIntervalMs() {
        return static_cast<uint32_t>(60000.0f / kMaxBpm);
    }

    float sample_rate_ = 48000.0f;
    volatile float bpm_ = kDefaultBpm;
    volatile float phase_samples_ = 0.0f;
    volatile uint32_t beat_count_ = 0;
    uint32_t last_tap_ms_ = 0;
    uint32_t intervals_ms_[kIntervalHistory] = {};
    uint8_t interval_count_ = 0;
    uint8_t interval_write_ = 0;
    uint8_t tap_count_ = 0;
};
