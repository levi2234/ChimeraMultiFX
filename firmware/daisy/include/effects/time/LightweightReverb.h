#pragma once
#include <cmath>

// Four damped combs and two all-pass diffusers provide a dense tail without
// per-sample transcendental functions or large modulated delay networks.
template <int PreBufferSize, int CombBufferSize, int AllpassBufferSize>
class LightweightReverb {
public:
    void Init(float sample_rate,
              const int (&comb_delays)[4],
              const int (&allpass_delays)[2],
              int early_delay_a,
              int early_delay_b,
              float wet_trim) {
        sample_rate_ = sample_rate > 1000.0f ? sample_rate : 48000.0f;
        sample_scale_ = sample_rate_ / 48000.0f;
        if (sample_scale_ > 1.0f) sample_scale_ = 1.0f;
        wet_trim_ = wet_trim;
        early_delay_a_ = ScaleDelay(early_delay_a, PreBufferSize - 1);
        early_delay_b_ = ScaleDelay(early_delay_b, PreBufferSize - 1);
        for (int line = 0; line < 4; ++line) {
            comb_delays_[line] = ScaleDelay(comb_delays[line], CombBufferSize - 2);
            comb_write_[line] = 0;
            comb_damping_[line] = 0.0f;
            feedback_[line] = feedback_target_[line] = 0.0f;
            for (int sample = 0; sample < CombBufferSize; ++sample) comb_[line][sample] = 0.0f;
        }
        for (int stage = 0; stage < 2; ++stage) {
            allpass_delays_[stage] = ScaleDelay(allpass_delays[stage], AllpassBufferSize - 1);
            allpass_write_[stage] = 0;
            for (int sample = 0; sample < AllpassBufferSize; ++sample) allpass_[stage][sample] = 0.0f;
        }
        for (int sample = 0; sample < PreBufferSize; ++sample) predelay_[sample] = 0.0f;
        predelay_write_ = 0;
        predelay_samples_ = predelay_target_ = 0.0f;
        size_ = size_target_ = 1.0f;
        damping_ = damping_target_ = DampingCoefficient(6500.0f);
        diffusion_ = diffusion_target_ = 0.68f;
        mix_ = mix_target_ = 0.25f;
        decay_seconds_ = 2.0f;
        dc_input_ = dc_output_ = 0.0f;
        wet_low_state_ = 0.0f;
        wet_low_shelf_gain_ = 0.0f;
        wet_low_shelf_coeff_ = DampingCoefficient(180.0f);
        smooth_coefficient_ = 1.0f - expf(-6.28318531f * 18.0f / sample_rate_);
        UpdateFeedbackTargets();
    }

    float Process(float input) {
        Smooth(predelay_samples_, predelay_target_);
        Smooth(size_, size_target_);
        Smooth(damping_, damping_target_);
        Smooth(diffusion_, diffusion_target_);
        Smooth(mix_, mix_target_);
        for (int line = 0; line < 4; ++line) Smooth(feedback_[line], feedback_target_[line]);

        predelay_[predelay_write_] = FlushTiny(input);
        float tank_input = ReadPredelay(predelay_samples_);
        tank_input += 0.11f * ReadPredelay(Clamp(predelay_samples_ + early_delay_a_, 0.0f, static_cast<float>(PreBufferSize - 2)));
        tank_input += 0.07f * ReadPredelay(Clamp(predelay_samples_ + early_delay_b_, 0.0f, static_cast<float>(PreBufferSize - 2)));

        float wet = 0.0f;
        for (int line = 0; line < 4; ++line) {
            float delay = static_cast<float>(comb_delays_[line]) * size_;
            float delayed = ReadComb(line, delay);
            comb_damping_[line] += damping_ * (delayed - comb_damping_[line]);
            comb_[line][comb_write_[line]] = FlushTiny(tank_input + comb_damping_[line] * feedback_[line]);
            comb_write_[line] = (comb_write_[line] + 1) & (CombBufferSize - 1);
            wet += delayed;
        }
        wet *= 0.25f;

        for (int stage = 0; stage < 2; ++stage) {
            int read = (allpass_write_[stage] - allpass_delays_[stage]) & (AllpassBufferSize - 1);
            float delayed = allpass_[stage][read];
            float output = delayed - diffusion_ * wet;
            allpass_[stage][allpass_write_[stage]] = FlushTiny(wet + diffusion_ * output);
            allpass_write_[stage] = (allpass_write_[stage] + 1) & (AllpassBufferSize - 1);
            wet = output;
        }

        float highpassed = wet - dc_input_ + 0.995f * dc_output_;
        dc_input_ = wet;
        dc_output_ = highpassed;
        if (wet_low_shelf_gain_ > 0.0f) {
            wet_low_state_ += wet_low_shelf_coeff_ * (highpassed - wet_low_state_);
            highpassed += wet_low_state_ * wet_low_shelf_gain_;
        }
        predelay_write_ = (predelay_write_ + 1) & (PreBufferSize - 1);
        return FlushTiny(input * (1.0f - mix_) + highpassed * wet_trim_ * mix_);
    }

    void SetDecay(float seconds) {
        decay_seconds_ = Clamp(seconds, 0.15f, 10.0f);
        UpdateFeedbackTargets();
    }

