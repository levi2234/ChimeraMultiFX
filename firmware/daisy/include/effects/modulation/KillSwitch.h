#pragma once
#include "Effect.h"
#include <cmath>
#include <cstring>

// Manual mute and rhythmic stutter gate with click-controlled gain edges.
class KillSwitch : public Effect {
public:
    void Init(float sample_rate) override {
        sample_rate_ = sample_rate > 1000.0f ? sample_rate : 48000.0f;
        kill_ = 1.0f;
        mode_ = 1.0f;
        rate_ = 8.0f;
        sync_ = 0.0f;
        division_ = 5.0f;
        bpm_ = 120.0f;
        duty_ = 0.50f;
        fade_ms_ = 1.0f;
        phase_ = 0.0f;
        gain_ = 0.0f;
        UpdateFadeCoefficient();
        UpdatePhaseIncrement();
    }

    float Process(float input) override {
        if (mode_ < 0.5f) {
            gain_ = 1.0f;
            return input;
        }

        float target = 1.0f;
        target = kill_ >= 0.5f ? 0.0f : 1.0f;
        if (target > 0.0f && mode_ >= 1.5f) {
            target = phase_ < duty_ ? 1.0f : 0.0f;
            phase_ += phase_increment_;
            if (phase_ >= 1.0f) phase_ -= 1.0f;
        }

        gain_ += fade_coefficient_ * (target - gain_);
        if (gain_ < 1.0e-12f) gain_ = 0.0f;
        return input * gain_;
    }

    const char* GetName() const override { return "KillSwitch"; }
    EffectCategory GetCategory() const override { return EffectCategory::Modulation; }

    void SetTempo(float bpm, bool restart_phase) override {
        bpm_ = Clamp(bpm, 30.0f, 300.0f);
        if (restart_phase) phase_ = 0.0f;
        UpdatePhaseIncrement();
    }

    void SetParam(const char* name, float value) override {
        if (strcmp(name, "kill") == 0) kill_ = Clamp(value, 0.0f, 1.0f);
        else if (strcmp(name, "mode") == 0) mode_ = Clamp(value, 0.0f, 2.0f);
        else if (strcmp(name, "rate") == 0) { rate_ = Clamp(value, 0.5f, 30.0f); UpdatePhaseIncrement(); }
        else if (strcmp(name, "sync") == 0) { sync_ = Clamp(value, 0.0f, 1.0f); UpdatePhaseIncrement(); }
        else if (strcmp(name, "division") == 0) { division_ = Clamp(value, 0.0f, 7.0f); UpdatePhaseIncrement(); }
        else if (strcmp(name, "duty") == 0) duty_ = Clamp(value, 5.0f, 95.0f) * 0.01f;
        else if (strcmp(name, "fade") == 0) {
            fade_ms_ = Clamp(value, 0.1f, 10.0f);
            UpdateFadeCoefficient();
        }
    }

    float GetParam(const char* name) override {
        if (strcmp(name, "kill") == 0) return kill_;
        if (strcmp(name, "mode") == 0) return mode_;
        if (strcmp(name, "rate") == 0) return rate_;
        if (strcmp(name, "sync") == 0) return sync_;
        if (strcmp(name, "division") == 0) return division_;
        if (strcmp(name, "duty") == 0) return duty_ * 100.0f;
        if (strcmp(name, "fade") == 0) return fade_ms_;
        return 0.0f;
    }

    const char* GetParamList() const override { return "kill,mode,rate,sync,division,duty,fade"; }
    int GetParamCount() const override { return 7; }
    bool GetParamInfo(int index, EffectParamInfo& info) const override {
        switch (index) {
            case 0: info = {"kill", "Kill", "", "switch", "linear", 0.0f, 1.0f, 1.0f, 1.0f, "OPEN,KILL"}; return true;
            case 1: info = {"mode", "Mode", "", "enum", "linear", 0.0f, 2.0f, 1.0f, 1.0f, "BYPASS,MANUAL,STUTTER"}; return true;
            case 2: info = {"rate", "Rate", "Hz", "float", "log", 0.5f, 30.0f, 8.0f, 0.1f}; return true;
            case 3: info = {"sync", "Rate Source", "", "switch", "linear", 0.0f, 1.0f, 0.0f, 1.0f, "FREE,BPM"}; return true;
            case 4: info = {"division", "Division", "", "enum", "linear", 0.0f, 7.0f, 5.0f, 1.0f, "1/1,1/2,1/4,1/8,1/8T,1/16,1/16T,1/32"}; return true;
            case 5: info = {"duty", "Open", "%", "float", "linear", 5.0f, 95.0f, 50.0f, 1.0f}; return true;
            case 6: info = {"fade", "Fade", "ms", "float", "log", 0.1f, 10.0f, 1.0f, 0.1f}; return true;
            default: return false;
        }
    }

private:
    void UpdateFadeCoefficient() {
        fade_coefficient_ = Clamp(1.0f - expf(-1.0f / (0.001f * fade_ms_ * sample_rate_)), 0.0001f, 1.0f);
    }

    void UpdatePhaseIncrement() {
        static const float beats_per_cycle[] = {4.0f, 2.0f, 1.0f, 0.5f, 1.0f / 3.0f, 0.25f, 1.0f / 6.0f, 0.125f};
        const int division = ClampInt(static_cast<int>(division_ + 0.5f), 0, 7);
        const float frequency = sync_ >= 0.5f
            ? bpm_ / (60.0f * beats_per_cycle[division])
            : rate_;
        phase_increment_ = frequency / sample_rate_;
    }

    float sample_rate_ = 48000.0f;
    float kill_ = 1.0f, mode_ = 1.0f;
    float rate_ = 8.0f, sync_ = 0.0f, division_ = 5.0f, bpm_ = 120.0f;
    float duty_ = 0.50f, fade_ms_ = 1.0f;
    float phase_ = 0.0f, phase_increment_ = 8.0f / 48000.0f;
    float gain_ = 0.0f, fade_coefficient_ = 0.02f;
};