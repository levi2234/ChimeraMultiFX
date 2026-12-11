#pragma once

#include "../../../Effect.h"
#include <cmath>
#include <cstring>

class Tuner : public Effect {
public:
    void Init(float sample_rate) override {
        sample_rate_ = sample_rate;
        write_index_ = 0;
        decimation_count_ = 0;
        decimation_sum_ = 0.0f;
        samples_since_analysis_ = 0;
        samples_collected_ = 0;
        input_rms_ = 0.0f;
        notch_input_1_ = 0.0f;
        notch_input_2_ = 0.0f;
        notch_output_1_ = 0.0f;
        notch_output_2_ = 0.0f;
        const float notch_radians = 2.0f * 3.14159265358979323846f * kHumFrequency
                      / (sample_rate_ / static_cast<float>(kDecimation));
        const float notch_alpha = std::sin(notch_radians) / (2.0f * kHumNotchQ);
        const float normalization = 1.0f / (1.0f + notch_alpha);
        notch_b0_ = normalization;
        notch_b1_ = -2.0f * std::cos(notch_radians) * normalization;
        notch_b2_ = normalization;
        notch_a1_ = notch_b1_;
        notch_a2_ = (1.0f - notch_alpha) * normalization;
        ResetTracking();
        std::memset(buffer_, 0, sizeof(buffer_));
    }

    float Process(float input) override {
        decimation_sum_ += input;
        if (++decimation_count_ == kDecimation) {
            const float decimated = decimation_sum_ / static_cast<float>(kDecimation);
            const float filtered = notch_b0_ * decimated
                                 + notch_b1_ * notch_input_1_
                                 + notch_b2_ * notch_input_2_
                                 - notch_a1_ * notch_output_1_
                                 - notch_a2_ * notch_output_2_;
            notch_input_2_ = notch_input_1_;
            notch_input_1_ = decimated;
            notch_output_2_ = notch_output_1_;
            notch_output_1_ = filtered;
            buffer_[write_index_] = filtered;
            write_index_ = (write_index_ + 1) % kFrameSize;
            decimation_count_ = 0;
            decimation_sum_ = 0.0f;
            if (samples_collected_ < kFrameSize) ++samples_collected_;
            if (++samples_since_analysis_ >= kHopSize && samples_collected_ >= kFrameSize) {
                samples_since_analysis_ = 0;
                Analyze();
            }
        }
        return mute_ ? 0.0f : input;
    }

    const char* GetName() const override { return "Tuner"; }
    EffectCategory GetCategory() const override { return EffectCategory::Dynamics; }

    void SetParam(const char* name, float value) override {
        if (std::strcmp(name, "mute") == 0) mute_ = value >= 0.5f;
        else if (std::strcmp(name, "reference") == 0) reference_hz_ = Clamp(value, 420.0f, 460.0f);
    }

    float GetParam(const char* name) override {
        if (std::strcmp(name, "mute") == 0) return mute_ ? 1.0f : 0.0f;
        if (std::strcmp(name, "reference") == 0) return reference_hz_;
        return 0.0f;
    }

    const char* GetParamList() const override { return "mute,reference"; }
    int GetParamCount() const override { return 2; }

    bool GetParamInfo(int index, EffectParamInfo& info) const override {
        static const EffectParamInfo params[] = {
            {"mute", "Mute", "", "toggle", "linear", 0.0f, 1.0f, 1.0f, 1.0f, ""},
            {"reference", "A4 Reference", "Hz", "continuous", "linear", 420.0f, 460.0f, 440.0f, 1.0f, ""},
        };
        if (index < 0 || index >= 2) return false;
        info = params[index];
        return true;
    }

