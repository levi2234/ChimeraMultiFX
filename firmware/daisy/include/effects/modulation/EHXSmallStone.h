#pragma once
#include "Effect.h"
#include "PhaserCore.h"
#include <cmath>
#include <cstring>

// Four-stage OTA phaser model; Color adds bounded regeneration and a wider sweep.
class EHXSmallStone : public Effect {
public:
    void Init(float sample_rate) override {
        sample_rate_=SafeRate(sample_rate); core_.Init(sample_rate_);
        rate_=rate_z_=0.75f; color_=color_z_=0.0f; phase_=0.0f;
        smooth_=1.0f-expf(-6.2831853f*18.0f/sample_rate_);
    }
    float Process(float in) override {
        if(!std::isfinite(in)) in=0.0f;
        rate_z_+=smooth_*(rate_-rate_z_); color_z_+=smooth_*(color_-color_z_);
        const float lfo=0.5f+0.5f*sinf(phase_*6.2831853f);
        const float sweep=0.08f+(0.74f+0.17f*color_z_)*lfo;
        const float shifted=core_.Process(in,4,sweep,0.18f+0.48f*color_z_);
        phase_=Wrap(phase_+rate_z_/sample_rate_);
        return 0.50f*in+0.50f*shifted;
    }
    const char* GetName() const override{return "ehx_small_stone";}
    EffectCategory GetCategory() const override{return EffectCategory::Modulation;}
    void SetParam(const char* n,float v) override{if(!std::isfinite(v))return;if(!strcmp(n,"rate"))rate_=Clamp(v,0.05f,8.0f);else if(!strcmp(n,"color"))color_=Clamp(v,0.0f,1.0f);}
    float GetParam(const char* n) override{if(!strcmp(n,"rate"))return rate_;if(!strcmp(n,"color"))return color_;return 0.0f;}
    const char* GetParamList() const override{return "rate,color";}
    int GetParamCount() const override{return 2;}
    bool GetParamInfo(int i,EffectParamInfo& p) const override{
        if(i==0){p={"rate","Rate","Hz","float","linear",0.05f,8.0f,0.75f,0.01f,""};return true;}
        if(i==1){p={"color","Color","","enum","linear",0.0f,1.0f,0.0f,1.0f,"Off,On"};return true;}return false;
    }
private:
    static float SafeRate(float r){return std::isfinite(r)&&r>=8000.0f?r:48000.0f;}
    static float Wrap(float x){return x>=1.0f?x-1.0f:x;}
    float sample_rate_=48000.0f,rate_=0.75f,rate_z_=0.75f,color_=0.0f,color_z_=0.0f,phase_=0.0f,smooth_=0.01f;
    PhaserCore core_;
};
