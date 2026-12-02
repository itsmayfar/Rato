#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace rato;

namespace
{
    inline float softClip (float x) noexcept
    {
        const float a = std::abs (x);
        if (a <= 0.8f) return x;
        return std::copysign (0.8f + 0.2f * std::tanh ((a - 0.8f) / 0.2f), x);
    }
}

RatoProcessor::RatoProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, &undoManager, "RATO", createLayout()),
      presets (apvts)
{
    for (int i = 0; i < numOscillators; ++i)
        oscPtrs[(size_t) i] = { p (id::osc (i, "wave")), p (id::osc (i, "pitch")), p (id::osc (i, "fine")),
                                p (id::osc (i, "shape")), p (id::osc (i, "level")) };

    presets.setDemoMode (! license->isActivated());
    license->addChangeListener (this);
    presets.loadPreset (0);
}

RatoProcessor::~RatoProcessor()
{
    license->removeChangeListener (this);
}

void RatoProcessor::changeListenerCallback (juce::ChangeBroadcaster*)
{
    const bool demo = ! license->isActivated();
    if (demo == presets.isDemoMode())
        return;

    presets.setDemoMode (demo);
    if (demo && ! presets.isAvailable (presets.getCurrentIndex()))
        presets.loadPreset (presets.getDemoPresets().getFirst());
    updateHostDisplay (ChangeDetails().withProgramChanged (true));
}

bool RatoProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::stereo() || out == juce::AudioChannelSet::mono();
}

void RatoProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    currentSampleRate = sampleRate;
    for (auto& v : voices) v.prepare (sampleRate);
    sustained.fill (false);
    monoStack.clearQuick();
    arpHeld.clearQuick();
    arpPlayingNote = -1;
    arpNextStep = arpNoteOffAt = 0.0;

    juce::dsp::ProcessSpec spec { sampleRate, (juce::uint32) samplesPerBlock, 2 };
    chorus.prepare (spec);
    chorus.setRate (0.7f);
    chorus.setDepth (0.3f);
    chorus.setCentreDelay (8.0f);
    chorus.setFeedback (0.0f);
    reverb.prepare (sampleRate);
    prepared = true;
    reverbLowCut.prepare (spec);
    reverbLowCut.setType (juce::dsp::StateVariableTPTFilterType::highpass);

    delayBuffer.setSize (2, (int) (sampleRate * 2.5) + 1);
    delayBuffer.clear();
    delayWritePos = 0;
    sendBuffer.setSize (2, samplesPerBlock);
    workBuffer.setSize (2, samplesPerBlock);
    revBuffer.setSize (2, samplesPerBlock);

    cutoffSmoothed.reset (sampleRate, 0.03);
    cutoffSmoothed.setCurrentAndTargetValue (p (id::fltCutoff)->load());
    masterSmoothed.reset (sampleRate, 0.03);
    masterSmoothed.setCurrentAndTargetValue (masterGain (p (id::master)->load()));
}