    bool GetTelemetry(EffectTelemetry& telemetry) const override {
        telemetry = telemetry_;
        telemetry.input_rms = input_rms_;
        return true;
    }

private:
    static constexpr int kDecimation = 4;
    static constexpr int kFrameSize = 2048;
    static constexpr int kHopSize = 256;
    static constexpr int kMaxLag = 160;
    static constexpr int kMedianWindow = 5;
    static constexpr int kStableFrames = 3;
    static constexpr int kNoteChangeFrames = 2;
    static constexpr int kHarmonicHoldFrames = 6;
    static constexpr float kAcquireRms = 0.0012f;
    static constexpr float kHoldRms = 0.0009f;
    static constexpr float kMinimumCandidateConfidence = 0.5f;
    static constexpr float kAcquireConfidence = kMinimumCandidateConfidence;
    static constexpr float kShiftConfidence = 0.8f;
    static constexpr float kOneEuroMinimumCutoff = 0.5f;
    static constexpr float kOneEuroBeta = 0.05f;
    static constexpr float kOneEuroDerivativeCutoff = 1.0f;
    static constexpr float kHumFrequency = 60.0f;
    static constexpr float kHumNotchQ = 8.0f;

    void ResetTracking() {
        telemetry_ = {};
        history_count_ = 0;
        history_index_ = 0;
        tracked_note_ = -1;
        candidate_note_ = -1;
        candidate_count_ = 0;
        missed_frames_ = 0;
        frames_since_shift_ = 0;
        harmonic_candidate_frames_ = 0;
        smoothed_frequency_ = 0.0f;
        filter_input_ = 0.0f;
        filter_derivative_ = 0.0f;
        filter_initialized_ = false;
    }

    void RejectFrame(bool silence) {
        if (silence || ++missed_frames_ >= 2) ResetTracking();
    }

    float LowPassAlpha(float cutoff, float interval) const {
        const float tau = 1.0f / (2.0f * 3.14159265358979323846f * cutoff);
        return 1.0f / (1.0f + tau / interval);
    }

    float SmoothFrequency(float frequency) {
        if (!filter_initialized_) {
            filter_initialized_ = true;
            filter_input_ = frequency;
            smoothed_frequency_ = frequency;
            return frequency;
        }

        const float interval = static_cast<float>(kHopSize * kDecimation) / sample_rate_;
        const float derivative = (frequency - filter_input_) / interval;
        const float derivative_alpha = LowPassAlpha(kOneEuroDerivativeCutoff, interval);
        filter_derivative_ += derivative_alpha * (derivative - filter_derivative_);
        const float cutoff = kOneEuroMinimumCutoff + kOneEuroBeta * std::fabs(filter_derivative_);
        const float frequency_alpha = LowPassAlpha(cutoff, interval);
        smoothed_frequency_ += frequency_alpha * (frequency - smoothed_frequency_);
        filter_input_ = frequency;
        return smoothed_frequency_;
    }

    float BiasToTrackedPitch(float frequency, float confidence) {
        if (!telemetry_.valid || smoothed_frequency_ <= 0.0f) return frequency;

        const float current = smoothed_frequency_;
        const float tolerance = current / 32.0f;
        if (std::fabs(current - frequency) < tolerance) {
            ++frames_since_shift_;
            harmonic_candidate_frames_ = 0;
            return frequency;
        }

        if (confidence < kShiftConfidence) {
            frames_since_shift_ = 0;
            harmonic_candidate_frames_ = 0;
            return current;
        }

        if (++frames_since_shift_ > 2) {
            if (current > frequency) {
                const int multiple = static_cast<int>(std::floor(current / frequency + 0.5f));
                const float harmonic = frequency * static_cast<float>(multiple);
                if (multiple > 1 && std::fabs(current - harmonic) < tolerance) {
                    if (++harmonic_candidate_frames_ <= kHarmonicHoldFrames) return harmonic;
                    return frequency;
                }
            } else {
                const int multiple = static_cast<int>(std::floor(frequency / current + 0.5f));
                const float fundamental = frequency / static_cast<float>(multiple);
                if (multiple > 1 && std::fabs(current - fundamental) < tolerance) {
                    if (++harmonic_candidate_frames_ <= kHarmonicHoldFrames) return fundamental;
                    return frequency;
                }
            }
        }
        harmonic_candidate_frames_ = 0;
        return frequency;
    }

