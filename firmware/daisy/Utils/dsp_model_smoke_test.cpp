#include "../include/effects/distortion/TubeScreamer.h"
#include "../include/effects/distortion/KlonCentaur.h"
#include "../include/effects/distortion/BigMuffPi.h"
#include "../include/effects/distortion/FulltoneOCD.h"
#include "../include/effects/modulation/TCSubNUp.h"
#include "../Router.h"
#include <cassert>
#include <cmath>
#include <cstdio>

static constexpr float SAMPLE_RATE = 48000.0f;
static constexpr float PI = 3.14159265359f;

class GainEffect : public Effect {
public:
	void Init(float sample_rate) override { (void)sample_rate; }
	float Process(float input) override { return input * 2.0f; }
	const char* GetName() const override { return "gain_test"; }
	EffectCategory GetCategory() const override { return EffectCategory::Dynamics; }
};

void CheckRouterActivation() {
	Router router;
	GainEffect effect;
	effect.Init(SAMPLE_RATE);
	router.lanes[0].Add(&effect);

	auto wet = router.Process(0.125f, -0.25f);
	assert(wet.out1 == 0.25f);
	assert(wet.out2 == 0.25f);

	router.lanes[0].SetEffectEnabled(0, false);
	auto dry = router.Process(0.125f, -0.25f);
	assert(dry.out1 == 0.125f);
	assert(dry.out2 == 0.125f);
}

template <typename EffectType>
void CheckMetadataAndBypass(EffectType& effect) {
	for (int index = 0; index < effect.GetParamCount(); index++) {
		EffectParamInfo info;
		assert(effect.GetParamInfo(index, info));
		assert(info.min >= 0.0f && info.max <= 2.0f);
		assert(info.default_value >= info.min && info.default_value <= info.max);
	}
	effect.SetEnabled(false);
	assert(effect.Tick(0.173f) == 0.173f);
	effect.SetEnabled(true);
}

template <typename EffectType>
void CheckDrive(EffectType& effect, const char* gain_name) {
	effect.Init(SAMPLE_RATE);
	CheckMetadataAndBypass(effect);
	float peak = 0.0f;
	float mean = 0.0f;
	float previous = 0.0f;
	for (int sample = 0; sample < 96000; sample++) {
		if (sample == 24000) effect.SetParam(gain_name, 1.0f);
		if (sample == 48000) effect.SetParam("tone", 0.05f);
		float input = 0.16f * sinf(2.0f * PI * 220.0f * sample / SAMPLE_RATE);
		float output = effect.Process(input);
		assert(std::isfinite(output));
		assert(fabsf(output - previous) < 1.5f);
		peak = fmaxf(peak, fabsf(output));
		if (sample >= 72000) mean += output / 24000.0f;
		previous = output;
	}
	assert(peak < 2.0f);
	assert(fabsf(mean) < 0.002f);
}

struct DriveMetrics {
	float rms_gain;
	float thd_and_noise;
	float second_harmonic;
	float third_harmonic;
};