VoiceParams RatoProcessor::snapshotParams()
{
    VoiceParams vp;
    for (int i = 0; i < numOscillators; ++i)
    {
        const auto& o = oscPtrs[(size_t) i];
        vp.osc[(size_t) i] = { (int) o.wave->load(), o.pitch->load() + o.fine->load(), o.shape->load(), o.level->load() };
    }
    vp.uniVoices = (int) p (id::uniVoices)->load();
    vp.uniDetune = p (id::uniDetune)->load();
    vp.uniWidth  = p (id::uniWidth)->load();

    vp.fltMode   = (int) p (id::fltMode)->load();
    vp.filterOn  = p (id::fltOn)->load() > 0.5f;
    vp.cutoff    = cutoffSmoothed.getCurrentValue();
    vp.reso      = p (id::fltReso)->load();
    vp.drive     = p (id::fltDrive)->load();
    vp.envAmount = p (id::fltEnv)->load();
    vp.keytrack  = p (id::fltKeytrack)->load();

    vp.attack  = envTimeSeconds (p (id::attack)->load());
    vp.decay   = envTimeSeconds (p (id::decay)->load());
    vp.sustain = p (id::sustain)->load();
    vp.release = envTimeSeconds (p (id::release)->load());

    vp.lfoHz     = lfoHz (p (id::lfoRate)->load());
    vp.lfoAmount = juce::jmin (1.0f, p (id::lfoAmount)->load() + 0.5f * modWheel);
    vp.lfoTarget = (int) p (id::lfoTarget)->load();

    vp.glideSeconds = p (id::mono)->load() > 0.5f ? glideSeconds (p (id::glide)->load()) : 0.0f;
    vp.pitchEnvSemis = p (id::pitchEnvAmt)->load();
    vp.pitchEnvSeconds = pitchEnvSeconds (p (id::pitchEnvDecay)->load());

    vp.env2[0] = envTimeSeconds (p (id::env2Attack)->load());
    vp.env2[1] = envTimeSeconds (p (id::env2Decay)->load());
    vp.env2[2] = p (id::env2Sustain)->load();
    vp.env2[3] = envTimeSeconds (p (id::env2Release)->load());
    vp.env3[0] = envTimeSeconds (p (id::env3Attack)->load());
    vp.env3[1] = envTimeSeconds (p (id::env3Decay)->load());
    vp.env3[2] = p (id::env3Sustain)->load();
    vp.env3[3] = envTimeSeconds (p (id::env3Release)->load());
    vp.lfo1Shape = (int) p (id::lfoShape)->load();
    vp.lfo1Beats = syncBeats ((int) p (id::lfoSync)->load());
    vp.lfo2Shape = (int) p (id::lfo2Shape)->load();
    vp.lfo2Beats = syncBeats ((int) p (id::lfo2Sync)->load());
    vp.lfo1Retrig = p (id::lfoRetrig)->load() > 0.5f;
    vp.lfo2Retrig = p (id::lfo2Retrig)->load() > 0.5f;
    vp.lfo2Hz = lfoHz (p (id::lfo2Rate)->load());
    vp.modWheel = modWheel;
    for (int i = 0; i < numMacros; ++i)
        vp.macro[i] = p (id::macro (i))->load();
    for (int i = 0; i < numModSlots; ++i)
        vp.mod[(size_t) i] = { (int) p (id::modSrc (i))->load(), (int) p (id::modDst (i))->load(), p (id::modAmt (i))->load() };
    vp.velAmp    = p (id::velAmp)->load();
    vp.velCutoff = p (id::velCutoff)->load();
    vp.pitchBendSemis = pitchBendSemis;
    return vp;
}

// ------------------------------------------------------------------ voices

void RatoProcessor::startNote (int note, float velocity)
{
    const bool mono = p (id::mono)->load() > 0.5f;

    if (mono)
    {
        monoStack.removeFirstMatchingValue (note);
        monoStack.add (note);
        const bool legato = monoStack.size() > 1 && voices[0].isActive() && ! voices[0].isReleasing();
        monoVelocity = velocity;
        sustained[0] = false;
        voices[0].noteOn (note, velocity, legato, ++noteCounter);
        return;
    }

    int target = -1;

    for (int i = 0; i < maxVoices && target < 0; ++i)      // same note already sounding: reuse it
        if (voices[(size_t) i].isActive() && voices[(size_t) i].getNote() == note)
            target = i;

    for (int i = 0; i < maxVoices && target < 0; ++i)      // a free voice
        if (! voices[(size_t) i].isActive())
            target = i;

    if (target < 0)                                         // steal: oldest releasing, then oldest
    {
        juce::uint64 oldest = std::numeric_limits<juce::uint64>::max();
        for (int pass = 0; pass < 2 && target < 0; ++pass)
            for (int i = 0; i < maxVoices; ++i)
            {
                auto& v = voices[(size_t) i];
                if ((pass == 1 || v.isReleasing()) && v.getOrder() < oldest)
                {
                    oldest = v.getOrder();
                    target = i;
                }
            }
    }

    sustained[(size_t) target] = false;
    voices[(size_t) target].noteOn (note, velocity, false, ++noteCounter);
}

void RatoProcessor::stopNote (int note)
{
    const bool mono = p (id::mono)->load() > 0.5f;

    if (mono)
    {
        monoStack.removeFirstMatchingValue (note);
        if (! monoStack.isEmpty())
        {
            if (voices[0].getNote() != monoStack.getLast())
                voices[0].noteOn (monoStack.getLast(), monoVelocity, true, ++noteCounter);
        }
        else if (voices[0].getNote() == note)
        {
            if (sustainPedal) sustained[0] = true;
            else voices[0].noteOff();
        }
        return;
    }

    for (int i = 0; i < maxVoices; ++i)
    {
        auto& v = voices[(size_t) i];
        if (v.isActive() && ! v.isReleasing() && v.getNote() == note)
        {
            if (sustainPedal) sustained[(size_t) i] = true;
            else v.noteOff();
        }
    }
}