    void PublishStable(float frequency, int note, float confidence) {
        missed_frames_ = 0;
        if (tracked_note_ < 0) tracked_note_ = note;
        if (note != tracked_note_) {
            if (note != candidate_note_) {
                candidate_note_ = note;
                candidate_count_ = 1;
            } else if (++candidate_count_ >= kNoteChangeFrames) {
                tracked_note_ = note;
                candidate_note_ = -1;
                candidate_count_ = 0;
                history_count_ = 0;
                history_index_ = 0;
                smoothed_frequency_ = 0.0f;
                filter_input_ = 0.0f;
                filter_derivative_ = 0.0f;
                filter_initialized_ = false;
                frames_since_shift_ = 0;
                harmonic_candidate_frames_ = 0;
                telemetry_ = {};
            }
            if (note != tracked_note_) return;
        } else {
            candidate_note_ = -1;
            candidate_count_ = 0;
        }

        frequency_history_[history_index_] = frequency;
        confidence_history_[history_index_] = confidence;
        history_index_ = (history_index_ + 1) % kMedianWindow;
        if (history_count_ < kMedianWindow) ++history_count_;
        if (history_count_ < kStableFrames) return;

        float sorted[kMedianWindow];
        float confidence_sum = 0.0f;
        for (int index = 0; index < history_count_; ++index) {
            sorted[index] = frequency_history_[index];
            confidence_sum += confidence_history_[index];
        }
        for (int index = 1; index < history_count_; ++index) {
            const float value = sorted[index];
            int position = index;
            while (position > 0 && sorted[position - 1] > value) {
                sorted[position] = sorted[position - 1];
                --position;
            }
            sorted[position] = value;
        }

        const float median_frequency = sorted[history_count_ / 2];
    const float stable_frequency = SmoothFrequency(median_frequency);
        const float midi_note = 69.0f + 12.0f * std::log2(stable_frequency / reference_hz_);
        const int nearest_note = static_cast<int>(std::floor(midi_note + 0.5f));
        telemetry_.valid = true;
        telemetry_.note = nearest_note;
        telemetry_.frequency_hz = stable_frequency;
        telemetry_.cents = (midi_note - static_cast<float>(nearest_note)) * 100.0f;
        telemetry_.confidence = Clamp(confidence_sum / static_cast<float>(history_count_), 0.0f, 1.0f);
    }

