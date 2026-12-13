#pragma once
#include "Effect.h"
#include "ChorusDelayLine.h"
#include <cmath>
#include <cstring>

// M117-inspired variable short delay. Manual sets center delay; Width and Speed
// sweep it, while Regeneration controls the characteristic bounded jet feedback.
class MXRFlanger : public Effect {
public:
    void Init(float sample_rate)override{sample_rate_=SafeRate(sample_rate);line_.Init();speed_=speed_z_=0.35f;width_=width_z_=0.65f;manual_=manual_z_=0.42f;regen_=regen_z_=0.32f;phase_=feedback_=0.0f;smooth_=1.0f-expf(-6.2831853f*18.0f/sample_rate_);tone_coeff_=1.0f-expf(-6.2831853f*9000.0f/sample_rate_);tone_=0.0f;}
    float Process(float in)override{if(!std::isfinite(in))in=0.0f;in=Clamp(in,-8.0f,8.0f);speed_z_+=smooth_*(speed_-speed_z_);width_z_+=smooth_*(width_-width_z_);manual_z_+=smooth_*(manual_-manual_z_);regen_z_+=smooth_*(regen_-regen_z_);const float lfo=0.5f+0.5f*sinf(phase_*6.2831853f);const float delay=(0.001f+0.006f*manual_z_+0.004f*width_z_*lfo)*sample_rate_;const float wet=line_.Read(delay);tone_+=tone_coeff_*(wet-tone_);line_.Write(Clamp(in+tone_*regen_z_,-4.0f,4.0f));feedback_=tone_;phase_=Wrap(phase_+speed_z_/sample_rate_);return 0.5f*in+0.5f*tone_;}
    const char* GetName()const override{return "mxr_m117_flanger";}EffectCategory GetCategory()const override{return EffectCategory::Modulation;}
    void SetParam(const char*n,float v)override{if(!std::isfinite(v))return;if(!strcmp(n,"speed"))speed_=Clamp(v,0.02f,8.0f);else if(!strcmp(n,"width"))width_=Clamp(v,0.0f,1.0f);else if(!strcmp(n,"manual"))manual_=Clamp(v,0.0f,1.0f);else if(!strcmp(n,"regeneration"))regen_=Clamp(v,-0.8f,0.8f);}
    float GetParam(const char*n)override{if(!strcmp(n,"speed"))return speed_;if(!strcmp(n,"width"))return width_;if(!strcmp(n,"manual"))return manual_;if(!strcmp(n,"regeneration"))return regen_;return 0.0f;}
    const char* GetParamList()const override{return "speed,width,manual,regeneration";}int GetParamCount()const override{return 4;}
    bool GetParamInfo(int i,EffectParamInfo&p)const override{switch(i){case 0:p={"speed","Speed","Hz","float","linear",0.02f,8.0f,0.35f,0.01f,""};return true;case 1:p={"width","Width","","float","linear",0.0f,1.0f,0.65f,0.01f,""};return true;case 2:p={"manual","Manual","","float","linear",0.0f,1.0f,0.42f,0.01f,""};return true;case 3:p={"regeneration","Regeneration","","float","linear",-0.8f,0.8f,0.32f,0.01f,""};return true;default:return false;}}
private:static float SafeRate(float r){return std::isfinite(r)&&r>=8000.0f?r:48000.0f;}static float Wrap(float x){return x>=1.0f?x-1.0f:x;}
    float sample_rate_=48000.0f,speed_=0.35f,speed_z_=0.35f,width_=0.65f,width_z_=0.65f,manual_=0.42f,manual_z_=0.42f,regen_=0.32f,regen_z_=0.32f,phase_=0.0f,feedback_=0.0f,tone_=0.0f,smooth_=0.01f,tone_coeff_=0.5f;ChorusDelayLine line_;
};
