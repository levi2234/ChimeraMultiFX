#pragma once

#include "Effect.h"
#include <cmath>
#include <cstring>

// Afterneath-inspired sparse multi-delay reverb. Eight taps share one short
// feedback buffer, keeping the characteristic shifted/clustered echoes much
// cheaper than a large network of independent delay lines.
class EQDAfterneath : public Effect {
public:
    void Init(float sample_rate) override {
        sample_rate_ = std::isfinite(sample_rate) && sample_rate >= 8000.0f
            ? sample_rate : 48000.0f;
        for (int i = 0; i < kBufferSize; ++i) delay_[i] = 0.0f;
        for (int i = 0; i < kTapCount; ++i) {
            base_taps_[i] = kTapSeconds[i] * sample_rate_;
            if (base_taps_[i] > kBufferSize - 2) base_taps_[i] = kBufferSize - 2;
        }
        write_ = 0;
        drag_ = drag_target_ = 0.5f;
        mode_ = 0;
        drag_scale_ = drag_scale_target_ = CalcDragScale();
        drag_tick_ = 0;
        diffuse_ = diffuse_target_ = 0.55f;
        dampen_ = dampen_target_ = 0.48f;
        length_ = length_target_ = 0.50f;
        reflect_ = reflect_target_ = 0.38f;
        mix_ = mix_target_ = 0.32f;
        feedback_ = feedback_target_ = 0.925f;
        feedback_filter_ = 0.0f;
        damp_coefficient_ = damp_coefficient_target_ = DampingCoefficient(dampen_);
        smooth_ = 1.0f - expf(-6.28318531f * 18.0f / sample_rate_);
        UpdateFeedbackTarget();
    }

    float Process(float input) override {
        if (!std::isfinite(input)) input = 0.0f;
        input = Clamp(input, -8.0f, 8.0f);
        const float drag_coefficient = mode_ == 1 ? 0.00022f : smooth_;
        drag_ += drag_coefficient * (drag_target_ - drag_);
        Smooth(diffuse_, diffuse_target_);
        Smooth(dampen_, dampen_target_);
        Smooth(length_, length_target_);
        Smooth(reflect_, reflect_target_);
        Smooth(mix_, mix_target_);
        Smooth(feedback_, feedback_target_);
        Smooth(damp_coefficient_, damp_coefficient_target_);

        if (++drag_tick_ >= 128) {
            drag_tick_ = 0;
            drag_scale_target_ = CalcDragScale();
        }
        Smooth(drag_scale_, drag_scale_target_);
        float taps[kTapCount];
        float sum = 0.0f;
        for (int tap = 0; tap < kTapCount; ++tap) {
            float delay = base_taps_[tap] * drag_scale_;
            if (delay > kBufferSize - 2) delay = kBufferSize - 2;
            taps[tap] = Read(delay);
            sum += taps[tap];
        }
        const float cloud = sum * (1.0f / kTapCount);
        const float sharp = taps[0] * 0.55f + taps[1] * 0.30f + taps[2] * 0.15f;
        const float wet = sharp + diffuse_ * (cloud - sharp);

        feedback_filter_ += damp_coefficient_ * (wet - feedback_filter_);
        const float write = input * 0.32f + feedback_filter_ * feedback_;
        delay_[write_] = FlushTiny(Clamp(write, -8.0f, 8.0f));
        write_ = (write_ + 1) & (kBufferSize - 1);

        // Mix keeps the clean attack present while bringing the clustered tail
        // forward; the wet endpoint is intentionally a little below full-wet.
        const float amount = mix_ * 0.94f;
        const float output = input * (1.0f - amount) + wet * amount;
        return std::isfinite(output) ? Clamp(output, -8.0f, 8.0f) : 0.0f;
    }

    const char* GetName() const override { return "eqd_afterneath"; }
    EffectCategory GetCategory() const override { return EffectCategory::Time; }

