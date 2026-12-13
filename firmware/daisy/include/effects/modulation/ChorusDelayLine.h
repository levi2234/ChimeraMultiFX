#pragma once

#include <cmath>

#ifndef DSY_SDRAM_BSS
#define DSY_SDRAM_BSS
#endif

// Chorus lines share SDRAM storage rather than placing several kilobytes of
// delay state in every effect object. One line is allocated per live effect.
namespace chorus_delay_storage {
static constexpr int kMaxInstances = 32;
static constexpr int kBufferSamples = 2048;
static float buffers[kMaxInstances][kBufferSamples] DSY_SDRAM_BSS;
static bool used[kMaxInstances] = {};
}

class ChorusDelayLine {
public:
    ChorusDelayLine() { Acquire(); }
    ~ChorusDelayLine() { Release(); }
    ChorusDelayLine(const ChorusDelayLine&) = delete;
    ChorusDelayLine& operator=(const ChorusDelayLine&) = delete;

    void Init() {
        write_index_ = 0;
        if (buffer_ == nullptr) return;
        for (int index = 0; index < chorus_delay_storage::kBufferSamples; ++index)
            buffer_[index] = 0.0f;
    }

    float Read(float delay_samples) const {
        if (buffer_ == nullptr) return 0.0f;
        if (!std::isfinite(delay_samples)) delay_samples = 1.0f;
        delay_samples = Clamp(delay_samples, 1.0f,
                              static_cast<float>(chorus_delay_storage::kBufferSamples - 2));

        float position = static_cast<float>(write_index_) - delay_samples;
        if (position < 0.0f) position += chorus_delay_storage::kBufferSamples;
        const int first = static_cast<int>(position);
        int second = first + 1;
        if (second >= chorus_delay_storage::kBufferSamples) second = 0;
        const float fraction = position - static_cast<float>(first);
        const float a = buffer_[first];
        const float b = buffer_[second];
        const float output = a + fraction * (b - a);
        return std::isfinite(output) ? output : 0.0f;
    }

    void Write(float input) {
        if (buffer_ == nullptr) return;
        if (!std::isfinite(input)) input = 0.0f;
        buffer_[write_index_] = Clamp(input, -8.0f, 8.0f);
        if (++write_index_ >= chorus_delay_storage::kBufferSamples) write_index_ = 0;
    }

private:
    static float Clamp(float value, float minimum, float maximum) {
        if (value < minimum) return minimum;
        if (value > maximum) return maximum;
        return value;
    }

    void Acquire() {
        for (int index = 0; index < chorus_delay_storage::kMaxInstances; ++index) {
            if (chorus_delay_storage::used[index]) continue;
            chorus_delay_storage::used[index] = true;
            slot_ = index;
            buffer_ = chorus_delay_storage::buffers[index];
            return;
        }
    }

    void Release() {
        if (slot_ >= 0) chorus_delay_storage::used[slot_] = false;
        slot_ = -1;
        buffer_ = nullptr;
    }

    float* buffer_ = nullptr;
    int slot_ = -1;
    int write_index_ = 0;
};
