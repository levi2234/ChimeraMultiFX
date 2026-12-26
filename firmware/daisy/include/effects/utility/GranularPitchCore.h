#pragma once

#include <cmath>
#include <cstring>

// Small dual-head delay-line pitch core shared by the Whammy-style sweep and
// tape brake. Crossfaded Hann grains avoid discontinuous buffer read jumps.
class GranularPitchCore {
public:
    static constexpr int BufferSize = 2048;

    void Init() {
        memset(buffer_, 0, sizeof(buffer_));
        write_index_ = 0;
        phase_ = 0.0f;
    }

    float Process(float input, float ratio) {
        if (!std::isfinite(input)) input = 0.0f;
        input = input < -8.0f ? -8.0f : (input > 8.0f ? 8.0f : input);
        if (!std::isfinite(ratio)) ratio = 1.0f;
        ratio = ratio < 0.025f ? 0.025f : (ratio > 2.0f ? 2.0f : ratio);
        buffer_[write_index_] = input;

        const float deviation = fabsf(1.0f - ratio);
        if (deviation < 0.0005f) {
            AdvanceWrite();
            return input;
        }

        phase_ += deviation / kDelayRange;
        if (phase_ >= 1.0f) phase_ -= floorf(phase_);
        const float phase_a = phase_;
        float phase_b = phase_a + 0.5f;
        if (phase_b >= 1.0f) phase_b -= 1.0f;

        const bool rising_delay = ratio < 1.0f;
        const float delay_a = kMinimumDelay + (rising_delay ? phase_a : 1.0f - phase_a) * kDelayRange;
        const float delay_b = kMinimumDelay + (rising_delay ? phase_b : 1.0f - phase_b) * kDelayRange;
        const float window_a = 0.5f - 0.5f * cosf(kTwoPi * phase_a);
        const float window_b = 0.5f - 0.5f * cosf(kTwoPi * phase_b);
        const float shifted = ReadDelay(delay_a) * window_a + ReadDelay(delay_b) * window_b;
        const float mix = deviation * 2.0f < 1.0f ? deviation * 2.0f : 1.0f;
        AdvanceWrite();
        return input * (1.0f - mix) + shifted * mix;
    }

private:
    static constexpr float kTwoPi = 6.2831853071795864769f;
    static constexpr float kMinimumDelay = 40.0f;
    static constexpr float kDelayRange = 960.0f;

    float ReadDelay(float delay) const {
        float read_position = static_cast<float>(write_index_) - delay;
        while (read_position < 0.0f) read_position += BufferSize;
        while (read_position >= BufferSize) read_position -= BufferSize;
        const int index = static_cast<int>(read_position);
        const int next = index + 1 == BufferSize ? 0 : index + 1;
        const float fraction = read_position - static_cast<float>(index);
        return buffer_[index] + fraction * (buffer_[next] - buffer_[index]);
    }

    void AdvanceWrite() {
        if (++write_index_ >= BufferSize) write_index_ = 0;
    }

    float buffer_[BufferSize] = {};
    int write_index_ = 0;
    float phase_ = 0.0f;
};
