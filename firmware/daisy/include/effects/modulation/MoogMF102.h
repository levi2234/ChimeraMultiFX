#pragma once
#include "Effect.h"
#include <cmath>
#include <cstring>

// MF-102-inspired balanced ring modulator with a variable carrier and LFO
// modulation. A rational soft drive avoids a high-order waveshaper or oversampling.
class MoogMF102 : public Effect {
public:
    void Init(float sample_rate)override{sample_rate_=SafeRate(sample_rate);frequency_=frequency_z_=180.0f;mix_=mix_z_=0.5f;drive_=drive_z_=0.25f;lfo_rate_=lfo_rate_z_=2.0f;lfo_amount_=lfo_amount_z_=0.25f;carrier_phase_=lfo_phase_=0.0f;smooth_=1.0f-expf(-6.2831853f*18.0f/sample_rate_);filter_coeff_=1.0f-expf(-6.2831853f*14000.0f/sample_rate_);filter_=0.0f;}
    float Process(float in)override{if(!std::isfinite(in))in=0.0f;in=Clamp(in,-8.0f,8.0f);frequency_z_+=smooth_*(frequency_-frequency_z_);mix_z_+=smooth_*(mix_-mix_z_);drive_z_+=smooth_*(drive_-drive_z_);lfo_rate_z_+=smooth_*(lfo_rate_-lfo_rate_z_);lfo_amount_z_+=smooth_*(lfo_amount_-lfo_amount_z_);const float lfo=sinf(lfo_phase_*6.2831853f);const float carrier_hz=Clamp(frequency_z_+lfo*lfo_amount_z_*220.0f,1.0f,0.42f*sample_rate_);const float carrier=sinf(carrier_phase_*6.2831853f);const float driven=in/(1.0f+fabsf(in)*drive_z_*0.7f);const float raw=driven*carrier;filter_+=filter_coeff_*(raw-filter_);const float out=in*(1.0f-mix_z_)+filter_*mix_z_;carrier_phase_=Wrap(carrier_phase_+carrier_hz/sample_rate_);lfo_phase_=Wrap(lfo_phase_+lfo_rate_z_/sample_rate_);return std::isfinite(out)?out:0.0f;}
    const char* GetName()const override{return "moog_mf102";}EffectCategory GetCategory()const override{return EffectCategory::Modulation;}
    void SetParam(const char*n,float v)override{if(!std::isfinite(v))return;if(!strcmp(n,"frequency"))frequency_=Clamp(v,1.0f,4000.0f);else if(!strcmp(n,"mix"))mix_=Clamp(v,0.0f,1.0f);else if(!strcmp(n,"drive"))drive_=Clamp(v,0.0f,1.0f);else if(!strcmp(n,"lfo_rate"))lfo_rate_=Clamp(v,0.1f,25.0f);else if(!strcmp(n,"lfo_amount"))lfo_amount_=Clamp(v,0.0f,1.0f);}
    float GetParam(const char*n)override{if(!strcmp(n,"frequency"))return frequency_;if(!strcmp(n,"mix"))return mix_;if(!strcmp(n,"drive"))return drive_;if(!strcmp(n,"lfo_rate"))return lfo_rate_;if(!strcmp(n,"lfo_amount"))return lfo_amount_;return 0.0f;}
    const char* GetParamList()const override{return "frequency,mix,drive,lfo_rate,lfo_amount";}int GetParamCount()const override{return 5;}
    bool GetParamInfo(int i,EffectParamInfo&p)const override{switch(i){case 0:p={"frequency","Frequency","Hz","float","linear",1.0f,4000.0f,180.0f,1.0f,""};return true;case 1:p={"mix","Mix","","float","linear",0.0f,1.0f,0.5f,0.01f,""};return true;case 2:p={"drive","Drive","","float","linear",0.0f,1.0f,0.25f,0.01f,""};return true;case 3:p={"lfo_rate","LFO Rate","Hz","float","linear",0.1f,25.0f,2.0f,0.01f,""};return true;case 4:p={"lfo_amount","LFO Amount","","float","linear",0.0f,1.0f,0.25f,0.01f,""};return true;default:return false;}}
private:static float SafeRate(float r){return std::isfinite(r)&&r>=8000.0f?r:48000.0f;}static float Wrap(float x){return x>=1.0f?x-1.0f:x;}
    float sample_rate_=48000.0f,frequency_=180.0f,frequency_z_=180.0f,mix_=0.5f,mix_z_=0.5f,drive_=0.25f,drive_z_=0.25f,lfo_rate_=2.0f,lfo_rate_z_=2.0f,lfo_amount_=0.25f,lfo_amount_z_=0.25f,carrier_phase_=0.0f,lfo_phase_=0.0f,smooth_=0.01f,filter_coeff_=0.5f,filter_=0.0f;
};
