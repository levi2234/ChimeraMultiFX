#pragma once
#include "Effect.h"
#include "PhaserCore.h"
#include <cmath>
#include <cstring>

// Two BOSS PH-2 sweep profiles represented by compact eight/twelve-stage all-pass banks.
class BossPH2 : public Effect {
public:
    void Init(float sample_rate) override {
        sample_rate_=SafeRate(sample_rate); core_.Init(sample_rate_);
        rate_=rate_z_=0.55f; depth_=depth_z_=0.72f; resonance_=resonance_z_=0.30f; mode_=mode_z_=0.0f; phase_=0.0f;
        smooth_=1.0f-expf(-6.2831853f*18.0f/sample_rate_);
    }
    float Process(float in) override {
        if(!std::isfinite(in))in=0.0f;
        rate_z_+=smooth_*(rate_-rate_z_);depth_z_+=smooth_*(depth_-depth_z_);resonance_z_+=smooth_*(resonance_-resonance_z_);mode_z_+=smooth_*(mode_-mode_z_);
        const float lfo=0.5f+0.5f*sinf(phase_*6.2831853f);
        const int stages=mode_z_<0.5f?8:12;
        const float shifted=core_.Process(in,stages,0.5f+(lfo-0.5f)*depth_z_,resonance_z_*0.76f);
        phase_=Wrap(phase_+rate_z_/sample_rate_);
        const float wet=mode_z_<0.5f?0.46f:0.50f;
        return in*(1.0f-wet)+shifted*wet;
    }
    const char* GetName() const override{return "boss_ph2";}
    EffectCategory GetCategory() const override{return EffectCategory::Modulation;}
    void SetParam(const char*n,float v)override{if(!std::isfinite(v))return;if(!strcmp(n,"rate"))rate_=Clamp(v,0.05f,8.0f);else if(!strcmp(n,"depth"))depth_=Clamp(v,0.0f,1.0f);else if(!strcmp(n,"resonance"))resonance_=Clamp(v,0.0f,1.0f);else if(!strcmp(n,"mode"))mode_=Clamp(v,0.0f,1.0f);}
    float GetParam(const char*n)override{if(!strcmp(n,"rate"))return rate_;if(!strcmp(n,"depth"))return depth_;if(!strcmp(n,"resonance"))return resonance_;if(!strcmp(n,"mode"))return mode_;return 0.0f;}
    const char* GetParamList()const override{return "rate,depth,resonance,mode";}
    int GetParamCount()const override{return 4;}
    bool GetParamInfo(int i,EffectParamInfo&p)const override{
        switch(i){case 0:p={"rate","Rate","Hz","float","linear",0.05f,8.0f,0.55f,0.01f,""};return true;
        case 1:p={"depth","Depth","","float","linear",0.0f,1.0f,0.72f,0.01f,""};return true;
        case 2:p={"resonance","Resonance","","float","linear",0.0f,1.0f,0.30f,0.01f,""};return true;
        case 3:p={"mode","Mode","","enum","linear",0.0f,1.0f,0.0f,1.0f,"I,II"};return true;default:return false;}
    }
private:
    static float SafeRate(float r){return std::isfinite(r)&&r>=8000.0f?r:48000.0f;}
    static float Wrap(float x){return x>=1.0f?x-1.0f:x;}
    float sample_rate_=48000.0f,rate_=0.55f,rate_z_=0.55f,depth_=0.72f,depth_z_=0.72f,resonance_=0.30f,resonance_z_=0.30f,mode_=0.0f,mode_z_=0.0f,phase_=0.0f,smooth_=0.01f;
    PhaserCore core_;
};
