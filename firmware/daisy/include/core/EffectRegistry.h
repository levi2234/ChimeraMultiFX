#pragma once

#include "Effect.h"
#include "effects/distortion/Boost.h"
#include "effects/distortion/MXRMicroAmp.h"
#include "effects/distortion/XoticEPBooster.h"
#include "effects/distortion/KeeleyKatana.h"
#include "effects/distortion/DallasRangemaster.h"
#include "effects/distortion/TCSparkBooster.h"
#include "effects/distortion/TubeScreamer.h"
#include "effects/distortion/KlonCentaur.h"
#include "effects/distortion/BigMuffPi.h"
#include "effects/distortion/FulltoneOCD.h"
#include "effects/distortion/BossBD2.h"
#include "effects/distortion/ProCoRat2.h"
#include "effects/distortion/SolaSoundToneBenderMkII.h"
#include "effects/distortion/DallasArbiterFuzzFace.h"
#include "effects/distortion/BossDS1.h"
#include "effects/distortion/BossMT2.h"
#include "effects/modulation/Chorus.h"
#include "effects/modulation/MXRPhase45.h"
#include "effects/modulation/EHXSmallStone.h"
#include "effects/modulation/BossPH2.h"
#include "effects/modulation/EHXElectricMistress.h"
#include "effects/modulation/MXRFlanger.h"
#include "effects/modulation/BossVB2W.h"
#include "effects/modulation/BossTR2.h"
#include "effects/modulation/DemeterTremulator.h"
#include "effects/modulation/MoogMF102.h"
#include "effects/modulation/StrymonLex.h"
#include "effects/modulation/BossCE2W.h"
#include "effects/modulation/EHXSmallClone.h"
#include "effects/modulation/MXRAnalogChorus.h"
#include "effects/modulation/TCSCF.h"
#include "effects/modulation/BossDC2W.h"
#include "effects/modulation/Tremolo.h"
#include "effects/modulation/KillSwitch.h"
#include "effects/modulation/MXRPhase90.h"
#include "effects/modulation/Univibe.h"
#include "effects/modulation/BossBF2.h"
#include "effects/modulation/SubNUp.h"
#include "effects/modulation/Whammy.h"
#include "effects/time/BossDD3.h"
#include "effects/time/CarbonCopy.h"
#include "effects/time/HallReverb.h"
#include "effects/time/RoomReverb.h"
#include "effects/time/CatalinbreadTopanga.h"
#include "effects/time/EHXDeluxeMemoryMan.h"
#include "effects/time/RaingerFXReverbX.h"
#include "effects/time/EHXHolyGrailNano.h"
#include "effects/time/BossRV6.h"
#include "effects/time/DigitechPolara.h"
#include "effects/time/TCHallOfFame2.h"
#include "effects/time/EQDAfterneath.h"
#include "effects/time/TapeStop.h"
#include "effects/time/FreezeBloom.h"
#include "effects/dynamics/Compressor.h"
#include "effects/dynamics/MXRDynaComp.h"
#include "effects/dynamics/KeeleyCompressorPlus.h"
#include "effects/dynamics/BossCS3.h"
#include "effects/dynamics/EmpressCompressorMkII.h"
#include "effects/dynamics/EHXHumDebugger.h"
#include "effects/dynamics/NoiseGate.h"
#include "effects/dynamics/Tuner.h"
#include "effects/utility/VolumePedal.h"
#include "effects/filter/LowPass.h"
#include "effects/filter/HighPass.h"
#include "effects/filter/BandPass.h"
#include "effects/filter/Notch.h"
#include "effects/filter/Equalizer.h"
#include "effects/filter/AutoWah.h"
#include "effects/filter/QTron.h"
#include "effects/filter/WahPedal.h"

class EffectRegistry {
private:
    using Factory = Effect* (*)();

    struct Descriptor {
        const char* name;
        EffectCategory category;
        Factory factory;
    };

    template <typename EffectType>
    static Effect* Instantiate() {
        return new EffectType();
    }

