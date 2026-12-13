#pragma once
#include "Effect.h"
#include "ChorusDelayLine.h"
#include <cmath>
#include <cstring>

// Compact BBD-inspired Deluxe Electric Mistress model: one short delay, filtered
// regeneration, and a fixed dry/wet blend. Filter Matrix holds the sweep still.
class EHXElectricMistress : public Effect {
public:
    void Init(float sample_rate) override {
        sample_rate_=SafeRate(sample_rate);line_.Init();rate_=rate_z_=0.8f;range_=range_z_=0.55f;color_=color_z_=0.4f;matrix_=matrix_z_=0.0f;
        phase_=feedback_=tone_=0.0f;smooth_=1.0f-expf(-6.2831853f*18.0f/sample_rate_);filter_=1.0f-expf(-6.2831853f*7200.0f/sample_rate_);
    }
    float Process(float in) override {
        if(!std::isfinite(in)) in=0.0f;
        in=Clamp(in,-8.0f,8.0f);
        rate_z_+=smooth_*(rate_-rate_z_);range_z_+=smooth_*(range_-range_z_);color_z_+=smooth_*(color_-color_z_);matrix_z_+=smooth_*(matrix_-matrix_z_);
        const float lfo=matrix_z_>0.5f?0.5f:(0.5f+0.5f*sinf(phase_*6.2831853f));
        const float delay_ms=2.0f+range_z_*(2.5f+2.0f*lfo);
        const float wet=line_.Read(delay_ms*0.001f*sample_rate_);
        tone_+=filter_*(wet-tone_);
        const float regen=matrix_z_>0.5f?0.68f:(0.12f+0.32f*color_z_);
        line_.Write(Clamp(in+tone_*regen,-4.0f,4.0f));
        phase_=matrix_z_>0.5f?phase_:Wrap(phase_+rate_z_/sample_rate_);
        return 0.52f*in+0.48f*(tone_*(0.82f+0.28f*color_z_));
    }
    const char* GetName()const override{return "ehx_electric_mistress";}
    EffectCategory GetCategory()const override{return EffectCategory::Modulation;}
    void SetParam(const char*n,float v)override{if(!std::isfinite(v))return;if(!strcmp(n,"rate"))rate_=Clamp(v,0.05f,10.0f);else if(!strcmp(n,"range"))range_=Clamp(v,0.0f,1.0f);else if(!strcmp(n,"color"))color_=Clamp(v,0.0f,1.0f);else if(!strcmp(n,"filter_matrix"))matrix_=Clamp(v,0.0f,1.0f);}
    float GetParam(const char*n)override{if(!strcmp(n,"rate"))return rate_;if(!strcmp(n,"range"))return range_;if(!strcmp(n,"color"))return color_;if(!strcmp(n,"filter_matrix"))return matrix_;return 0.0f;}
    const char* GetParamList()const override{return "rate,range,color,filter_matrix";}
    int GetParamCount()const override{return 4;}
    bool GetParamInfo(int i,EffectParamInfo&p)const override{switch(i){case 0:p={"rate","Rate","Hz","float","linear",0.05f,10.0f,0.8f,0.01f,""};return true;case 1:p={"range","Range","","float","linear",0.0f,1.0f,0.55f,0.01f,""};return true;case 2:p={"color","Color","","float","linear",0.0f,1.0f,0.4f,0.01f,""};return true;case 3:p={"filter_matrix","Filter Matrix","","enum","linear",0.0f,1.0f,0.0f,1.0f,"Off,On"};return true;default:return false;}}
private:
    static float SafeRate(float r){return std::isfinite(r)&&r>=8000.0f?r:48000.0f;}static float Wrap(float x){return x>=1.0f?x-1.0f:x;}
    float sample_rate_=48000.0f,rate_=0.8f,rate_z_=0.8f,range_=0.55f,range_z_=0.55f,color_=0.4f,color_z_=0.4f,matrix_=0.0f,matrix_z_=0.0f;
    float phase_=0.0f,feedback_=0.0f,tone_=0.0f,smooth_=0.01f,filter_=0.5f;ChorusDelayLine line_;
};