void RatoProcessor::handleMidi (const juce::MidiMessage& m)
{
    if (m.isNoteOn())
        startNote (m.getNoteNumber(), m.getFloatVelocity());
    else if (m.isNoteOff())
        stopNote (m.getNoteNumber());
    else if (m.isPitchWheel())
        pitchBendSemis = 2.0f * ((float) m.getPitchWheelValue() - 8192.0f) / 8192.0f;
    else if (m.isControllerOfType (1))
        modWheel = (float) m.getControllerValue() / 127.0f;
    else if (m.isSustainPedalOn())
        sustainPedal = true;
    else if (m.isSustainPedalOff())
    {
        sustainPedal = false;
        for (int i = 0; i < maxVoices; ++i)
            if (sustained[(size_t) i]) { voices[(size_t) i].noteOff(); sustained[(size_t) i] = false; }
    }
    else if (m.isAllNotesOff() || m.isAllSoundOff())
    {
        monoStack.clearQuick();
        sustained.fill (false);
        for (auto& v : voices)
            if (m.isAllSoundOff()) v.kill(); else v.noteOff();
    }
}

void RatoProcessor::renderVoices (float* left, float* right, int numSamples, int blockOffset)
{
    int pos = 0;
    while (pos < numSamples)
    {
        const int n = juce::jmin (32, numSamples - pos);
        cutoffSmoothed.skip (n);
        auto vp = snapshotParams();
        vp.bpm = blockBpm;
        vp.hostPlaying = hostPlaying;
        vp.ppq = blockPpq + (double) (blockOffset + pos + n / 2) / currentSampleRate * blockBpm / 60.0;
        vp.songSeconds = songSeconds;
        for (auto& v : voices)
            v.render (left + pos, right + pos, n, vp);
        pos += n;
        songSeconds += (double) n / currentSampleRate;
    }
}

// ------------------------------------------------------------------ arpeggiator

void RatoProcessor::runArp (juce::MidiBuffer& midi, int numSamples, double bpm)
{
    const bool on = p (id::arpOn)->load() > 0.5f;
    juce::MidiBuffer out;

    for (const auto meta : midi)
    {
        const auto m = meta.getMessage();
        if (on && m.isNoteOn())       { arpHeld.addIfNotAlreadyThere (m.getNoteNumber()); arpVelocity = m.getFloatVelocity(); }
        else if (on && m.isNoteOff()) { arpHeld.removeFirstMatchingValue (m.getNoteNumber()); }
        else if (! on && (m.isNoteOn() || m.isNoteOff())) out.addEvent (m, meta.samplePosition);
        else out.addEvent (m, meta.samplePosition);
    }

    if (! on)
    {
        if (arpWasOn && arpPlayingNote >= 0)
            out.addEvent (juce::MidiMessage::noteOff (1, arpPlayingNote), 0);
        arpPlayingNote = -1;
        arpHeld.clearQuick();
        arpNextStep = 0.0;
        arpWasOn = false;
        midi.swapWith (out);
        return;
    }
    arpWasOn = true;

    arpHeld.sort();
    const int rate = (int) p (id::arpRate)->load();
    const int octaves = (int) p (id::arpOctaves)->load();
    const double beats = rate == 0 ? 0.5 : (rate == 1 ? 0.25 : 1.0 / 6.0);
    const double stepLen = 60.0 / bpm * beats * currentSampleRate;
    const double gateLen = stepLen * 0.7;

    if (arpHeld.isEmpty() && arpPlayingNote < 0)
    {
        arpIndex = 0;
        arpNextStep = 0.0;
        midi.swapWith (out);
        return;
    }

    for (;;)
    {
        const double offAt = arpPlayingNote >= 0 ? arpNoteOffAt : 1.0e18;
        if (juce::jmin (arpNextStep, offAt) >= (double) numSamples)
            break;

        if (arpPlayingNote >= 0 && offAt <= arpNextStep)
        {
            out.addEvent (juce::MidiMessage::noteOff (1, arpPlayingNote), (int) offAt);
            arpPlayingNote = -1;
            continue;
        }

        if (arpHeld.isEmpty())
        {
            arpIndex = 0;
            arpNextStep = 0.0;
            break;
        }

        const int size = arpHeld.size() * octaves;
        const int idx = arpIndex % size;
        const int note = juce::jmin (127, arpHeld[idx % arpHeld.size()] + 12 * (idx / arpHeld.size()));
        ++arpIndex;

        const int at = (int) arpNextStep;
        if (arpPlayingNote >= 0)
            out.addEvent (juce::MidiMessage::noteOff (1, arpPlayingNote), at);
        out.addEvent (juce::MidiMessage::noteOn (1, note, arpVelocity), at);
        arpPlayingNote = note;
        arpNoteOffAt = arpNextStep + gateLen;
        arpNextStep += stepLen;
    }

    if (! arpHeld.isEmpty() || arpPlayingNote >= 0)
    {
        arpNextStep -= numSamples;
        arpNoteOffAt -= numSamples;
    }
    midi.swapWith (out);
}

