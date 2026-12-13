#pragma once
#include "Effect.h"
#include "ChorusDelayLine.h"
#include <cmath>
#include <cstring>

// VB-2W-inspired pitch vibrato: the delayed path is fully wet in Standard and
// Custom; Unison restores a restrained dry component. Rise smooths depth changes.
class BossVB2W : public Effect {
public:
    void Init(float sample_rate)override{sample_rate_=SafeRate(sample_rate);line_.Init();rate_=rate_z_=1.2f;depth_=depth_z_=0.55f;rise_=rise_z_=0.25f;mode_=mode_z_=0.0f;phase_=0.0f;smooth_=1.0f-expf(-6.2831853f*18.0f/sample_rate_);}
    float Process(float in)override{if(!std::isfinite(in))in=0.0f;in=Clamp(in,-8.0f,8.0f);rate_z_+=smooth_*(rate_-rate_z_);rise_z_+=smooth_*(rise_-rise_z_);mode_z_+=smooth_*(mode_-mode_z_);const float rise_coeff=1.0f-expf(-1.0f/((0.02f+rise_z_*0.8f)*sample_rate_));depth_z_+=rise_coeff*(depth_-depth_z_);const float sine=0.5f+0.5f*sinf(phase_*6.2831853f);const float triangle=phase_<0.5f?phase_*2.0f:(2.0f-2.0f*phase_);const float lfo=mode_z_>0.5f&&mode_z_<1.5f?triangle:sine;const float delay=(0.010f+0.0038f*depth_z_*(2.0f*lfo-1.0f))*sample_rate_;const float wet=line_.Read(delay);line_.Write(in);phase_=Wrap(phase_+rate_z_/sample_rate_);const float dry=mode_z_>1.5f?0.30f:0.0f;return (1.0f-dry)*wet+dry*in;}
    const char* GetName()const override{return "boss_vb2w";}EffectCategory GetCategory()const override{return EffectCategory::Modulation;}
    void SetParam(const char*n,float v)override{if(!std::isfinite(v))return;if(!strcmp(n,"rate"))rate_=Clamp(v,0.1f,10.0f);else if(!strcmp(n,"depth"))depth_=Clamp(v,0.0f,1.0f);else if(!strcmp(n,"rise"))rise_=Clamp(v,0.0f,1.0f);else if(!strcmp(n,"mode"))mode_=Clamp(v,0.0f,2.0f);}
    float GetParam(const char*n)override{if(!strcmp(n,"rate"))return rate_;if(!strcmp(n,"depth"))return depth_;if(!strcmp(n,"rise"))return rise_;if(!strcmp(n,"mode"))return mode_;return 0.0f;}
    const char* GetParamList()const override{return "rate,depth,rise,mode";}int GetParamCount()const override{return 4;}
    bool GetParamInfo(int i,EffectParamInfo&p)const override{switch(i){case 0:p={"rate","Rate","Hz","float","linear",0.1f,10.0f,1.2f,0.01f,""};return true;case 1:p={"depth","Depth","","float","linear",0.0f,1.0f,0.55f,0.01f,""};return true;case 2:p={"rise","Rise Time","s","float","linear",0.0f,1.0f,0.25f,0.01f,""};return true;case 3:p={"mode","Mode","","enum","linear",0.0f,2.0f,0.0f,1.0f,"Standard,Custom,Unison"};return true;default:return false;}}
private:static float SafeRate(float r){return std::isfinite(r)&&r>=8000.0f?r:48000.0f;}static float Wrap(float x){return x>=1.0f?x-1.0f:x;}
    float sample_rate_=48000.0f,rate_=1.2f,rate_z_=1.2f,depth_=0.55f,depth_z_=0.55f,rise_=0.25f,rise_z_=0.25f,mode_=0.0f,mode_z_=0.0f,phase_=0.0f,smooth_=0.01f;ChorusDelayLine line_;
};
