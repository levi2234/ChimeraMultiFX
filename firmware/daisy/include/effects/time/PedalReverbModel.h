#pragma once

#include "Effect.h"
#include "LightweightReverb.h"
#include <cmath>
#include <cstring>

enum class PedalReverbControl : unsigned char {
    Mode,
    Amount,
    Time,
    Tone,
    Predelay,
    Liveliness,
};

enum class PedalReverbTexture : unsigned char {
    Standard,
    Modulated,
    ShimmerLike,
    Dynamic,
    ReverseSwell,
    LoFiVoicing,
};

struct PedalReverbParam {
    EffectParamInfo info;
    PedalReverbControl control;
};

struct PedalReverbVoice {
    float decay_seconds;
    float size;
    float damping_hz;
    float diffusion;
    float predelay_seconds;
    PedalReverbTexture texture;
    float texture_amount;
};

// Shared, low-cost tank for the classic and multi-mode pedal models. It keeps
// one four-comb/two-allpass network per effect and changes its voice targets;
// it never runs multiple reverb algorithms in parallel.
class PedalReverbModel : public Effect {
public:
    static constexpr int kMaxParams = 6;

    PedalReverbModel(const char* name,
                     const char* param_list,
                     const PedalReverbParam* params,
                     int param_count,
                     const PedalReverbVoice* voices,
                     int voice_count,
                     const int (&comb_delays)[4],
                     const int (&allpass_delays)[2],
                     int early_delay_a,
                     int early_delay_b)
        : name_(name),
          param_list_(param_list),
          params_(params),
          param_count_(param_count),
          voices_(voices),
          voice_count_(voice_count),
          early_delay_a_(early_delay_a),
          early_delay_b_(early_delay_b) {
        for (int i = 0; i < 4; ++i) comb_delays_[i] = comb_delays[i];
        for (int i = 0; i < 2; ++i) allpass_delays_[i] = allpass_delays[i];
        for (int i = 0; i < kMaxParams; ++i) values_[i] = 0.0f;
        for (int i = 0; i < param_count_ && i < kMaxParams; ++i)
            values_[i] = params_[i].info.default_value;
    }

    void Init(float sample_rate) override {
        for (int i = 0; i < param_count_; ++i)
            values_[i] = params_[i].info.default_value;
        sample_rate_ = std::isfinite(sample_rate) && sample_rate >= 8000.0f
            ? sample_rate : 48000.0f;
        const float attack_ms = 16.0f;
        const float release_ms = 170.0f;
        envelope_attack_ = expf(-1.0f / (attack_ms * 0.001f * sample_rate_));
        envelope_release_ = expf(-1.0f / (release_ms * 0.001f * sample_rate_));
        smooth_ = 1.0f - expf(-6.28318531f * 18.0f / sample_rate_);
        tank_.Init(sample_rate_, comb_delays_, allpass_delays_,
                   early_delay_a_, early_delay_b_, 1.0f);
        tank_.SetMix(1.0f);
        mode_ = ClampInt(static_cast<int>(Value(PedalReverbControl::Mode, 0.0f) + 0.5f),
                         0, voice_count_ - 1);
        envelope_ = 0.0f;
        shimmer_dc_ = 0.0f;
        diffusion_lfo_phase_ = 0.0f;
        diffusion_lfo_tick_ = 0;
        reverse_write_buffer_ = 0;
        reverse_read_buffer_ = 1;
        reverse_write_pos_ = 0;
        reverse_read_pos_ = 0;
        reverse_ready_ = false;
        for (int i = 0; i < 2; ++i)
            for (int j = 0; j < kReverseFrame; ++j) reverse_frames_[i][j] = 0.0f;
        UpdateWetAmount();
        ApplyVoice();
        tank_.SnapParameters();
    }

