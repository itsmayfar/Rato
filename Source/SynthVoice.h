#pragma once

#include "Params.h"
#include <juce_audio_basics/juce_audio_basics.h>
#include <array>

namespace rato
{
// A snapshot of every engine parameter, taken once per small render block.
struct VoiceParams
{
    struct Osc { int wave = Saw; float semis = 0.0f; float shape = 0.0f; float level = 0.0f; };
    std::array<Osc, numOscillators> osc;

    int   uniVoices = 1;
    float uniDetune = 0.0f, uniWidth = 0.0f;

    int   fltMode = LP24;
    bool  filterOn = true;
    float cutoff = 0.7f, reso = 0.2f, drive = 0.0f, envAmount = 0.0f, keytrack = 0.5f;

    float attack = 0.01f, decay = 0.3f, sustain = 0.7f, release = 0.3f; // seconds / level

    float lfoHz = 1.0f, lfoAmount = 0.0f;
    int   lfoTarget = ToCutoff;

    float glideSeconds = 0.0f;
    float pitchEnvSemis = 0.0f, pitchEnvSeconds = 0.05f;   // pitch drop on each note (kicks, 808s, toms)
    float velAmp = 0.4f, velCutoff = 0.2f;
    float pitchBendSemis = 0.0f;

    // modulation
    float env2[4] { 0.01f, 0.3f, 0.0f, 0.3f };   // seconds / level
    float env3[4] { 0.001f, 0.3f, 0.0f, 0.3f };
    int   lfo1Shape = 0, lfo2Shape = 0;
    double lfo1Beats = 0.0, lfo2Beats = 0.0;      // > 0: tempo-synced cycle length in beats
    float lfo2Hz = 1.0f;
    double bpm = 120.0, ppq = 0.0;
    bool  hostPlaying = false;
    bool  lfo1Retrig = true, lfo2Retrig = true;
    double songSeconds = 0.0;   // running time, for free-running (non-retriggered) LFOs
    float modWheel = 0.0f;
    float macro[numMacros] {};
    struct Slot { int src = 0, dst = 0; float amount = 0.0f; };
    std::array<Slot, numModSlots> mod {};
};

// ADSR envelope. Release always starts from the current level (so a note released during
// its decay fades out smoothly even when sustain is 0), and parameters can be changed on
// every block without disturbing a note that is already releasing.
class Envelope
{
public:
    void setSampleRate (double newRate) noexcept { sr = (float) newRate; }
    void setParameters (float attackS, float decayS, float sustainLevel, float releaseS) noexcept
    {
        if (attackS != a || decayS != d || sustainLevel != s || releaseS != r)
        {
            a = attackS; d = decayS; s = sustainLevel; r = releaseS;
            attackStep = 1.0f / juce::jmax (1.0f, a * sr);
            decayCoef = coefFor (d);
            releaseCoef = coefFor (r);
        }
    }
    void noteOn() noexcept  { state = Attack; }
    void noteOff() noexcept { if (state != Idle) state = Release; }
    void reset() noexcept   { state = Idle; value = 0.0f; }
    bool isActive() const noexcept { return state != Idle; }

    float getNextSample() noexcept
    {
        switch (state)
        {
            case Attack:  value += attackStep; if (value >= 1.0f) { value = 1.0f; state = Decay; } break;
            case Decay:   value = s + (value - s) * decayCoef;
                          if (value - s < 1.0e-4f) { value = s; state = s > 1.0e-4f ? Sustain : Idle; } break;
            case Sustain: value = s; break;
            case Release: value *= releaseCoef; if (value < 1.0e-4f) reset(); break;
            case Idle:    default: break;
        }
        return value;
    }

private:
    // exponential segment that is ~98% complete after `seconds`
    float coefFor (float seconds) const noexcept { return std::exp (-4.0f / juce::jmax (1.0f, seconds * sr)); }

