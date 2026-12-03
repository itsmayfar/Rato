#include "SynthVoice.h"

namespace rato
{
namespace
{
    constexpr float twoPi = juce::MathConstants<float>::twoPi;

    inline float polyBlep (float t, float dt) noexcept
    {
        if (t < dt)        { t /= dt;          return t + t - t * t - 1.0f; }
        if (t > 1.0f - dt) { t = (t - 1.0f) / dt; return t * t + t + t + 1.0f; }
        return 0.0f;
    }

    inline float wrap01 (float x) noexcept { return x - std::floor (x); }

    inline float sawWave (float t, float dt) noexcept    { return 2.0f * t - 1.0f - polyBlep (t, dt); }

    inline float pulseWave (float t, float dt, float pw) noexcept
    {
        float v = t < pw ? 1.0f : -1.0f;
        v += polyBlep (t, dt);
        v -= polyBlep (wrap01 (t + 1.0f - pw), dt);
        return v;
    }

    inline float triWave (float t) noexcept   { return 1.0f - 4.0f * std::abs (t - 0.5f); }

    inline float softSat (float x, float amount) noexcept
    {
        if (amount < 0.01f) return x;
        const float d = 1.0f + 3.0f * amount;
        return std::tanh (x * d) / std::tanh (d);
    }
}

// ------------------------------------------------------------------ piano

void PianoString::strike (float freqHz, float midiNote, float velocity, float hardness, float sampleRate) noexcept
{
    fs = sampleRate;
    f0 = freqHz;
    rng.setSeed ((juce::int64) (midiNote * 7919.0f) ^ juce::Time::getHighResolutionTicks());   // each key gets its own hammer noise
    stiffness = juce::jlimit (0.00005f, 0.004f, 0.00012f * std::pow (2.0f, (midiNote - 36.0f) / 14.0f));
    const float t60 = juce::jlimit (1.5f, 25.0f, 22.0f * std::pow (2.0f, -(midiNote - 33.0f) / 24.0f));   // ~10 s around middle C
    const float rolloff = juce::jlimit (0.6f, 2.4f, 2.2f - 1.2f * velocity - 0.6f * hardness);

    count = 0;
    float energy = 0.0f;
    for (int n = 1; n <= maxPartials; ++n)
    {
        const float fn = (float) n * f0 * std::sqrt (1.0f + stiffness * (float) (n * n));
        if (fn > 0.45f * fs) break;
        const int i = count++;
        const float strikePos = 0.15f + std::abs (std::sin ((float) n * juce::MathConstants<float>::pi / 8.0f));   // hammer at 1/8 of the string
        const float amp = strikePos / std::pow ((float) n, rolloff);
        const float tn = t60 / (1.0f + 0.035f * std::pow ((float) (n - 1), 1.7f));
        ampA[i] = 0.6f * amp;                                   // prompt sound: decays ~3x faster
        ampB[i] = 0.4f * amp;                                   // aftersound
        decA[i] = std::exp (-6.9f / (0.35f * tn * fs));
        decB[i] = std::exp (-6.9f / (tn * fs));
        detuneB[i] = 1.0f + 0.0004f * (1.0f + 0.5f * rng.nextFloat());   // second string ~0.7-1 cent sharp
        reA[i] = reB[i] = 1.0f;
        imA[i] = imB[i] = 0.0f;
        energy += amp * amp;
    }
    const float norm = 0.75f / std::sqrt (juce::jmax (1.0e-6f, energy));
    for (int i = 0; i < count; ++i) { ampA[i] *= norm; ampB[i] *= norm; }
    setRotations();

    hammer = 0.08f * velocity * (0.5f + hardness);
    hammerDecay = std::exp (-1.0f / (0.004f * fs));
    noiseCoef = juce::jlimit (0.05f, 0.9f, f0 * 8.0f / fs);
    noiseLp = 0.0f;
    renorm = 0;
}

void PianoString::setRotations() noexcept
{
    for (int i = 0; i < count; ++i)
    {
        const float n = (float) (i + 1);
        const float fn = n * f0 * std::sqrt (1.0f + stiffness * n * n);
        const float wA = juce::MathConstants<float>::twoPi * juce::jmin (fn, 0.49f * fs) / fs;
        const float wB = juce::MathConstants<float>::twoPi * juce::jmin (fn * detuneB[i], 0.49f * fs) / fs;
        cA[i] = std::cos (wA); sA[i] = std::sin (wA);
        cB[i] = std::cos (wB); sB[i] = std::sin (wB);
    }
}

void PianoString::setPitch (float freqHz) noexcept
{
    if (std::abs (freqHz - f0) > f0 * 1.0e-4f)
    {
        f0 = freqHz;
        setRotations();
    }
}

float PianoString::next() noexcept
{
    float sum = 0.0f;
    for (int i = 0; i < count; ++i)
    {
        const float ra = reA[i] * cA[i] - imA[i] * sA[i];
        imA[i] = reA[i] * sA[i] + imA[i] * cA[i];
        reA[i] = ra;
        const float rb = reB[i] * cB[i] - imB[i] * sB[i];
        imB[i] = reB[i] * sB[i] + imB[i] * cB[i];
        reB[i] = rb;
        sum += ampA[i] * imA[i] + ampB[i] * imB[i];
        ampA[i] *= decA[i];
        ampB[i] *= decB[i];
    }
    if (++renorm >= 64)   // keep the rotating phasors on the unit circle
    {
        renorm = 0;
        for (int i = 0; i < count; ++i)
        {
            const float ga = 1.5f - 0.5f * (reA[i] * reA[i] + imA[i] * imA[i]);
            const float gb = 1.5f - 0.5f * (reB[i] * reB[i] + imB[i] * imB[i]);
            reA[i] *= ga; imA[i] *= ga; reB[i] *= gb; imB[i] *= gb;
        }
    }
    if (hammer > 1.0e-5f)
    {
        noiseLp += noiseCoef * ((rng.nextFloat() * 2.0f - 1.0f) - noiseLp);
        sum += hammer * noiseLp;
        hammer *= hammerDecay;
    }
    return sum;
}

// ------------------------------------------------------------------ voice

void Voice::prepare (double sampleRate)
{
    sr = sampleRate;
    ampEnv.setSampleRate (sampleRate);
    modEnv.setSampleRate (sampleRate);
    filterEnv.setSampleRate (sampleRate);
    random.setSeedRandomly();
    for (auto& o : phase)
        for (auto& ph : o)
            ph = random.nextFloat();
    kill();
}

void Voice::noteOn (int midiNote, float vel, bool legato, juce::uint64 newOrder)
{
    note = midiNote;
    order = newOrder;
    targetNote = (float) midiNote;

    if (legato && active && gate)
        return; // mono legato: keep envelopes running, just glide to the new pitch

    velocity = vel;
    if (! active)
    {
        currentNote = targetNote;
        for (auto& s : svf) for (auto& st : s) st.reset();
        for (auto& s : formant) for (auto& st : s) st.reset();
        for (auto& s : ladder) for (auto& st : s) st = 0.0f;
        ladderOut[0] = ladderOut[1] = 0.0f;
        noiseState.fill (0.0f);
    }
    lfoPhase = lfo2Phase = 0.0f;
    pitchEnvTime = 0.0f;
    for (auto& struck : pianoStruck) struck = false;   // every new note strikes the strings again
    smoothReady = false;
    active = gate = true;
    ampEnv.noteOn();
    filterEnv.noteOn();
    modEnv.noteOn();
}

void Voice::noteOff()
{
    gate = false;
    ampEnv.noteOff();
    filterEnv.noteOff();
    modEnv.noteOff();
}

void Voice::kill()
{
    gate = active = false;
    ampEnv.reset();
    filterEnv.reset();
    modEnv.reset();
    lastEnv2 = lastEnv3 = 0.0f;
    for (auto& s : svf) for (auto& st : s) st.reset();
    for (auto& s : formant) for (auto& st : s) st.reset();
    for (auto& s : ladder) for (auto& st : s) st = 0.0f;
    ladderOut[0] = ladderOut[1] = 0.0f;
}

// One LFO step per render block. Tempo-synced LFOs follow the host's beat position while
// it plays (so a 1/4 pump always lands on the beat); otherwise they run from the note start.
float Voice::advanceLfo (float& lfoPh, float& hold, int shape, double beats, float hz, float seconds, bool retrig, const VoiceParams& p)
{
    const float previous = lfoPh;
    if (beats > 0.0 && p.hostPlaying)
        lfoPh = (float) std::fmod (p.ppq / beats, 1.0);
    else if (! retrig)   // free running: every note shares one LFO, so movement continues across notes (arps, risers)
    {
        const double rate = beats > 0.0 ? p.bpm / 60.0 / beats : (double) hz;
        lfoPh = (float) std::fmod (p.songSeconds * rate, 1.0);
    }
    else
    {
        const float rate = beats > 0.0 ? (float) (p.bpm / 60.0 / beats) : hz;
        lfoPh = wrap01 (lfoPh + rate * seconds);
    }
    const bool wrapped = lfoPh < previous;

    switch (shape)
    {
        case 1:  return 1.0f - 4.0f * std::abs (lfoPh - 0.5f);                 // triangle
        case 2:  return 1.0f - 2.0f * lfoPh;                                    // falling saw (pump shape)
        case 3:  return lfoPh < 0.5f ? 1.0f : -1.0f;                            // square
        case 4:  if (wrapped || hold == 0.0f) hold = random.nextFloat() * 2.0f - 1.0f; return hold;   // random step
        default: return std::sin (twoPi * lfoPh);
    }
}

void Voice::render (float* left, float* right, int numSamples, const VoiceParams& p)
{
    if (! active)
        return;

    ampEnv.setParameters (p.attack, p.decay, p.sustain, p.release);
    filterEnv.setParameters (p.env2[0], juce::jmax (0.005f, p.env2[1]), p.env2[2], p.env2[3]);
    modEnv.setParameters (p.env3[0], juce::jmax (0.005f, p.env3[1]), p.env3[2], p.env3[3]);

    const float fs = (float) sr;
    const float blockSeconds = (float) numSamples / fs;

    // ---- glide ----
    if (p.glideSeconds > 0.001f)
        currentNote += (targetNote - currentNote) * (1.0f - std::exp (-blockSeconds / p.glideSeconds));
    else
        currentNote = targetNote;

    // ---- LFOs (evaluated once per block, they are slow) ----
    const float lfo1Raw = advanceLfo (lfoPhase, lfo1Hold, p.lfo1Shape, p.lfo1Beats, p.lfoHz, blockSeconds, p.lfo1Retrig, p);
    const float lfo2Raw = advanceLfo (lfo2Phase, lfo2Hold, p.lfo2Shape, p.lfo2Beats, p.lfo2Hz, blockSeconds, p.lfo2Retrig, p);
    const float lfo = lfo1Raw * p.lfoAmount;

    const float lfoPitch  = p.lfoTarget == ToPitch  ? lfo * 2.0f : 0.0f;
    const float lfoCut    = p.lfoTarget == ToCutoff ? lfo * 3.0f : 0.0f;
    const float lfoShape  = p.lfoTarget == ToShape  ? lfo * 0.5f : 0.0f;
    const float lfoVolume = p.lfoTarget == ToVolume ? 1.0f - 0.5f * p.lfoAmount * (1.0f + lfo1Raw) : 1.0f;

    // ---- modulation matrix: sum every slot into its target ----
    float m[NumTargets] {};
    {
        const float src[NumSources] = { 0.0f, lastEnv2, lastEnv3, lfo1Raw, lfo2Raw, velocity, p.modWheel,
                                        juce::jlimit (-1.0f, 1.0f, ((float) note - 60.0f) / 48.0f),
                                        p.macro[0], p.macro[1], p.macro[2], p.macro[3] };
        for (const auto& slot : p.mod)
            if (slot.src > 0 && slot.dst > 0 && slot.src < NumSources && slot.dst < NumTargets)
                m[slot.dst] += src[slot.src] * slot.amount;
    }

    // pitch envelope: starts at +amount semitones and falls back to the played note
    const float pitchEnv = std::abs (p.pitchEnvSemis) > 0.01f
                         ? p.pitchEnvSemis * std::exp (-(pitchEnvTime + 0.5f * blockSeconds) / juce::jmax (0.001f, p.pitchEnvSeconds))
                         : 0.0f;
    pitchEnvTime += blockSeconds;

    const float baseNote = currentNote + p.pitchBendSemis + lfoPitch + pitchEnv + m[DstPitch] * 12.0f;

    // ---- prepare oscillator stacks ----
    struct StackInfo { int count = 0; float inc[maxUnison]; float gainL[maxUnison]; float gainR[maxUnison]; float shape = 0; float level = 0; int wave = 0; };
    StackInfo stacks[numOscillators];

    for (int o = 0; o < numOscillators; ++o)
    {
        auto& s = stacks[o];
        const auto& op = p.osc[(size_t) o];
        s.level = op.level <= 0.0001f ? 0.0f : op.level * juce::jlimit (0.0f, 2.0f, 1.0f + m[DstLevel1 + o]);
        if (s.level <= 0.0001f) { s.count = 0; continue; }

        s.wave = op.wave;
        s.shape = juce::jlimit (0.0f, 1.0f, op.shape + lfoShape + m[DstShape1 + o]);

        int count = p.uniVoices;
        float detuneCents = juce::jlimit (0.0f, 1.0f, p.uniDetune + m[DstDetune]) * 60.0f;
        float width = p.uniWidth;

        if (op.wave == Supersaw)
        {
            count = maxUnison;
            detuneCents = juce::jmax (detuneCents, 10.0f + 50.0f * s.shape);
            width = juce::jmax (width, 0.6f);
        }
        if (op.wave == Noise || op.wave == Sine || op.wave == Piano)
            count = 1;   // sines (subs, FM tines) stay one clean centred voice even when unison is on

        s.count = count;
        const float freq = 440.0f * std::pow (2.0f, (baseNote + op.semis - 69.0f) / 12.0f);
        if (op.wave == Piano)
        {
            if (! pianoStruck[o]) { piano[o].strike (freq, baseNote + op.semis, velocity, s.shape, fs); pianoStruck[o] = true; }
            else                  piano[o].setPitch (freq);
        }
        const float norm = 1.0f / std::sqrt ((float) count);

        for (int k = 0; k < count; ++k)
        {
            const float t = count == 1 ? 0.0f : -1.0f + 2.0f * (float) k / (float) (count - 1);
            const float f = freq * std::pow (2.0f, t * detuneCents / 1200.0f);
            s.inc[k] = juce::jlimit (0.0f, 0.49f, f / fs);
            const float pan = 0.5f + 0.5f * t * width; // 0..1
            s.gainL[k] = norm * std::cos (pan * juce::MathConstants<float>::halfPi) * juce::MathConstants<float>::sqrt2;
            s.gainR[k] = norm * std::sin (pan * juce::MathConstants<float>::halfPi) * juce::MathConstants<float>::sqrt2;
        }
    }

    // ---- filter setup ----
    const float velScale = 1.0f - p.velCutoff * (1.0f - velocity);
    const float baseOct = std::log2 (cutoffHz (p.cutoff))
                        + p.keytrack * ((float) note - 60.0f) / 12.0f
                        + lfoCut + m[DstCutoff] * 6.0f
                        + p.velCutoff * (velocity - 1.0f) * 2.0f;
    const float k1 = 2.0f - 1.94f * juce::jlimit (0.0f, 1.0f, p.reso + m[DstReso]);
    const float k2 = 1.4142f;
    const float drive = juce::jlimit (0.0f, 1.0f, p.drive + m[DstDrive]);
    const float driveGain = 1.0f + 5.0f * drive;
    const float driveComp = 1.0f / (1.0f + 1.5f * drive);
    const float ampVel = 1.0f - p.velAmp * (1.0f - velocity);
    const float voiceGain = 0.35f * ampVel * lfoVolume * juce::jlimit (0.0f, 2.0f, 1.0f + m[DstVolume]);
    const float pan = juce::jlimit (-1.0f, 1.0f, m[DstPan]);
    const float maxFc = 0.45f * fs;
    const float resoNow = juce::jlimit (0.0f, 1.0f, p.reso + m[DstReso]);
    const float ladderFeedback = 4.1f * resoNow;          // ~4 = self-oscillation
    const float formantK = 1.0f / (5.0f + 15.0f * resoNow);
    float formantG[3] { 0.1f, 0.2f, 0.3f };

    if (! smoothReady)
    {
        prevGain = smoothGain = voiceGain;
        prevBaseOct = baseOct;
        prevPan = pan;
        for (int o = 0; o < numOscillators; ++o)
        {
            prevLevel[o] = stacks[o].level;
            prevShape[o] = stacks[o].shape;
            prevCount[o] = stacks[o].count;
            for (int k = 0; k < stacks[o].count; ++k) prevInc[o][k] = stacks[o].inc[k];
        }
        smoothReady = true;
    }
    for (int o = 0; o < numOscillators; ++o)
        if (prevCount[o] != stacks[o].count)   // unison count changed: no ramp for this block
        {
            prevCount[o] = stacks[o].count;
            for (int k = 0; k < stacks[o].count; ++k) prevInc[o][k] = stacks[o].inc[k];
        }
    const float invN = 1.0f / (float) numSamples;
    const float gainCoef = 1.0f - std::exp (-1.0f / (0.0015f * fs));   // ~1.5 ms: turns LFO jumps (saw wrap, square) into soft edges

    float g = 0.0f;
    const float mixStep = 1.0f / (0.01f * fs);
    constexpr float bypassGain = 0.62f;

    for (int i = 0; i < numSamples; ++i)
    {
        float l = 0.0f, r = 0.0f;
        const float ramp = (float) (i + 1) * invN;   // 0 -> 1 across the block

        for (int o = 0; o < numOscillators; ++o)
        {
            auto& s = stacks[o];
            if (s.count == 0) continue;

            const float level = prevLevel[o] + ramp * (s.level - prevLevel[o]);
            const float shape = prevShape[o] + ramp * (s.shape - prevShape[o]);
            float ol = 0.0f, orr = 0.0f;

            if (s.wave == Piano)
            {
                ol = orr = piano[o].next();
            }
            else if (s.wave == Noise)
            {
                const float white = random.nextFloat() * 2.0f - 1.0f;
                const float coeff = 0.05f + 0.95f * (1.0f - shape);
                noiseState[(size_t) o] += coeff * (white - noiseState[(size_t) o]);
                ol = orr = noiseState[(size_t) o];
            }
            else
            {
                auto& ph = phase[(size_t) o];
                for (int k = 0; k < s.count; ++k)
                {
                    const float t = ph[(size_t) k];
                    const float dt = prevInc[o][k] + ramp * (s.inc[k] - prevInc[o][k]);
                    float v = 0.0f;

                    switch (s.wave)
                    {
                        case Saw:
                        case Supersaw: v = sawWave (t, dt); break;
                        case Square:   v = pulseWave (t, dt, 0.5f + 0.45f * shape); break;
                        case Sine:     v = std::sin (twoPi * t + shape * 1.5f * std::sin (twoPi * t)); break;
                        case Triangle: v = triWave (t); break;
                        case Wavetable:
                        {
                            const float morph = shape * 3.0f;
                            const int seg = juce::jmin (2, (int) morph);
                            const float x = morph - (float) seg;
                            float a, b;
                            if (seg == 0)      { a = std::sin (twoPi * t); b = triWave (t); }
                            else if (seg == 1) { a = triWave (t);          b = sawWave (t, dt); }
                            else               { a = sawWave (t, dt);      b = pulseWave (t, dt, 0.5f); }
                            v = a + x * (b - a);
                            break;
                        }
                        default: break;
                    }

                    ol  += v * s.gainL[k];
                    orr += v * s.gainR[k];
                    ph[(size_t) k] = wrap01 (t + dt);
                }

                if (s.wave == Saw || s.wave == Triangle)
                {
                    ol  = softSat (ol, shape);
                    orr = softSat (orr, shape);
                }
            }

            l += ol * level;
            r += orr * level;
        }

        // ---- filter (coefficients refreshed every 8 samples) ----
        const float fenv = filterEnv.getNextSample();
        lastEnv2 = fenv;
        lastEnv3 = modEnv.getNextSample();
        float ladderFb = 0.0f;
        {
            const float oct = prevBaseOct + ramp * (baseOct - prevBaseOct) + p.envAmount * 7.0f * fenv * velScale;
            const float fc = juce::jlimit (20.0f, maxFc, std::exp2 (oct));
            g = std::tan (juce::MathConstants<float>::pi * fc / fs);
            // The ladder's feedback runs through a one-sample delay, so the amount that makes it
            // self-oscillate drops as the cutoff rises (4.0 at low cutoff, ~1.2 near Nyquist).
            // Scale it so Resonance = 100 % is always just below that edge: no squeal at high notes.
            ladderFb = ladderFeedback * (0.94f / (1.0f + 2.7f * (g / (1.0f + g))));
        }
        if ((i & 3) == 0)
        {
            const float oct = prevBaseOct + ramp * (baseOct - prevBaseOct) + p.envAmount * 7.0f * fenv * velScale;
            if (p.fltMode == Formant)
            {
                // the cutoff (and everything that moves it) sweeps through the vowels A - E - I - O - U
                static const float vowels[5][3] = { { 730, 1090, 2440 }, { 530, 1840, 2480 }, { 270, 2290, 3010 },
                                                    { 570, 840, 2410 }, { 300, 870, 2240 } };
                const float pos = juce::jlimit (0.0f, 0.999f, (oct - 6.32f) / 6.64f) * 4.0f;   // 80 Hz .. 8 kHz
                const int v0 = (int) pos;
                const float t = pos - (float) v0;
                for (int f = 0; f < 3; ++f)
                {
                    const float hz = vowels[v0][f] + t * (vowels[v0 + 1][f] - vowels[v0][f]);
                    formantG[f] = std::tan (juce::MathConstants<float>::pi * juce::jmin (hz, maxFc) / fs);
                }
            }
        }

        float in[2] = { std::tanh (l * driveGain) * driveComp, std::tanh (r * driveGain) * driveComp };
        float out[2];

        // Filter on/off crossfades over ~10 ms (no click). When off, the oscillators pass
        // straight through, level-matched (-4 dB) so switching does not jump in loudness.
        filterMix += juce::jlimit (-mixStep, mixStep, (p.filterOn ? 1.0f : 0.0f) - filterMix);
        out[0] = out[1] = 0.0f;
        if (filterMix > 0.0f)
        {
            for (int c = 0; c < 2; ++c)
            {
                float lp, bp, hp, o;
                svf[c][0].process (in[c], g, k1, lp, bp, hp);
                if (p.fltMode == Ladder)
                {
                    // 4-pole ladder: four one-pole stages, saturated feedback from the last one
                    const float G = g / (1.0f + g);
                    float u = std::tanh (in[c] - ladderFb * ladderOut[c]);
                    for (int st = 0; st < 4; ++st)
                    {
                        const float v = (u - ladder[c][st]) * G;
                        const float y = v + ladder[c][st];
                        ladder[c][st] = y + v;
                        u = y;
                    }
                    ladderOut[c] = u;
                    out[c] = u * 1.3f * (1.0f + 0.3f * ladderFeedback) * filterMix;
                    continue;
                }
                if (p.fltMode == Formant)
                {
                    static const float gains[3] = { 1.0f, 0.65f, 0.35f };
                    float sum = 0.0f;
                    for (int f = 0; f < 3; ++f)
                    {
                        float flp, fbp, fhp;
                        formant[c][f].process (in[c], formantG[f], formantK, flp, fbp, fhp);
                        sum += fbp * formantK * gains[f];
                    }
                    out[c] = sum * 2.1f * filterMix;
                    continue;
                }
                if (p.fltMode == LP24)      { float lp2, bp2, hp2; svf[c][1].process (lp, g, k2, lp2, bp2, hp2); o = lp2; }
                else if (p.fltMode == HP)   { float lp2, bp2, hp2; svf[c][1].process (hp, g, k2, lp2, bp2, hp2); o = hp2; }
                else                        { o = bp * k1; }
                out[c] = o * filterMix;
            }
        }
        if (filterMix < 1.0f)
        {
            const float dry = (1.0f - filterMix) * bypassGain;
            out[0] += l * dry;
            out[1] += r * dry;
        }

        smoothGain += gainCoef * ((prevGain + ramp * (voiceGain - prevGain)) - smoothGain);
        const float panNow = prevPan + ramp * (pan - prevPan);
        const float amp = ampEnv.getNextSample() * smoothGain;
        left[i]  += out[0] * amp * juce::jmin (1.0f, 1.0f - panNow);
        right[i] += out[1] * amp * juce::jmin (1.0f, 1.0f + panNow);
    }

    // this block's targets are the next block's starting points
    prevGain = voiceGain;
    prevBaseOct = baseOct;
    prevPan = pan;
    for (int o = 0; o < numOscillators; ++o)
    {
        prevLevel[o] = stacks[o].level;
        prevShape[o] = stacks[o].shape;
        for (int k = 0; k < stacks[o].count; ++k) prevInc[o][k] = stacks[o].inc[k];
    }

    if (! ampEnv.isActive())
        kill();
}
} // namespace rato