    float Process(float input) override {
        if (!std::isfinite(input)) input = 0.0f;
        input = Clamp(input, -8.0f, 8.0f);
        const PedalReverbVoice& voice = voices_[mode_];

        const float detector = fabsf(input);
        const float envelope_coefficient = detector > envelope_ ? envelope_attack_ : envelope_release_;
        envelope_ = envelope_coefficient * envelope_ + (1.0f - envelope_coefficient) * detector;

        float tank_input = input;
        if (voice.texture == PedalReverbTexture::ReverseSwell)
            tank_input = ReverseFrame(input);
        float wet = tank_.Process(tank_input);

        if (voice.texture == PedalReverbTexture::ShimmerLike) {
            // Rectified upper harmonics give a restrained octave-like sheen
            // without a pitch-shifter or a second delay network.
            const float rectified = fabsf(wet);
            shimmer_dc_ += 0.0018f * (rectified - shimmer_dc_);
            const float upper = rectified - shimmer_dc_;
            wet += voice.texture_amount * (upper - wet) * 0.42f;
        } else if (voice.texture == PedalReverbTexture::Dynamic) {
            const float duck = Clamp(1.0f - envelope_ * 2.1f, 0.42f, 1.0f);
            wet *= duck;
        } else if (voice.texture == PedalReverbTexture::LoFiVoicing) {
            wet = wet * 0.76f + 0.24f * (wet / (1.0f + fabsf(wet) * 2.0f));
        }

        if (voice.texture == PedalReverbTexture::Modulated) {
            diffusion_lfo_phase_ += 0.17f / sample_rate_;
            if (diffusion_lfo_phase_ >= 1.0f) diffusion_lfo_phase_ -= 1.0f;
            if (++diffusion_lfo_tick_ >= 128) {
                diffusion_lfo_tick_ = 0;
                const float triangle = 1.0f - 4.0f * fabsf(diffusion_lfo_phase_ - 0.5f);
                const float diffusion = Clamp(voice.diffusion + triangle * voice.texture_amount,
                                              0.35f, 0.78f);
                tank_.SetDiffusion(diffusion);
            }
        }

        wet_amount_ += smooth_ * (wet_amount_target_ - wet_amount_);
        const float amount = wet_amount_;
        const float output = input * (1.0f - amount) + wet * amount;
        return std::isfinite(output) ? Clamp(output, -8.0f, 8.0f) : 0.0f;
    }

    const char* GetName() const override { return name_; }
    EffectCategory GetCategory() const override { return EffectCategory::Time; }
    const char* GetParamList() const override { return param_list_; }
    int GetParamCount() const override { return param_count_; }
    bool GetParamInfo(int index, EffectParamInfo& info) const override {
        if (index < 0 || index >= param_count_) return false;
        info = params_[index].info;
        return true;
    }

    void SetParam(const char* name, float value) override {
        if (!name || !std::isfinite(value)) return;
        for (int i = 0; i < param_count_; ++i) {
            if (strcmp(name, params_[i].info.name) != 0) continue;
            const EffectParamInfo& info = params_[i].info;
            value = Clamp(value, info.min, info.max);
            if (params_[i].control == PedalReverbControl::Mode)
                value = static_cast<float>(ClampInt(static_cast<int>(value + 0.5f), 0, voice_count_ - 1));
            values_[i] = value;
            if (params_[i].control == PedalReverbControl::Amount) {
                wet_amount_target_ = value;
            } else if (params_[i].control == PedalReverbControl::Mode) {
                mode_ = static_cast<int>(value);
                ApplyVoice();
            } else {
                ApplyVoice();
            }
            return;
        }
    }

    float GetParam(const char* name) override {
        if (!name) return 0.0f;
        for (int i = 0; i < param_count_; ++i)
            if (strcmp(name, params_[i].info.name) == 0) return values_[i];
        return 0.0f;
    }

protected:
    static PedalReverbParam Param(const char* name,
                                  const char* label,
                                  const char* unit,
                                  const char* kind,
                                  float minimum,
                                  float maximum,
                                  float default_value,
                                  float step,
                                  const char* options,
                                  PedalReverbControl control) {
        PedalReverbParam result = {
            {name, label, unit, kind, "linear", minimum, maximum, default_value, step, options},
            control,
        };
        return result;
    }

private:
    static constexpr int kReverseFrame = 512;

