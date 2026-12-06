#pragma once

#include <cmath>

#ifndef DSY_SDRAM_BSS
#define DSY_SDRAM_BSS
#endif

class LightweightOctaver {
public:
    LightweightOctaver() { AcquireBuffer(); }
    ~LightweightOctaver() { ReleaseBuffer(); }
    LightweightOctaver(const LightweightOctaver&) = delete;
    LightweightOctaver& operator=(const LightweightOctaver&) = delete;

    void Init(float sample_rate) {
        if (!buffer_) AcquireBuffer();
        sample_rate_ = sample_rate;
        write_index_ = 0;
        up_phase_ = 0.0f;
        sub_phase_ = 0.0f;
        sub2_phase_ = 0.0f;
        up_filter_ = 0.0f;
        sub_filter_ = 0.0f;
        sub2_filter_ = 0.0f;
        for (int index = 0; index < BufferSize; ++index) buffer_[index] = 0.0f;
        SnapParameters();
    }

    void SetLevels(float dry, float up, float sub, float sub2) {
        target_dry_ = Clamp(dry, 0.0f, 1.0f);
        target_up_ = Clamp(up, 0.0f, 1.0f);
        target_sub_ = Clamp(sub, 0.0f, 1.0f);
        target_sub2_ = Clamp(sub2, 0.0f, 1.0f);
    }

    void SnapParameters() {
        dry_ = target_dry_;
        up_ = target_up_;
        sub_ = target_sub_;
        sub2_ = target_sub2_;
    }

    float Process(float input) {
        dry_ += 0.002f * (target_dry_ - dry_);
        up_ += 0.002f * (target_up_ - up_);
        sub_ += 0.002f * (target_sub_ - sub_);
        sub2_ += 0.002f * (target_sub2_ - sub2_);

        buffer_[write_index_] = input;
        if (++write_index_ >= BufferSize) write_index_ = 0;

        float up_voice = ReadVoice(up_phase_, 2.0f);
        float sub_voice = ReadVoice(sub_phase_, 0.5f);
        float sub2_voice = ReadVoice(sub2_phase_, 0.25f);
        up_filter_ += 0.62f * (up_voice - up_filter_);
        sub_filter_ += 0.22f * (sub_voice - sub_filter_);
        sub2_filter_ += 0.12f * (sub2_voice - sub2_filter_);

        float output = dry_ * input + up_ * up_filter_ + sub_ * sub_filter_ + sub2_ * sub2_filter_;
        return SoftLimit(output);
    }

private:
    static constexpr int BufferSize = 2048;
    static constexpr int MaxInstances = 32;
    static float buffer_pool_[MaxInstances][BufferSize] DSY_SDRAM_BSS;
    static bool buffer_used_[MaxInstances];

    void AcquireBuffer() {
        for (int index = 0; index < MaxInstances; ++index) {
            if (!buffer_used_[index]) {
                buffer_used_[index] = true;
                buffer_slot_ = index;
                buffer_ = buffer_pool_[index];
                return;
            }
        }
    }

    void ReleaseBuffer() {
        if (buffer_slot_ >= 0) buffer_used_[buffer_slot_] = false;
        buffer_slot_ = -1;
        buffer_ = nullptr;
    }
    static constexpr float WindowSamples = 1024.0f;
    static constexpr float MinimumDelay = 24.0f;

    static float Clamp(float value, float minimum, float maximum) {
        if (value < minimum) return minimum;
        if (value > maximum) return maximum;
        return value;
    }

    static float SoftLimit(float value) {
        float magnitude = fabsf(value);
        if (magnitude <= 0.9f) return value;
        float limited = 0.9f + (magnitude - 0.9f) / (1.0f + magnitude - 0.9f);
        return value < 0.0f ? -limited : limited;
    }

    float ReadVoice(float& phase, float ratio) {
        phase += (1.0f - ratio) / WindowSamples;
        if (phase >= 1.0f) phase -= 1.0f;
        if (phase < 0.0f) phase += 1.0f;

        float second_phase = phase + 0.5f;
        if (second_phase >= 1.0f) second_phase -= 1.0f;
        float first_weight = 1.0f - fabsf(2.0f * phase - 1.0f);
        float first = Read(MinimumDelay + phase * WindowSamples);
        float second = Read(MinimumDelay + second_phase * WindowSamples);
        return first * first_weight + second * (1.0f - first_weight);
    }

    float Read(float delay_samples) const {
        float position = static_cast<float>(write_index_) - delay_samples;
        while (position < 0.0f) position += static_cast<float>(BufferSize);
        int index_a = static_cast<int>(position);
        int index_b = index_a + 1;
        if (index_b >= BufferSize) index_b = 0;
        float fraction = position - static_cast<float>(index_a);
        return buffer_[index_a] + fraction * (buffer_[index_b] - buffer_[index_a]);
    }

    float* buffer_ = nullptr;
    int buffer_slot_ = -1;
    float sample_rate_ = 48000.0f;
    float up_phase_ = 0.0f;
    float sub_phase_ = 0.0f;
    float sub2_phase_ = 0.0f;
    float up_filter_ = 0.0f;
    float sub_filter_ = 0.0f;
    float sub2_filter_ = 0.0f;
    float target_dry_ = 0.55f;
    float target_up_ = 0.0f;
    float target_sub_ = 0.45f;
    float target_sub2_ = 0.0f;
    float dry_ = 0.55f;
    float up_ = 0.0f;
    float sub_ = 0.45f;
    float sub2_ = 0.0f;
    int write_index_ = 0;
};

float LightweightOctaver::buffer_pool_[LightweightOctaver::MaxInstances][LightweightOctaver::BufferSize] DSY_SDRAM_BSS;
bool LightweightOctaver::buffer_used_[LightweightOctaver::MaxInstances] = {};