    enum State { Idle, Attack, Decay, Sustain, Release } state = Idle;
    float sr = 44100.0f, value = 0.0f;
    float a = -1.0f, d = -1.0f, s = -1.0f, r = -1.0f;
    float attackStep = 1.0f, decayCoef = 0.0f, releaseCoef = 0.0f;
};

// Acoustic piano oscillator: additive model of a struck string pair.
//  - up to 32 partials, stretched by string stiffness (inharmonicity grows towards the treble)
//  - hammer position and velocity set the spectrum (harder = brighter)
//  - every partial decays at its own rate; two slightly detuned strings give the
//    natural beating and the fast-then-slow (prompt + aftersound) decay
//  - a short filtered hammer noise on the attack
class PianoString
{
public:
    void strike (float freqHz, float midiNote, float velocity, float hardness, float sampleRate) noexcept;
    void setPitch (float freqHz) noexcept;   // glide / bend / modulation, keeps the ringing partials
    float next() noexcept;

private:
    static constexpr int maxPartials = 32;
    int count = 0, renorm = 0;
    float fs = 44100.0f, f0 = 0.0f, stiffness = 0.0f;
    float reA[maxPartials] {}, imA[maxPartials] {}, cA[maxPartials] {}, sA[maxPartials] {}, ampA[maxPartials] {}, decA[maxPartials] {};
    float reB[maxPartials] {}, imB[maxPartials] {}, cB[maxPartials] {}, sB[maxPartials] {}, ampB[maxPartials] {}, decB[maxPartials] {};
    float detuneB[maxPartials] {};
    float hammer = 0.0f, hammerDecay = 0.0f, noiseLp = 0.0f, noiseCoef = 0.3f;
    juce::Random rng;
    void setRotations() noexcept;
};

class Voice
{
public:
    void prepare (double sampleRate);
    void noteOn (int midiNote, float velocity, bool legato, juce::uint64 order);
    void noteOff();
    void kill();

    bool isActive() const noexcept     { return ampEnv.isActive(); }
    bool isReleasing() const noexcept  { return active && ! gate; }
    int  getNote() const noexcept      { return note; }
    juce::uint64 getOrder() const noexcept { return order; }

    // Adds `numSamples` of output into left/right starting at index 0.
    void render (float* left, float* right, int numSamples, const VoiceParams& p);

private:
    struct Svf
    {
        float ic1 = 0.0f, ic2 = 0.0f;
        void reset() noexcept { ic1 = ic2 = 0.0f; }
        // returns { low, band, high }
        inline void process (float x, float g, float k, float& lp, float& bp, float& hp) noexcept
        {
            const float a1 = 1.0f / (1.0f + g * (g + k));
            const float a2 = g * a1;
            const float a3 = g * a2;
            const float v3 = x - ic2;
            const float v1 = a1 * ic1 + a2 * v3;
            const float v2 = ic2 + a2 * ic1 + a3 * v3;
            ic1 = 2.0f * v1 - ic1;
            ic2 = 2.0f * v2 - ic2;
            lp = v2; bp = v1; hp = x - k * v1 - v2;
        }
    };

    double sr = 44100.0;
    bool active = false, gate = false;
    int note = 60;
    float velocity = 1.0f;
    juce::uint64 order = 0;

    float currentNote = 60.0f, targetNote = 60.0f;
    float filterMix = 1.0f;   // 1 = filtered, 0 = filter bypassed

    std::array<std::array<float, maxUnison>, numOscillators> phase {};
    std::array<float, numOscillators> noiseState {};
    float lfoPhase = 0.0f;
    float pitchEnvTime = 0.0f;

    Envelope ampEnv, filterEnv, modEnv;
    float lfo2Phase = 0.0f, lfo1Hold = 0.0f, lfo2Hold = 0.0f, lastEnv2 = 0.0f, lastEnv3 = 0.0f;
    float advanceLfo (float& lfoPh, float& hold, int shape, double beats, float hz, float seconds, bool retrig, const VoiceParams& p);
    Svf svf[2][2];          // [channel][stage]
    Svf formant[2][3];      // [channel][formant]
    float ladder[2][4] {};  // [channel][stage] one-pole states
    float ladderOut[2] {};
    PianoString piano[numOscillators];

    // Values from the previous render block. Everything that is computed once per block
    // (gain, levels, pitch, shape, cutoff) is ramped sample by sample from these, so
    // modulation never "steps" (stepping every 32 samples made an audible ~1.4 kHz whine).
    bool  smoothReady = false;
    float prevGain = 0.0f, smoothGain = 0.0f, prevBaseOct = 0.0f, prevPan = 0.0f;
    float prevLevel[numOscillators] {}, prevShape[numOscillators] {};
    float prevInc[numOscillators][maxUnison] {};
    int   prevCount[numOscillators] {};
    bool pianoStruck[numOscillators] {};
    juce::Random random;
};
} // namespace rato