    static float Clamp(float value, float minimum, float maximum) {
        if (value < minimum) return minimum;
        if (value > maximum) return maximum;
        return value;
    }

    float Value(PedalReverbControl control, float fallback) const {
        for (int i = 0; i < param_count_; ++i)
            if (params_[i].control == control) return values_[i];
        return fallback;
    }

    void UpdateWetAmount() {
        wet_amount_ = wet_amount_target_ = Clamp(Value(PedalReverbControl::Amount, 0.35f), 0.0f, 1.0f);
    }

    void ApplyVoice() {
        if (voice_count_ <= 0) return;
        mode_ = ClampInt(mode_, 0, voice_count_ - 1);
        const PedalReverbVoice& voice = voices_[mode_];
        const float time = Clamp(Value(PedalReverbControl::Time, 0.5f), 0.0f, 1.0f);
        const float tone = Clamp(Value(PedalReverbControl::Tone, 0.5f), 0.0f, 1.0f);
        const float liveliness = Clamp(Value(PedalReverbControl::Liveliness, 0.5f), 0.0f, 1.0f);
        const float time_scale = exp2f((time - 0.5f) * 1.6f);
        const float tone_scale = exp2f((tone - 0.5f) * 1.2f);
        const float decay = Clamp(voice.decay_seconds * time_scale, 0.2f, 9.0f);
        const float damping = Clamp(voice.damping_hz * tone_scale, 900.0f, sample_rate_ * 0.42f);
        const float diffusion = Clamp(voice.diffusion * (0.72f + liveliness * 0.56f), 0.35f, 0.78f);
        const float predelay = Value(PedalReverbControl::Predelay, voice.predelay_seconds);

        tank_.SetDecay(decay);
        tank_.SetSize(voice.size);
        tank_.SetDamping(damping);
        tank_.SetDiffusion(diffusion);
        tank_.SetPredelay(predelay);
        tank_.SetMix(1.0f);
    }

    float ReverseFrame(float input) {
        float output = reverse_ready_ ? reverse_frames_[reverse_read_buffer_][reverse_read_pos_] : 0.0f;
        reverse_frames_[reverse_write_buffer_][reverse_write_pos_] = input;
        if (reverse_ready_) {
            if (reverse_read_pos_ == 0) reverse_read_pos_ = kReverseFrame - 1;
            else --reverse_read_pos_;
        }
        if (++reverse_write_pos_ >= kReverseFrame) {
            reverse_write_pos_ = 0;
            const int completed = reverse_write_buffer_;
            reverse_write_buffer_ = reverse_read_buffer_;
            reverse_read_buffer_ = completed;
            reverse_read_pos_ = kReverseFrame - 1;
            reverse_ready_ = true;
        }
        return output;
    }

    const char* name_;
    const char* param_list_;
    const PedalReverbParam* params_;
    int param_count_;
    const PedalReverbVoice* voices_;
    int voice_count_;
    int comb_delays_[4] = {};
    int allpass_delays_[2] = {};
    int early_delay_a_;
    int early_delay_b_;
    LightweightReverb<2048, 2048, 512> tank_;
    float values_[kMaxParams] = {};
    float sample_rate_ = 48000.0f;
    float wet_amount_ = 0.35f;
    float wet_amount_target_ = 0.35f;
    float smooth_ = 0.002f;
    float envelope_attack_ = 0.99f;
    float envelope_release_ = 0.999f;
    float envelope_ = 0.0f;
    float shimmer_dc_ = 0.0f;
    float diffusion_lfo_phase_ = 0.0f;
    int diffusion_lfo_tick_ = 0;
    int mode_ = 0;
    float reverse_frames_[2][kReverseFrame] = {};
    int reverse_write_buffer_ = 0;
    int reverse_read_buffer_ = 1;
    int reverse_write_pos_ = 0;
    int reverse_read_pos_ = 0;
    bool reverse_ready_ = false;
};