template <typename EffectType>
DriveMetrics MeasureDrive(const char* gain_name, float gain_value, float input_amplitude) {
	EffectType effect;
	effect.Init(SAMPLE_RATE);
	effect.SetParam(gain_name, gain_value);
	constexpr int warmup_samples = 4096;
	constexpr int measured_samples = 16384;
	constexpr float frequency = 375.0f;
	double energy = 0.0;
	double cosine = 0.0;
	double sine = 0.0;
	double cosine2 = 0.0;
	double sine2 = 0.0;
	double cosine3 = 0.0;
	double sine3 = 0.0;
	for (int sample = 0; sample < warmup_samples + measured_samples; sample++) {
		float input = input_amplitude * sinf(2.0f * PI * frequency * sample / SAMPLE_RATE);
		float output = effect.Process(input);
		assert(std::isfinite(output));
		if (sample < warmup_samples) continue;
		int measured = sample - warmup_samples;
		energy += output * output;
		cosine += output * cosf(2.0f * PI * frequency * measured / SAMPLE_RATE);
		sine += output * sinf(2.0f * PI * frequency * measured / SAMPLE_RATE);
		cosine2 += output * cosf(4.0f * PI * frequency * measured / SAMPLE_RATE);
		sine2 += output * sinf(4.0f * PI * frequency * measured / SAMPLE_RATE);
		cosine3 += output * cosf(6.0f * PI * frequency * measured / SAMPLE_RATE);
		sine3 += output * sinf(6.0f * PI * frequency * measured / SAMPLE_RATE);
	}
	float rms = sqrtf(static_cast<float>(energy / measured_samples));
	float fundamental = sqrtf(2.0f) * sqrtf(static_cast<float>(cosine * cosine + sine * sine)) / measured_samples;
	float residual = sqrtf(fmaxf(0.0f, rms * rms - fundamental * fundamental));
	float harmonic2 = sqrtf(2.0f) * sqrtf(static_cast<float>(cosine2 * cosine2 + sine2 * sine2)) / measured_samples;
	float harmonic3 = sqrtf(2.0f) * sqrtf(static_cast<float>(cosine3 * cosine3 + sine3 * sine3)) / measured_samples;
	return {rms / (input_amplitude / sqrtf(2.0f)), residual / fundamental,
		harmonic2 / fundamental, harmonic3 / fundamental};
}

template <typename EffectType>
float MeasureTwoToneResidual(const char* gain_name, float gain_value) {
	EffectType effect;
	effect.Init(SAMPLE_RATE);
	effect.SetParam(gain_name, gain_value);
	constexpr int warmup_samples = 4096;
	constexpr int measured_samples = 16384;
	constexpr float frequency1 = 375.0f;
	constexpr float frequency2 = 562.5f;
	double energy = 0.0;
	double projections[4] = {};
	for (int sample = 0; sample < warmup_samples + measured_samples; sample++) {
		float phase1 = 2.0f * PI * frequency1 * sample / SAMPLE_RATE;
		float phase2 = 2.0f * PI * frequency2 * sample / SAMPLE_RATE;
		float output = effect.Process(0.014f * (sinf(phase1) + sinf(phase2)));
		assert(std::isfinite(output));
		if (sample < warmup_samples) continue;
		int measured = sample - warmup_samples;
		energy += output * output;
		projections[0] += output * cosf(2.0f * PI * frequency1 * measured / SAMPLE_RATE);
		projections[1] += output * sinf(2.0f * PI * frequency1 * measured / SAMPLE_RATE);
		projections[2] += output * cosf(2.0f * PI * frequency2 * measured / SAMPLE_RATE);
		projections[3] += output * sinf(2.0f * PI * frequency2 * measured / SAMPLE_RATE);
	}
	float rms = sqrtf(static_cast<float>(energy / measured_samples));
	float fundamental1 = sqrtf(2.0f) * hypotf(static_cast<float>(projections[0]), static_cast<float>(projections[1])) / measured_samples;
	float fundamental2 = sqrtf(2.0f) * hypotf(static_cast<float>(projections[2]), static_cast<float>(projections[3])) / measured_samples;
	float residual = sqrtf(fmaxf(0.0f, rms * rms - fundamental1 * fundamental1 - fundamental2 * fundamental2));
	return residual / sqrtf(fundamental1 * fundamental1 + fundamental2 * fundamental2);
}

template <typename EffectType>
void CheckPluckDecay(const char* gain_name) {
	EffectType effect;
	effect.Init(SAMPLE_RATE);
	effect.SetParam(gain_name, 1.0f);
	double block_energy[4] = {};
	constexpr int block_samples = 12000;
	for (int sample = 0; sample < block_samples * 4; sample++) {
		float envelope = expf(-static_cast<float>(sample) / (SAMPLE_RATE * 0.35f));
		float input = 0.03f * envelope * sinf(2.0f * PI * 220.0f * sample / SAMPLE_RATE);
		float output = effect.Process(input);
		assert(std::isfinite(output));
		block_energy[sample / block_samples] += output * output;
	}
	assert(block_energy[0] > block_energy[1]);
	assert(block_energy[1] > block_energy[2]);
	assert(block_energy[2] > block_energy[3]);
}

