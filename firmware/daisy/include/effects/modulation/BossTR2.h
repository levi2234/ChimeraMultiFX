#pragma once
#include "Effect.h"
#include <cmath>
#include <cstring>

// TR-2-inspired optical amplitude modulation. Wave morphs the sine toward a
// rounded square; the output path remains direct and has no buffering latency.
class BossTR2 : public Effect {
public:
    void Init(float sample_rate)override{sample_rate_=SafeRate(sample_rate);rate_=rate_z_=4.8f;depth_=depth_z_=0.72f;wave_=wave_z_=0.22f;phase_=0.0f;smooth_=1.0f-expf(-6.2831853f*18.0f/sample_rate_);}
    float Process(float in)override{if(!std::isfinite(in))in=0.0f;rate_z_+=smooth_*(rate_-rate_z_);depth_z_+=smooth_*(depth_-depth_z_);wave_z_+=smooth_*(wave_-wave_z_);const float sine=sinf(phase_*6.2831853f);const float sharp=3.0f*wave_z_;const float square=sine*(1.0f+sharp)/(1.0f+sharp*fabsf(sine));const float lfo=sine+(square-sine)*wave_z_;const float gain=1.0f-depth_z_*0.5f*(1.0f-lfo);phase_=Wrap(phase_+rate_z_/sample_rate_);const float out=in*gain;return std::isfinite(out)?out:0.0f;}
    const char* GetName()const override{return "boss_tr2";}EffectCategory GetCategory()const override{return EffectCategory::Modulation;}
    void SetParam(const char*n,float v)override{if(!std::isfinite(v))return;if(!strcmp(n,"rate"))rate_=Clamp(v,0.1f,12.0f);else if(!strcmp(n,"depth"))depth_=Clamp(v,0.0f,1.0f);else if(!strcmp(n,"wave"))wave_=Clamp(v,0.0f,1.0f);}
    float GetParam(const char*n)override{if(!strcmp(n,"rate"))return rate_;if(!strcmp(n,"depth"))return depth_;if(!strcmp(n,"wave"))return wave_;return 0.0f;}
    const char* GetParamList()const override{return "rate,depth,wave";}int GetParamCount()const override{return 3;}
    bool GetParamInfo(int i,EffectParamInfo&p)const override{switch(i){case 0:p={"rate","Rate","Hz","float","linear",0.1f,12.0f,4.8f,0.01f,""};return true;case 1:p={"depth","Depth","","float","linear",0.0f,1.0f,0.72f,0.01f,""};return true;case 2:p={"wave","Wave","","float","linear",0.0f,1.0f,0.22f,0.01f,""};return true;default:return false;}}
private:static float SafeRate(float r){return std::isfinite(r)&&r>=8000.0f?r:48000.0f;}static float Wrap(float x){return x>=1.0f?x-1.0f:x;}
    float sample_rate_=48000.0f,rate_=4.8f,rate_z_=4.8f,depth_=0.72f,depth_z_=0.72f,wave_=0.22f,wave_z_=0.22f,phase_=0.0f,smooth_=0.01f;
};
