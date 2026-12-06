#pragma once

#include <cmath>
#include <cstdint>

#ifndef DSY_SDRAM_BSS
#define DSY_SDRAM_BSS
#endif

namespace lightweight_delay_storage {
static constexpr int MaxInstances = 32;
static constexpr int MaxBufferSize = 40000;
static int16_t buffer_pool[MaxInstances][MaxBufferSize] DSY_SDRAM_BSS;
static bool buffer_used[MaxInstances] = {};
}

template <int BufferSize>
class LightweightDelay {
public:
    LightweightDelay() { AcquireBuffer(); }
    ~LightweightDelay() { ReleaseBuffer(); }
    LightweightDelay(const LightweightDelay&) = delete;
    LightweightDelay& operator=(const LightweightDelay&) = delete;

    void Init(float sample_rate, float filter_alpha, bool saturate) {
        if (!buffer_) AcquireBuffer();
        sample_rate_ = sample_rate;
        filter_alpha_ = filter_alpha;
        saturate_ = saturate;
        write_index_ = 0;
        feedback_state_ = 0.0f;
        dc_input_ = 0.0f;
        dc_output_ = 0.0f;
        phase_ = 0.0f;
        for (int index = 0; index < BufferSize; ++index) buffer_[index] = 0;
        SnapParameters();
    }

    void SetTime(float seconds) { target_delay_samples_ = seconds * sample_rate_; }
    void SetFeedback(float feedback) { target_feedback_ = Clamp(feedback, 0.0f, 0.96f); }
    void SetMix(float mix) { target_mix_ = Clamp(mix, 0.0f, 1.0f); }
    void SetModulation(float depth_seconds, float rate_hz) {
        target_mod_depth_samples_ = depth_seconds * sample_rate_;
        mod_rate_hz_ = Clamp(rate_hz, 0.05f, 8.0f);
    }

    void SnapParameters() {
        delay_samples_ = target_delay_samples_;
        feedback_ = target_feedback_;
        mix_ = target_mix_;
        mod_depth_samples_ = target_mod_depth_samples_;
    }

    float Process(float input) {
        delay_samples_ += 0.002f * (target_delay_samples_ - delay_samples_);
        feedback_ += 0.002f * (target_feedback_ - feedback_);
        mix_ += 0.002f * (target_mix_ - mix_);
        mod_depth_samples_ += 0.002f * (target_mod_depth_samples_ - mod_depth_samples_);

        phase_ += mod_rate_hz_ / sample_rate_;
        if (phase_ >= 1.0f) phase_ -= 1.0f;
        float triangle = 1.0f - 4.0f * fabsf(phase_ - 0.5f);
        float delay = delay_samples_ + triangle * mod_depth_samples_;
        delay = Clamp(delay, 1.0f, static_cast<float>(BufferSize - 2));

        float wet = Read(delay);
        feedback_state_ += filter_alpha_ * (wet - feedback_state_);
        float highpassed = feedback_state_ - dc_input_ + 0.995f * dc_output_;
        dc_input_ = feedback_state_;
        dc_output_ = highpassed;

        float write = input + highpassed * feedback_;
        if (saturate_) write = SoftLimit(write);
        buffer_[write_index_] = FloatToSample(write);
        if (++write_index_ >= BufferSize) write_index_ = 0;

        return input + mix_ * (wet - input);
    }

private:
    static_assert(BufferSize <= lightweight_delay_storage::MaxBufferSize,
                  "Delay buffer exceeds shared SDRAM slot size");

    void AcquireBuffer() {
        for (int index = 0; index < lightweight_delay_storage::MaxInstances; ++index) {
            if (!lightweight_delay_storage::buffer_used[index]) {
                lightweight_delay_storage::buffer_used[index] = true;
                buffer_slot_ = index;
                buffer_ = lightweight_delay_storage::buffer_pool[index];
                return;
            }
        }
    }

    void ReleaseBuffer() {
        if (buffer_slot_ >= 0) lightweight_delay_storage::buffer_used[buffer_slot_] = false;
        buffer_slot_ = -1;
        buffer_ = nullptr;
    }

    static float Clamp(float value, float minimum, float maximum) {
        if (value < minimum) return minimum;
        if (value > maximum) return maximum;
        return value;
    }

    static float SoftLimit(float value) {
        value = Clamp(value, -1.5f, 1.5f);
        return value - 0.12f * value * value * value;
    }

    static int16_t FloatToSample(float value) {
        value = Clamp(value, -0.999969f, 0.999969f);
        return static_cast<int16_t>(value * 32767.0f);
    }

    float Read(float delay_samples) const {
        float position = static_cast<float>(write_index_) - delay_samples;
        while (position < 0.0f) position += static_cast<float>(BufferSize);
        int index_a = static_cast<int>(position);
        int index_b = index_a + 1;
        if (index_b >= BufferSize) index_b = 0;
        float fraction = position - static_cast<float>(index_a);
        float a = static_cast<float>(buffer_[index_a]) / 32768.0f;
        float b = static_cast<float>(buffer_[index_b]) / 32768.0f;
        return a + fraction * (b - a);
    }

    int16_t* buffer_ = nullptr;
    int buffer_slot_ = -1;
    float sample_rate_ = 48000.0f;
    float target_delay_samples_ = 12000.0f;
    float delay_samples_ = 12000.0f;
    float target_feedback_ = 0.35f;
    float feedback_ = 0.35f;
    float target_mix_ = 0.35f;
    float mix_ = 0.35f;
    float target_mod_depth_samples_ = 0.0f;
    float mod_depth_samples_ = 0.0f;
    float mod_rate_hz_ = 0.3f;
    float filter_alpha_ = 1.0f;
    float feedback_state_ = 0.0f;
    float dc_input_ = 0.0f;
    float dc_output_ = 0.0f;
    float phase_ = 0.0f;
    int write_index_ = 0;
    bool saturate_ = false;
};