// ------------------------------------------------------------------ audio

void RatoProcessor::resetDsp()
{
    for (auto& v : voices) v.kill();
    sustained.fill (false);
    monoStack.clearQuick();
    reverb.reset();
    reverbLowCut.reset();
    chorus.reset();
    delayBuffer.clear();
    delayWritePos = 0;
    for (auto& ch : monoBassState) for (auto& st : ch) st[0] = st[1] = 0.0f;
}

void RatoProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    buffer.clear();
    if (! prepared || buffer.getNumChannels() == 0)
        return;   // a host called us before prepareToPlay

    keyboardState.processNextMidiBuffer (midi, 0, numSamples, true);

    double bpm = 120.0;
    hostPlaying = false;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto b = pos->getBpm())
                bpm = juce::jlimit (30.0, 300.0, *b);
            if (auto q = pos->getPpqPosition())
            {
                blockPpq = *q;
                hostPlaying = pos->getIsPlaying();
            }
        }
    blockBpm = bpm;

    // switching between mono and poly mid-note would leave hanging voices
    const bool mono = p (id::mono)->load() > 0.5f;
    if (mono != wasMono)
    {
        for (auto& v : voices) v.noteOff();
        monoStack.clearQuick();
        wasMono = mono;
    }

    runArp (midi, numSamples, bpm);

    cutoffSmoothed.setTargetValue (p (id::fltCutoff)->load());

    float* left = buffer.getWritePointer (0);
    float* right = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : nullptr;

    for (auto* b : { &workBuffer, &sendBuffer, &revBuffer })
        if (b->getNumSamples() < numSamples)
            b->setSize (2, numSamples, false, false, true);   // only if the host exceeds the announced block size

    juce::AudioBuffer<float> work (workBuffer.getArrayOfWritePointers(), 2, numSamples);
    work.clear();
    float* wl = work.getWritePointer (0);
    float* wr = work.getWritePointer (1);

    int pos = 0;
    for (const auto meta : midi)
    {
        const int evPos = juce::jlimit (0, numSamples, meta.samplePosition);
        if (evPos > pos) { renderVoices (wl + pos, wr + pos, evPos - pos, pos); pos = evPos; }
        handleMidi (meta.getMessage());
    }
    if (pos < numSamples)
        renderVoices (wl + pos, wr + pos, numSamples - pos, pos);

    // ---- distortion ----
    const float dist = p (id::fxDist)->load();
    if (dist > 0.001f)
    {
        const float drive = 1.0f + dist * 8.0f;
        for (int c = 0; c < 2; ++c)
        {
            auto* d = work.getWritePointer (c);
            for (int i = 0; i < numSamples; ++i)
                d[i] += dist * (std::tanh (d[i] * drive) * 0.7f - d[i]);
        }
    }

    // ---- chorus ----
    const float chorusAmt = p (id::fxChorus)->load();
    if (chorusAmt > 0.001f)
    {
        chorus.setMix (0.5f * chorusAmt);
        juce::dsp::AudioBlock<float> block (work);
        chorus.process (juce::dsp::ProcessContextReplacing<float> (block));
    }

    // ---- delay + reverb sends ----
    const float fxMix = p (id::fxMix)->load() * 2.0f;
    const float delayAmt = p (id::fxDelay)->load();
    const float reverbAmt = p (id::fxReverb)->load();

    sendBuffer.clear();

    if (delayAmt > 0.001f)
    {
        const int delaySamples = juce::jlimit (1, delayBuffer.getNumSamples() - 1,
                                               (int) (60.0 / bpm * 0.75 * currentSampleRate));
        const float feedback = 0.25f + 0.45f * delayAmt;
        const int len = delayBuffer.getNumSamples();
        auto* dl = delayBuffer.getWritePointer (0);
        auto* dr = delayBuffer.getWritePointer (1);

        for (int i = 0; i < numSamples; ++i)
        {
            const int readPos = (delayWritePos - delaySamples + len) % len;
            const float outL = dl[readPos], outR = dr[readPos];
            const float in = 0.5f * (wl[i] + wr[i]) * delayAmt;
            dl[delayWritePos] = in + outR * feedback;   // ping-pong
            dr[delayWritePos] = outL * feedback;
            sendBuffer.addSample (0, i, outL * 0.6f);
            sendBuffer.addSample (1, i, outR * 0.6f);
            delayWritePos = (delayWritePos + 1) % len;
        }
    }
    else
    {
        delayBuffer.clear();
    }

    if (reverbAmt > 0.001f)
    {
        juce::AudioBuffer<float> rev (revBuffer.getArrayOfWritePointers(), 2, numSamples);
        rev.copyFrom (0, 0, work, 0, 0, numSamples);
        rev.copyFrom (1, 0, work, 1, 0, numSamples);
        rev.applyGain (reverbAmt);

        reverbLowCut.setCutoffFrequency (juce::jmax (20.0f, p (id::fxLowCut)->load()));
        juce::dsp::AudioBlock<float> rb (rev);
        reverbLowCut.process (juce::dsp::ProcessContextReplacing<float> (rb));

        reverb.setParameters (p (id::fxSize)->load(), 0.45f, 1.0f);
        reverb.process (rev.getWritePointer (0), rev.getWritePointer (1), numSamples);

        sendBuffer.addFrom (0, 0, rev, 0, 0, numSamples);
        sendBuffer.addFrom (1, 0, rev, 1, 0, numSamples);
    }

    work.addFrom (0, 0, sendBuffer, 0, 0, numSamples, fxMix);
    work.addFrom (1, 0, sendBuffer, 1, 0, numSamples, fxMix);

    // ---- mono bass: Linkwitz-Riley split; the low band is summed to mono, the high band stays stereo ----
    // (LR4 low + LR4 high sum to a flat all-pass, so the bass level is untouched, only its width)
    if (const float monoHz = p (id::monoBass)->load(); monoHz >= 1.0f)
    {
        const float g = std::tan (juce::MathConstants<float>::pi * juce::jmin (monoHz, 1000.0f) / (float) currentSampleRate);
        const float k = 1.41421356f;   // Butterworth stages
        const float a1 = 1.0f / (1.0f + g * (g + k)), a2 = g * a1, a3 = g * a2;
        auto svf = [&] (float x, float* st, bool high)
        {
            const float v3 = x - st[1];
            const float v1 = a1 * st[0] + a2 * v3;
            const float v2 = st[1] + a2 * st[0] + a3 * v3;
            st[0] = 2.0f * v1 - st[0];
            st[1] = 2.0f * v2 - st[1];
            return high ? x - k * v1 - v2 : v2;
        };
        float* ch[2] = { wl, wr };
        for (int i = 0; i < numSamples; ++i)
        {
            float low[2], high[2];
            for (int c = 0; c < 2; ++c)
            {
                auto& st = monoBassState[c];
                low[c]  = svf (svf (ch[c][i], st[0], false), st[1], false);
                high[c] = svf (svf (ch[c][i], st[2], true),  st[3], true);
            }
            const float monoLow = 0.5f * (low[0] + low[1]);
            wl[i] = high[0] + monoLow;
            wr[i] = high[1] + monoLow;
        }
    }

    // ---- master + safety clip ----
    masterSmoothed.setTargetValue (masterGain (p (id::master)->load()));
    for (int i = 0; i < numSamples; ++i)
    {
        const float g = masterSmoothed.getNextValue();
        const float l = softClip (wl[i] * g);
        const float r = softClip (wr[i] * g);
        if (right != nullptr) { left[i] = l; right[i] = r; }
        else                  { left[i] = 0.5f * (l + r); }
    }

    // ---- safety net: never let a broken value reach the speakers ----
    // If anything produced NaN/inf, silence this block and reset every sound generator and effect,
    // so a glitch can never turn into a stuck full-scale noise.
    {
        bool broken = false;
        for (int c = 0; c < buffer.getNumChannels() && ! broken; ++c)
        {
            const float* d = buffer.getReadPointer (c);
            for (int i = 0; i < numSamples; ++i)
                if (! std::isfinite (d[i])) { broken = true; break; }
        }
        if (broken)
        {
            buffer.clear();
            resetDsp();
        }
    }

    // ---- feed the spectrum display (drops samples if the GUI is not reading) ----
    {
        const auto scope = scopeFifo.write (juce::jmin (numSamples, scopeFifo.getFreeSpace()));
        int src = 0;
        auto copyMono = [&] (int start, int size)
        {
            for (int i = 0; i < size; ++i, ++src)
                scopeData[(size_t) (start + i)] = right != nullptr ? 0.5f * (left[src] + right[src]) : left[src];
        };
        copyMono (scope.startIndex1, scope.blockSize1);
        copyMono (scope.startIndex2, scope.blockSize2);
    }
}