    void SetPredelay(float seconds) {
        predelay_target_ = Clamp(seconds * sample_rate_, 0.0f, static_cast<float>(PreBufferSize - 2));
    }

    void SetDamping(float cutoff_hz) {
        damping_target_ = DampingCoefficient(Clamp(cutoff_hz, 600.0f, sample_rate_ * 0.42f));
    }

    // Adds a gentle low shelf to the wet return only. It does not change the
    // tank feedback, so it fills out a thin hall without increasing decay.
    void SetWetLowShelf(float gain, float cutoff_hz) {
        wet_low_shelf_gain_ = Clamp(gain, 0.0f, 0.75f);
        const float cutoff = Clamp(cutoff_hz, 30.0f, sample_rate_ * 0.40f);
        wet_low_shelf_coeff_ = Clamp(
            1.0f - expf(-6.28318531f * cutoff / sample_rate_), 0.001f, 0.95f);
    }

    void SetDiffusion(float amount) {
        diffusion_target_ = Clamp(amount, 0.35f, 0.78f);
    }

    void SetSize(float amount) {
        size_target_ = Clamp(amount, 0.58f, 1.0f);
        UpdateFeedbackTargets();
    }

    void SetMix(float amount) { mix_target_ = Clamp(amount, 0.0f, 1.0f); }

    void SnapParameters() {
        predelay_samples_ = predelay_target_;
        size_ = size_target_;
        damping_ = damping_target_;
        diffusion_ = diffusion_target_;
        mix_ = mix_target_;
        for (int line = 0; line < 4; ++line) feedback_[line] = feedback_target_[line];
    }

private:
    static_assert((PreBufferSize & (PreBufferSize - 1)) == 0, "Pre-delay buffer must be a power of two");
    static_assert((CombBufferSize & (CombBufferSize - 1)) == 0, "Comb buffer must be a power of two");
    static_assert((AllpassBufferSize & (AllpassBufferSize - 1)) == 0, "All-pass buffer must be a power of two");

    static float Clamp(float value, float minimum, float maximum) {
        if (value < minimum) return minimum;
        if (value > maximum) return maximum;
        return value;
    }

    int ScaleDelay(int samples, int maximum) const {
        int scaled = static_cast<int>(samples * sample_scale_ + 0.5f);
        if (scaled < 1) return 1;
        return scaled > maximum ? maximum : scaled;
    }

    float DampingCoefficient(float cutoff_hz) const {
        return Clamp(1.0f - expf(-6.28318531f * cutoff_hz / sample_rate_), 0.001f, 0.95f);
    }

    void UpdateFeedbackTargets() {
        for (int line = 0; line < 4; ++line) {
            float delay_seconds = static_cast<float>(comb_delays_[line]) * size_target_ / sample_rate_;
            feedback_target_[line] = Clamp(powf(0.001f, delay_seconds / decay_seconds_), 0.0f, 0.985f);
        }
    }

    void Smooth(float& current, float target) const {
        current += smooth_coefficient_ * (target - current);
    }

    float ReadPredelay(float delay) const {
        float position = static_cast<float>(predelay_write_) - delay;
        while (position < 0.0f) position += PreBufferSize;
        int first = static_cast<int>(position) & (PreBufferSize - 1);
        int second = (first + 1) & (PreBufferSize - 1);
        float fraction = position - floorf(position);
        return predelay_[first] + fraction * (predelay_[second] - predelay_[first]);
    }

    float ReadComb(int line, float delay) const {
        float position = static_cast<float>(comb_write_[line]) - delay;
        while (position < 0.0f) position += CombBufferSize;
        int first = static_cast<int>(position) & (CombBufferSize - 1);
        int second = (first + 1) & (CombBufferSize - 1);
        float fraction = position - floorf(position);
        return comb_[line][first] + fraction * (comb_[line][second] - comb_[line][first]);
    }

    static float FlushTiny(float value) { return fabsf(value) < 1.0e-18f ? 0.0f : value; }

    float sample_rate_ = 48000.0f;
    float sample_scale_ = 1.0f;
    float wet_trim_ = 1.0f;
    float decay_seconds_ = 2.0f;
    float smooth_coefficient_ = 0.002f;
    float predelay_samples_ = 0.0f;
    float predelay_target_ = 0.0f;
    float size_ = 1.0f;
    float size_target_ = 1.0f;
    float damping_ = 0.5f;
    float damping_target_ = 0.5f;
    float diffusion_ = 0.68f;
    float diffusion_target_ = 0.68f;
    float mix_ = 0.25f;
    float mix_target_ = 0.25f;
    float dc_input_ = 0.0f;
    float dc_output_ = 0.0f;
    float wet_low_state_ = 0.0f;
    float wet_low_shelf_gain_ = 0.0f;
    float wet_low_shelf_coeff_ = 0.02f;
    int predelay_write_ = 0;
    int early_delay_a_ = 1;
    int early_delay_b_ = 1;
    int comb_delays_[4] = {};
    int comb_write_[4] = {};
    int allpass_delays_[2] = {};
    int allpass_write_[2] = {};
    float feedback_[4] = {};
    float feedback_target_[4] = {};
    float comb_damping_[4] = {};
    float predelay_[PreBufferSize] = {};
    float comb_[4][CombBufferSize] = {};
    float allpass_[2][AllpassBufferSize] = {};
};
