#pragma once
#include "Effect.h"
#include <cmath>
#include <cstring>

// Circuit-inspired BD-2 model optimized for multi-effect chains. The two
// clipping stages and post-gain voicing are preserved without oversampling or
// transcendental math in the audio-rate path.
class BossBD2 : public Effect {
public:
	void Init(float sample_rate) override {
		sample_rate_ = sample_rate > 1000.0f ? sample_rate : 48000.0f;
		gain_ = 0.35f;
		tone_ = 0.50f;
		level_ = 0.50f;
		gain_z_ = gain_;
		tone_z_ = tone_;
		level_z_ = level_;
		input_lp_ = bass_lp_ = stack_lp_ = tone_lp_ = 0.0f;
		peak_x1_ = peak_x2_ = peak_y1_ = peak_y2_ = 0.0f;
		dc_x1_ = dc_y1_ = 0.0f;
		smooth_coeff_ = OnePoleCoeff(30.0f);
		input_coeff_ = OnePoleCoeff(25.0f);
		bass_coeff_ = OnePoleCoeff(180.0f);
		stack_coeff_ = OnePoleCoeff(720.0f);
		tone_min_coeff_ = OnePoleCoeff(1200.0f);
		tone_max_coeff_ = OnePoleCoeff(12000.0f);
		ConfigureBassPeak();
	}

	float Process(float in) override {
		gain_z_ += smooth_coeff_ * (gain_ - gain_z_);
		tone_z_ += smooth_coeff_ * (tone_ - tone_z_);
		level_z_ += smooth_coeff_ * (level_ - level_z_);

		input_lp_ += input_coeff_ * (in - input_lp_);
		float coupled = in - input_lp_;
		bass_lp_ += bass_coeff_ * (coupled - bass_lp_);
		float stage_input = coupled - 0.28f * bass_lp_;

		float gain_curve = gain_z_ * gain_z_;
		float first = RailLimit(stage_input * (1.2f + 18.0f * gain_curve), 0.68f, 0.76f, 3.0f);
		stack_lp_ += stack_coeff_ * (first - stack_lp_);
		float stacked = first + 0.32f * (first - stack_lp_);
		float diode = RailLimit(stacked, 0.30f, 0.34f, 5.0f);
		float second = RailLimit(diode * (1.05f + 9.0f * gain_curve), 0.66f, 0.72f, 8.0f);

		float tone_curve = tone_z_ * tone_z_;
		float tone_coeff = tone_min_coeff_ + tone_curve * (tone_max_coeff_ - tone_min_coeff_);
		tone_lp_ += tone_coeff * (second - tone_lp_);
		float peaked = ProcessBassPeak(tone_lp_);

		float gain_compensation = 1.0f / (1.0f + 2.1f * gain_curve);
		float output_gain = (0.06f + 3.0f * level_z_ * level_z_) * gain_compensation;
		float wet = RailLimit(peaked * output_gain, 1.35f, 1.35f, 2.0f);
		float dc_blocked = wet - dc_x1_ + 0.995f * dc_y1_;
		dc_x1_ = wet;
		dc_y1_ = FlushTiny(dc_blocked);
		return dc_y1_;
	}

	const char* GetName() const override { return "BossBD2"; }
	EffectCategory GetCategory() const override { return EffectCategory::Distortion; }

	void SetParam(const char* name, float value) override {
		if (strcmp(name, "gain") == 0) gain_ = Clamp(value, 0.0f, 1.0f);
		else if (strcmp(name, "tone") == 0) tone_ = Clamp(value, 0.0f, 1.0f);
		else if (strcmp(name, "level") == 0) level_ = Clamp(value, 0.0f, 1.0f);
	}

	float GetParam(const char* name) override {
		if (strcmp(name, "gain") == 0) return gain_;
		if (strcmp(name, "tone") == 0) return tone_;
		if (strcmp(name, "level") == 0) return level_;
		return 0.0f;
	}

	const char* GetParamList() const override { return "gain,tone,level"; }
	int GetParamCount() const override { return 3; }
	bool GetParamInfo(int index, EffectParamInfo& info) const override {
		switch (index) {
			case 0: info = {"gain", "BD-2 Gain", "", "float", "linear", 0.0f, 1.0f, 0.35f, 0.01f}; return true;
			case 1: info = {"tone", "BD-2 Tone", "", "float", "linear", 0.0f, 1.0f, 0.50f, 0.01f}; return true;
			case 2: info = {"level", "BD-2 Level", "", "float", "linear", 0.0f, 1.0f, 0.50f, 0.01f}; return true;
			default: return false;
		}
	}

private:
	float OnePoleCoeff(float hz) const {
		return Clamp(1.0f - expf(-6.28318531f * hz / sample_rate_), 0.0001f, 0.98f);
	}

	float RailLimit(float sample, float positive_knee, float negative_knee, float slope) const {
		float magnitude = fabsf(sample);
		float knee = sample >= 0.0f ? positive_knee : negative_knee;
		if (magnitude <= knee) return sample;
		float excess = magnitude - knee;
		float limited = knee + excess / (1.0f + slope * excess);
		return sample >= 0.0f ? limited : -limited;
	}

	void ConfigureBassPeak() {
		constexpr float center_hz = 120.0f;
		constexpr float q = 0.75f;
		constexpr float gain_db = 4.0f;
		float amplitude = powf(10.0f, gain_db / 40.0f);
		float omega = 6.28318531f * center_hz / sample_rate_;
		float alpha = sinf(omega) / (2.0f * q);
		float a0 = 1.0f + alpha / amplitude;
		peak_b0_ = (1.0f + alpha * amplitude) / a0;
		peak_b1_ = (-2.0f * cosf(omega)) / a0;
		peak_b2_ = (1.0f - alpha * amplitude) / a0;
		peak_a1_ = peak_b1_;
		peak_a2_ = (1.0f - alpha / amplitude) / a0;
	}

	float ProcessBassPeak(float sample) {
		float output = peak_b0_ * sample + peak_b1_ * peak_x1_ + peak_b2_ * peak_x2_
			- peak_a1_ * peak_y1_ - peak_a2_ * peak_y2_;
		peak_x2_ = peak_x1_;
		peak_x1_ = sample;
		peak_y2_ = peak_y1_;
		peak_y1_ = FlushTiny(output);
		return peak_y1_;
	}

	float FlushTiny(float value) const { return fabsf(value) < 1.0e-18f ? 0.0f : value; }

	float sample_rate_ = 48000.0f;
	float gain_ = 0.35f, tone_ = 0.50f, level_ = 0.50f;
	float gain_z_ = 0.35f, tone_z_ = 0.50f, level_z_ = 0.50f;
	float input_lp_ = 0.0f, bass_lp_ = 0.0f, stack_lp_ = 0.0f, tone_lp_ = 0.0f;
	float peak_x1_ = 0.0f, peak_x2_ = 0.0f, peak_y1_ = 0.0f, peak_y2_ = 0.0f;
	float dc_x1_ = 0.0f, dc_y1_ = 0.0f;
	float smooth_coeff_ = 0.01f, input_coeff_ = 0.01f, bass_coeff_ = 0.01f, stack_coeff_ = 0.1f;
	float tone_min_coeff_ = 0.1f, tone_max_coeff_ = 0.5f;
	float peak_b0_ = 1.0f, peak_b1_ = 0.0f, peak_b2_ = 0.0f, peak_a1_ = 0.0f, peak_a2_ = 0.0f;
};