template <typename EffectType>
void CheckDriveCharacter(const char* effect_name, const char* gain_name, bool asymmetric) {
	constexpr float levels[] = {0.005f, 0.01f, 0.02f, 0.05f, 0.10f, 0.20f};
	for (float level : levels) {
		DriveMetrics low = MeasureDrive<EffectType>(gain_name, 0.0f, level);
		DriveMetrics high = MeasureDrive<EffectType>(gain_name, 1.0f, level);
		std::printf("%-14s input %.3f low %.2fx %.1f%% high %.2fx %.1f%% H2 %.1f%% H3 %.1f%%\n", effect_name, level,
			low.rms_gain, low.thd_and_noise * 100.0f, high.rms_gain, high.thd_and_noise * 100.0f,
			high.second_harmonic * 100.0f, high.third_harmonic * 100.0f);
		if (level == 0.005f) {
			assert(high.thd_and_noise > low.thd_and_noise + 0.03f);
			assert(high.rms_gain > 0.5f && high.rms_gain < 7.0f);
		}
		if (level == 0.02f) {
			assert(low.thd_and_noise < 0.02f);
			assert(high.thd_and_noise > low.thd_and_noise + 0.18f);
			assert(high.rms_gain > 0.5f && high.rms_gain < 3.0f);
			if (asymmetric) assert(high.second_harmonic > 0.02f);
			else assert(high.second_harmonic < 0.005f && high.third_harmonic > 0.10f);
		}
		if (level == 0.10f) assert(high.rms_gain > 0.15f && high.rms_gain < 2.0f);
	}
	float low_two_tone = MeasureTwoToneResidual<EffectType>(gain_name, 0.0f);
	float high_two_tone = MeasureTwoToneResidual<EffectType>(gain_name, 1.0f);
	assert(high_two_tone > low_two_tone + 0.08f);
	CheckPluckDecay<EffectType>(gain_name);
}

void CheckOctaver() {
	TCSubNUp effect;
	effect.Init(SAMPLE_RATE);
	CheckMetadataAndBypass(effect);
	effect.SetParam("dry", 0.0f);
	effect.SetParam("up", 0.0f);
	effect.SetParam("sub", 0.75f);
	effect.SetParam("sub2", 0.0f);
	effect.SetParam("mode", 1.0f);
	float peak = 0.0f;
	float locked_energy = 0.0f;
	float recovered_energy = 0.0f;
	for (int sample = 0; sample < 120000; sample++) {
		bool silence = sample >= 50000 && sample < 76000;
		float input = silence ? 0.0f : 0.11f * sinf(2.0f * PI * 110.0f * sample / SAMPLE_RATE);
		float output = effect.Process(input);
		assert(std::isfinite(output));
		peak = fmaxf(peak, fabsf(output));
		if (sample >= 30000 && sample < 48000) locked_energy += output * output;
		if (sample >= 92000 && sample < 110000) recovered_energy += output * output;
	}
	assert(peak < 2.0f);
	assert(locked_energy > 1.0f);
	assert(recovered_energy > 1.0f);
}

int main() {
	CheckRouterActivation();
	TubeScreamer tube_screamer;
	KlonCentaur klon;
	BigMuffPi big_muff;
	FulltoneOCD ocd;
	CheckDrive(tube_screamer, "drive");
	CheckDrive(klon, "gain");
	CheckDrive(big_muff, "sustain");
	CheckDrive(ocd, "drive");
	CheckDriveCharacter<TubeScreamer>("TubeScreamer", "drive", false);
	CheckDriveCharacter<KlonCentaur>("KlonCentaur", "gain", true);
	CheckDriveCharacter<BigMuffPi>("BigMuffPi", "sustain", false);
	CheckDriveCharacter<FulltoneOCD>("FulltoneOCD", "drive", true);
	CheckOctaver();
	std::puts("DSP model smoke tests passed");
	return 0;
}