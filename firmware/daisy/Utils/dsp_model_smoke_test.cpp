#include "../include/effects/distortion/TubeScreamer.h"
#include "../include/effects/distortion/MXRMicroAmp.h"
#include "../include/effects/distortion/XoticEPBooster.h"
#include "../include/effects/distortion/KeeleyKatana.h"
#include "../include/effects/distortion/DallasRangemaster.h"
#include "../include/effects/distortion/TCSparkBooster.h"
#include "../include/effects/distortion/KlonCentaur.h"
#include "../include/effects/distortion/BigMuffPi.h"
#include "../include/effects/distortion/FulltoneOCD.h"
#include "../include/effects/distortion/BossBD2.h"
#include "../include/effects/distortion/ProCoRat2.h"
#include "../include/effects/distortion/SolaSoundToneBenderMkII.h"
#include "../include/effects/distortion/DallasArbiterFuzzFace.h"
#include "../include/effects/distortion/BossDS1.h"
#include "../include/effects/distortion/BossMT2.h"
#include "../include/effects/time/HallReverb.h"
#include "../include/effects/time/RoomReverb.h"
#include "../include/effects/time/BossDD3.h"
#include "../include/effects/time/CarbonCopy.h"
#include "../include/effects/time/CatalinbreadTopanga.h"
#include "../include/effects/time/EHXDeluxeMemoryMan.h"
#include "../include/effects/time/RaingerFXReverbX.h"
#include "../include/effects/time/EHXHolyGrailNano.h"
#include "../include/effects/time/BossRV6.h"
#include "../include/effects/time/DigitechPolara.h"
#include "../include/effects/time/TCHallOfFame2.h"
#include "../include/effects/time/EQDAfterneath.h"
#include "../include/effects/modulation/SubNUp.h"
#include "../include/effects/modulation/KillSwitch.h"
#include "../include/effects/modulation/Univibe.h"
#include "../include/effects/modulation/MXRPhase45.h"
#include "../include/effects/modulation/EHXSmallStone.h"
#include "../include/effects/modulation/BossPH2.h"
#include "../include/effects/modulation/EHXElectricMistress.h"
#include "../include/effects/modulation/MXRFlanger.h"
#include "../include/effects/modulation/BossVB2W.h"
#include "../include/effects/modulation/BossTR2.h"
#include "../include/effects/modulation/DemeterTremulator.h"
#include "../include/effects/modulation/MoogMF102.h"
#include "../include/effects/modulation/StrymonLex.h"
#include "../include/effects/modulation/PhaserCore.h"
#include "../include/effects/dynamics/Tuner.h"
#include "../include/effects/dynamics/MXRDynaComp.h"
#include "../include/effects/dynamics/Compressor.h"
#include "../include/effects/filter/QTron.h"
#include "../include/core/TempoClock.h"
#include "../include/core/EffectRegistry.h"
#include "../include/core/ThreeTrackLooper.h"
#include "../Router.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <limits>

static constexpr float SAMPLE_RATE = 48000.0f;
static constexpr float PI = 3.14159265359f;

class GainEffect : public Effect {
public:
	void Init(float sample_rate) override { (void)sample_rate; }
	float Process(float input) override { return input * 2.0f; }
	const char* GetName() const override { return "gain_test"; }
	EffectCategory GetCategory() const override { return EffectCategory::Dynamics; }
};

class CountingGainEffect : public GainEffect {
public:
	float Process(float input) override {
		calls++;
		return GainEffect::Process(input);
	}
	int calls = 0;
};

class TempoProbeEffect : public GainEffect {
public:
	void SetTempo(float bpm, bool restart_phase) override {
		last_bpm = bpm;
		restarted = restart_phase;
		updates++;
	}

	float last_bpm = 0.0f;
	bool restarted = false;
	int updates = 0;
};

void CheckRouterActivation() {
	Router router;
	assert(router.lanes[0].input == InputSource::In_1);
	assert(router.lanes[0].output == OutputDest::Out_1);
	assert(router.lanes[1].input == InputSource::In_2);
	assert(router.lanes[1].output == OutputDest::Out_2);
	assert(router.lanes[2].input == InputSource::In_None);
	assert(router.lanes[2].output == OutputDest::Out_None);
	assert(router.lanes[3].input == InputSource::In_None);
	assert(router.lanes[3].output == OutputDest::Out_None);

	auto dry_defaults = router.Process(0.125f, -0.25f);
	assert(dry_defaults.out1 == 0.125f);
	assert(dry_defaults.out2 == -0.25f);

	GainEffect effect;
	effect.Init(SAMPLE_RATE);
	router.lanes[0].Add(&effect);

	auto wet = router.Process(0.125f, -0.25f);
	assert(wet.out1 == 0.25f);
	assert(wet.out2 == -0.25f);

	router.lanes[0].SetEffectEnabled(0, false);
	auto dry_bypassed = router.Process(0.125f, -0.25f);
	assert(dry_bypassed.out1 == 0.125f);
	assert(dry_bypassed.out2 == -0.25f);
}

void CheckRouterParallelSplit() {
	Router router;
	CountingGainEffect shared;
	GainEffect path_a;
	GainEffect path_b;
	shared.Init(SAMPLE_RATE);
	path_a.Init(SAMPLE_RATE);
	path_b.Init(SAMPLE_RATE);
	router.lanes[0].Add(&shared);
	router.lanes[0].Add(&path_a);
	router.lanes[1].Add(&path_b);
	router.lanes[0].split_slot = 1;

	const auto output = router.Process(0.125f, -0.25f);
	assert(output.out1 == 0.5f);
	assert(output.out2 == 0.5f);
	assert(router.lanes[0].last_out == output.out1);
	assert(router.lanes[1].last_out == output.out2);
	assert(shared.calls == 1);
}

void CheckSplitBoundaryChanges() {
	Router::Lane lane;
	GainEffect first;
	GainEffect second;
	GainEffect inserted;
	lane.Add(&first);
	lane.Add(&second);
	lane.split_slot = 1;
	lane.Insert(0, &inserted);
	assert(lane.split_slot == 2);
	lane.Remove(0);
	assert(lane.split_slot == 1);
	lane.Remove(1);
	assert(lane.split_slot == 1);
	lane.Clear();
	assert(lane.split_slot == -1);
}

void CheckRouterTempoPropagation() {
	Router router;
	TempoProbeEffect first;
	TempoProbeEffect second;
	router.lanes[0].Add(&first);
	router.lanes[2].Add(&second);
	router.lanes[2].SetEffectEnabled(0, false);
	router.SetTempo(137.0f, true);
	assert(first.updates == 1 && second.updates == 1);
	assert(first.last_bpm == 137.0f && second.last_bpm == 137.0f);
	assert(first.restarted && second.restarted);
}

void CheckThreeTrackLooper() {
	ThreeTrackLooper looper;
	looper.Init(SAMPLE_RATE);

	auto dry = looper.Process(0.25f, -0.5f);
	assert(dry.left == 0.25f && dry.right == -0.5f);
	assert(looper.GetStatus(0).state == ThreeTrackLooper::State::Empty);

	assert(looper.Trigger(0));
	assert(looper.GetStatus(0).state == ThreeTrackLooper::State::Recording);
	assert(!looper.Trigger(1));
	const float recorded_left[] = {0.125f, 0.25f, -0.375f, 0.5f};
	const float recorded_right[] = {-0.5f, 0.375f, -0.25f, 0.125f};
	for (int frame = 0; frame < 4; ++frame) {
		auto output = looper.Process(recorded_left[frame], recorded_right[frame]);
		assert(output.left == recorded_left[frame]);
		assert(output.right == recorded_right[frame]);
	}
	assert(looper.Trigger(0));
	auto status = looper.GetStatus(0);
	assert(status.state == ThreeTrackLooper::State::Playing);
	assert(status.length_frames == 4 && status.position_frames == 0);

	for (int frame = 0; frame < 8; ++frame) {
		auto output = looper.Process(0.0f, 0.0f);
		const int source = frame % 4;
		assert(fabsf(output.left - recorded_left[source]) <= (1.0f / 32768.0f));
		assert(fabsf(output.right - recorded_right[source]) <= (1.0f / 32768.0f));
	}

	assert(looper.Trigger(0));
	status = looper.GetStatus(0);
	assert(status.state == ThreeTrackLooper::State::Paused);
	const uint32_t paused_position = status.position_frames;
	dry = looper.Process(0.2f, -0.2f);
	assert(dry.left == 0.2f && dry.right == -0.2f);
	assert(looper.GetStatus(0).position_frames == (paused_position + 1) % 4);
	assert(looper.Trigger(0));
	assert(looper.GetStatus(0).state == ThreeTrackLooper::State::Playing);

	looper.Init(SAMPLE_RATE);
	assert(looper.Trigger(0));
	looper.Process(0.1f, -0.1f);
	assert(looper.Trigger(0));
	assert(looper.Trigger(1));
	assert(looper.GetStatus(1).state == ThreeTrackLooper::State::Armed);
	looper.Process(0.2f, -0.2f);
	assert(looper.GetStatus(1).state == ThreeTrackLooper::State::Playing);
	assert(looper.Trigger(2));
	looper.Process(0.3f, -0.3f);
	assert(looper.GetStatus(2).state == ThreeTrackLooper::State::Playing);
	auto mixed = looper.Process(0.05f, -0.05f);
	assert(fabsf(mixed.left - 0.65f) < 0.0001f);
	assert(fabsf(mixed.right + 0.65f) < 0.0001f);
	assert(looper.Clear(1));
	assert(looper.GetStatus(1).state == ThreeTrackLooper::State::Empty);
	assert(looper.GetStatus(0).state == ThreeTrackLooper::State::Playing);
	assert(looper.GetStatus(2).state == ThreeTrackLooper::State::Playing);
	mixed = looper.Process(0.05f, -0.05f);
	assert(fabsf(mixed.left - 0.45f) < 0.0001f);
	assert(fabsf(mixed.right + 0.45f) < 0.0001f);
	assert(std::isfinite(mixed.left) && std::isfinite(mixed.right));

	looper.Init(SAMPLE_RATE);
	assert(looper.Trigger(0));
	for (int frame = 0; frame < 4; ++frame) looper.Process(0.1f * (frame + 1), 0.0f);
	assert(looper.Trigger(0));
	looper.Process(0.0f, 0.0f);
	assert(looper.GetStatus(0).position_frames == 1);
	assert(looper.Trigger(1));
	assert(looper.GetStatus(1).state == ThreeTrackLooper::State::Armed);
	for (int frame = 0; frame < 3; ++frame) looper.Process(0.0f, 0.0f);
	assert(looper.GetStatus(1).state == ThreeTrackLooper::State::Armed);
	const float synchronized_track[] = {0.5f, 0.6f, 0.7f, 0.8f};
	looper.Process(synchronized_track[0], 0.0f);
	assert(looper.Trigger(1));
	for (int frame = 1; frame < 4; ++frame) looper.Process(synchronized_track[frame], 0.0f);
	status = looper.GetStatus(1);
	assert(status.state == ThreeTrackLooper::State::Playing);
	assert(status.length_frames == 4 && status.position_frames == 0);
	mixed = looper.Process(0.0f, 0.0f);
	assert(fabsf(mixed.left - 0.6f) <= (2.0f / 32768.0f));
	mixed = looper.Process(0.0f, 0.0f);
	assert(fabsf(mixed.left - 0.2f) <= (2.0f / 32768.0f));
	assert(looper.Clear(0));
	assert(looper.GetStatus(1).length_frames == 4);
	assert(looper.Clear(1));
	assert(looper.Trigger(2));
	looper.Process(0.2f, 0.0f);
	looper.Process(0.3f, 0.0f);
	assert(looper.Trigger(2));
	assert(looper.GetStatus(2).length_frames == 2);

	looper.Init(SAMPLE_RATE);
	assert(looper.Trigger(2));
	for (uint32_t frame = 0; frame < ThreeTrackLooper::MaxFrames; ++frame) {
		looper.Process(0.0f, 0.0f);
	}
	status = looper.GetStatus(2);
	assert(status.state == ThreeTrackLooper::State::Playing);
	assert(status.length_frames == ThreeTrackLooper::MaxFrames);
	assert(status.position_frames == 0);
	looper.Process(0.0f, 0.0f);
	assert(looper.GetStatus(2).position_frames == 1);
	assert(!looper.Trigger(ThreeTrackLooper::TrackCount));
	assert(!looper.Clear(ThreeTrackLooper::TrackCount));
}

