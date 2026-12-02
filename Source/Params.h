#pragma once

#include <juce_core/juce_core.h>
#include <cmath>

namespace rato
{
static constexpr int numOscillators = 4;
static constexpr int maxUnison = 7;
static constexpr int maxVoices = 16;

inline const juce::StringArray waveNames { "Saw", "Square", "Sine", "Triangle", "Supersaw", "Noise", "Wavetable", "Piano" };
inline const juce::StringArray filterModes { "LP24", "HP", "BP", "Ladder", "Formant" };
inline const juce::StringArray lfoTargets { "Cutoff", "Pitch", "Shape", "Volume" };
inline const juce::StringArray arpRates { "1/8", "1/16", "1/16T" };
inline const juce::StringArray lfoShapes { "Sine", "Triangle", "Saw", "Square", "Random" };
inline const juce::StringArray lfoSyncs { "Free", "1/1", "1/2", "1/4", "1/8", "1/16", "1/4.", "1/8.", "1/8T", "1/16T" };
inline const juce::StringArray modSources { "None", "Env 2", "Env 3", "LFO 1", "LFO 2", "Velocity", "Mod Wheel", "Note",
                                            "Macro 1", "Macro 2", "Macro 3", "Macro 4" };
inline const juce::StringArray modTargets { "None", "Cutoff", "Resonance", "Pitch", "Osc 1 Shape", "Osc 2 Shape", "Osc 3 Shape", "Osc 4 Shape",
                                            "Osc 1 Level", "Osc 2 Level", "Osc 3 Level", "Osc 4 Level", "Detune", "Volume", "Pan", "Drive" };
static constexpr int numModSlots = 8;
enum ModSource { SrcNone = 0, SrcEnv2, SrcEnv3, SrcLfo1, SrcLfo2, SrcVelocity, SrcModWheel, SrcNote,
                 SrcMacro1, SrcMacro2, SrcMacro3, SrcMacro4, NumSources };
static constexpr int numMacros = 4;
enum ModTarget { DstNone = 0, DstCutoff, DstReso, DstPitch, DstShape1, DstShape2, DstShape3, DstShape4,
                 DstLevel1, DstLevel2, DstLevel3, DstLevel4, DstDetune, DstVolume, DstPan, DstDrive, NumTargets };
inline double syncBeats (int index)   // length of one LFO cycle in beats (0 = free running)
{
    static const double beats[] = { 0.0, 4.0, 2.0, 1.0, 0.5, 0.25, 1.5, 0.75, 1.0 / 3.0, 1.0 / 6.0 };
    return beats[juce::jlimit (0, 9, index)];
}

enum Wave { Saw = 0, Square, Sine, Triangle, Supersaw, Noise, Wavetable, Piano };
enum FilterMode { LP24 = 0, HP, BP, Ladder, Formant };
enum LfoTarget { ToCutoff = 0, ToPitch, ToShape, ToVolume };

namespace id
{
    inline juce::String osc (int i, const char* what) { return "osc" + juce::String (i + 1) + "_" + what; }

    inline const juce::String uniVoices   = "uni_voices";
    inline const juce::String uniDetune   = "uni_detune";
    inline const juce::String uniWidth    = "uni_width";
    inline const juce::String fltMode     = "flt_mode";
    inline const juce::String fltCutoff   = "flt_cutoff";
    inline const juce::String fltReso     = "flt_reso";
    inline const juce::String fltDrive    = "flt_drive";
    inline const juce::String fltEnv      = "flt_env";
    inline const juce::String fltKeytrack = "flt_keytrack";
    inline const juce::String fltOn       = "flt_on";
    inline const juce::String attack      = "env_attack";
    inline const juce::String decay       = "env_decay";
    inline const juce::String sustain     = "env_sustain";
    inline const juce::String release     = "env_release";
    inline const juce::String lfoRate     = "lfo_rate";
    inline const juce::String lfoAmount   = "lfo_amount";
    inline const juce::String lfoTarget   = "lfo_target";
    inline const juce::String arpOn       = "arp_on";
    inline const juce::String arpRate     = "arp_rate";
    inline const juce::String arpOctaves  = "arp_octaves";
    inline const juce::String mono        = "mono";
    inline const juce::String glide       = "glide";
    inline const juce::String pitchEnvAmt   = "pitch_env_amt";
    inline const juce::String pitchEnvDecay = "pitch_env_decay";
    inline const juce::String velAmp      = "vel_amp";
    inline const juce::String velCutoff   = "vel_cutoff";
    inline const juce::String fxReverb    = "fx_reverb";
    inline const juce::String fxSize      = "fx_size";
    inline const juce::String fxDelay     = "fx_delay";
    inline const juce::String fxChorus    = "fx_chorus";
    inline const juce::String fxDist      = "fx_dist";
    inline const juce::String fxMix       = "fx_mix";
    inline const juce::String fxLowCut    = "fx_lowcut";
    inline const juce::String master      = "master";
    inline const juce::String monoBass    = "fx_monobass";   // Hz below which the output is mono (0 = off)

    inline const juce::String env2Attack  = "env2_attack";
    inline const juce::String env2Decay   = "env2_decay";
    inline const juce::String env2Sustain = "env2_sustain";
    inline const juce::String env2Release = "env2_release";
    inline const juce::String env3Attack  = "env3_attack";
    inline const juce::String env3Decay   = "env3_decay";
    inline const juce::String env3Sustain = "env3_sustain";
    inline const juce::String env3Release = "env3_release";
    inline const juce::String lfoShape    = "lfo_shape";
    inline const juce::String lfoSync     = "lfo_sync";
    inline const juce::String lfo2Rate    = "lfo2_rate";
    inline const juce::String lfo2Shape   = "lfo2_shape";
    inline const juce::String lfo2Sync    = "lfo2_sync";
    inline const juce::String lfoRetrig   = "lfo_retrig";    // on: restart on every note; off: one free-running LFO for all notes
    inline const juce::String lfo2Retrig  = "lfo2_retrig";
    inline juce::String macro (int i)  { return "macro" + juce::String (i + 1); }
    inline juce::String modSrc (int i) { return "mod" + juce::String (i + 1) + "_src"; }
    inline juce::String modDst (int i) { return "mod" + juce::String (i + 1) + "_dst"; }
    inline juce::String modAmt (int i) { return "mod" + juce::String (i + 1) + "_amt"; }
}

// ---- value mappings shared by the engine and the GUI ----
inline float envTimeSeconds (float x)    { return 0.001f + 6.0f * std::pow (juce::jlimit (0.0f, 1.0f, x), 2.5f); }
inline float cutoffHz (float x)          { return 20.0f * std::pow (1000.0f, juce::jlimit (0.0f, 1.0f, x)); }
inline float lfoHz (float x)             { return 0.05f * std::pow (400.0f, juce::jlimit (0.0f, 1.0f, x)); }
inline float glideSeconds (float x)      { return 0.5f * x * x; }
inline float pitchEnvSeconds (float x)   { return 0.002f + x * x; }
inline float masterGain (float x)        { return 2.0f * x * x; }
} // namespace rato