    void SetParam(const char* name, float value) override {
        if (!name || !std::isfinite(value)) return;
        if (strcmp(name, "length") == 0) {
            length_target_ = Clamp(value, 0.0f, 1.0f);
            UpdateFeedbackTarget();
        }
        else if (strcmp(name, "diffuse") == 0) diffuse_target_ = Clamp(value, 0.0f, 1.0f);
        else if (strcmp(name, "dampen") == 0) {
            dampen_target_ = Clamp(value, 0.0f, 1.0f);
            damp_coefficient_target_ = DampingCoefficient(dampen_target_);
        } else if (strcmp(name, "drag") == 0) drag_target_ = Clamp(value, 0.0f, 1.0f);
        else if (strcmp(name, "mode") == 0) {
            mode_ = ClampInt(static_cast<int>(value + 0.5f), 0, 8);
            drag_tick_ = 128;
        }
        else if (strcmp(name, "reflect") == 0) {
            reflect_target_ = Clamp(value, 0.0f, 1.0f);
            UpdateFeedbackTarget();
        } else if (strcmp(name, "mix") == 0) mix_target_ = Clamp(value, 0.0f, 1.0f);
    }

    float GetParam(const char* name) override {
        if (!name) return 0.0f;
        if (strcmp(name, "length") == 0) return length_target_;
        if (strcmp(name, "diffuse") == 0) return diffuse_target_;
        if (strcmp(name, "dampen") == 0) return dampen_target_;
        if (strcmp(name, "drag") == 0) return drag_target_;
        if (strcmp(name, "mode") == 0) return static_cast<float>(mode_);
        if (strcmp(name, "reflect") == 0) return reflect_target_;
        if (strcmp(name, "mix") == 0) return mix_target_;
        return 0.0f;
    }

    const char* GetParamList() const override { return "length,diffuse,dampen,drag,mode,reflect,mix"; }
    int GetParamCount() const override { return 7; }
    bool GetParamInfo(int index, EffectParamInfo& info) const override {
        switch (index) {
            case 0: info = {"length", "Length", "", "float", "linear", 0.0f, 1.0f, 0.50f, 0.01f, ""}; return true;
            case 1: info = {"diffuse", "Diffuse", "", "float", "linear", 0.0f, 1.0f, 0.55f, 0.01f, ""}; return true;
            case 2: info = {"dampen", "Dampen", "", "float", "linear", 0.0f, 1.0f, 0.48f, 0.01f, ""}; return true;
            case 3: info = {"drag", "Drag", "", "float", "linear", 0.0f, 1.0f, 0.50f, 0.01f, ""}; return true;
            case 4: info = {"mode", "Mode", "", "enum", "linear", 0.0f, 8.0f, 0.0f, 1.0f,
                           "Unquantized,Unquantized with Slew,Unquantized Volt/Octave,Chromatic,Minor,Lydian Major,Pentatonic,Octaves & Fifths,Octaves"}; return true;
            case 5: info = {"reflect", "Reflect", "", "float", "linear", 0.0f, 1.0f, 0.38f, 0.01f, ""}; return true;
            case 6: info = {"mix", "Mix", "", "float", "linear", 0.0f, 1.0f, 0.32f, 0.01f, ""}; return true;
            default: return false;
        }
    }

private:
    static constexpr int kBufferSize = 8192;
    static constexpr int kTapCount = 8;
    static constexpr float kTapSeconds[kTapCount] = {
        0.0041f, 0.0068f, 0.0109f, 0.0173f, 0.0257f, 0.0369f, 0.0517f, 0.0703f,
    };

    static float Clamp(float value, float minimum, float maximum) {
        if (value < minimum) return minimum;
        if (value > maximum) return maximum;
        return value;
    }

    static int ClampInt(int value, int minimum, int maximum) {
        if (value < minimum) return minimum;
        if (value > maximum) return maximum;
        return value;
    }