int RatoProcessor::pullScopeSamples (float* dest, int maxSamples)
{
    const auto scope = scopeFifo.read (juce::jmin (maxSamples, scopeFifo.getNumReady()));
    int n = 0;
    for (int i = 0; i < scope.blockSize1; ++i) dest[n++] = scopeData[(size_t) (scope.startIndex1 + i)];
    for (int i = 0; i < scope.blockSize2; ++i) dest[n++] = scopeData[(size_t) (scope.startIndex2 + i)];
    return n;
}

// ------------------------------------------------------------------ programs & state

// The host's program list shows only what this copy may load: 20 demo presets, or all of them once activated.
int RatoProcessor::programToPreset (int program) const
{
    if (! presets.isDemoMode()) return program;
    return juce::isPositiveAndBelow (program, presets.getDemoPresets().size()) ? presets.getDemoPresets()[program] : -1;
}

int RatoProcessor::getNumPrograms()  { return juce::jmax (1, presets.getNumAvailable()); }

int RatoProcessor::getCurrentProgram()
{
    const int index = presets.getCurrentIndex();
    return presets.isDemoMode() ? juce::jmax (0, presets.getDemoPresets().indexOf (index)) : index;
}

void RatoProcessor::setCurrentProgram (int program) { presets.loadPreset (programToPreset (program)); }