    void Analyze() {
        float energy = 0.0f;
        float mean = 0.0f;
        for (int index = 0; index < kFrameSize; ++index) {
            frame_[index] = buffer_[(write_index_ + index) % kFrameSize];
            energy += frame_[index] * frame_[index];
            mean += frame_[index];
        }

        input_rms_ = std::sqrt(energy / static_cast<float>(kFrameSize));
        const float required_rms = telemetry_.valid ? kHoldRms : kAcquireRms;
        if (input_rms_ < required_rms) {
            RejectFrame(true);
            return;
        }

        mean /= static_cast<float>(kFrameSize);
        const float analysis_rate = sample_rate_ / static_cast<float>(kDecimation);
        const int minimum_lag = static_cast<int>(analysis_rate / 500.0f);
        for (int lag = minimum_lag; lag <= kMaxLag; ++lag) {
            float correlation = 0.0f;
            float normalization = 0.0f;
            for (int index = 0; index < kFrameSize - lag; ++index) {
                const float current = frame_[index] - mean;
                const float delayed = frame_[index + lag] - mean;
                correlation += current * delayed;
                normalization += current * current + delayed * delayed;
            }
            nsdf_[lag] = normalization > 0.0f ? 2.0f * correlation / normalization : 0.0f;
        }

        float strongest_peak = nsdf_[minimum_lag] >= nsdf_[minimum_lag + 1]
            ? nsdf_[minimum_lag] : -1.0f;
        int strongest_lag = strongest_peak >= 0.0f ? minimum_lag : -1;
        for (int lag = minimum_lag + 1; lag < kMaxLag; ++lag) {
            if (nsdf_[lag] > nsdf_[lag - 1] && nsdf_[lag] >= nsdf_[lag + 1]
                && nsdf_[lag] > strongest_peak) {
                strongest_peak = nsdf_[lag];
                strongest_lag = lag;
            }
        }
        if (nsdf_[kMaxLag] > nsdf_[kMaxLag - 1] && nsdf_[kMaxLag] > strongest_peak) {
            strongest_peak = nsdf_[kMaxLag];
            strongest_lag = kMaxLag;
        }
        if (strongest_lag < 0 || strongest_peak < kMinimumCandidateConfidence) {
            RejectFrame(false);
            return;
        }

        int selected_lag = strongest_lag;
        for (int lag = minimum_lag; lag < strongest_lag; ++lag) {
            const bool peak = lag == minimum_lag
                ? nsdf_[lag] >= nsdf_[lag + 1]
                : nsdf_[lag] > nsdf_[lag - 1] && nsdf_[lag] >= nsdf_[lag + 1];
            if (peak && nsdf_[lag] >= 0.9f * strongest_peak) {
                selected_lag = lag;
                break;
            }
        }

        float refined_lag = static_cast<float>(selected_lag);
        if (selected_lag > minimum_lag && selected_lag < kMaxLag) {
            const float left = nsdf_[selected_lag - 1];
            const float center = nsdf_[selected_lag];
            const float right = nsdf_[selected_lag + 1];
            const float denominator = 2.0f * (2.0f * center - right - left);
            if (std::fabs(denominator) > 1.0e-9f) refined_lag += (right - left) / denominator;
        }

        const float confidence = Clamp(nsdf_[selected_lag], 0.0f, 1.0f);
        if (!telemetry_.valid && confidence < kAcquireConfidence) {
            RejectFrame(false);
            return;
        }

        const float frequency = BiasToTrackedPitch(analysis_rate / refined_lag, confidence);
        const float midi_note = 69.0f + 12.0f * std::log2(frequency / reference_hz_);
        const int nearest_note = static_cast<int>(std::floor(midi_note + 0.5f));
        PublishStable(frequency, nearest_note, confidence);
    }

    float sample_rate_ = 48000.0f;
    float reference_hz_ = 440.0f;
    bool mute_ = true;
    float buffer_[kFrameSize] = {};
    float frame_[kFrameSize] = {};
    float nsdf_[kMaxLag + 1] = {};
    int write_index_ = 0;
    int decimation_count_ = 0;
    float decimation_sum_ = 0.0f;
    float notch_b0_ = 1.0f;
    float notch_b1_ = 0.0f;
    float notch_b2_ = 0.0f;
    float notch_a1_ = 0.0f;
    float notch_a2_ = 0.0f;
    float notch_input_1_ = 0.0f;
    float notch_input_2_ = 0.0f;
    float notch_output_1_ = 0.0f;
    float notch_output_2_ = 0.0f;
    float input_rms_ = 0.0f;
    int samples_since_analysis_ = 0;
    int samples_collected_ = 0;
    float frequency_history_[kMedianWindow] = {};
    float confidence_history_[kMedianWindow] = {};
    int history_count_ = 0;
    int history_index_ = 0;
    int tracked_note_ = -1;
    int candidate_note_ = -1;
    int candidate_count_ = 0;
    int missed_frames_ = 0;
    int frames_since_shift_ = 0;
    int harmonic_candidate_frames_ = 0;
    float smoothed_frequency_ = 0.0f;
    float filter_input_ = 0.0f;
    float filter_derivative_ = 0.0f;
    bool filter_initialized_ = false;
    EffectTelemetry telemetry_ = {};
};