    static float FlushTiny(float value) { return fabsf(value) < 1.0e-18f ? 0.0f : value; }

    float DampingCoefficient(float amount) const {
        const float cutoff = 16200.0f - amount * 13600.0f;
        const float bounded = cutoff > sample_rate_ * 0.42f ? sample_rate_ * 0.42f : cutoff;
        return Clamp(1.0f - expf(-6.28318531f * bounded / sample_rate_), 0.001f, 0.95f);
    }

    void Smooth(float& current, float target) const { current += smooth_ * (target - current); }

    void UpdateFeedbackTarget() {
        feedback_target_ = Clamp(0.88f + 0.085f * length_target_ + 0.025f * reflect_target_,
                                 0.0f, 0.98f);
    }

    float CalcDragScale() const {
        if (mode_ == 0 || mode_ == 1) return 1.86f - 1.20f * drag_;
        const float semitones = Clamp((0.5f - drag_) * 24.0f, -12.0f, 12.0f);
        if (mode_ == 2) return exp2f(semitones / 12.0f);

        static const int chromatic[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11};
        static const int minor[] = {0, 2, 3, 5, 7, 8, 10};
        static const int lydian[] = {0, 2, 4, 6, 7, 9, 11};
        static const int pentatonic[] = {0, 2, 4, 7, 9};
        static const int fifths[] = {0, 7};
        static const int octaves[] = {0};
        const int* scale = chromatic;
        int scale_size = 12;
        if (mode_ == 4) { scale = minor; scale_size = 7; }
        else if (mode_ == 5) { scale = lydian; scale_size = 7; }
        else if (mode_ == 6) { scale = pentatonic; scale_size = 5; }
        else if (mode_ == 7) { scale = fifths; scale_size = 2; }
        else if (mode_ == 8) { scale = octaves; scale_size = 1; }

        int note = static_cast<int>(semitones + 12.5f);
        note = ClampInt(note, 0, 24);
        int best = 0;
        int best_distance = 127;
        for (int octave = 0; octave <= 2; ++octave) {
            for (int degree = 0; degree < scale_size; ++degree) {
                const int candidate = octave * 12 + scale[degree];
                if (candidate > 24) continue;
                const int distance = candidate > note ? candidate - note : note - candidate;
                if (distance < best_distance) { best = candidate; best_distance = distance; }
            }
        }
        return exp2f((static_cast<float>(best) - 12.0f) / 12.0f);
    }

    float Read(float delay) const {
        float position = static_cast<float>(write_) - delay;
        if (position < 0.0f) position += kBufferSize;
        const int first = static_cast<int>(position) & (kBufferSize - 1);
        const int second = (first + 1) & (kBufferSize - 1);
        const float fraction = position - static_cast<float>(static_cast<int>(position));
        return delay_[first] + fraction * (delay_[second] - delay_[first]);
    }

    float sample_rate_ = 48000.0f;
    float delay_[kBufferSize] = {};
    float base_taps_[kTapCount] = {};
    int write_ = 0;
    float length_ = 0.5f, length_target_ = 0.5f;
    float diffuse_ = 0.55f, diffuse_target_ = 0.55f;
    float dampen_ = 0.48f, dampen_target_ = 0.48f;
    float drag_ = 0.5f, drag_target_ = 0.5f;
    float drag_scale_ = 1.26f, drag_scale_target_ = 1.26f;
    int mode_ = 0;
    int drag_tick_ = 0;
    float reflect_ = 0.38f, reflect_target_ = 0.38f;
    float mix_ = 0.32f, mix_target_ = 0.32f;
    float feedback_ = 0.925f, feedback_target_ = 0.925f;
    float feedback_filter_ = 0.0f;
    float damp_coefficient_ = 0.3f;
    float damp_coefficient_target_ = 0.3f;
    float smooth_ = 0.002f;
};

constexpr float EQDAfterneath::kTapSeconds[EQDAfterneath::kTapCount];