const juce::String RatoProcessor::getProgramName (int program)
{
    const int index = programToPreset (program);
    return juce::isPositiveAndBelow (index, presets.getNumPresets()) ? presets.getPreset (index).name : juce::String ("Init");
}

juce::ValueTree RatoProcessor::captureSlot()
{
    auto state = apvts.copyState();
    state.setProperty ("presetIndex", presets.getCurrentIndex(), nullptr);
    state.setProperty ("presetFile", presets.getCurrentSource() == PresetManager::Source::System
                                         ? juce::String() : presets.getCurrentFile().getFullPathName(), nullptr);
    return state;
}

void RatoProcessor::applySlot (const juce::ValueTree& slot)
{
    undoManager.beginNewTransaction();
    for (int i = 0; i < slot.getNumChildren(); ++i)
    {
        const auto child = slot.getChild (i);
        if (auto* param = apvts.getParameter (child.getProperty ("id").toString()))
            param->setValueNotifyingHost (param->convertTo0to1 ((float) child.getProperty ("value")));
    }
    const auto file = slot.getProperty ("presetFile").toString();
    presets.restoreLocation ((int) slot.getProperty ("presetIndex", 0), file.isNotEmpty() ? juce::File (file) : juce::File());
}

void RatoProcessor::selectAB (int slot)
{
    slot = juce::jlimit (0, 1, slot);
    if (slot == abSlot) return;
    abSlots[abSlot] = captureSlot();
    if (abSlots[slot].isValid()) applySlot (abSlots[slot]);
    else                         abSlots[slot] = abSlots[abSlot].createCopy();   // B starts as a copy of A
    abSlot = slot;
}

void RatoProcessor::copyToOtherSlot()
{
    abSlots[1 - abSlot] = captureSlot();
}

void RatoProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("presetIndex", presets.getCurrentIndex(), nullptr);
    state.setProperty ("userPreset", presets.getUserPresetName(), nullptr);
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void RatoProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
    {
        auto tree = juce::ValueTree::fromXml (*xml);
        if (tree.hasType (apvts.state.getType()))
        {
            presets.setCurrentIndexSilently ((int) tree.getProperty ("presetIndex", 0));
            apvts.replaceState (tree);
            if (presets.onPresetChanged) presets.onPresetChanged();
        }
    }
}

juce::AudioProcessorEditor* RatoProcessor::createEditor() { return new RatoEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new RatoProcessor(); }
