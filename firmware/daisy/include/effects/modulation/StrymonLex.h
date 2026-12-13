#pragma once
#include "Effect.h"
#include "ChorusDelayLine.h"
#include <cmath>
#include <cstring>

// Lex-inspired mono rotary cabinet approximation: a low/high split feeds two
// independently modulated short delay lines with rotor-rate AM. No convolution.
class StrymonLex : public Effect {
public:
    void Init(float sample_rate)override{sample_rate_=SafeRate(sample_rate);horn_.Init();drum_.Init();speed_=speed_z_=0.0f;drive_=drive_z_=0.15f;horn_level_=horn_z_=0.7f;distance_=distance_z_=0.45f;dry_level_=dry_z_=0.25f;horn_phase_=0.0f;drum_phase_=0.23f;low_=0.0f;smooth_=1.0f-expf(-6.2831853f*18.0f/sample_rate_);cross_=1.0f-expf(-6.2831853f*780.0f/sample_rate_);}
    float Process(float in)override{if(!std::isfinite(in))in=0.0f;in=Clamp(in,-8.0f,8.0f);speed_z_+=smooth_*(speed_-speed_z_);drive_z_+=smooth_*(drive_-drive_z_);horn_z_+=smooth_*(horn_level_-horn_z_);distance_z_+=smooth_*(distance_-distance_z_);dry_z_+=smooth_*(dry_level_-dry_z_);low_+=cross_*(in-low_);const float high=in-low_;const float horn_rate=0.8f+6.0f*speed_z_;const float drum_rate=0.65f+5.0f*speed_z_;const float hs=sinf(horn_phase_*6.2831853f);const float ds=sinf(drum_phase_*6.2831853f+1.5707963f);const float horn=horn_.Read((0.0075f+0.0018f*hs)*sample_rate_);const float drum=drum_.Read((0.0105f+0.0026f*ds)*sample_rate_);const float driven=in/(1.0f+fabsf(in)*drive_z_*0.25f);horn_.Write(high);drum_.Write(low_);const float horn_gain=horn_z_*(1.0f-0.18f*distance_z_);const float drum_gain=0.62f+0.30f*distance_z_;const float wet=(horn*horn_gain*(0.78f+0.22f*hs)+drum*drum_gain*(0.72f+0.28f*ds))*0.72f;const float out=driven*dry_z_+wet*(1.0f-dry_z_);horn_phase_=Wrap(horn_phase_+horn_rate/sample_rate_);drum_phase_=Wrap(drum_phase_+drum_rate/sample_rate_);return std::isfinite(out)?out:0.0f;}
    const char* GetName()const override{return "strymon_lex";}EffectCategory GetCategory()const override{return EffectCategory::Modulation;}
    void SetParam(const char*n,float v)override{if(!std::isfinite(v))return;if(!strcmp(n,"speed"))speed_=Clamp(v,0.0f,1.0f);else if(!strcmp(n,"drive"))drive_=Clamp(v,0.0f,1.0f);else if(!strcmp(n,"horn_level"))horn_level_=Clamp(v,0.0f,1.0f);else if(!strcmp(n,"distance"))distance_=Clamp(v,0.0f,1.0f);else if(!strcmp(n,"dry_level"))dry_level_=Clamp(v,0.0f,1.0f);}
    float GetParam(const char*n)override{if(!strcmp(n,"speed"))return speed_;if(!strcmp(n,"drive"))return drive_;if(!strcmp(n,"horn_level"))return horn_level_;if(!strcmp(n,"distance"))return distance_;if(!strcmp(n,"dry_level"))return dry_level_;return 0.0f;}
    const char* GetParamList()const override{return "speed,drive,horn_level,distance,dry_level";}int GetParamCount()const override{return 5;}
    bool GetParamInfo(int i,EffectParamInfo&p)const override{switch(i){case 0:p={"speed","Speed","","enum","linear",0.0f,1.0f,0.0f,1.0f,"Slow,Fast"};return true;case 1:p={"drive","Drive","","float","linear",0.0f,1.0f,0.15f,0.01f,""};return true;case 2:p={"horn_level","Horn Level","","float","linear",0.0f,1.0f,0.7f,0.01f,""};return true;case 3:p={"distance","Mic Distance","","float","linear",0.0f,1.0f,0.45f,0.01f,""};return true;case 4:p={"dry_level","Dry Level","","float","linear",0.0f,1.0f,0.25f,0.01f,""};return true;default:return false;}}
private:static float SafeRate(float r){return std::isfinite(r)&&r>=8000.0f?r:48000.0f;}static float Wrap(float x){return x>=1.0f?x-1.0f:x;}
    float sample_rate_=48000.0f,speed_=0.0f,speed_z_=0.0f,drive_=0.15f,drive_z_=0.15f,horn_level_=0.7f,horn_z_=0.7f,distance_=0.45f,distance_z_=0.45f,dry_level_=0.25f,dry_z_=0.25f,horn_phase_=0.0f,drum_phase_=0.23f,low_=0.0f,smooth_=0.01f,cross_=0.1f;ChorusDelayLine horn_,drum_;
};
