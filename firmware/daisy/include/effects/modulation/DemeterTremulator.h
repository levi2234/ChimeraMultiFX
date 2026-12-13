#pragma once
#include "Effect.h"
#include <cmath>
#include <cstring>

// Tremulator-inspired optocoupler tremolo: a smooth lamp-like envelope follows
// the oscillator with asymmetric charge/discharge rates and a softened valley.
class DemeterTremulator : public Effect {
public:
    void Init(float sample_rate)override{sample_rate_=SafeRate(sample_rate);rate_=rate_z_=4.0f;depth_=depth_z_=0.68f;phase_=0.0f;lamp_=1.0f;smooth_=1.0f-expf(-6.2831853f*18.0f/sample_rate_);attack_=1.0f-expf(-1.0f/(0.006f*sample_rate_));release_=1.0f-expf(-1.0f/(0.035f*sample_rate_));}
    float Process(float in)override{if(!std::isfinite(in))in=0.0f;rate_z_+=smooth_*(rate_-rate_z_);depth_z_+=smooth_*(depth_-depth_z_);const float sine=sinf(phase_*6.2831853f);const float target=0.5f+0.5f*sine;const float c=target>lamp_?attack_:release_;lamp_+=c*(target-lamp_);const float shaped=lamp_*lamp_*(3.0f-2.0f*lamp_);const float gain=1.0f-depth_z_*(1.0f-shaped);phase_=Wrap(phase_+rate_z_/sample_rate_);const float out=in*gain;return std::isfinite(out)?out:0.0f;}
    const char* GetName()const override{return "demeter_tremulator";}EffectCategory GetCategory()const override{return EffectCategory::Modulation;}
    void SetParam(const char*n,float v)override{if(!std::isfinite(v))return;if(!strcmp(n,"rate"))rate_=Clamp(v,0.5f,15.0f);else if(!strcmp(n,"depth"))depth_=Clamp(v,0.0f,1.0f);}
    float GetParam(const char*n)override{if(!strcmp(n,"rate"))return rate_;if(!strcmp(n,"depth"))return depth_;return 0.0f;}
    const char* GetParamList()const override{return "rate,depth";}int GetParamCount()const override{return 2;}
    bool GetParamInfo(int i,EffectParamInfo&p)const override{if(i==0){p={"rate","Rate","Hz","float","linear",0.5f,15.0f,4.0f,0.01f,""};return true;}if(i==1){p={"depth","Depth","","float","linear",0.0f,1.0f,0.68f,0.01f,""};return true;}return false;}
private:static float SafeRate(float r){return std::isfinite(r)&&r>=8000.0f?r:48000.0f;}static float Wrap(float x){return x>=1.0f?x-1.0f:x;}
    float sample_rate_=48000.0f,rate_=4.0f,rate_z_=4.0f,depth_=0.68f,depth_z_=0.68f,phase_=0.0f,lamp_=1.0f,smooth_=0.01f,attack_=0.01f,release_=0.001f;
};