    static const Descriptor* Descriptors(int& count) {
        static const Descriptor descriptors[] = {
            {"boost", EffectCategory::Distortion, &Instantiate<Boost>},
            {"mxr_micro_amp", EffectCategory::Distortion, &Instantiate<MXRMicroAmp>},
            {"xotic_ep_booster", EffectCategory::Distortion, &Instantiate<XoticEPBooster>},
            {"keeley_katana", EffectCategory::Distortion, &Instantiate<KeeleyKatana>},
            {"dallas_rangemaster", EffectCategory::Distortion, &Instantiate<DallasRangemaster>},
            {"tc_spark_booster", EffectCategory::Distortion, &Instantiate<TCSparkBooster>},
            {"TubeScreamer", EffectCategory::Distortion, &Instantiate<TubeScreamer>},
            {"KlonCentaur", EffectCategory::Distortion, &Instantiate<KlonCentaur>},
            {"BigMuffPi", EffectCategory::Distortion, &Instantiate<BigMuffPi>},
            {"FulltoneOCD", EffectCategory::Distortion, &Instantiate<FulltoneOCD>},
            {"boss_bd2", EffectCategory::Distortion, &Instantiate<BossBD2>},
            {"proco_rat2", EffectCategory::Distortion, &Instantiate<ProCoRat2>},
            {"sola_sound_tone_bender_mk2", EffectCategory::Distortion, &Instantiate<SolaSoundToneBenderMkII>},
            {"dallas_arbiter_fuzz_face", EffectCategory::Distortion, &Instantiate<DallasArbiterFuzzFace>},
            {"boss_ds1", EffectCategory::Distortion, &Instantiate<BossDS1>},
            {"boss_mt2", EffectCategory::Distortion, &Instantiate<BossMT2>},
            {"chorus", EffectCategory::Modulation, &Instantiate<Chorus>},
            {"mxr_phase45", EffectCategory::Modulation, &Instantiate<MXRPhase45>},
            {"ehx_small_stone", EffectCategory::Modulation, &Instantiate<EHXSmallStone>},
            {"boss_ph2", EffectCategory::Modulation, &Instantiate<BossPH2>},
            {"ehx_electric_mistress", EffectCategory::Modulation, &Instantiate<EHXElectricMistress>},
            {"mxr_m117_flanger", EffectCategory::Modulation, &Instantiate<MXRFlanger>},
            {"boss_vb2w", EffectCategory::Modulation, &Instantiate<BossVB2W>},
            {"boss_tr2", EffectCategory::Modulation, &Instantiate<BossTR2>},
            {"demeter_tremulator", EffectCategory::Modulation, &Instantiate<DemeterTremulator>},
            {"moog_mf102", EffectCategory::Modulation, &Instantiate<MoogMF102>},
            {"strymon_lex", EffectCategory::Modulation, &Instantiate<StrymonLex>},
            {"boss_ce2w", EffectCategory::Modulation, &Instantiate<BossCE2W>},
            {"ehx_small_clone", EffectCategory::Modulation, &Instantiate<EHXSmallClone>},
            {"mxr_analog_chorus", EffectCategory::Modulation, &Instantiate<MXRAnalogChorus>},
            {"tc_scf", EffectCategory::Modulation, &Instantiate<TCSCF>},
            {"boss_dc2w", EffectCategory::Modulation, &Instantiate<BossDC2W>},
            {"tremolo", EffectCategory::Modulation, &Instantiate<Tremolo>},
            {"killswitch", EffectCategory::Modulation, &Instantiate<KillSwitch>},
            {"mxr_phase90", EffectCategory::Modulation, &Instantiate<MXRPhase90>},
            {"univibe", EffectCategory::Modulation, &Instantiate<Univibe>},
            {"boss_bf2", EffectCategory::Modulation, &Instantiate<BossBF2>},
            {"sub_n_up", EffectCategory::Modulation, &Instantiate<SubNUp>},
            {"whammy", EffectCategory::Modulation, &Instantiate<Whammy>},
            {"boss_dd3", EffectCategory::Time, &Instantiate<BossDD3>},
            {"carbon_copy", EffectCategory::Time, &Instantiate<CarbonCopy>},
            {"hall_reverb", EffectCategory::Time, &Instantiate<HallReverb>},
            {"room_reverb", EffectCategory::Time, &Instantiate<RoomReverb>},
            {"catalinbread_topanga", EffectCategory::Time, &Instantiate<CatalinbreadTopanga>},
            {"ehx_deluxe_memory_man", EffectCategory::Time, &Instantiate<EHXDeluxeMemoryMan>},
            {"rainger_fx_reverb_x", EffectCategory::Time, &Instantiate<RaingerFXReverbX>},
            {"ehx_holy_grail_nano", EffectCategory::Time, &Instantiate<EHXHolyGrailNano>},
            {"boss_rv6", EffectCategory::Time, &Instantiate<BossRV6>},
            {"digitech_polara", EffectCategory::Time, &Instantiate<DigitechPolara>},
            {"tc_hall_of_fame_2", EffectCategory::Time, &Instantiate<TCHallOfFame2>},
            {"eqd_afterneath", EffectCategory::Time, &Instantiate<EQDAfterneath>},
            {"tape_stop", EffectCategory::Time, &Instantiate<TapeStop>},
            {"freeze_bloom", EffectCategory::Time, &Instantiate<FreezeBloom>},
            {"compressor", EffectCategory::Dynamics, &Instantiate<Compressor>},
            {"mxr_dyna_comp", EffectCategory::Dynamics, &Instantiate<MXRDynaComp>},
            {"keeley_compressor_plus", EffectCategory::Dynamics, &Instantiate<KeeleyCompressorPlus>},
            {"boss_cs3", EffectCategory::Dynamics, &Instantiate<BossCS3>},
            {"empress_compressor_mkii", EffectCategory::Dynamics, &Instantiate<EmpressCompressorMkII>},
            {"ehx_hum_debugger", EffectCategory::Dynamics, &Instantiate<EHXHumDebugger>},
            {"noisegate", EffectCategory::Dynamics, &Instantiate<NoiseGate>},
            {"tuner", EffectCategory::Dynamics, &Instantiate<Tuner>},
            {"volume_pedal", EffectCategory::Utility, &Instantiate<VolumePedal>},
            {"lowpass", EffectCategory::Filter, &Instantiate<LowPass>},
            {"highpass", EffectCategory::Filter, &Instantiate<HighPass>},
            {"bandpass", EffectCategory::Filter, &Instantiate<BandPass>},
            {"notch", EffectCategory::Filter, &Instantiate<Notch>},
            {"eq", EffectCategory::Filter, &Instantiate<Equalizer>},
            {"autowah", EffectCategory::Filter, &Instantiate<AutoWah>},
            {"ehx_qtron", EffectCategory::Filter, &Instantiate<QTron>},
            {"wah_pedal", EffectCategory::Filter, &Instantiate<WahPedal>},
        };
        count = sizeof(descriptors) / sizeof(descriptors[0]);
        return descriptors;
    }

public:
    static Effect* Create(const char* name, float sample_rate) {
        int count = 0;
        const Descriptor* descriptors = Descriptors(count);
        for (int index = 0; index < count; index++) {
            if (strcmp(name, descriptors[index].name) == 0) {
                Effect* effect = descriptors[index].factory();
                effect->Init(sample_rate);
                return effect;
            }
        }
        return nullptr;
    }

    static int Count() {
        int count = 0;
        Descriptors(count);
        return count;
    }

    static const char* NameAt(int index) {
        int count = 0;
        const Descriptor* descriptors = Descriptors(count);
        return index >= 0 && index < count ? descriptors[index].name : "";
    }

    static EffectCategory CategoryAt(int index) {
        int count = 0;
        const Descriptor* descriptors = Descriptors(count);
        return index >= 0 && index < count ? descriptors[index].category : EffectCategory::Distortion;
    }

    static const char* CategoryName(EffectCategory category) {
        switch (category) {
            case EffectCategory::Distortion: return "distortion";
            case EffectCategory::Modulation: return "modulation";
            case EffectCategory::Time:       return "time";
            case EffectCategory::Dynamics:   return "dynamics";
            case EffectCategory::Utility:    return "utility";
            case EffectCategory::Filter:     return "filter";
            default: return "unknown";
        }
    }
};