template <typename EffectType>
void CheckMetadataAndBypass(EffectType& effect) {
	for (int index = 0; index < effect.GetParamCount(); index++) {
		EffectParamInfo info;
		assert(effect.GetParamInfo(index, info));
		assert(std::isfinite(info.min) && std::isfinite(info.max));
		assert(info.min <= info.max);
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
float MeasureSmallSignalNoiseRms(const char* parameter, float value, float amplitude) {
	EffectType effect;
	effect.Init(SAMPLE_RATE);
	effect.SetParam(parameter, value);
	unsigned int state = 0x7a31d92bu;
	double energy = 0.0;
	constexpr int warmup_samples = 4096;
	constexpr int measured_samples = 48000;
	for (int sample = 0; sample < warmup_samples + measured_samples; ++sample) {
		state = state * 1664525u + 1013904223u;
		const float white = static_cast<float>((state >> 8) & 0xffffu) / 32767.5f - 1.0f;
		const float output = effect.Process(amplitude * white);
		assert(std::isfinite(output));
		if (sample >= warmup_samples) energy += output * output;
	}
	return sqrtf(static_cast<float>(energy / measured_samples));
}

template <typename EffectType>
float MeasureQuietToneRms(const char* parameter, float value, float amplitude) {
	EffectType effect;
	effect.Init(SAMPLE_RATE);
	effect.SetParam(parameter, value);
	double energy = 0.0;
	constexpr int warmup_samples = 4096;
	constexpr int measured_samples = 48000;
	for (int sample = 0; sample < warmup_samples + measured_samples; ++sample) {
		const float input = amplitude * sinf(2.0f * PI * 440.0f * sample / SAMPLE_RATE);
		const float output = effect.Process(input);
		assert(std::isfinite(output));
		if (sample >= warmup_samples) energy += output * output;
	}
	return sqrtf(static_cast<float>(energy / measured_samples));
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

float MeasureBossBD2Magnitude(float frequency, float tone, float input_amplitude) {
	BossBD2 effect;
	effect.Init(SAMPLE_RATE);
	effect.SetParam("gain", 0.0f);
	effect.SetParam("tone", tone);
	constexpr int warmup_samples = 8192;
	constexpr int measured_samples = 48000;
	double cosine = 0.0;
	double sine = 0.0;
	for (int sample = 0; sample < warmup_samples + measured_samples; ++sample) {
		float input = input_amplitude * sinf(2.0f * PI * frequency * sample / SAMPLE_RATE);
		float output = effect.Process(input);
		assert(std::isfinite(output));
		if (sample < warmup_samples) continue;
		int measured = sample - warmup_samples;
		cosine += output * cosf(2.0f * PI * frequency * measured / SAMPLE_RATE);
		sine += output * sinf(2.0f * PI * frequency * measured / SAMPLE_RATE);
	}
	return 2.0f * hypotf(static_cast<float>(cosine), static_cast<float>(sine)) / measured_samples;
}

float MeasureBossBD2RmsGain(float input_amplitude) {
	BossBD2 effect;
	effect.Init(SAMPLE_RATE);
	effect.SetParam("gain", 0.75f);
	constexpr int warmup_samples = 4096;
	constexpr int measured_samples = 16384;
	double energy = 0.0;
	for (int sample = 0; sample < warmup_samples + measured_samples; ++sample) {
		float input = input_amplitude * sinf(2.0f * PI * 375.0f * sample / SAMPLE_RATE);
		float output = effect.Process(input);
		assert(std::isfinite(output));
		if (sample >= warmup_samples) energy += output * output;
	}
	float rms = sqrtf(static_cast<float>(energy / measured_samples));
	return rms / (input_amplitude / sqrtf(2.0f));
}

void CheckBossBD2Character() {
	BossBD2 effect;
	effect.Init(SAMPLE_RATE);
	CheckMetadataAndBypass(effect);
	CheckDrive(effect, "gain");

	DriveMetrics clean = MeasureDrive<BossBD2>("gain", 0.0f, 0.02f);
	DriveMetrics driven = MeasureDrive<BossBD2>("gain", 1.0f, 0.02f);
	std::printf("BossBD2       clean THD %.1f%% driven THD %.1f%% H2 %.1f%% H3 %.1f%%\n",
		clean.thd_and_noise * 100.0f, driven.thd_and_noise * 100.0f,
		driven.second_harmonic * 100.0f, driven.third_harmonic * 100.0f);
	assert(clean.thd_and_noise < 0.03f);
	assert(driven.thd_and_noise > clean.thd_and_noise + 0.18f);
	assert(driven.third_harmonic > 0.08f);

	float quiet_gain = MeasureBossBD2RmsGain(0.005f);
	float loud_gain = MeasureBossBD2RmsGain(0.10f);
	std::printf("BossBD2       touch gain quiet %.2fx loud %.2fx\n", quiet_gain, loud_gain);
	assert(loud_gain < quiet_gain * 0.65f);

	float dark_ratio = MeasureBossBD2Magnitude(4000.0f, 0.0f, 0.005f)
		/ MeasureBossBD2Magnitude(440.0f, 0.0f, 0.005f);
	float bright_ratio = MeasureBossBD2Magnitude(4000.0f, 1.0f, 0.005f)
		/ MeasureBossBD2Magnitude(440.0f, 1.0f, 0.005f);
	std::printf("BossBD2       HF/440 dark %.3f bright %.3f\n", dark_ratio, bright_ratio);
	assert(bright_ratio > dark_ratio * 2.5f);

	float bass_60 = MeasureBossBD2Magnitude(60.0f, 1.0f, 0.005f);
	float bass_120 = MeasureBossBD2Magnitude(120.0f, 1.0f, 0.005f);
	float bass_300 = MeasureBossBD2Magnitude(300.0f, 1.0f, 0.005f);
	std::printf("BossBD2       bass magnitudes 60=%.5f 120=%.5f 300=%.5f\n",
		bass_60, bass_120, bass_300);
	assert(bass_120 > bass_60 * 1.059f);
	assert(bass_120 > bass_300 * 1.059f);

	float clean_two_tone = MeasureTwoToneResidual<BossBD2>("gain", 0.0f);
	float driven_two_tone = MeasureTwoToneResidual<BossBD2>("gain", 1.0f);
	assert(driven_two_tone > clean_two_tone + 0.08f);
	CheckPluckDecay<BossBD2>("gain");
}

void CheckBossBD2Registry() {
	Effect* effect = EffectRegistry::Create("boss_bd2", SAMPLE_RATE);
	assert(effect != nullptr);
	assert(strcmp(effect->GetName(), "BossBD2") == 0);
	assert(effect->GetCategory() == EffectCategory::Distortion);
	assert(strcmp(effect->GetParamList(), "gain,tone,level") == 0);
	for (int index = 0; index < effect->GetParamCount(); ++index) {
		EffectParamInfo info;
		assert(effect->GetParamInfo(index, info));
		assert(strcmp(info.scale, "linear") == 0);
	}
	delete effect;
}

float MeasureQTronGain(float amplitude, float frequency, float drive, float response,
	float mode, int warmup_samples = 48000, int measured_samples = 12000) {
	QTron effect;
	effect.Init(SAMPLE_RATE);
	effect.SetParam("gain", 0.72f);
	effect.SetParam("peak", 0.48f);
	effect.SetParam("range", 0.0f);
	effect.SetParam("drive", drive);
	effect.SetParam("response", response);
	effect.SetParam("mode", mode);
	double energy = 0.0;
	for (int sample = 0; sample < warmup_samples + measured_samples; ++sample) {
		float input = amplitude * sinf(2.0f * PI * frequency * sample / SAMPLE_RATE);
		float output = effect.Process(input);
		assert(std::isfinite(output));
		if (sample >= warmup_samples) energy += output * output;
	}
	float output_rms = sqrtf(static_cast<float>(energy / measured_samples));
	return output_rms / (amplitude / sqrtf(2.0f));
}

float MeasureQTronOnset(float response) {
	QTron effect;
	effect.Init(SAMPLE_RATE);
	effect.SetParam("gain", 0.85f);
	effect.SetParam("peak", 0.35f);
	effect.SetParam("range", 0.0f);
	effect.SetParam("drive", 0.0f);
	effect.SetParam("response", response);
	effect.SetParam("mode", 0.0f);
	double energy = 0.0;
	for (int sample = 0; sample < 720; ++sample) {
		float input = 0.25f * sinf(2.0f * PI * 1000.0f * sample / SAMPLE_RATE);
		float output = effect.Process(input);
		if (sample >= 240) energy += output * output;
	}
	return sqrtf(static_cast<float>(energy / 480.0));
}

void CheckQTron() {
	QTron effect;
	effect.Init(SAMPLE_RATE);
	CheckMetadataAndBypass(effect);
	assert(strcmp(effect.GetParamList(), "gain,peak,boost,range,drive,response,mode") == 0);

	for (int mode = 0; mode < 4; ++mode) {
		for (int switches = 0; switches < 8; ++switches) {
			effect.Init(SAMPLE_RATE);
			effect.SetParam("gain", switches & 1 ? 1.0f : 0.0f);
			effect.SetParam("peak", switches & 2 ? 1.0f : 0.0f);
			effect.SetParam("boost", switches & 4 ? 1.0f : 0.0f);
			effect.SetParam("range", switches & 1 ? 1.0f : 0.0f);
			effect.SetParam("drive", switches & 2 ? 1.0f : 0.0f);
			effect.SetParam("response", switches & 4 ? 1.0f : 0.0f);
			effect.SetParam("mode", static_cast<float>(mode));
		for (int sample = 0; sample < 24000; ++sample) {
			float input = 0.35f * sinf(2.0f * PI * 1379.0f * sample / SAMPLE_RATE);
			float output = effect.Process(input);
			assert(std::isfinite(output));
			assert(fabsf(output) < 2.0f);
		}
		}
	}

	float up_quiet = MeasureQTronGain(0.006f, 1000.0f, 0.0f, 0.0f, 0.0f);
	float up_loud = MeasureQTronGain(0.20f, 1000.0f, 0.0f, 0.0f, 0.0f);
	float down_quiet = MeasureQTronGain(0.006f, 1000.0f, 1.0f, 0.0f, 0.0f);
	float down_loud = MeasureQTronGain(0.20f, 1000.0f, 1.0f, 0.0f, 0.0f);
	std::printf("Q-Tron LP gains: up quiet=%.3f loud=%.3f, down quiet=%.3f loud=%.3f\n",
		up_quiet, up_loud, down_quiet, down_loud);
	assert(up_loud > up_quiet * 1.8f);
	assert(down_loud < down_quiet * 0.70f);

	float mode_gain[4];
	for (int mode = 0; mode < 4; ++mode)
		mode_gain[mode] = MeasureQTronGain(0.03f, 900.0f, 0.0f, 0.0f, static_cast<float>(mode));
	std::printf("Q-Tron modes: LP=%.3f BP=%.3f HP=%.3f MIX=%.3f\n",
		mode_gain[0], mode_gain[1], mode_gain[2], mode_gain[3]);
	assert(mode_gain[2] > mode_gain[0] * 2.0f);
	assert(fabsf(mode_gain[3] - mode_gain[2]) > 0.15f);
	assert(fabsf(mode_gain[1] - mode_gain[0]) > 0.10f);

	float fast_onset = MeasureQTronOnset(0.0f);
	float slow_onset = MeasureQTronOnset(1.0f);
	std::printf("Q-Tron onset RMS: fast=%.5f slow=%.5f\n", fast_onset, slow_onset);
	assert(fast_onset > slow_onset * 1.35f);

	QTron release;
	release.Init(SAMPLE_RATE);
	release.SetParam("gain", 1.0f);
	release.SetParam("peak", 0.35f);
	release.SetParam("mode", 0.0f);
	for (int sample = 0; sample < 12000; ++sample)
		release.Process(0.30f * sinf(2.0f * PI * 120.0f * sample / SAMPLE_RATE));
	double early_energy = 0.0;
	double late_energy = 0.0;
	for (int sample = 0; sample < 72000; ++sample) {
		float input = 0.006f * sinf(2.0f * PI * 1000.0f * sample / SAMPLE_RATE);
		float output = release.Process(input);
		if (sample < 2400) early_energy += output * output;
		if (sample >= 69600) late_energy += output * output;
	}
	std::printf("Q-Tron release energy: early=%.7f late=%.7f\n", early_energy, late_energy);
	assert(late_energy < early_energy * 0.35);

	Effect* registered = EffectRegistry::Create("ehx_qtron", SAMPLE_RATE);
	assert(registered != nullptr);
	assert(strcmp(registered->GetName(), "QTron") == 0);
	assert(registered->GetCategory() == EffectCategory::Filter);
	assert(registered->GetParamCount() == 7);
	EffectParamInfo mode_info;
	assert(registered->GetParamInfo(6, mode_info));
	assert(strcmp(mode_info.kind, "enum") == 0);
	assert(strcmp(mode_info.options, "LP,BP,HP,MIX") == 0);
	delete registered;
}

template <typename ReverbType>
float CheckReverb(const char* name) {
	ReverbType effect;
	effect.Init(SAMPLE_RATE);
	CheckMetadataAndBypass(effect);
	effect.Init(SAMPLE_RATE);
	effect.SetParam("mix", 1.0f);
	for (int sample = 0; sample < 24000; ++sample) effect.Process(0.0f);

	double early_energy = 0.0;
	double late_energy = 0.0;
	double mean = 0.0;
	float peak = 0.0f;
	int first_wet_sample = -1;
	for (int sample = 0; sample < 192000; ++sample) {
		float output = effect.Process(sample == 0 ? 0.5f : 0.0f);
		assert(std::isfinite(output));
		if (first_wet_sample < 0 && fabsf(output) > 1.0e-4f) first_wet_sample = sample;
		peak = fmaxf(peak, fabsf(output));
		if (sample >= 12000 && sample < 48000) early_energy += output * output;
		if (sample >= 144000 && sample < 192000) {
			late_energy += output * output;
			mean += output / 48000.0;
		}
	}
	assert(first_wet_sample > 500);
	assert(peak > 0.001f && peak < 1.0f);
	assert(early_energy > 1.0e-5);
	assert(late_energy < early_energy);
	assert(fabs(mean) < 0.001);
	float tail_ratio = static_cast<float>(late_energy / early_energy);
	std::printf("%-14s late/early tail energy %.6f\n", name, tail_ratio);
	return tail_ratio;
}

template <typename ReverbType>
float MeasureModeledReverbEnergy(int mode, const char* wet_parameter) {
	ReverbType effect;
	effect.Init(SAMPLE_RATE);
	effect.SetParam(wet_parameter, 1.0f);
	effect.SetParam("mode", static_cast<float>(mode));
	double energy = 0.0;
	float peak = 0.0f;
	for (int sample = 0; sample < 144000; ++sample) {
		const float output = effect.Process(sample == 0 ? 0.5f : 0.0f);
		assert(std::isfinite(output));
		assert(fabsf(output) <= 8.0f);
		peak = fmaxf(peak, fabsf(output));
		if (sample >= 12000) energy += output * output;
	}
	assert(peak > 0.001f && peak < 2.0f);
	return static_cast<float>(energy);
}

template <typename ReverbType>
void CheckModeledReverb(const char* registry_name,
	                    const char* wet_parameter,
	                    int mode_count,
	                    int parameter_count) {
	ReverbType effect;
	effect.Init(SAMPLE_RATE);
	assert(effect.GetParamCount() == parameter_count);
	assert(effect.GetCategory() == EffectCategory::Time);
	CheckMetadataAndBypass(effect);
	EffectParamInfo mode_info;
	assert(effect.GetParamInfo(0, mode_info));
	assert(strcmp(mode_info.name, "mode") == 0);
	assert(strcmp(mode_info.kind, "enum") == 0);
	assert(mode_info.max == static_cast<float>(mode_count - 1));
	assert(strlen(mode_info.options) > 0);

	float minimum_energy = std::numeric_limits<float>::max();
	float maximum_energy = 0.0f;
	for (int mode = 0; mode < mode_count; ++mode) {
		const float energy = MeasureModeledReverbEnergy<ReverbType>(mode, wet_parameter);
		minimum_energy = fminf(minimum_energy, energy);
		maximum_energy = fmaxf(maximum_energy, energy);
	}
	assert(maximum_energy > 0.0f);
	assert(maximum_energy > minimum_energy * 1.02f);

	Effect* registered = EffectRegistry::Create(registry_name, SAMPLE_RATE);
	assert(registered != nullptr);
	assert(registered->GetCategory() == EffectCategory::Time);
	assert(registered->GetParamCount() == parameter_count);
	delete registered;
	std::printf("%-24s mode tail-energy range %.7f..%.7f\n", registry_name,
	            minimum_energy, maximum_energy);
}

float MeasureAfterneathTail(float length, float reflect) {
	EQDAfterneath effect;
	effect.Init(SAMPLE_RATE);
	effect.SetParam("mix", 1.0f);
	effect.SetParam("length", length);
	effect.SetParam("reflect", reflect);
	double early = 0.0;
	double late = 0.0;
	for (int sample = 0; sample < 192000; ++sample) {
		const float output = effect.Process(sample == 0 ? 0.5f : 0.0f);
		assert(std::isfinite(output));
		assert(fabsf(output) <= 8.0f);
		if (sample >= 12000 && sample < 48000) early += output * output;
		if (sample >= 120000) late += output * output;
	}
	assert(early > 1.0e-6);
	return static_cast<float>(late);
}

void CheckEQDAfterneath() {
	EQDAfterneath effect;
	effect.Init(SAMPLE_RATE);
	assert(strcmp(effect.GetName(), "eqd_afterneath") == 0);
	assert(effect.GetCategory() == EffectCategory::Time);
	assert(strcmp(effect.GetParamList(), "length,diffuse,dampen,drag,mode,reflect,mix") == 0);
	assert(effect.GetParamCount() == 7);
	CheckMetadataAndBypass(effect);
	EffectParamInfo mode_info;
	assert(effect.GetParamInfo(4, mode_info));
	assert(strcmp(mode_info.name, "mode") == 0);
	assert(strcmp(mode_info.options,
	              "Unquantized,Unquantized with Slew,Unquantized Volt/Octave,Chromatic,Minor,Lydian Major,Pentatonic,Octaves & Fifths,Octaves") == 0);

	float minimum_energy = std::numeric_limits<float>::max();
	float maximum_energy = 0.0f;
	for (int mode = 0; mode < 9; ++mode) {
		effect.Init(SAMPLE_RATE);
		effect.SetParam("mix", 1.0f);
		effect.SetParam("drag", 0.29f);
		effect.SetParam("mode", static_cast<float>(mode));
		double energy = 0.0;
		float peak = 0.0f;
		for (int sample = 0; sample < 96000; ++sample) {
			const float output = effect.Process(sample == 0 ? 0.5f : 0.0f);
			assert(std::isfinite(output));
			assert(fabsf(output) <= 8.0f);
			peak = fmaxf(peak, fabsf(output));
			if (sample >= 6000) energy += output * output;
		}
		assert(peak > 0.001f);
		minimum_energy = fminf(minimum_energy, static_cast<float>(energy));
		maximum_energy = fmaxf(maximum_energy, static_cast<float>(energy));
	}
	assert(maximum_energy > minimum_energy * 1.02f);
	const float short_tail = MeasureAfterneathTail(0.0f, 0.0f);
	const float long_tail = MeasureAfterneathTail(1.0f, 1.0f);
	assert(long_tail > short_tail * 1.2f);
	Effect* registered = EffectRegistry::Create("eqd_afterneath", SAMPLE_RATE);
	assert(registered != nullptr && registered->GetParamCount() == 7);
	delete registered;
	std::printf("Afterneath V3 tail %.7f -> %.7f; mode energy %.5f..%.5f\n",
	            short_tail, long_tail, minimum_energy, maximum_energy);
}

template <typename DelayType>
void CheckDelay(const char* name, const char* feedback_name, bool has_modulation) {
	DelayType effect;
	effect.Init(SAMPLE_RATE);
	CheckMetadataAndBypass(effect);
	effect.Init(SAMPLE_RATE);
	effect.SetParam("time", 0.100f);
	effect.SetParam(feedback_name, 0.0f);
	effect.SetParam("mix", 1.0f);
	if (has_modulation) effect.SetParam("mod_depth", 0.0f);
	for (int sample = 0; sample < 12000; ++sample) effect.Process(0.0f);

	int first_wet_sample = -1;
	for (int sample = 0; sample < 6000; ++sample) {
		float output = effect.Process(sample == 0 ? 0.5f : 0.0f);
		assert(std::isfinite(output));
		if (first_wet_sample < 0 && fabsf(output) > 0.01f) first_wet_sample = sample;
	}
	std::printf("%-14s first repeat at %d samples\n", name, first_wet_sample);
	assert(first_wet_sample >= 4798 && first_wet_sample <= 4802);

	effect.Init(SAMPLE_RATE);
	effect.SetParam("time", 0.050f);
	effect.SetParam(feedback_name, 0.72f);
	effect.SetParam("mix", 1.0f);
	if (has_modulation) effect.SetParam("mod_depth", 0.0f);
	for (int sample = 0; sample < 12000; ++sample) effect.Process(0.0f);
	float first_peak = 0.0f;
	float second_peak = 0.0f;
	for (int sample = 0; sample < 8000; ++sample) {
		float output = effect.Process(sample == 0 ? 0.5f : 0.0f);
		assert(std::isfinite(output));
		assert(fabsf(output) < 2.0f);
		if (sample >= 2350 && sample < 2500) first_peak = fmaxf(first_peak, fabsf(output));
		if (sample >= 4700 && sample < 5000) second_peak = fmaxf(second_peak, fabsf(output));
	}
	assert(first_peak > 0.45f);
	assert(second_peak > 0.01f && second_peak < first_peak);
}

template <typename DelayType>
float MeasureSecondRepeatPeak(const char* feedback_name, bool has_modulation) {
	DelayType effect;
	effect.Init(SAMPLE_RATE);
	effect.SetParam("time", 0.050f);
	effect.SetParam(feedback_name, 0.75f);
	effect.SetParam("mix", 1.0f);
	if (has_modulation) effect.SetParam("mod_depth", 0.0f);
	for (int sample = 0; sample < 12000; ++sample) effect.Process(0.0f);
	float peak = 0.0f;
	for (int sample = 0; sample < 5200; ++sample) {
		float input = sample == 0 ? 0.5f : 0.0f;
		float output = effect.Process(input);
		if (sample >= 4700) peak = fmaxf(peak, fabsf(output));
	}
	return peak;
}

float MeasureOctaveMagnitude(const char* voice, float frequency) {
	SubNUp effect;
	effect.Init(SAMPLE_RATE);
	effect.SetParam("dry", 0.0f);
	effect.SetParam("up", strcmp(voice, "up") == 0 ? 1.0f : 0.0f);
	effect.SetParam("sub", strcmp(voice, "sub") == 0 ? 1.0f : 0.0f);
	effect.SetParam("sub2", strcmp(voice, "sub2") == 0 ? 1.0f : 0.0f);
	constexpr int warmup_samples = 8192;
	constexpr int measured_samples = 32768;
	double cosine = 0.0;
	double sine = 0.0;
	for (int sample = 0; sample < warmup_samples + measured_samples; ++sample) {
		float input = 0.2f * sinf(2.0f * PI * 375.0f * sample / SAMPLE_RATE);
		float output = effect.Process(input);
		assert(std::isfinite(output));
		if (sample < warmup_samples) continue;
		int measured = sample - warmup_samples;
		cosine += output * cosf(2.0f * PI * frequency * measured / SAMPLE_RATE);
		sine += output * sinf(2.0f * PI * frequency * measured / SAMPLE_RATE);
	}
	return 2.0f * hypotf(static_cast<float>(cosine), static_cast<float>(sine)) / measured_samples;
}

void CheckOctaver() {
	SubNUp effect;
	effect.Init(SAMPLE_RATE);
	CheckMetadataAndBypass(effect);
	float up = MeasureOctaveMagnitude("up", 750.0f);
	float sub = MeasureOctaveMagnitude("sub", 187.5f);
	float sub2 = MeasureOctaveMagnitude("sub2", 93.75f);
	float original = MeasureOctaveMagnitude("up", 375.0f);
	std::printf("Octaver magnitudes: up=%.4f sub=%.4f sub2=%.4f original leak=%.4f\n", up, sub, sub2, original);
	assert(up > 0.03f && sub > 0.03f && sub2 > 0.02f);
	assert(up > original * 2.0f);
}

void CheckTempoClock() {
	TempoClock tempo;
	tempo.Init(SAMPLE_RATE);
	assert(fabsf(tempo.Bpm() - 120.0f) < 0.001f);
	assert(fabsf(tempo.SamplesPerBeat() - 24000.0f) < 0.001f);

	tempo.Advance(12000);
	assert(fabsf(tempo.BeatPhase() - 0.5f) < 0.001f);
	tempo.Advance(12000);
	assert(tempo.BeatCount() == 1);
	assert(tempo.BeatPhase() < 0.001f);

	assert(!tempo.Tap(1000));
	assert(tempo.Tap(1500));
	assert(fabsf(tempo.Bpm() - 120.0f) < 0.001f);
	assert(tempo.Tap(2020));
	assert(tempo.Tap(2500));
	assert(fabsf(tempo.Bpm() - 120.0f) < 0.5f);

	assert(!tempo.Tap(5001));
	assert(tempo.TapCount() == 1);
	assert(fabsf(tempo.Bpm() - 120.0f) < 0.5f);

	tempo.SetBpm(90.0f);
	assert(fabsf(tempo.Bpm() - 90.0f) < 0.001f);
	assert(tempo.TapCount() == 0);
	assert(fabsf(tempo.SubdivisionSamples(0.25f) - 8000.0f) < 0.001f);
}

void CheckKillSwitch() {
	KillSwitch effect;
	effect.Init(SAMPLE_RATE);
	CheckMetadataAndBypass(effect);
	assert(effect.GetParam("kill") == 1.0f);
	assert(effect.GetParam("mode") == 1.0f);
	assert(effect.Process(0.25f) == 0.0f);

	effect.SetParam("mode", 0.0f);
	effect.SetParam("kill", 1.0f);
	for (int sample = 0; sample < 2000; ++sample) {
		assert(fabsf(effect.Process(0.25f) - 0.25f) < 0.0001f);
	}

	effect.SetParam("mode", 1.0f);
	for (int sample = 0; sample < 960; ++sample) effect.Process(0.25f);
	assert(fabsf(effect.Process(0.25f)) < 0.000025f);
	effect.SetParam("kill", 0.0f);
	for (int sample = 0; sample < 960; ++sample) effect.Process(0.25f);
	assert(fabsf(effect.Process(0.25f) - 0.25f) < 0.000025f);

	effect.Init(SAMPLE_RATE);
	effect.SetParam("mode", 2.0f);
	effect.SetParam("kill", 0.0f);
	effect.SetParam("rate", 10.0f);
	effect.SetTempo(60.0f, true);
	effect.SetParam("duty", 25.0f);
	effect.SetParam("fade", 0.1f);
	int transitions = 0;
	int open_samples = 0;
	bool was_open = true;
	float previous = 0.0f;
	float largest_jump = 0.0f;
	for (int sample = 0; sample < 48000; ++sample) {
		float output = effect.Process(0.25f);
		assert(std::isfinite(output));
		assert(output >= 0.0f && output <= 0.25f);
		largest_jump = fmaxf(largest_jump, fabsf(output - previous));
		bool is_open = output > 0.125f;
		if (is_open) ++open_samples;
		if (is_open != was_open) ++transitions;
		was_open = is_open;
		previous = output;
	}
	float open_fraction = static_cast<float>(open_samples) / 48000.0f;
	std::printf("KillSwitch stutter: edges=%d open=%.3f max_jump=%.5f\n",
	            transitions,
	            open_fraction,
	            largest_jump);
	assert(transitions >= 19 && transitions <= 21);
	assert(open_fraction > 0.22f && open_fraction < 0.28f);
	assert(largest_jump < 0.06f);

	effect.Init(SAMPLE_RATE);
	effect.SetParam("mode", 2.0f);
	effect.SetParam("kill", 0.0f);
	effect.SetParam("sync", 1.0f);
	effect.SetParam("division", 5.0f);
	effect.SetParam("fade", 0.1f);
	effect.SetTempo(120.0f, true);
	int bpm_transitions = 0;
	was_open = true;
	for (int sample = 0; sample < 48000; ++sample) {
		bool is_open = effect.Process(0.25f) > 0.125f;
		if (is_open != was_open) ++bpm_transitions;
		was_open = is_open;
	}
	std::printf("KillSwitch BPM sync: 120 BPM 1/16 edges=%d\n", bpm_transitions);
	assert(bpm_transitions >= 15 && bpm_transitions <= 17);

	effect.SetParam("division", 3.0f);
	effect.SetTempo(120.0f, true);
	bpm_transitions = 0;
	was_open = true;
	for (int sample = 0; sample < 48000; ++sample) {
		bool is_open = effect.Process(0.25f) > 0.125f;
		if (is_open != was_open) ++bpm_transitions;
		was_open = is_open;
	}
	assert(bpm_transitions >= 7 && bpm_transitions <= 9);
	for (int sample = 0; sample < 7000; ++sample) effect.Process(0.25f);
	float before_restart = effect.Process(0.25f);
	effect.SetTempo(120.0f, true);
	float after_restart = 0.0f;
	for (int sample = 0; sample < 50; ++sample) after_restart = effect.Process(0.25f);
	assert(before_restart < 0.01f);
	assert(after_restart > 0.20f);

	Effect* registered = EffectRegistry::Create("killswitch", SAMPLE_RATE);
	assert(registered != nullptr);
	assert(strcmp(registered->GetName(), "KillSwitch") == 0);
	assert(registered->GetCategory() == EffectCategory::Modulation);
	assert(registered->GetParamCount() == 7);
	delete registered;
}

EffectTelemetry FeedTuner(Tuner& effect, float frequency, int sample_count, float amplitude = 0.1f) {
	for (int sample = 0; sample < sample_count; ++sample) {
		const float input = amplitude * sinf(2.0f * PI * frequency * sample / SAMPLE_RATE);
		effect.Process(input);
	}
	EffectTelemetry telemetry;
	assert(effect.GetTelemetry(telemetry));
	return telemetry;
}

EffectTelemetry FeedGuitarTuner(Tuner& effect, float frequency, int sample_count) {
	for (int sample = 0; sample < sample_count; ++sample) {
		const float phase = 2.0f * PI * frequency * sample / SAMPLE_RATE;
		const float input = 0.025f * sinf(phase)
		                  + 0.100f * sinf(2.0f * phase + 0.2f)
		                  + 0.055f * sinf(3.0f * phase - 0.3f)
		                  + 0.025f * sinf(4.0f * phase + 0.5f);
		effect.Process(input);
	}
	EffectTelemetry telemetry;
	assert(effect.GetTelemetry(telemetry));
	return telemetry;
}

int MeasureTunerAcquisition(Tuner& effect, float frequency, int sample_limit) {
	for (int sample = 0; sample < sample_limit; ++sample) {
		const float input = 0.1f * sinf(2.0f * PI * frequency * sample / SAMPLE_RATE);
		effect.Process(input);
		EffectTelemetry telemetry;
		effect.GetTelemetry(telemetry);
		if (telemetry.valid) return sample + 1;
	}
	return -1;
}

void CheckTuner() {
	Tuner effect;
	effect.Init(SAMPLE_RATE);
	EffectTelemetry telemetry = FeedTuner(effect, 440.0f, 14000);
	std::printf("Tuner A4: valid=%d note=%d frequency=%.3f cents=%.2f confidence=%.3f\n",
	            telemetry.valid, telemetry.note, telemetry.frequency_hz, telemetry.cents, telemetry.confidence);
	assert(telemetry.valid);
	assert(telemetry.note == 69);
	assert(fabsf(telemetry.cents) < 2.0f);
	assert(telemetry.confidence > 0.8f);
	assert(effect.Process(0.25f) == 0.0f);

	effect.Init(SAMPLE_RATE);
	telemetry = FeedTuner(effect, 82.4069f, 18000);
	assert(telemetry.valid);
	assert(telemetry.note == 40);
	assert(fabsf(telemetry.cents) < 2.0f);

	Tuner hum_effect;
	hum_effect.Init(SAMPLE_RATE);
	for (int sample = 0; sample < 48000; ++sample) {
		const float target_phase = 2.0f * PI * 110.0f * sample / SAMPLE_RATE;
		const float hum_phase = 2.0f * PI * 60.0f * sample / SAMPLE_RATE;
		const float input = 0.025f * sinf(target_phase)
		                  + 0.018f * sinf(2.0f * target_phase + 0.2f)
		                  + 0.040f * sinf(hum_phase);
		hum_effect.Process(input);
	}
	hum_effect.GetTelemetry(telemetry);
	const float hum_error_cents = 1200.0f * log2f(telemetry.frequency_hz / 110.0f);
	std::printf("Tuner hum-contaminated A2: measured=%.3f error=%.2f cents confidence=%.3f\n",
	            telemetry.frequency_hz, hum_error_cents, telemetry.confidence);
	assert(telemetry.valid);
	assert(telemetry.note == 45);
	assert(fabsf(hum_error_cents) < 3.0f);

	effect.Init(SAMPLE_RATE);
	telemetry = FeedTuner(effect, 110.0f, 18000, 0.002f);
	assert(telemetry.valid);
	assert(telemetry.note == 45);
	assert(fabsf(telemetry.cents) < 2.0f);

	Tuner idle_interference_effect;
	idle_interference_effect.Init(SAMPLE_RATE);
	telemetry = FeedTuner(idle_interference_effect, 114.0f, 18000, 0.0012f);
	assert(!telemetry.valid);

	Tuner live_level_effect;
	live_level_effect.Init(SAMPLE_RATE);
	unsigned int live_noise_state = 0x2468aceu;
	for (int sample = 0; sample < 48000; ++sample) {
		live_noise_state = live_noise_state * 1664525u + 1013904223u;
		const float noise = (static_cast<float>((live_noise_state >> 8) & 0xffffu) / 32767.5f - 1.0f) * 0.010f;
		const float input = 0.012f * sinf(2.0f * PI * 110.0f * sample / SAMPLE_RATE) + noise;
		live_level_effect.Process(input);
	}
	live_level_effect.GetTelemetry(telemetry);
	std::printf("Tuner live-level noisy A2: valid=%d frequency=%.3f confidence=%.3f\n",
	            telemetry.valid, telemetry.frequency_hz, telemetry.confidence);
	assert(telemetry.valid);
	assert(telemetry.note == 45);
	assert(fabsf(telemetry.cents) < 15.0f);
	assert(telemetry.confidence < 0.9f);

	Tuner low_e_effect;
	low_e_effect.Init(SAMPLE_RATE);
	unsigned int low_e_noise_state = 0x82e4069u;
	int low_e_valid_readings = 0;
	for (int sample = 0; sample < 48000; ++sample) {
		low_e_noise_state = low_e_noise_state * 1664525u + 1013904223u;
		const float noise = (static_cast<float>((low_e_noise_state >> 8) & 0xffffu) / 32767.5f - 1.0f) * 0.008f;
		const float phase = 2.0f * PI * 82.4069f * sample / SAMPLE_RATE;
		const float input = 0.010f * sinf(phase)
		                  + 0.014f * sinf(2.0f * phase + 0.2f)
		                  + 0.007f * sinf(3.0f * phase - 0.3f)
		                  + 0.004f * sinf(2.0f * PI * 60.0f * sample / SAMPLE_RATE)
		                  + noise;
		low_e_effect.Process(input);
		if (sample > 12000 && (sample % 1024) == 1023) {
			low_e_effect.GetTelemetry(telemetry);
			if (telemetry.valid && telemetry.note == 40) ++low_e_valid_readings;
		}
	}
	low_e_effect.GetTelemetry(telemetry);
	const float low_e_error_cents = 1200.0f * log2f(telemetry.frequency_hz / 82.4069f);
	std::printf("Tuner noisy harmonic E2: valid readings=%d measured=%.3f error=%.2f cents confidence=%.3f\n",
	            low_e_valid_readings, telemetry.frequency_hz, low_e_error_cents, telemetry.confidence);
	assert(low_e_valid_readings >= 30);
	assert(telemetry.valid);
	assert(telemetry.note == 40);
	assert(fabsf(low_e_error_cents) < 5.0f);

	const float guitar_frequencies[] = {75.0f, 82.4069f, 110.0f, 146.8324f,
	                                    196.0f, 246.9417f, 329.6276f, 500.0f};
	for (float frequency : guitar_frequencies) {
		Tuner sweep_effect;
		sweep_effect.Init(SAMPLE_RATE);
		telemetry = FeedTuner(sweep_effect, frequency, 18000);
		const float error_cents = 1200.0f * log2f(telemetry.frequency_hz / frequency);
		std::printf("Tuner sweep %.3f Hz: measured=%.3f error=%.2f cents confidence=%.3f\n",
		            frequency, telemetry.frequency_hz, error_cents, telemetry.confidence);
		assert(telemetry.valid);
		assert(fabsf(error_cents) < 1.0f);
	}

	Tuner guitar_effect;
	guitar_effect.Init(SAMPLE_RATE);
	telemetry = FeedGuitarTuner(guitar_effect, 110.0f, 18000);
	const float guitar_error_cents = 1200.0f * log2f(telemetry.frequency_hz / 110.0f);
	std::printf("Tuner harmonic A2: measured=%.3f error=%.2f cents confidence=%.3f\n",
	            telemetry.frequency_hz, guitar_error_cents, telemetry.confidence);
	assert(telemetry.valid);
	assert(telemetry.note == 45);
	assert(fabsf(guitar_error_cents) < 2.0f);

	Tuner decaying_effect;
	decaying_effect.Init(SAMPLE_RATE);
	for (int sample = 0; sample < 30000; ++sample) {
		const float phase = 2.0f * PI * 110.0f * sample / SAMPLE_RATE;
		const float envelope = expf(-static_cast<float>(sample) / (0.45f * SAMPLE_RATE));
		const float input = envelope * (0.060f * sinf(phase)
		                                  + 0.100f * sinf(2.0f * phase + 0.2f)
		                                  + 0.055f * sinf(3.0f * phase - 0.3f));
		decaying_effect.Process(input);
	}
	decaying_effect.GetTelemetry(telemetry);
	const float decaying_error_cents = 1200.0f * log2f(telemetry.frequency_hz / 110.0f);
	std::printf("Tuner decaying A2: measured=%.3f error=%.2f cents confidence=%.3f\n",
	            telemetry.frequency_hz, decaying_error_cents, telemetry.confidence);
	assert(telemetry.valid);
	assert(fabsf(decaying_error_cents) < 2.0f);

	Tuner noisy_effect;
	noisy_effect.Init(SAMPLE_RATE);
	unsigned int noise_state = 0x13579bdu;
	float minimum_cents = 1000.0f;
	float maximum_cents = -1000.0f;
	int noisy_readings = 0;
	for (int sample = 0; sample < 48000; ++sample) {
		noise_state = noise_state * 1664525u + 1013904223u;
		const float noise = (static_cast<float>((noise_state >> 8) & 0xffffu) / 32767.5f - 1.0f) * 0.020f;
		const float phase = 2.0f * PI * 110.0f * sample / SAMPLE_RATE;
		const float input = 0.060f * sinf(phase)
		                  + 0.035f * sinf(2.0f * phase + 0.2f)
		                  + 0.018f * sinf(3.0f * phase - 0.3f)
		                  + 0.010f * sinf(2.0f * PI * 60.0f * sample / SAMPLE_RATE)
		                  + noise;
		noisy_effect.Process(input);
		if (sample > 10000 && (sample % 1024) == 1023) {
			noisy_effect.GetTelemetry(telemetry);
			if (telemetry.valid) {
				if (telemetry.cents < minimum_cents) minimum_cents = telemetry.cents;
				if (telemetry.cents > maximum_cents) maximum_cents = telemetry.cents;
				++noisy_readings;
			}
		}
	}
	noisy_effect.GetTelemetry(telemetry);
	const float noisy_error_cents = 1200.0f * log2f(telemetry.frequency_hz / 110.0f);
	std::printf("Tuner noisy A2: measured=%.3f error=%.2f spread=%.2f cents confidence=%.3f\n",
	            telemetry.frequency_hz, noisy_error_cents, maximum_cents - minimum_cents, telemetry.confidence);
	assert(noisy_readings > 20);
	assert(telemetry.valid);
	assert(telemetry.note == 45);
	assert(fabsf(noisy_error_cents) < 3.0f);
	assert(maximum_cents - minimum_cents < 4.0f);

	Tuner harmonic_burst_effect;
	harmonic_burst_effect.Init(SAMPLE_RATE);
	telemetry = FeedTuner(harmonic_burst_effect, 110.0f, 18000);
	assert(telemetry.valid);
	assert(telemetry.note == 45);
	telemetry = FeedTuner(harmonic_burst_effect, 220.0f, 5000);
	std::printf("Tuner brief octave burst: note=%d frequency=%.3f cents=%.2f\n",
	            telemetry.note, telemetry.frequency_hz, telemetry.cents);
	assert(telemetry.valid);
	assert(telemetry.note == 45);
	assert(fabsf(telemetry.cents) < 3.0f);
	telemetry = FeedTuner(harmonic_burst_effect, 220.0f, 16000);
	std::printf("Tuner sustained octave change: note=%d frequency=%.3f cents=%.2f\n",
	            telemetry.note, telemetry.frequency_hz, telemetry.cents);
	assert(telemetry.valid);
	assert(telemetry.note == 57);
	assert(fabsf(telemetry.cents) < 3.0f);

	Tuner acquisition_effect;
	acquisition_effect.Init(SAMPLE_RATE);
	const int acquisition_samples = MeasureTunerAcquisition(acquisition_effect, 110.0f, 12000);
	std::printf("Tuner acquisition: %d samples (%.1f ms)\n",
	            acquisition_samples, 1000.0f * acquisition_samples / SAMPLE_RATE);
	assert(acquisition_samples >= 10000);
	assert(acquisition_samples <= 10500);

	effect.SetParam("reference", 442.0f);
	telemetry = FeedTuner(effect, 442.0f, 14000);
	assert(telemetry.valid);
	assert(telemetry.note == 69);
	assert(fabsf(telemetry.cents) < 2.0f);

	effect.SetParam("mute", 0.0f);
	assert(fabsf(effect.Process(0.25f) - 0.25f) < 0.0001f);
	for (int sample = 0; sample < 12000; ++sample) effect.Process(0.0f);
	effect.GetTelemetry(telemetry);
	assert(!telemetry.valid);

	Effect* registered = EffectRegistry::Create("tuner", SAMPLE_RATE);
	assert(registered != nullptr);
	assert(strcmp(registered->GetName(), "Tuner") == 0);
	assert(registered->GetCategory() == EffectCategory::Dynamics);
	assert(registered->GetParamCount() == 2);
	delete registered;
}

float MeasureTopangaTailRatio(float dwell) {
	CatalinbreadTopanga effect;
	effect.Init(SAMPLE_RATE);
	effect.SetParam("dwell", dwell);
	effect.SetParam("tone", 0.7f);
	effect.SetParam("volume", 1.0f);
	for (int sample = 0; sample < 24000; ++sample) effect.Process(0.0f);
	double early_energy = 0.0;
	double late_energy = 0.0;
	for (int sample = 0; sample < 192000; ++sample) {
		const float output = effect.Process(sample == 0 ? 0.5f : 0.0f);
		assert(std::isfinite(output));
		if (sample >= 12000 && sample < 48000) early_energy += output * output;
		if (sample >= 144000 && sample < 192000) late_energy += output * output;
	}
	assert(early_energy > 1.0e-7);
	assert(late_energy < early_energy);
	return static_cast<float>(late_energy / early_energy);
}

float MeasureTopangaHighFrequencyTail(float tone) {
	CatalinbreadTopanga effect;
	effect.Init(SAMPLE_RATE);
	effect.SetParam("dwell", 0.85f);
	effect.SetParam("tone", tone);
	effect.SetParam("volume", 1.0f);
	for (int sample = 0; sample < 24000; ++sample) effect.Process(0.0f);
	double difference_energy = 0.0;
	float previous = 0.0f;
	for (int sample = 0; sample < 96000; ++sample) {
		const float input = sample < 4096 ? ((sample & 1) ? 0.04f : -0.04f) : 0.0f;
		const float output = effect.Process(input);
		assert(std::isfinite(output));
		if (sample >= 24000) {
			const float difference = output - previous;
			difference_energy += difference * difference;
		}
		previous = output;
	}
	return static_cast<float>(difference_energy);
}

void CheckTopanga() {
	CatalinbreadTopanga effect;
	effect.Init(SAMPLE_RATE);
	assert(strcmp(effect.GetName(), "catalinbread_topanga") == 0);
	assert(effect.GetCategory() == EffectCategory::Time);
	assert(strcmp(effect.GetParamList(), "dwell,tone,volume") == 0);
	assert(effect.GetParamCount() == 3);
	CheckMetadataAndBypass(effect);
	assert(fabsf(effect.GetParam("dwell") - 0.45f) < 0.0001f);
	assert(fabsf(effect.GetParam("tone") - 0.55f) < 0.0001f);
	assert(fabsf(effect.GetParam("volume") - 0.70f) < 0.0001f);
	effect.SetParam("dwell", -1.0f);
	effect.SetParam("tone", 2.0f);
	effect.SetParam("volume", 3.0f);
	assert(fabsf(effect.GetParam("dwell")) < 0.0001f);
	assert(fabsf(effect.GetParam("tone") - 1.0f) < 0.0001f);
	assert(fabsf(effect.GetParam("volume") - 2.0f) < 0.0001f);
	effect.SetParam("tone", std::numeric_limits<float>::quiet_NaN());
	assert(fabsf(effect.GetParam("tone") - 1.0f) < 0.0001f);

	const float low_dwell = MeasureTopangaTailRatio(0.1f);
	const float high_dwell = MeasureTopangaTailRatio(0.9f);
	std::printf("Topanga late/early tail: low dwell %.6f high dwell %.6f\n", low_dwell, high_dwell);
	assert(high_dwell > low_dwell * 1.15f);
	assert(high_dwell > 0.00001f);

	const float dark_tail = MeasureTopangaHighFrequencyTail(0.0f);
	const float bright_tail = MeasureTopangaHighFrequencyTail(1.0f);
	std::printf("Topanga HF tail energy: dark %.8f bright %.8f\n", dark_tail, bright_tail);
	assert(bright_tail > dark_tail * 1.5f);

	effect.Init(SAMPLE_RATE);
	effect.SetParam("volume", 0.0f);
	for (int sample = 0; sample < 36000; ++sample) effect.Process(0.0f);
	assert(fabsf(effect.Process(0.25f) - 0.25f) < 0.00001f);
	for (int sample = 0; sample < 50000; ++sample) assert(fabsf(effect.Process(0.0f)) < 0.00001f);

	effect.SetParam("dwell", 1.0f);
	effect.SetParam("tone", 0.0f);
	effect.SetParam("volume", 2.0f);
	for (int sample = 0; sample < 20000; ++sample) {
		const float input = sample % 3 == 0 ? std::numeric_limits<float>::max()
			: sample % 3 == 1 ? -std::numeric_limits<float>::max() : 0.0f;
		assert(std::isfinite(effect.Process(input)));
	}

	Effect* registered = EffectRegistry::Create("catalinbread_topanga", SAMPLE_RATE);
	assert(registered != nullptr);
	assert(strcmp(registered->GetName(), "catalinbread_topanga") == 0);
	assert(registered->GetCategory() == EffectCategory::Time);
	assert(registered->GetParamCount() == 3);
	delete registered;
}

float MeasureDmmModulationResidual(float mode) {
	EHXDeluxeMemoryMan effect;
	effect.Init(SAMPLE_RATE);
	effect.SetParam("delay", 0.110f);
	effect.SetParam("feedback", 0.0f);
	effect.SetParam("blend", 1.0f);
	effect.SetParam("level", 1.0f);
	effect.SetParam("mode", mode);
	for (int sample = 0; sample < 36000; ++sample) effect.Process(0.0f);
	constexpr int measured_samples = 48000;
	double energy = 0.0;
	double cosine = 0.0;
	double sine = 0.0;
	for (int sample = 0; sample < measured_samples; ++sample) {
		const float input = 0.1f * sinf(2.0f * PI * 440.0f * sample / SAMPLE_RATE);
		const float output = effect.Process(input);
		assert(std::isfinite(output));
		energy += output * output;
		cosine += output * cosf(2.0f * PI * 440.0f * sample / SAMPLE_RATE);
		sine += output * sinf(2.0f * PI * 440.0f * sample / SAMPLE_RATE);
	}
	const float rms = sqrtf(static_cast<float>(energy / measured_samples));
	const float fundamental = sqrtf(2.0f) * hypotf(static_cast<float>(cosine), static_cast<float>(sine)) / measured_samples;
	const float residual = sqrtf(fmaxf(0.0f, rms * rms - fundamental * fundamental));
	return residual / fundamental;
}

void CheckDeluxeMemoryMan() {
	EHXDeluxeMemoryMan effect;
	effect.Init(SAMPLE_RATE);
	assert(strcmp(effect.GetName(), "ehx_deluxe_memory_man") == 0);
	assert(effect.GetCategory() == EffectCategory::Time);
	assert(strcmp(effect.GetParamList(), "delay,feedback,blend,level,mode") == 0);
	assert(effect.GetParamCount() == 5);
	CheckMetadataAndBypass(effect);
	EffectParamInfo mode_info;
	assert(effect.GetParamInfo(4, mode_info));
	assert(strcmp(mode_info.kind, "enum") == 0);
	assert(strcmp(mode_info.options, "Chorus,Vibrato") == 0);
	assert(fabsf(effect.GetParam("delay") - 0.320f) < 0.0001f);
	assert(fabsf(effect.GetParam("feedback") - 0.42f) < 0.0001f);
	assert(fabsf(effect.GetParam("blend") - 0.35f) < 0.0001f);
	assert(fabsf(effect.GetParam("level") - 0.9f) < 0.0001f);
	assert(fabsf(effect.GetParam("mode")) < 0.0001f);

	effect.SetParam("delay", -1.0f);
	effect.SetParam("feedback", 2.0f);
	effect.SetParam("blend", -1.0f);
	effect.SetParam("level", 4.0f);
	effect.SetParam("mode", 2.0f);
	assert(fabsf(effect.GetParam("delay") - 0.04f) < 0.0001f);
	assert(fabsf(effect.GetParam("feedback") - 0.92f) < 0.0001f);
	assert(fabsf(effect.GetParam("blend")) < 0.0001f);
	assert(fabsf(effect.GetParam("level") - 2.0f) < 0.0001f);
	assert(fabsf(effect.GetParam("mode") - 1.0f) < 0.0001f);
	effect.SetParam("feedback", std::numeric_limits<float>::quiet_NaN());
	assert(fabsf(effect.GetParam("feedback") - 0.92f) < 0.0001f);

	effect.Init(SAMPLE_RATE);
	effect.SetParam("delay", 0.100f);
	effect.SetParam("feedback", 0.0f);
	effect.SetParam("blend", 1.0f);
	effect.SetParam("level", 1.0f);
	for (int sample = 0; sample < 12000; ++sample) effect.Process(0.0f);
	int first_repeat = -1;
	for (int sample = 0; sample < 6000; ++sample) {
		const float output = effect.Process(sample == 0 ? 0.5f : 0.0f);
		assert(std::isfinite(output));
		if (first_repeat < 0 && fabsf(output) > 0.02f) first_repeat = sample;
	}
	std::printf("Deluxe Memory Man first repeat: %d samples\n", first_repeat);
	assert(first_repeat >= 4720 && first_repeat <= 4880);

	effect.Init(SAMPLE_RATE);
	effect.SetParam("delay", 0.050f);
	effect.SetParam("feedback", 0.72f);
	effect.SetParam("blend", 1.0f);
	effect.SetParam("level", 1.0f);
	for (int sample = 0; sample < 12000; ++sample) effect.Process(0.0f);
	float first_peak = 0.0f;
	float second_peak = 0.0f;
	float previous = 0.0f;
	double first_hf_energy = 0.0;
	double second_hf_energy = 0.0;
	for (int sample = 0; sample < 11500; ++sample) {
		const float input = sample < 512 ? 0.2f * sinf(2.0f * PI * 4000.0f * sample / SAMPLE_RATE) : 0.0f;
		const float output = effect.Process(input);
		assert(std::isfinite(output));
		assert(fabsf(output) < 2.0f);
		if (sample >= 2300 && sample < 2700) first_peak = fmaxf(first_peak, fabsf(output));
		if (sample >= 4600 && sample < 5100) second_peak = fmaxf(second_peak, fabsf(output));
		const float difference = output - previous;
		if (sample >= 4300 && sample < 5700) first_hf_energy += difference * difference;
		if (sample >= 9000 && sample < 11000) second_hf_energy += difference * difference;
		previous = output;
	}
	assert(first_peak > 0.01f);
	assert(second_peak > 0.005f && second_peak < first_peak);
	std::printf("Deluxe Memory Man repeat HF energy: first %.8f second %.8f\n",
	            first_hf_energy, second_hf_energy);
	assert(second_hf_energy < first_hf_energy * 0.8);

	const float chorus_residual = MeasureDmmModulationResidual(0.0f);
	const float vibrato_residual = MeasureDmmModulationResidual(1.0f);
	std::printf("Deluxe Memory Man modulation residual: chorus %.4f vibrato %.4f\n",
	            chorus_residual, vibrato_residual);
	assert(vibrato_residual > chorus_residual * 1.5f);

	effect.Init(SAMPLE_RATE);
	effect.SetParam("blend", 0.0f);
	effect.SetParam("level", 1.0f);
	for (int sample = 0; sample < 36000; ++sample) effect.Process(0.0f);
	assert(fabsf(effect.Process(0.25f) - 0.25f) < 0.0001f);

	effect.SetParam("feedback", 0.92f);
	effect.SetParam("blend", 1.0f);
	effect.SetParam("mode", 1.0f);
	for (int sample = 0; sample < 25000; ++sample) {
		const float input = sample % 3 == 0 ? std::numeric_limits<float>::max()
			: sample % 3 == 1 ? -std::numeric_limits<float>::max() : 0.0f;
		assert(std::isfinite(effect.Process(input)));
	}

	Effect* registered = EffectRegistry::Create("ehx_deluxe_memory_man", SAMPLE_RATE);
	assert(registered != nullptr);
	assert(strcmp(registered->GetName(), "ehx_deluxe_memory_man") == 0);
	assert(registered->GetCategory() == EffectCategory::Time);
	assert(registered->GetParamCount() == 5);
	delete registered;
}

float MeasureHallHighFrequencyTail(float damping) {
	HallReverb effect;
	effect.Init(SAMPLE_RATE);
	effect.SetParam("mix", 1.0f);
	effect.SetParam("damping", damping);
	for (int sample = 0; sample < 24000; ++sample) effect.Process(0.0f);

	double high_frequency_energy = 0.0;
	float previous = 0.0f;
	for (int sample = 0; sample < 72000; ++sample) {
		float input = sample < 4096 ? (sample & 1 ? 0.04f : -0.04f) : 0.0f;
		float output = effect.Process(input);
		assert(std::isfinite(output));
		if (sample >= 24000) {
			float difference = output - previous;
			high_frequency_energy += difference * difference;
		}
		previous = output;
	}
	return static_cast<float>(high_frequency_energy);
}

float MeasureUnivibeRms(float mode) {
	Univibe effect;
	effect.Init(SAMPLE_RATE);
	effect.SetParam("speed", 1.2f);
	effect.SetParam("intensity", 0.0f);
	effect.SetParam("mode", mode);
	double energy = 0.0;
	const int start = 12000;
	const int length = 24000;
	for (int sample = 0; sample < start + length; ++sample) {
		const float input = 0.2f * sinf(2.0f * PI * 220.0f * sample / SAMPLE_RATE);
		const float output = effect.Process(input);
		assert(std::isfinite(output));
		if (sample >= start) energy += output * output;
	}
	return sqrtf(static_cast<float>(energy / length));
}

float MeasureRatMagnitude(float frequency, float filter) {
	ProCoRat2 effect;
	effect.Init(SAMPLE_RATE);
	effect.SetParam("distortion", 0.0f);
	effect.SetParam("filter", filter);
	effect.SetParam("volume", 1.0f);
	constexpr int warmup_samples = 8192;
	constexpr int measured_samples = 48000;
	double cosine = 0.0;
	double sine = 0.0;
	for (int sample = 0; sample < warmup_samples + measured_samples; ++sample) {
		const float input = 0.01f * sinf(2.0f * PI * frequency * sample / SAMPLE_RATE);
		const float output = effect.Process(input);
		assert(std::isfinite(output));
		if (sample < warmup_samples) continue;
		const int measured = sample - warmup_samples;
		cosine += output * cosf(2.0f * PI * frequency * measured / SAMPLE_RATE);
		sine += output * sinf(2.0f * PI * frequency * measured / SAMPLE_RATE);
	}
	return 2.0f * hypotf(static_cast<float>(cosine), static_cast<float>(sine)) / measured_samples;
}

void CheckProCoRat2() {
	ProCoRat2 effect;
	effect.Init(SAMPLE_RATE);
	assert(strcmp(effect.GetName(), "proco_rat2") == 0);
	assert(effect.GetCategory() == EffectCategory::Distortion);
	assert(strcmp(effect.GetParamList(), "distortion,filter,volume") == 0);
	assert(effect.GetParamCount() == 3);
	CheckMetadataAndBypass(effect);
	assert(fabsf(effect.GetParam("distortion") - 0.55f) < 0.0001f);
	assert(fabsf(effect.GetParam("filter") - 0.35f) < 0.0001f);
	assert(fabsf(effect.GetParam("volume") - 0.9f) < 0.0001f);

	effect.SetParam("distortion", -1.0f);
	effect.SetParam("filter", 2.0f);
	effect.SetParam("volume", 4.0f);
	assert(fabsf(effect.GetParam("distortion")) < 0.0001f);
	assert(fabsf(effect.GetParam("filter") - 1.0f) < 0.0001f);
	assert(fabsf(effect.GetParam("volume") - 2.0f) < 0.0001f);
	effect.SetParam("distortion", std::numeric_limits<float>::quiet_NaN());
	assert(fabsf(effect.GetParam("distortion")) < 0.0001f);

	DriveMetrics clean = MeasureDrive<ProCoRat2>("distortion", 0.0f, 0.02f);
	DriveMetrics driven = MeasureDrive<ProCoRat2>("distortion", 1.0f, 0.02f);
	std::printf("ProCo RAT 2 distortion: clean THD %.1f%% driven THD %.1f%% H3 %.1f%% RMS gain %.2fx\n",
	            clean.thd_and_noise * 100.0f,
	            driven.thd_and_noise * 100.0f,
	            driven.third_harmonic * 100.0f,
	            driven.rms_gain);
	std::fflush(stdout);
	assert(clean.thd_and_noise < 0.03f);
	assert(driven.thd_and_noise > clean.thd_and_noise + 0.10f);
	assert(driven.rms_gain > 0.1f && driven.rms_gain < 3.0f);

	DriveMetrics quiet = MeasureDrive<ProCoRat2>("distortion", 1.0f, 0.005f);
	DriveMetrics loud = MeasureDrive<ProCoRat2>("distortion", 1.0f, 0.10f);
	assert(loud.rms_gain < quiet.rms_gain * 0.75f);

	const float bright_ratio = MeasureRatMagnitude(4000.0f, 0.0f) / MeasureRatMagnitude(440.0f, 0.0f);
	const float dark_ratio = MeasureRatMagnitude(4000.0f, 1.0f) / MeasureRatMagnitude(440.0f, 1.0f);
	std::printf("ProCo RAT 2 HF/440: bright %.3f dark %.3f\n", bright_ratio, dark_ratio);
	assert(bright_ratio > dark_ratio * 2.0f);

	effect.Init(SAMPLE_RATE);
	effect.SetParam("distortion", 1.0f);
	effect.SetParam("filter", 1.0f);
	effect.SetParam("volume", 2.0f);
	for (int sample = 0; sample < 30000; ++sample) {
		const float input = (sample % 7 == 0) ? std::numeric_limits<float>::max()
			: (sample % 7 == 1) ? -std::numeric_limits<float>::max()
			: 0.5f * sinf(2.0f * PI * 110.0f * sample / SAMPLE_RATE);
		assert(std::isfinite(effect.Process(input)));
	}

	Effect* registered = EffectRegistry::Create("proco_rat2", SAMPLE_RATE);
	assert(registered != nullptr);
	assert(strcmp(registered->GetName(), "proco_rat2") == 0);
	assert(registered->GetCategory() == EffectCategory::Distortion);
	assert(registered->GetParamCount() == 3);
	delete registered;
}

void CheckToneBenderMkII() {
	SolaSoundToneBenderMkII effect;
	effect.Init(SAMPLE_RATE);
	assert(strcmp(effect.GetName(), "sola_sound_tone_bender_mk2") == 0);
	assert(effect.GetCategory() == EffectCategory::Distortion);
	assert(strcmp(effect.GetParamList(), "attack,volume") == 0);
	assert(effect.GetParamCount() == 2);
	CheckMetadataAndBypass(effect);
	assert(fabsf(effect.GetParam("attack") - 0.68f) < 0.0001f);
	assert(fabsf(effect.GetParam("volume") - 0.78f) < 0.0001f);
	effect.SetParam("attack", -1.0f);
	effect.SetParam("volume", 5.0f);
	assert(fabsf(effect.GetParam("attack")) < 0.0001f);
	assert(fabsf(effect.GetParam("volume") - 2.0f) < 0.0001f);
	effect.SetParam("attack", std::numeric_limits<float>::quiet_NaN());
	assert(fabsf(effect.GetParam("attack")) < 0.0001f);

	DriveMetrics cleanup = MeasureDrive<SolaSoundToneBenderMkII>("attack", 0.30f, 0.003f);
	DriveMetrics hard = MeasureDrive<SolaSoundToneBenderMkII>("attack", 0.30f, 0.050f);
	DriveMetrics attack_low = MeasureDrive<SolaSoundToneBenderMkII>("attack", 0.05f, 0.025f);
	DriveMetrics attack_high = MeasureDrive<SolaSoundToneBenderMkII>("attack", 0.95f, 0.025f);
	std::printf("Tone Bender MkII cleanup THD: guitar-low %.2f%% / guitar-high %.2f%%; attack THD %.2f%% / %.2f%%\n",
	            cleanup.thd_and_noise * 100.0f, hard.thd_and_noise * 100.0f,
	            attack_low.thd_and_noise * 100.0f, attack_high.thd_and_noise * 100.0f);
	const float tone_bender_noise = MeasureSmallSignalNoiseRms<SolaSoundToneBenderMkII>("attack", 0.68f, 0.0005f);
	const float tone_bender_tone = MeasureQuietToneRms<SolaSoundToneBenderMkII>("attack", 0.68f, 0.020f);
	std::printf("Tone Bender MkII noise-to-note: white-noise RMS %.6f, quiet-note RMS %.6f (%.1f dB)\n",
	            tone_bender_noise, tone_bender_tone, 20.0f * log10f(tone_bender_noise / tone_bender_tone));
	std::fflush(stdout);
	assert(tone_bender_noise < tone_bender_tone * 0.03f);
	assert(hard.thd_and_noise > cleanup.thd_and_noise + 0.015f);
	assert(attack_high.thd_and_noise > attack_low.thd_and_noise + 0.05f);
	assert(hard.second_harmonic > cleanup.second_harmonic * 1.2f);

	effect.Init(SAMPLE_RATE);
	effect.SetParam("attack", 1.0f);
	effect.SetParam("volume", 2.0f);
	for (int sample = 0; sample < 30000; ++sample) {
		const float input = (sample % 5 == 0) ? std::numeric_limits<float>::max()
			: (sample % 5 == 1) ? -std::numeric_limits<float>::max()
			: 0.4f * sinf(2.0f * PI * 110.0f * sample / SAMPLE_RATE);
		assert(std::isfinite(effect.Process(input)));
	}
	Effect* registered = EffectRegistry::Create("sola_sound_tone_bender_mk2", SAMPLE_RATE);
	assert(registered != nullptr && registered->GetParamCount() == 2);
	assert(registered->GetCategory() == EffectCategory::Distortion);
	delete registered;
}

float MeasureFuzzFaceRms(float frequency) {
	DallasArbiterFuzzFace effect;
	effect.Init(SAMPLE_RATE);
	effect.SetParam("fuzz", 0.5f);
	effect.SetParam("volume", 1.0f);
	double energy = 0.0;
	constexpr int warmup = 48000;
	constexpr int measured = 96000;
	for (int sample = 0; sample < warmup + measured; ++sample) {
		const float input = 0.01f * sinf(2.0f * PI * frequency * sample / SAMPLE_RATE);
		const float output = effect.Process(input);
		assert(std::isfinite(output));
		if (sample >= warmup) energy += output * output;
	}
	return sqrtf(static_cast<float>(energy / measured));
}

void CheckDallasArbiterFuzzFace() {
	DallasArbiterFuzzFace effect;
	effect.Init(SAMPLE_RATE);
	assert(strcmp(effect.GetName(), "dallas_arbiter_fuzz_face") == 0);
	assert(effect.GetCategory() == EffectCategory::Distortion);
	assert(strcmp(effect.GetParamList(), "fuzz,volume") == 0);
	assert(effect.GetParamCount() == 2);
	CheckMetadataAndBypass(effect);
	assert(fabsf(effect.GetParam("fuzz") - 0.72f) < 0.0001f);
	assert(fabsf(effect.GetParam("volume") - 0.70f) < 0.0001f);
	effect.SetParam("fuzz", -1.0f);
	effect.SetParam("volume", 2.0f);
	assert(fabsf(effect.GetParam("fuzz")) < 0.0001f);
	assert(fabsf(effect.GetParam("volume") - 1.0f) < 0.0001f);
	effect.SetParam("fuzz", 0.5f);
	effect.SetParam("volume", 1.0f);
	effect.SetParam("fuzz", std::numeric_limits<float>::quiet_NaN());
	assert(fabsf(effect.GetParam("fuzz") - 0.5f) < 0.0001f);

	DriveMetrics quiet = MeasureDrive<DallasArbiterFuzzFace>("fuzz", 0.5f, 0.003f);
	DriveMetrics hot = MeasureDrive<DallasArbiterFuzzFace>("fuzz", 0.5f, 0.050f);
	DriveMetrics fuzz_low = MeasureDrive<DallasArbiterFuzzFace>("fuzz", 0.10f, 0.025f);
	DriveMetrics fuzz_high = MeasureDrive<DallasArbiterFuzzFace>("fuzz", 0.90f, 0.025f);
	std::printf("Fuzz Face cleanup THD: quiet %.2f%% / hot %.2f%%; Fuzz sweep %.2f%% / %.2f%%; H2/H3 %.2f/%.2f\n",
	            quiet.thd_and_noise * 100.0f, hot.thd_and_noise * 100.0f,
	            fuzz_low.thd_and_noise * 100.0f, fuzz_high.thd_and_noise * 100.0f,
	            fuzz_high.second_harmonic * 100.0f, fuzz_high.third_harmonic * 100.0f);
	std::fflush(stdout);
	assert(hot.thd_and_noise > quiet.thd_and_noise + 0.05f);
	assert(fuzz_high.thd_and_noise > fuzz_low.thd_and_noise + 0.03f);
	const float asymmetry_ratio = fuzz_high.second_harmonic / fuzz_high.third_harmonic;
	assert(fuzz_high.second_harmonic > 0.05f);
	assert(asymmetry_ratio > 0.15f && asymmetry_ratio < 0.80f);
	const float fuzz_face_idle = MeasureSmallSignalNoiseRms<DallasArbiterFuzzFace>("fuzz", 0.5f, 0.0005f);
	const float fuzz_face_note = MeasureQuietToneRms<DallasArbiterFuzzFace>("fuzz", 0.5f, 0.003f);
	std::printf("Fuzz Face soft gate: noise %.7f, quiet note %.7f RMS\n", fuzz_face_idle, fuzz_face_note);
	std::fflush(stdout);
	assert(fuzz_face_idle < fuzz_face_note * 0.03f);

	const float high_frequency = MeasureFuzzFaceRms(1000.0f);
	const float bass_corner = MeasureFuzzFaceRms(31.0f);
	const float bass_ratio = bass_corner / high_frequency;
	std::printf("Fuzz Face 31Hz/full-volume to 1kHz ratio: %.3f\n", bass_ratio);
	assert(bass_ratio > 0.45f && bass_ratio < 0.85f);

	effect.Init(SAMPLE_RATE);
	for (int sample = 0; sample < 8192; ++sample) assert(effect.Process(0.0f) == 0.0f);
	effect.SetParam("fuzz", 1.0f);
	effect.SetParam("volume", 1.0f);
	for (int sample = 0; sample < 30000; ++sample) {
		const float input = (sample % 5 == 0) ? std::numeric_limits<float>::max()
			: (sample % 5 == 1) ? -std::numeric_limits<float>::max()
			: 0.4f * sinf(2.0f * PI * 110.0f * sample / SAMPLE_RATE);
		const float output = effect.Process(input);
		assert(std::isfinite(output));
		assert(fabsf(output) <= 2.0f);
	}
	Effect* registered = EffectRegistry::Create("dallas_arbiter_fuzz_face", SAMPLE_RATE);
	assert(registered != nullptr && registered->GetParamCount() == 2);
	assert(registered->GetCategory() == EffectCategory::Distortion);
	delete registered;
}

float MeasureBossDS1Rms(float frequency, float tone) {
	BossDS1 effect;
	effect.Init(SAMPLE_RATE);
	effect.SetParam("distortion", 0.0f);
	effect.SetParam("tone", tone);
	effect.SetParam("level", 1.0f);
	double energy = 0.0;
	constexpr int warmup = 48000;
	constexpr int measured = 96000;
	for (int sample = 0; sample < warmup + measured; ++sample) {
		const float input = 0.003f * sinf(2.0f * PI * frequency * sample / SAMPLE_RATE);
		const float output = effect.Process(input);
		assert(std::isfinite(output));
		if (sample >= warmup) energy += output * output;
	}
	return sqrtf(static_cast<float>(energy / measured));
}

void CheckBossDS1() {
	BossDS1 effect;
	effect.Init(SAMPLE_RATE);
	assert(strcmp(effect.GetName(), "boss_ds1") == 0);
	assert(effect.GetCategory() == EffectCategory::Distortion);
	assert(strcmp(effect.GetParamList(), "distortion,tone,level") == 0);
	assert(effect.GetParamCount() == 3);
	CheckMetadataAndBypass(effect);
	assert(fabsf(effect.GetParam("distortion") - 0.55f) < 0.0001f);
	assert(fabsf(effect.GetParam("tone") - 0.50f) < 0.0001f);
	assert(fabsf(effect.GetParam("level") - 1.0f) < 0.0001f);
	effect.SetParam("distortion", -2.0f);
	effect.SetParam("tone", 2.0f);
	effect.SetParam("level", 4.0f);
	assert(fabsf(effect.GetParam("distortion")) < 0.0001f);
	assert(fabsf(effect.GetParam("tone") - 1.0f) < 0.0001f);
	assert(fabsf(effect.GetParam("level") - 2.0f) < 0.0001f);
	effect.SetParam("distortion", 0.5f);
	effect.SetParam("distortion", std::numeric_limits<float>::quiet_NaN());
	assert(fabsf(effect.GetParam("distortion") - 0.5f) < 0.0001f);

	const DriveMetrics low_distortion = MeasureDrive<BossDS1>("distortion", 0.05f, 0.003f);
	const DriveMetrics high_distortion = MeasureDrive<BossDS1>("distortion", 0.95f, 0.003f);
	const float low_100 = MeasureBossDS1Rms(100.0f, 0.0f);
	const float high_100 = MeasureBossDS1Rms(100.0f, 1.0f);
	const float low_4k = MeasureBossDS1Rms(4000.0f, 0.0f);
	const float high_4k = MeasureBossDS1Rms(4000.0f, 1.0f);
	const float mid_500 = MeasureBossDS1Rms(500.0f, 0.5f);
	const float low_500 = MeasureBossDS1Rms(500.0f, 0.0f);
	const float high_500 = MeasureBossDS1Rms(500.0f, 1.0f);
	std::printf("Boss DS-1 THD %.2f%% -> %.2f%%; Tone 100Hz %.2fx, 4kHz %.2fx; 500Hz scoop %.2fdB\n",
	            low_distortion.thd_and_noise * 100.0f,
	            high_distortion.thd_and_noise * 100.0f,
	            low_100 / high_100,
	            high_4k / low_4k,
	            20.0f * log10f(mid_500 / sqrtf(low_500 * high_500)));
	std::fflush(stdout);
	assert(high_distortion.thd_and_noise > low_distortion.thd_and_noise + 0.10f);
	const float ds1_idle = MeasureSmallSignalNoiseRms<BossDS1>("distortion", 0.55f, 0.0005f);
	const float ds1_note = MeasureQuietToneRms<BossDS1>("distortion", 0.55f, 0.003f);
	std::printf("Boss DS-1 soft gate: noise %.7f, quiet note %.7f RMS\n", ds1_idle, ds1_note);
	std::fflush(stdout);
	assert(ds1_idle < ds1_note * 0.03f);
	assert(low_100 > high_100 * 2.5f);
	assert(high_4k > low_4k * 2.5f);
	assert(mid_500 < sqrtf(low_500 * high_500) * 0.80f);

	effect.Init(SAMPLE_RATE);
	for (int sample = 0; sample < 8192; ++sample) assert(effect.Process(0.0f) == 0.0f);
	effect.SetParam("distortion", 1.0f);
	effect.SetParam("tone", 0.5f);
	effect.SetParam("level", 2.0f);
	for (int sample = 0; sample < 30000; ++sample) {
		const float input = (sample % 5 == 0) ? std::numeric_limits<float>::max()
			: (sample % 5 == 1) ? -std::numeric_limits<float>::max()
			: 0.4f * sinf(2.0f * PI * 110.0f * sample / SAMPLE_RATE);
		const float output = effect.Process(input);
		assert(std::isfinite(output));
		assert(fabsf(output) <= 4.0f);
	}
	Effect* registered = EffectRegistry::Create("boss_ds1", SAMPLE_RATE);
	assert(registered != nullptr && registered->GetParamCount() == 3);
	assert(registered->GetCategory() == EffectCategory::Distortion);
	delete registered;
}

float MeasureRaingerFXGateRms(float gate_mode) {
	RaingerFXReverbX effect;
	effect.Init(SAMPLE_RATE);
	effect.SetParam("size", 0.75f);
	effect.SetParam("level", 1.0f);
	effect.SetParam("distn", 0.0f);
	effect.SetParam("gate", gate_mode);
	for (int sample = 0; sample < 12000; ++sample) effect.Process(0.0f);
	double energy = 0.0;
	constexpr int total = 48000;
	constexpr int measure_start = 18000;
	for (int sample = 0; sample < total; ++sample) {
		const float input = sample < 12000
			? 0.15f * sinf(2.0f * PI * 440.0f * sample / SAMPLE_RATE) : 0.0f;
		const float output = effect.Process(input);
		assert(std::isfinite(output));
		if (sample >= measure_start) energy += output * output;
	}
	return sqrtf(static_cast<float>(energy / (total - measure_start)));
}

int FirstRaingerFXWetSample(float dark) {
	RaingerFXReverbX effect;
	effect.Init(SAMPLE_RATE);
	effect.SetParam("size", 0.7f);
	effect.SetParam("level", 1.0f);
	effect.SetParam("dark", dark);
	for (int sample = 0; sample < 12000; ++sample) effect.Process(0.0f);
	for (int sample = 0; sample < 8000; ++sample) {
		const float input = sample == 0 ? 0.5f : 0.0f;
		const float output = effect.Process(input);
		if (sample > 0 && fabsf(output) > 1.0e-8f) return sample;
	}
	return -1;
}

float MeasureRaingerFXLateTail(float size) {
	RaingerFXReverbX effect;
	effect.Init(SAMPLE_RATE);
	effect.SetParam("size", size);
	effect.SetParam("level", 1.0f);
	effect.SetParam("distn", 0.0f);
	for (int sample = 0; sample < 12000; ++sample) effect.Process(0.0f);
	double energy = 0.0;
	constexpr int note_samples = 12000;
	constexpr int total = note_samples + 6 * static_cast<int>(SAMPLE_RATE);
	constexpr int measure_start = note_samples + 5 * static_cast<int>(SAMPLE_RATE);
	for (int sample = 0; sample < total; ++sample) {
		const float input = sample < note_samples
			? 0.25f * sinf(2.0f * PI * 440.0f * sample / SAMPLE_RATE) : 0.0f;
		const float output = effect.Process(input);
		assert(std::isfinite(output));
		if (sample >= measure_start) energy += output * output;
	}
	return sqrtf(static_cast<float>(energy / (total - measure_start)));
}

DriveMetrics MeasureRaingerFXDistortion(float distn) {
	RaingerFXReverbX effect;
	effect.Init(SAMPLE_RATE);
	effect.SetParam("size", 0.0f);
	effect.SetParam("level", 1.0f);
	effect.SetParam("input", 2.0f);
	effect.SetParam("distn", distn);
	constexpr int warmup_samples = 3 * static_cast<int>(SAMPLE_RATE);
	constexpr int measured_samples = static_cast<int>(SAMPLE_RATE);
	constexpr float frequency = 440.0f;
	double energy = 0.0;
	double cosine = 0.0, sine = 0.0, cosine2 = 0.0, sine2 = 0.0;
	double cosine3 = 0.0, sine3 = 0.0;
	for (int sample = 0; sample < warmup_samples + measured_samples; ++sample) {
		const float input = 0.35f * sinf(2.0f * PI * frequency * sample / SAMPLE_RATE);
		const float output = effect.Process(input);
		assert(std::isfinite(output));
		if (sample < warmup_samples) continue;
		const int measured = sample - warmup_samples;
		energy += output * output;
		cosine += output * cosf(2.0f * PI * frequency * measured / SAMPLE_RATE);
		sine += output * sinf(2.0f * PI * frequency * measured / SAMPLE_RATE);
		cosine2 += output * cosf(4.0f * PI * frequency * measured / SAMPLE_RATE);
		sine2 += output * sinf(4.0f * PI * frequency * measured / SAMPLE_RATE);
		cosine3 += output * cosf(6.0f * PI * frequency * measured / SAMPLE_RATE);
		sine3 += output * sinf(6.0f * PI * frequency * measured / SAMPLE_RATE);
	}
	const float rms = sqrtf(static_cast<float>(energy / measured_samples));
	const float fundamental = sqrtf(2.0f)
		* sqrtf(static_cast<float>(cosine * cosine + sine * sine)) / measured_samples;
	const float residual = sqrtf(fmaxf(0.0f, rms * rms - fundamental * fundamental));
	const float harmonic2 = sqrtf(2.0f)
		* sqrtf(static_cast<float>(cosine2 * cosine2 + sine2 * sine2)) / measured_samples;
	const float harmonic3 = sqrtf(2.0f)
		* sqrtf(static_cast<float>(cosine3 * cosine3 + sine3 * sine3)) / measured_samples;
	return {rms / (0.35f / sqrtf(2.0f)), residual / fundamental,
		harmonic2 / fundamental, harmonic3 / fundamental};
}

void CheckRaingerFXReverbX() {
	RaingerFXReverbX effect;
	effect.Init(SAMPLE_RATE);
	assert(strcmp(effect.GetName(), "rainger_fx_reverb_x") == 0);
	assert(effect.GetCategory() == EffectCategory::Time);
	assert(strcmp(effect.GetParamList(), "size,level,distn,input,output,dark,gate") == 0);
	assert(effect.GetParamCount() == 7);
	CheckMetadataAndBypass(effect);
	assert(fabsf(effect.GetParam("size") - 0.55f) < 0.0001f);
	assert(fabsf(effect.GetParam("distn") - 0.15f) < 0.0001f);
	EffectParamInfo mode_info;
	assert(effect.GetParamInfo(5, mode_info) && strcmp(mode_info.kind, "enum") == 0);
	assert(strcmp(mode_info.options, "Bright,Dark") == 0);
	assert(effect.GetParamInfo(6, mode_info) && strcmp(mode_info.options, "Pre,Post") == 0);
	effect.SetParam("size", 2.0f);
	effect.SetParam("level", -1.0f);
	effect.SetParam("distn", 3.0f);
	effect.SetParam("input", 5.0f);
	effect.SetParam("output", 5.0f);
	effect.SetParam("dark", 1.0f);
	effect.SetParam("gate", 1.0f);
	assert(fabsf(effect.GetParam("size") - 1.0f) < 0.0001f);
	assert(fabsf(effect.GetParam("level")) < 0.0001f);
	assert(fabsf(effect.GetParam("distn") - 1.0f) < 0.0001f);
	assert(fabsf(effect.GetParam("input") - 2.0f) < 0.0001f);
	assert(fabsf(effect.GetParam("output") - 2.0f) < 0.0001f);

	effect.Init(SAMPLE_RATE);
	effect.SetParam("level", 0.0f);
	effect.SetParam("distn", 1.0f);
	for (int sample = 0; sample < 6000; ++sample) effect.Process(0.0f);
	for (int sample = 0; sample < 1000; ++sample) {
		const float input = 0.27f * sinf(2.0f * PI * 220.0f * sample / SAMPLE_RATE);
		assert(fabsf(effect.Process(input) - input) < 1.0e-6f);
	}

	const float pre_gate_tail = MeasureRaingerFXGateRms(0.0f);
	const float post_gate_tail = MeasureRaingerFXGateRms(1.0f);
	const int bright_onset = FirstRaingerFXWetSample(0.0f);
	const int dark_onset = FirstRaingerFXWetSample(1.0f);
	const float short_tail = MeasureRaingerFXLateTail(0.0f);
	const float long_tail = MeasureRaingerFXLateTail(1.0f);
	const DriveMetrics clean_wet = MeasureRaingerFXDistortion(0.0f);
	const DriveMetrics driven_wet = MeasureRaingerFXDistortion(1.0f);
	std::printf("Rainger FX Reverb-X gate tail %.5f -> %.5f; dark onset +%d samples; 5s tail %.10f -> %.10f; Distn THD %.2f%% -> %.2f%%\n",
		pre_gate_tail, post_gate_tail, dark_onset - bright_onset,
		short_tail, long_tail,
		clean_wet.thd_and_noise * 100.0f, driven_wet.thd_and_noise * 100.0f);
	std::fflush(stdout);
	assert(pre_gate_tail > 0.001f);
	assert(post_gate_tail < pre_gate_tail * 0.10f);
	assert(bright_onset > 0 && dark_onset > bright_onset + 1000);
	assert(long_tail > short_tail * 10.0f);
	assert(long_tail > 0.00001f);
	assert(driven_wet.thd_and_noise > clean_wet.thd_and_noise + 0.02f);

	Effect* registered = EffectRegistry::Create("rainger_fx_reverb_x", SAMPLE_RATE);
	assert(registered != nullptr && registered->GetParamCount() == 7);
	assert(registered->GetCategory() == EffectCategory::Time);
	delete registered;
	effect.Init(SAMPLE_RATE);
	effect.SetParam("size", 1.0f);
	effect.SetParam("level", 1.0f);
	effect.SetParam("distn", 1.0f);
	effect.SetParam("input", 2.0f);
	effect.SetParam("output", 2.0f);
	effect.SetParam("gate", 1.0f);
	for (int sample = 0; sample < 30000; ++sample) {
		const float input = (sample % 5 == 0) ? std::numeric_limits<float>::max()
			: (sample % 5 == 1) ? -std::numeric_limits<float>::max()
			: 0.4f * sinf(2.0f * PI * 110.0f * sample / SAMPLE_RATE);
		const float output = effect.Process(input);
		assert(std::isfinite(output));
		assert(fabsf(output) <= 8.0f);
	}
}

float MeasureDynaCompRms(float sensitivity, float amplitude) {
	MXRDynaComp effect;
	effect.Init(SAMPLE_RATE);
	effect.SetParam("sensitivity", sensitivity);
	double energy = 0.0;
	constexpr int warmup = 24000;
	constexpr int measured = 48000;
	for (int sample = 0; sample < warmup + measured; ++sample) {
		const float input = amplitude * sinf(2.0f * PI * 220.0f * sample / SAMPLE_RATE);
		const float output = effect.Process(input);
		assert(std::isfinite(output));
		if (sample >= warmup) energy += output * output;
	}
	return sqrtf(static_cast<float>(energy / measured));
}

float MeasureGenericCompressorRms(float threshold, float ratio, float amplitude) {
	Compressor effect;
	effect.Init(SAMPLE_RATE);
	effect.SetThreshold(threshold);
	effect.SetRatio(ratio);
	effect.SetMakeup(1.0f);
	constexpr int warmup = 48000;
	constexpr int measured = 48000;
	double energy = 0.0;
	for (int sample = 0; sample < warmup + measured; ++sample) {
		const float input = amplitude * sinf(2.0f * PI * 220.0f * sample / SAMPLE_RATE);
		const float output = effect.Process(input);
		assert(std::isfinite(output));
		if (sample >= warmup) energy += output * output;
	}
	return sqrtf(static_cast<float>(energy / measured));
}

void CheckGenericCompressor() {
	Compressor effect;
	effect.Init(SAMPLE_RATE);
	assert(strcmp(effect.GetName(), "compressor") == 0);
	assert(effect.GetCategory() == EffectCategory::Dynamics);
	assert(effect.GetParamCount() == 5);
	CheckMetadataAndBypass(effect);
	assert(fabsf(effect.GetParam("threshold") - 0.005f) < 0.0001f);
	assert(fabsf(effect.GetParam("ratio") - 4.0f) < 0.0001f);
	const float uncompressed = MeasureGenericCompressorRms(0.005f, 1.0f, 0.03f);
	const float high_ratio = MeasureGenericCompressorRms(0.005f, 8.0f, 0.03f);
	const float high_threshold = MeasureGenericCompressorRms(0.08f, 8.0f, 0.03f);
	std::printf("Generic compressor RMS: 1:1 %.6f, 8:1 %.6f, threshold 0.08 %.6f\n",
	            uncompressed, high_ratio, high_threshold);
	std::fflush(stdout);
	assert(high_ratio < uncompressed * 0.70f);
	assert(high_ratio < high_threshold * 0.70f);
}

void CheckMXRDynaComp() {
	MXRDynaComp effect;
	effect.Init(SAMPLE_RATE);
	assert(strcmp(effect.GetName(), "mxr_dyna_comp") == 0);
	assert(effect.GetCategory() == EffectCategory::Dynamics);
	assert(strcmp(effect.GetParamList(), "sensitivity,output") == 0);
	assert(effect.GetParamCount() == 2);
	CheckMetadataAndBypass(effect);
	effect.SetParam("sensitivity", 2.0f);
	effect.SetParam("output", -1.0f);
	assert(fabsf(effect.GetParam("sensitivity") - 1.0f) < 0.0001f);
	assert(fabsf(effect.GetParam("output")) < 0.0001f);
	effect.SetParam("sensitivity", 0.55f);
	effect.SetParam("output", 0.82f);

	const float low_sens_quiet = MeasureDynaCompRms(0.0f, 0.10f);
	const float low_sens_loud = MeasureDynaCompRms(0.0f, 0.40f);
	const float high_sens_quiet = MeasureDynaCompRms(1.0f, 0.10f);
	const float high_sens_loud = MeasureDynaCompRms(1.0f, 0.40f);
	const float low_ratio = low_sens_loud / low_sens_quiet;
	const float high_ratio = high_sens_loud / high_sens_quiet;
	std::printf("MXR Dyna Comp dynamic range: Sensitivity min %.2f:1, max %.2f:1\n", low_ratio, high_ratio);
	assert(low_ratio > 3.2f && low_ratio < 4.8f);
	assert(high_ratio < low_ratio * 0.70f);
	assert(high_sens_quiet > 0.0f);

	MXRDynaComp recovery;
	recovery.Init(SAMPLE_RATE);
	recovery.SetParam("sensitivity", 1.0f);
	double early_energy = 0.0;
	double recovered_energy = 0.0;
	constexpr int loud_samples = 14400;
	constexpr int quiet_samples = 21600;
	for (int sample = 0; sample < loud_samples + quiet_samples; ++sample) {
		const float amplitude = sample < loud_samples ? 0.40f : 0.025f;
		const float input = amplitude * sinf(2.0f * PI * 220.0f * sample / SAMPLE_RATE);
		const float output = recovery.Process(input);
		assert(std::isfinite(output));
		const int quiet_offset = sample - loud_samples;
		if (quiet_offset >= 0 && quiet_offset < 2400) early_energy += output * output;
		if (quiet_offset >= 19200 && quiet_offset < 21600) recovered_energy += output * output;
	}
	const float early_quiet_rms = sqrtf(static_cast<float>(early_energy / 2400.0));
	const float recovered_quiet_rms = sqrtf(static_cast<float>(recovered_energy / 2400.0));
	std::printf("MXR Dyna Comp recovery: early %.5f, after 400 ms %.5f RMS\n", early_quiet_rms, recovered_quiet_rms);
	assert(recovered_quiet_rms > early_quiet_rms * 1.4f);

	effect.Init(SAMPLE_RATE);
	effect.SetParam("sensitivity", 1.0f);
	effect.SetParam("output", 2.0f);
	for (int sample = 0; sample < 30000; ++sample) {
		const float input = (sample % 7 == 0) ? std::numeric_limits<float>::max()
			: 0.5f * sinf(2.0f * PI * 110.0f * sample / SAMPLE_RATE);
		assert(std::isfinite(effect.Process(input)));
	}
	Effect* registered = EffectRegistry::Create("mxr_dyna_comp", SAMPLE_RATE);
	assert(registered != nullptr && registered->GetParamCount() == 2);
	assert(registered->GetCategory() == EffectCategory::Dynamics);
	delete registered;
}

float MeasureBossMT2Rms(float frequency, float mid_frequency, float low, float high, float mid) {
	BossMT2 effect;
	effect.Init(SAMPLE_RATE);
	effect.SetParam("distortion", 0.0f);
	effect.SetParam("level", 1.0f);
	effect.SetParam("low", low);
	effect.SetParam("high", high);
	effect.SetParam("mid", mid);
	effect.SetParam("mid_freq", mid_frequency);
	double energy = 0.0;
	constexpr int warmup = 24000;
	constexpr int measured = 48000;
	for (int sample = 0; sample < warmup + measured; ++sample) {
		const float input = 0.008f * sinf(2.0f * PI * frequency * sample / SAMPLE_RATE);
		const float output = effect.Process(input);
		assert(std::isfinite(output));
		if (sample >= warmup) energy += output * output;
	}
	return sqrtf(static_cast<float>(energy / measured));
}

void CheckBossMT2() {
	BossMT2 effect;
	effect.Init(SAMPLE_RATE);
	assert(strcmp(effect.GetName(), "boss_mt2") == 0);
	assert(effect.GetCategory() == EffectCategory::Distortion);
	assert(strcmp(effect.GetParamList(), "distortion,level,low,high,mid,mid_freq,gate") == 0);
	assert(effect.GetParamCount() == 7);
	CheckMetadataAndBypass(effect);
	effect.SetParam("distortion", 2.0f);
	effect.SetParam("mid_freq", 10000.0f);
	assert(fabsf(effect.GetParam("distortion") - 1.0f) < 0.0001f);
	assert(fabsf(effect.GetParam("mid_freq") - 5000.0f) < 0.0001f);
	effect.SetParam("mid_freq", std::numeric_limits<float>::quiet_NaN());
	assert(fabsf(effect.GetParam("mid_freq") - 5000.0f) < 0.0001f);
	effect.SetParam("gate", 2.0f);
	assert(fabsf(effect.GetParam("gate") - 1.0f) < 0.0001f);
	effect.SetParam("gate", std::numeric_limits<float>::quiet_NaN());
	assert(fabsf(effect.GetParam("gate") - 1.0f) < 0.0001f);

	const float mid_700_boost = MeasureBossMT2Rms(700.0f, 700.0f, 0.5f, 0.5f, 1.0f);
	const float mid_700_swept_away = MeasureBossMT2Rms(700.0f, 2500.0f, 0.5f, 0.5f, 1.0f);
	const float low_boost = MeasureBossMT2Rms(120.0f, 700.0f, 0.98f, 0.5f, 0.5f);
	const float low_cut = MeasureBossMT2Rms(120.0f, 700.0f, 0.02f, 0.5f, 0.5f);
	const float high_boost = MeasureBossMT2Rms(6000.0f, 700.0f, 0.5f, 0.98f, 0.5f);
	const float high_cut = MeasureBossMT2Rms(6000.0f, 700.0f, 0.5f, 0.02f, 0.5f);
	const DriveMetrics low_distortion = MeasureDrive<BossMT2>("distortion", 0.0f, 0.020f);
	const DriveMetrics high_distortion = MeasureDrive<BossMT2>("distortion", 1.0f, 0.020f);
	std::printf("Boss MT-2 EQ ratios: mid sweep %.2f, low shelf %.2f, high shelf %.2f\n",
	            mid_700_boost / mid_700_swept_away, low_boost / low_cut, high_boost / high_cut);
	std::printf("Boss MT-2 distortion THD: low %.2f%% high %.2f%%\n",
	            low_distortion.thd_and_noise * 100.0f, high_distortion.thd_and_noise * 100.0f);
	const float mt2_noise = MeasureSmallSignalNoiseRms<BossMT2>("distortion", 0.58f, 0.0005f);
	const float mt2_ungated_noise = MeasureSmallSignalNoiseRms<BossMT2>("gate", 0.0f, 0.0005f);
	const float mt2_tone = MeasureQuietToneRms<BossMT2>("distortion", 0.58f, 0.020f);
	std::printf("Boss MT-2 noise gate: enabled white-noise RMS %.6f, disabled %.6f, quiet-note RMS %.6f\n",
	            mt2_noise, mt2_ungated_noise, mt2_tone);
	assert(mt2_noise < mt2_tone * 0.03f);
	assert(mt2_ungated_noise > mt2_tone * 0.10f);
	assert(mid_700_boost > mid_700_swept_away * 2.0f);
	assert(low_boost > low_cut * 2.0f);
	assert(high_boost > high_cut * 2.0f);
	assert(high_distortion.thd_and_noise > low_distortion.thd_and_noise + 0.15f);

	effect.Init(SAMPLE_RATE);
	effect.SetParam("distortion", 1.0f);
	effect.SetParam("level", 1.0f);
	effect.SetParam("low", 0.0f);
	effect.SetParam("high", 1.0f);
	effect.SetParam("mid", 1.0f);
	effect.SetParam("mid_freq", 5000.0f);
	for (int sample = 0; sample < 30000; ++sample) {
		const float input = (sample % 7 == 0) ? std::numeric_limits<float>::max()
			: 0.6f * sinf(2.0f * PI * 110.0f * sample / SAMPLE_RATE);
		assert(std::isfinite(effect.Process(input)));
	}
	Effect* registered = EffectRegistry::Create("boss_mt2", SAMPLE_RATE);
	assert(registered != nullptr && registered->GetParamCount() == 7);
	assert(registered->GetCategory() == EffectCategory::Distortion);
	delete registered;
}

template <typename EffectType, typename Configure>
float MeasureBoostPedalTone(float frequency, float amplitude, Configure configure) {
    EffectType effect;
    effect.Init(SAMPLE_RATE);
    configure(effect);
    constexpr int warmup = 12000;
    constexpr int measured = 24000;
    double energy = 0.0;
    for (int sample = 0; sample < warmup + measured; ++sample) {
        const float input = amplitude * sinf(2.0f * PI * frequency * sample / SAMPLE_RATE);
        const float output = effect.Process(input);
        assert(std::isfinite(output));
        if (sample >= warmup) energy += output * output;
    }
    return sqrtf(static_cast<float>(energy / measured));
}

template <typename EffectType, typename Configure>
float MeasureBoostPedalTHD(float frequency, float amplitude, Configure configure) {
    EffectType effect;
    effect.Init(SAMPLE_RATE);
    configure(effect);
    constexpr int warmup = 4096;
    constexpr int measured = 16384;
    double energy = 0.0, cosine = 0.0, sine = 0.0;
    for (int sample = 0; sample < warmup + measured; ++sample) {
        const float input = amplitude * sinf(2.0f * PI * frequency * sample / SAMPLE_RATE);
        const float output = effect.Process(input);
        assert(std::isfinite(output));
        if (sample < warmup) continue;
        const int offset = sample - warmup;
        energy += output * output;
        cosine += output * cosf(2.0f * PI * frequency * offset / SAMPLE_RATE);
        sine += output * sinf(2.0f * PI * frequency * offset / SAMPLE_RATE);
    }
    const float rms = sqrtf(static_cast<float>(energy / measured));
    const float fundamental = sqrtf(2.0f) * hypotf(static_cast<float>(cosine), static_cast<float>(sine)) / measured;
    return fundamental > 0.0f ? sqrtf(fmaxf(0.0f, rms * rms - fundamental * fundamental)) / fundamental : 0.0f;
}

template <typename EffectType>
void CheckSilentInputIsQuiet() {
    EffectType effect;
    effect.Init(SAMPLE_RATE);
    for (int sample = 0; sample < 48000; ++sample) {
        const float output = effect.Process(0.0f);
        assert(std::isfinite(output));
        assert(fabsf(output) < 1.0e-9f);
    }
}

void CheckBoostPedals() {
    MXRMicroAmp micro;
    micro.Init(SAMPLE_RATE);
    CheckMetadataAndBypass(micro);
    assert(strcmp(micro.GetName(), "mxr_micro_amp") == 0);
    assert(strcmp(micro.GetParamList(), "gain") == 0);
    micro.SetParam("gain", 30.0f);
    assert(fabsf(micro.GetParam("gain") - 26.0f) < 0.0001f);
    micro.SetParam("gain", std::numeric_limits<float>::quiet_NaN());
    assert(fabsf(micro.GetParam("gain") - 26.0f) < 0.0001f);
    const float micro_min = MeasureBoostPedalTone<MXRMicroAmp>(440.0f, 0.002f,
        [](MXRMicroAmp& effect) { effect.SetParam("gain", 0.0f); });
    const float micro_max = MeasureBoostPedalTone<MXRMicroAmp>(440.0f, 0.002f,
        [](MXRMicroAmp& effect) { effect.SetParam("gain", 26.0f); });
    const float micro_low = MeasureBoostPedalTone<MXRMicroAmp>(110.0f, 0.002f,
        [](MXRMicroAmp& effect) { effect.SetParam("gain", 0.0f); });
    const float micro_high = MeasureBoostPedalTone<MXRMicroAmp>(4000.0f, 0.002f,
        [](MXRMicroAmp& effect) { effect.SetParam("gain", 0.0f); });
    assert(micro_max > micro_min * 15.0f);
    assert(micro_high > micro_low * 0.98f && micro_high < micro_low * 1.02f);
    CheckSilentInputIsQuiet<MXRMicroAmp>();

    XoticEPBooster ep;
    ep.Init(SAMPLE_RATE);
    CheckMetadataAndBypass(ep);
    assert(strcmp(ep.GetName(), "xotic_ep_booster") == 0);
    assert(strcmp(ep.GetParamList(), "volume,boost,bright") == 0);
    const float ep_min = MeasureBoostPedalTone<XoticEPBooster>(440.0f, 0.0015f,
        [](XoticEPBooster& effect) { effect.SetParam("volume", 0.0f); });
    const float ep_max = MeasureBoostPedalTone<XoticEPBooster>(440.0f, 0.0015f,
        [](XoticEPBooster& effect) { effect.SetParam("volume", 20.0f); });
    const float ep_boost_off = MeasureBoostPedalTone<XoticEPBooster>(440.0f, 0.0015f,
        [](XoticEPBooster& effect) { effect.SetParam("volume", 0.0f); });
    const float ep_boost_on = MeasureBoostPedalTone<XoticEPBooster>(440.0f, 0.0015f,
        [](XoticEPBooster& effect) { effect.SetParam("volume", 0.0f); effect.SetParam("boost", 1.0f); });
    const float ep_bright_off = MeasureBoostPedalTone<XoticEPBooster>(5000.0f, 0.002f,
        [](XoticEPBooster& effect) { effect.SetParam("volume", 0.0f); });
    const float ep_bright_on = MeasureBoostPedalTone<XoticEPBooster>(5000.0f, 0.002f,
        [](XoticEPBooster& effect) { effect.SetParam("volume", 0.0f); effect.SetParam("bright", 1.0f); });
    assert(ep_max > ep_min * 8.0f);
    assert(ep_boost_on > ep_boost_off * 1.35f);
    assert(ep_bright_on > ep_bright_off * 1.10f);
    CheckSilentInputIsQuiet<XoticEPBooster>();

    KeeleyKatana katana;
    katana.Init(SAMPLE_RATE);
    CheckMetadataAndBypass(katana);
    assert(strcmp(katana.GetName(), "keeley_katana") == 0);
    assert(strcmp(katana.GetParamList(), "volume,mode") == 0);
    const float katana_min = MeasureBoostPedalTone<KeeleyKatana>(440.0f, 0.001f,
        [](KeeleyKatana& effect) { effect.SetParam("volume", 0.0f); });
    const float katana_max = MeasureBoostPedalTone<KeeleyKatana>(440.0f, 0.001f,
        [](KeeleyKatana& effect) { effect.SetParam("volume", 35.0f); });
    const float katana_clean_thd = MeasureBoostPedalTHD<KeeleyKatana>(440.0f, 0.60f,
        [](KeeleyKatana& effect) { effect.SetParam("volume", 12.0f); });
    const float katana_boost_thd = MeasureBoostPedalTHD<KeeleyKatana>(440.0f, 0.60f,
        [](KeeleyKatana& effect) { effect.SetParam("volume", 12.0f); effect.SetParam("mode", 1.0f); });
    assert(katana_max > katana_min * 35.0f);
    assert(katana_boost_thd > katana_clean_thd + 0.01f);
    CheckSilentInputIsQuiet<KeeleyKatana>();

    DallasRangemaster rangemaster;
    rangemaster.Init(SAMPLE_RATE);
    CheckMetadataAndBypass(rangemaster);
    assert(strcmp(rangemaster.GetName(), "dallas_rangemaster") == 0);
    assert(strcmp(rangemaster.GetParamList(), "boost") == 0);
    const float range_low = MeasureBoostPedalTone<DallasRangemaster>(220.0f, 0.001f,
        [](DallasRangemaster& effect) { effect.SetParam("boost", 0.0f); });
    const float range_high = MeasureBoostPedalTone<DallasRangemaster>(3500.0f, 0.001f,
        [](DallasRangemaster& effect) { effect.SetParam("boost", 0.0f); });
    const float range_min_boost = MeasureBoostPedalTone<DallasRangemaster>(3500.0f, 0.001f,
        [](DallasRangemaster& effect) { effect.SetParam("boost", 0.0f); });
    const float range_max_boost = MeasureBoostPedalTone<DallasRangemaster>(3500.0f, 0.001f,
        [](DallasRangemaster& effect) { effect.SetParam("boost", 1.0f); });
    assert(range_high > range_low * 5.0f);
    assert(range_max_boost > range_min_boost * 20.0f);
    CheckSilentInputIsQuiet<DallasRangemaster>();

    TCSparkBooster spark;
    spark.Init(SAMPLE_RATE);
    CheckMetadataAndBypass(spark);
    assert(strcmp(spark.GetName(), "tc_spark_booster") == 0);
    assert(strcmp(spark.GetParamList(), "gain,level,bass,treble,mode") == 0);
    const float spark_low_cut = MeasureBoostPedalTone<TCSparkBooster>(100.0f, 0.01f,
        [](TCSparkBooster& effect) { effect.SetParam("gain", 0.0f); effect.SetParam("bass", 0.0f); });
    const float spark_low_boost = MeasureBoostPedalTone<TCSparkBooster>(100.0f, 0.01f,
        [](TCSparkBooster& effect) { effect.SetParam("gain", 0.0f); effect.SetParam("bass", 1.0f); });
    const float spark_high_cut = MeasureBoostPedalTone<TCSparkBooster>(5000.0f, 0.01f,
        [](TCSparkBooster& effect) { effect.SetParam("gain", 0.0f); effect.SetParam("treble", 0.0f); });
    const float spark_high_boost = MeasureBoostPedalTone<TCSparkBooster>(5000.0f, 0.01f,
        [](TCSparkBooster& effect) { effect.SetParam("gain", 0.0f); effect.SetParam("treble", 1.0f); });
    const float spark_clean = MeasureBoostPedalTone<TCSparkBooster>(900.0f, 0.01f,
        [](TCSparkBooster& effect) { effect.SetParam("gain", 0.0f); effect.SetParam("mode", 0.0f); });
    const float spark_mid = MeasureBoostPedalTone<TCSparkBooster>(900.0f, 0.01f,
        [](TCSparkBooster& effect) { effect.SetParam("gain", 0.0f); effect.SetParam("mode", 2.0f); });
    assert(spark_low_boost > spark_low_cut * 2.0f);
    assert(spark_high_boost > spark_high_cut * 2.0f);
    assert(spark_mid > spark_clean * 1.05f);
    CheckSilentInputIsQuiet<TCSparkBooster>();

    const char* ids[] = {"mxr_micro_amp", "xotic_ep_booster", "keeley_katana", "dallas_rangemaster", "tc_spark_booster"};
    for (const char* id : ids) {
        Effect* registered = EffectRegistry::Create(id, SAMPLE_RATE);
        assert(registered != nullptr);
        assert(registered->GetCategory() == EffectCategory::Distortion);
        assert(registered->GetParamCount() > 0);
        delete registered;
    }
    std::printf("Boost circuit checks: Micro Amp %.1fx gain, EP Booster %.1fx gain, Katana %.1fx gain (Clean/Boost THD %.2f/%.2f), Rangemaster %.1fx treble ratio, Spark Bass %.1fx range\n",
        micro_max / micro_min, ep_max / ep_min, katana_max / katana_min, katana_clean_thd, katana_boost_thd,
        range_high / range_low, spark_low_boost / spark_low_cut);
}

float MeasureUnivibeChorusSweepRange() {
	Univibe effect;
	effect.Init(SAMPLE_RATE);
	effect.SetParam("speed", 2.0f);
	effect.SetParam("intensity", 1.0f);
	effect.SetParam("mode", 0.0f);
	float min_rms = 1.0f;
	float max_rms = 0.0f;
	constexpr int window = 960;
	for (int block = 0; block < 100; ++block) {
		double energy = 0.0;
		for (int offset = 0; offset < window; ++offset) {
			const int sample = block * window + offset;
			const float input = 0.2f * sinf(2.0f * PI * 440.0f * sample / SAMPLE_RATE);
			const float output = effect.Process(input);
			assert(std::isfinite(output));
			energy += output * output;
		}
		const float rms = sqrtf(static_cast<float>(energy / window));
		if (block >= 10) {
			min_rms = fminf(min_rms, rms);
			max_rms = fmaxf(max_rms, rms);
		}
	}
	return max_rms - min_rms;
}

void CheckUnivibe() {
	Univibe effect;
	effect.Init(SAMPLE_RATE);
	assert(strcmp(effect.GetName(), "univibe") == 0);
	assert(effect.GetCategory() == EffectCategory::Modulation);
	assert(strcmp(effect.GetParamList(), "speed,intensity,level,mode") == 0);
	assert(effect.GetParamCount() == 4);
	CheckMetadataAndBypass(effect);
	EffectParamInfo mode_info;
	assert(effect.GetParamInfo(3, mode_info));
	assert(strcmp(mode_info.kind, "enum") == 0);
	assert(strcmp(mode_info.options, "Chorus,Vibrato") == 0);
	assert(fabsf(effect.GetParam("speed") - 1.2f) < 0.0001f);
	assert(fabsf(effect.GetParam("intensity") - 0.8f) < 0.0001f);
	assert(fabsf(effect.GetParam("level") - 1.0f) < 0.0001f);
	assert(fabsf(effect.GetParam("mode")) < 0.0001f);

	effect.SetParam("speed", -20.0f);
	effect.SetParam("intensity", 3.0f);
	effect.SetParam("level", 5.0f);
	effect.SetParam("mode", -2.0f);
	assert(fabsf(effect.GetParam("speed") - 0.1f) < 0.0001f);
	assert(fabsf(effect.GetParam("intensity") - 1.0f) < 0.0001f);
	assert(fabsf(effect.GetParam("level") - 2.0f) < 0.0001f);
	assert(fabsf(effect.GetParam("mode")) < 0.0001f);
	effect.SetParam("speed", 1.2f);
	effect.SetParam("intensity", 0.0f);
	effect.SetParam("level", 1.0f);
	effect.SetParam("mode", 0.0f);
	effect.SetParam("speed", std::numeric_limits<float>::quiet_NaN());
	assert(fabsf(effect.GetParam("speed") - 1.2f) < 0.0001f);

	const float input_rms = 0.2f / sqrtf(2.0f);
	const float vibrato_rms = MeasureUnivibeRms(1.0f);
	const float chorus_rms = MeasureUnivibeRms(0.0f);
	std::printf("Univibe static paths at 220 Hz: chorus RMS=%.6f vibrato RMS=%.6f input RMS=%.6f\n",
	            chorus_rms, vibrato_rms, input_rms);
	assert(fabsf(vibrato_rms - input_rms) / input_rms < 0.005f);
	assert(fabsf(chorus_rms - vibrato_rms) > 0.02f);

	const float sweep_range = MeasureUnivibeChorusSweepRange();
	std::printf("Univibe chorus envelope range: %.6f\n", sweep_range);
	assert(sweep_range > 0.05f);

	effect.Init(SAMPLE_RATE);
	effect.SetParam("speed", 10.0f);
	effect.SetParam("intensity", 1.0f);
	effect.SetParam("level", 2.0f);
	effect.SetParam("mode", 1.0f);
	const float stress_inputs[] = {0.0f, 1.0f, -1.0f, 8.0f, -8.0f, 1.0e30f,
	                               -1.0e30f, std::numeric_limits<float>::max(),
	                               -std::numeric_limits<float>::max()};
	for (int sample = 0; sample < 40000; ++sample) {
		if (sample % 5000 == 0) {
			const bool alternate = (sample / 5000) % 2 != 0;
			effect.SetParam("speed", alternate ? 0.1f : 10.0f);
			effect.SetParam("intensity", alternate ? 0.0f : 1.0f);
			effect.SetParam("level", alternate ? 0.0f : 2.0f);
			effect.SetParam("mode", alternate ? 0.0f : 1.0f);
		}
		const float output = effect.Process(stress_inputs[sample % 9]);
		assert(std::isfinite(output));
	}

	Effect* registered = EffectRegistry::Create("univibe", SAMPLE_RATE);
	assert(registered != nullptr);
	assert(strcmp(registered->GetName(), "univibe") == 0);
	assert(registered->GetCategory() == EffectCategory::Modulation);
	assert(registered->GetParamCount() == 4);
	delete registered;
}

template <typename EffectType>
float MeasureChorusConfigurationDifference(const char* parameter, float value) {
	EffectType reference;
	EffectType changed;
	reference.Init(SAMPLE_RATE);
	changed.Init(SAMPLE_RATE);
	changed.SetParam(parameter, value);
	double difference_energy = 0.0;
	constexpr int measured_samples = 24000;
	for (int sample = 0; sample < measured_samples; ++sample) {
		const float input = 0.18f * sinf(2.0f * PI * 330.0f * sample / SAMPLE_RATE);
		const float a = reference.Process(input);
		const float b = changed.Process(input);
		assert(std::isfinite(a) && std::isfinite(b));
		const double difference = static_cast<double>(a - b);
		difference_energy += difference * difference;
	}
	return static_cast<float>(difference_energy / measured_samples);
}

template <typename EffectType>
float MeasureConfigurationDifferenceAtFrequency(const char* parameter, float value, float frequency_hz) {
	EffectType reference;
	EffectType changed;
	reference.Init(SAMPLE_RATE);
	changed.Init(SAMPLE_RATE);
	changed.SetParam(parameter, value);
	double difference_energy = 0.0;
	constexpr int measured_samples = 24000;
	for (int sample = 0; sample < measured_samples; ++sample) {
		const float input = 0.18f * sinf(2.0f * PI * frequency_hz * sample / SAMPLE_RATE);
		const float difference = reference.Process(input) - changed.Process(input);
		assert(std::isfinite(difference));
		difference_energy += static_cast<double>(difference) * difference;
	}
	return static_cast<float>(difference_energy / measured_samples);
}

float MeasurePhaserCoreToneGain(int stages, float frequency_hz, float sweep) {
	PhaserCore core;
	core.Init(SAMPLE_RATE);
	double output_energy = 0.0;
	constexpr int warmup_samples = 12000;
	constexpr int measured_samples = 12000;
	for (int sample = 0; sample < warmup_samples + measured_samples; ++sample) {
		const float input = 0.2f * sinf(2.0f * PI * frequency_hz * sample / SAMPLE_RATE);
		const float output = 0.5f * input + 0.5f * core.Process(input, stages, sweep, 0.0f);
		assert(std::isfinite(output));
		if (sample >= warmup_samples) output_energy += static_cast<double>(output) * output;
	}
	const double input_rms = 0.2 / sqrt(2.0);
	const double output_rms = sqrt(output_energy / measured_samples);
	return static_cast<float>(output_rms / input_rms);
}

void CheckChorusPedals() {
	const char* const names[] = {
		"boss_ce2w", "ehx_small_clone", "mxr_analog_chorus", "tc_scf", "boss_dc2w"
	};
	for (const char* name : names) {
		Effect* registered = EffectRegistry::Create(name, SAMPLE_RATE);
		assert(registered != nullptr);
		assert(strcmp(registered->GetName(), name) == 0);
		assert(registered->GetCategory() == EffectCategory::Modulation);
		CheckMetadataAndBypass(*registered);
		delete registered;
	}

	const float ce2_mode = MeasureChorusConfigurationDifference<BossCE2W>("mode", 2.0f);
	const float clone_depth = MeasureChorusConfigurationDifference<EHXSmallClone>("depth", 0.0f);
	const float mxr_tone = MeasureChorusConfigurationDifference<MXRAnalogChorus>("low", 1.0f);
	const float mxr_high = MeasureConfigurationDifferenceAtFrequency<MXRAnalogChorus>("high", 1.0f, 7040.0f);
	const float scf_mode = MeasureChorusConfigurationDifference<TCSCF>("mode", 1.0f);
	const float dc2_preset = MeasureChorusConfigurationDifference<BossDC2W>("preset", 3.0f);
	std::printf("Chorus model differences: CE-2W=%.8f Small Clone=%.8f MXR low=%.8f high@7k=%.8f SCF=%.8f DC-2W=%.8f\n",
	            ce2_mode, clone_depth, mxr_tone, mxr_high, scf_mode, dc2_preset);
	assert(ce2_mode > 1.0e-6f);
	assert(clone_depth > 1.0e-6f);
	assert(mxr_tone > 1.0e-6f);
	assert(mxr_high > 1.0e-6f);
	assert(scf_mode > 1.0e-6f);
	assert(dc2_preset > 1.0e-6f);

	CheckSilentInputIsQuiet<BossCE2W>();
	CheckSilentInputIsQuiet<EHXSmallClone>();
	CheckSilentInputIsQuiet<MXRAnalogChorus>();
	CheckSilentInputIsQuiet<TCSCF>();
	CheckSilentInputIsQuiet<BossDC2W>();
}

void CheckNewModulationPedals() {
	struct PedalCheck { const char* id; const char* parameter; float value; };
	const PedalCheck checks[] = {
		{"mxr_phase45", "rate", 8.0f},
		{"ehx_small_stone", "color", 1.0f},
		{"boss_ph2", "mode", 1.0f},
		{"ehx_electric_mistress", "filter_matrix", 1.0f},
		{"mxr_m117_flanger", "regeneration", 0.78f},
		{"boss_vb2w", "mode", 1.0f},
		{"boss_tr2", "wave", 1.0f},
		{"demeter_tremulator", "rate", 12.0f},
		{"moog_mf102", "frequency", 1100.0f},
		{"strymon_lex", "speed", 1.0f},
	};
	for (const PedalCheck& check : checks) {
		Effect* effect = EffectRegistry::Create(check.id, SAMPLE_RATE);
		assert(effect != nullptr);
		assert(strcmp(effect->GetName(), check.id) == 0);
		assert(effect->GetCategory() == EffectCategory::Modulation);
		CheckMetadataAndBypass(*effect);
		delete effect;
	}

	const float differences[] = {
		MeasureConfigurationDifferenceAtFrequency<MXRPhase45>("rate", 8.0f, 1800.0f),
		MeasureChorusConfigurationDifference<EHXSmallStone>("color", 1.0f),
		MeasureChorusConfigurationDifference<BossPH2>("mode", 1.0f),
		MeasureChorusConfigurationDifference<EHXElectricMistress>("filter_matrix", 1.0f),
		MeasureChorusConfigurationDifference<MXRFlanger>("regeneration", 0.78f),
		MeasureChorusConfigurationDifference<BossVB2W>("mode", 1.0f),
		MeasureChorusConfigurationDifference<BossTR2>("wave", 1.0f),
		MeasureChorusConfigurationDifference<DemeterTremulator>("rate", 12.0f),
		MeasureChorusConfigurationDifference<MoogMF102>("frequency", 1100.0f),
		MeasureChorusConfigurationDifference<StrymonLex>("speed", 1.0f),
	};
	std::printf("New modulation mode/parameter differences:");
	for (float difference : differences) std::printf(" %.9f", difference);
	std::printf("\n");
	std::fflush(stdout);
	for (int i = 0; i < static_cast<int>(sizeof(differences) / sizeof(differences[0])); ++i) {
		assert(differences[i] > 1.0e-7f);
	}

	// A fixed-frequency all-pass stack mixed with dry should make a clear notch.
	// These checks catch coefficient/recurrence sign mismatches that still pass
	// generic finite-output and parameter-difference tests.
	const float phaser_tone_gains[] = {
		MeasurePhaserCoreToneGain(2, 450.0f, 0.5f),
		MeasurePhaserCoreToneGain(4, 120.0f, 0.5f),
		MeasurePhaserCoreToneGain(8, 260.0f, 0.5f),
		MeasurePhaserCoreToneGain(12, 300.0f, 0.5f),
	};
	std::printf("Phaser fixed-sweep notch gains (2/4/8/12 stages): %.3f %.3f %.3f %.3f\n",
	            phaser_tone_gains[0], phaser_tone_gains[1], phaser_tone_gains[2], phaser_tone_gains[3]);
	std::fflush(stdout);
	for (float gain : phaser_tone_gains) assert(gain < 0.35f);

	CheckSilentInputIsQuiet<MXRPhase45>();
	CheckSilentInputIsQuiet<EHXSmallStone>();
	CheckSilentInputIsQuiet<BossPH2>();
	CheckSilentInputIsQuiet<EHXElectricMistress>();
	CheckSilentInputIsQuiet<MXRFlanger>();
	CheckSilentInputIsQuiet<BossVB2W>();
	CheckSilentInputIsQuiet<BossTR2>();
	CheckSilentInputIsQuiet<DemeterTremulator>();
	CheckSilentInputIsQuiet<MoogMF102>();
	CheckSilentInputIsQuiet<StrymonLex>();
}

bool ParamNameIsListed(const char* list, const char* name) {
	if (list == nullptr || name == nullptr) return false;
	const size_t name_length = strlen(name);
	const char* token = list;
	while (*token != '\0') {
		const char* end = strchr(token, ',');
		const size_t token_length = end ? static_cast<size_t>(end - token) : strlen(token);
		if (token_length == name_length && strncmp(token, name, name_length) == 0) return true;
		if (!end) break;
		token = end + 1;
	}
	return false;
}

int ParamListCount(const char* list) {
	if (list == nullptr || list[0] == '\0') return 0;
	int count = 1;
	for (const char* cursor = list; *cursor != '\0'; ++cursor) {
		if (*cursor == ',') ++count;
	}
	return count;
}

void CheckEffectRegistryContractsAndStability() {
	const int effect_count = EffectRegistry::Count();
	assert(effect_count > 0);
	const float sample_rates[] = {44100.0f, 48000.0f};
	const float stress_inputs[] = {0.0f, 0.25f, -0.25f, 1.0f, -1.0f, 8.0f, -8.0f};

	for (int index = 0; index < effect_count; ++index) {
		const char* registry_name = EffectRegistry::NameAt(index);
		assert(registry_name != nullptr && registry_name[0] != '\0');
		for (int prior = 0; prior < index; ++prior) {
			assert(strcmp(registry_name, EffectRegistry::NameAt(prior)) != 0);
		}

		Effect* effect = EffectRegistry::Create(registry_name, 48000.0f);
		assert(effect != nullptr);
		assert(effect->GetName() != nullptr && effect->GetName()[0] != '\0');
		assert(effect->GetCategory() == EffectRegistry::CategoryAt(index));
		effect->SetEnabled(false);
		assert(effect->Tick(0.173f) == 0.173f);
		effect->SetEnabled(true);

		const int parameter_count = effect->GetParamCount();
		assert(parameter_count >= 0 && parameter_count <= 32);
		assert(ParamListCount(effect->GetParamList()) == parameter_count);
		for (int parameter_index = 0; parameter_index < parameter_count; ++parameter_index) {
			EffectParamInfo info = {};
			assert(effect->GetParamInfo(parameter_index, info));
			assert(info.name != nullptr && info.name[0] != '\0');
			assert(info.label != nullptr && info.label[0] != '\0');
			assert(info.unit != nullptr && info.kind != nullptr && info.scale != nullptr);
			assert(std::isfinite(info.min) && std::isfinite(info.max));
			assert(std::isfinite(info.default_value) && std::isfinite(info.step));
			assert(info.min <= info.default_value && info.default_value <= info.max);
			assert(info.min <= info.max && info.step >= 0.0f);
			assert(ParamNameIsListed(effect->GetParamList(), info.name));
			if (strcmp(info.kind, "enum") == 0) {
				assert(info.options != nullptr && info.options[0] != '\0');
			}
			for (int prior = 0; prior < parameter_index; ++prior) {
				EffectParamInfo prior_info = {};
				assert(effect->GetParamInfo(prior, prior_info));
				assert(strcmp(info.name, prior_info.name) != 0);
			}

			if (strcmp(info.kind, "bool") == 0) {
				effect->SetBoolParam(info.name, false);
				assert(!effect->GetBoolParam(info.name));
				effect->SetBoolParam(info.name, true);
				assert(effect->GetBoolParam(info.name));
				effect->SetBoolParam(info.name, info.default_value >= 0.5f);
			} else {
				const float margin = fmaxf(1.0f, info.max - info.min);
				effect->SetParam(info.name, info.min - margin);
				float value = effect->GetParam(info.name);
				assert(std::isfinite(value) && value >= info.min - 0.0001f && value <= info.max + 0.0001f);
				effect->SetParam(info.name, info.max + margin);
				value = effect->GetParam(info.name);
				assert(std::isfinite(value) && value >= info.min - 0.0001f && value <= info.max + 0.0001f);
				effect->SetParam(info.name, info.default_value);
				value = effect->GetParam(info.name);
				assert(std::isfinite(value) && value >= info.min - 0.0001f && value <= info.max + 0.0001f);
				assert(fabsf(value - info.default_value) <= fmaxf(0.0001f, info.step * 0.51f));
			}
		}

		for (float sample_rate : sample_rates) {
			float first_pass[256] = {};
			for (int pass = 0; pass < 2; ++pass) {
				effect->Init(sample_rate);
				for (int parameter_index = 0; parameter_index < parameter_count; ++parameter_index) {
					EffectParamInfo info = {};
					assert(effect->GetParamInfo(parameter_index, info));
					if (strcmp(info.kind, "bool") == 0) {
						effect->SetBoolParam(info.name, info.default_value >= 0.5f);
					} else {
						effect->SetParam(info.name, info.default_value);
					}
				}
				for (int sample = 0; sample < 256; ++sample) {
					const float input = 0.2f * sinf(2.0f * PI * 220.0f * sample / sample_rate);
					const float output = effect->Process(input);
					assert(std::isfinite(output));
					if (pass == 0) first_pass[sample] = output;
					else assert(fabsf(output - first_pass[sample]) < 0.000001f);
				}
			}

			effect->Init(sample_rate);
			for (int sample = 0; sample < 8192; ++sample) {
				if (sample == 2048 || sample == 6144) {
					const bool use_maximums = sample == 2048;
					for (int parameter_index = 0; parameter_index < parameter_count; ++parameter_index) {
						EffectParamInfo info = {};
						assert(effect->GetParamInfo(parameter_index, info));
						if (strcmp(info.kind, "bool") == 0) {
							effect->SetBoolParam(info.name, use_maximums);
						} else {
							effect->SetParam(info.name, use_maximums ? info.max : info.min);
						}
					}
				}

				const int phase = sample % 2048;
				float input = 0.0f;
				if (phase >= 512 && phase < 1024) input = 0.25f;
				else if (phase >= 1024 && phase < 1536) input = 0.25f * sinf(2.0f * PI * 220.0f * sample / sample_rate);
				else if (phase >= 1536 && sample % 32 == 0) input = stress_inputs[(sample / 32) % (sizeof(stress_inputs) / sizeof(stress_inputs[0]))];

				const float output = effect->Process(input);
				assert(std::isfinite(output));
				assert(fabsf(output) < 10000.0f);
			}
		}

		std::printf("Registry contract and stress passed: %s (%d parameters)\n", registry_name, parameter_count);
		delete effect;
	}
}

int main() {
	CheckTempoClock();
	CheckKillSwitch();
	CheckTuner();
	CheckThreeTrackLooper();
	CheckRouterActivation();
	CheckRouterParallelSplit();
	CheckSplitBoundaryChanges();
	CheckRouterTempoPropagation();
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
	CheckBossBD2Character();
	CheckBossBD2Registry();
	CheckProCoRat2();
	CheckToneBenderMkII();
	CheckDallasArbiterFuzzFace();
	CheckBossDS1();
	CheckRaingerFXReverbX();
	CheckGenericCompressor();
	CheckMXRDynaComp();
	CheckBossMT2();
	CheckBoostPedals();
	CheckTopanga();
	CheckQTron();
	CheckModeledReverb<EHXHolyGrailNano>("ehx_holy_grail_nano", "reverb", 3, 2);
	CheckModeledReverb<BossRV6>("boss_rv6", "level", 8, 4);
	CheckModeledReverb<DigitechPolara>("digitech_polara", "level", 7, 4);
	CheckModeledReverb<TCHallOfFame2>("tc_hall_of_fame_2", "level", 8, 4);
	CheckEQDAfterneath();
	float hall_tail = CheckReverb<HallReverb>("Hall Reverb");
	float room_tail = CheckReverb<RoomReverb>("Room Reverb");
	assert(hall_tail > room_tail);

	float bright_hall_energy = MeasureHallHighFrequencyTail(0.0f);
	float dark_hall_energy = MeasureHallHighFrequencyTail(1.0f);
	std::printf("Hall damping HF energy: bright=%.8f dark=%.8f\n",
	            bright_hall_energy,
	            dark_hall_energy);
	assert(dark_hall_energy < bright_hall_energy * 0.5f);

	CheckDelay<BossDD3>("Boss DD-3", "feedback", false);
	CheckDelay<CarbonCopy>("Carbon Copy", "regen", true);
	CheckDeluxeMemoryMan();
	float dd3_repeat_peak = MeasureSecondRepeatPeak<BossDD3>("feedback", false);
	float carbon_repeat_peak = MeasureSecondRepeatPeak<CarbonCopy>("regen", true);
	std::printf("Second repeat peaks: DD-3=%.5f Carbon Copy=%.5f\n", dd3_repeat_peak, carbon_repeat_peak);
	assert(carbon_repeat_peak < dd3_repeat_peak * 0.75f);
	CheckOctaver();
	CheckUnivibe();
	CheckChorusPedals();
	CheckNewModulationPedals();
	CheckEffectRegistryContractsAndStability();

	std::puts("DSP model smoke tests passed");
	return 0;
}
