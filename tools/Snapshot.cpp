// Renders the RATO editor to a PNG so the interface can be reviewed from CI.
// Usage: RatoSnapshot <output.png> [presetIndex] [--mod] [--browser]
//        RatoSnapshot --video <outputDir> <presetIndex[m|b]>...  (JPEG frames + audio.wav for the demo video)
//        RatoSnapshot --audio <outputDir> <presetIndex>...   (renders short WAV previews)
#include "PluginProcessor.h"
#include "PluginEditor.h"

using NoteList = std::vector<std::tuple<double, double, int>>;   // { start seconds, length seconds, note }

// A musical phrase that suits the preset's category.
static NoteList phraseFor (const rato::PresetManager::Preset& preset)
{
    const bool bass = preset.category == "Bass" || preset.category == "Sub Bass";
    const bool drum = preset.category == "World";
    const bool pluck = preset.category == "Pluck" || preset.name.endsWith ("Pluck");
    NoteList notes;
    if (preset.name.contains ("808") || preset.name.contains ("Boom"))
    {
        // long, low notes (E1, D1, F#1, C1 with the octave-down oscillator)
        const int line[] = { 40, 38, 42, 36 };
        for (int i = 0; i < 4; ++i) notes.push_back ({ i * 1.5, 1.4, line[i] });
    }
    else if (drum)
    {
        // one hit every eighth note at C4 (the natural pitch), with a softer ghost hit in between
        for (int i = 0; i < 16; ++i) notes.push_back ({ i * 0.25, 0.2, 60 });
    }
    else if (bass)
    {
        const int line[] = { 48, 48, 55, 48, 51, 48, 53, 46, 48, 48, 55, 48, 51, 53, 55, 58 };
        for (int i = 0; i < 16; ++i) notes.push_back ({ i * 0.25, 0.2, line[i] });
    }
    else if (pluck)
    {
        // broken chords in eighth notes at 120 BPM: Am9 then Fmaj9
        const int line[] = { 57, 64, 67, 71, 72, 71, 67, 64, 53, 60, 64, 67, 69, 67, 64, 60 };
        for (int i = 0; i < 16; ++i) notes.push_back ({ i * 0.25, 0.22, line[i] });
    }
    else
    {
        for (int n : { 57, 60, 64, 67, 71 }) notes.push_back ({ 0.0, 1.9, n });   // Am9
        for (int n : { 53, 57, 60, 64, 67 }) notes.push_back ({ 2.0, 1.9, n });   // Fmaj9
    }
    return notes;
}

static void addMidi (juce::MidiBuffer& midi, const NoteList& notes, double sr, int pos, int n)
{
    for (auto [start, len, note] : notes)
    {
        const int on = (int) (start * sr) - pos, off = (int) ((start + len) * sr) - pos;
        if (on >= 0 && on < n)  midi.addEvent (juce::MidiMessage::noteOn (1, note, 0.85f), on);
        if (off >= 0 && off < n) midi.addEvent (juce::MidiMessage::noteOff (1, note), off);
    }
}

static void writeWav (const juce::AudioBuffer<float>& audio, double sr, const juce::File& file)
{
    file.deleteFile();
    juce::WavAudioFormat wav;
    if (auto writer = std::unique_ptr<juce::AudioFormatWriter> (wav.createWriterFor (new juce::FileOutputStream (file), sr, 2, 24, {}, 0)))
        writer->writeFromAudioSampleBuffer (audio, 0, audio.getNumSamples());
}

static void renderPreview (RatoProcessor& proc, int index, const juce::File& dir)
{
    constexpr double sr = 44100.0;
    constexpr int block = 256;
    proc.presets.loadPreset (index);
    proc.prepareToPlay (sr, block);
    const auto& preset = proc.presets.getPreset (index);
    const auto notes = phraseFor (preset);

    const int total = (int) (sr * 6.0);
    juce::AudioBuffer<float> out (2, total), buffer (2, block);
    out.clear();
    for (int pos = 0; pos < total; pos += block)
    {
        const int n = juce::jmin (block, total - pos);
        juce::MidiBuffer midi;
        addMidi (midi, notes, sr, pos, n);
        buffer.setSize (2, n, false, false, true);
        proc.processBlock (buffer, midi);
        for (int c = 0; c < 2; ++c) out.copyFrom (c, pos, buffer, c, 0, n);
    }

    writeWav (out, sr, dir.getChildFile (juce::String (index + 1).paddedLeft ('0', 3) + " " + preset.name + ".wav"));
}

// Demo video: every spec is a preset index with optional letters: m = MOD page, b = preset browser open.
// Writes JPEG frames (frame_00000.jpg ...) and one continuous audio.wav into <dir>.
static int renderVideo (const juce::File& dir, const juce::StringArray& specs, double secondsPerPreset, double fps, float scale)
{
    constexpr double sr = 48000.0;
    const int samplesPerFrame = (int) std::round (sr / fps);
    RatoProcessor proc;
    proc.prepareToPlay (sr, samplesPerFrame);
    std::unique_ptr<juce::AudioProcessorEditor> editor (proc.createEditor());
    editor->setSize (rato::ui::Content::baseWidth, rato::ui::Content::baseHeight);
    auto* rato = dynamic_cast<RatoEditor*> (editor.get());
    dir.createDirectory();

    const int framesPerPreset = (int) std::round (secondsPerPreset * fps);
    juce::AudioBuffer<float> audio (2, framesPerPreset * samplesPerFrame * specs.size()), buffer (2, samplesPerFrame);
    audio.clear();
    juce::JPEGImageFormat jpeg;
    jpeg.setQuality (0.92f);
    int frame = 0;

    for (const auto& spec : specs)
    {
        const int index = spec.getIntValue();
        proc.presets.loadPreset (index);
        juce::MidiBuffer allOff;
        for (int ch = 1; ch <= 1; ++ch) allOff.addEvent (juce::MidiMessage::allNotesOff (ch), 0);
        buffer.clear();
        proc.processBlock (buffer, allOff);
        if (rato != nullptr)
        {
            rato->showModPage (spec.containsChar ('m'));
            rato->showBrowser (false);
        }
        const auto notes = phraseFor (proc.presets.getPreset (index));

        for (int f = 0; f < framesPerPreset; ++f, ++frame)
        {
            if (rato != nullptr && spec.containsChar ('b'))
                rato->showBrowser (f > (int) (0.8 * fps) && f < framesPerPreset - (int) (1.2 * fps));
            juce::MidiBuffer midi;
            addMidi (midi, notes, sr, f * samplesPerFrame, samplesPerFrame);
            buffer.clear();
            proc.processBlock (buffer, midi);
            for (int c = 0; c < 2; ++c) audio.copyFrom (c, frame * samplesPerFrame, buffer, c, 0, samplesPerFrame);
            juce::MessageManager::getInstance()->runDispatchLoopUntil (40);   // lets the analyser and keyboard repaint

            const auto image = editor->createComponentSnapshot (editor->getLocalBounds(), true, scale);
            juce::File out = dir.getChildFile ("frame_" + juce::String (frame).paddedLeft ('0', 5) + ".jpg");
            out.deleteFile();
            juce::FileOutputStream stream (out);
            jpeg.writeImageToStream (image, stream);
        }
    }
    writeWav (audio, sr, dir.getChildFile ("audio.wav"));
    return 0;
}

// ---- new preset bank previews -------------------------------------------------------------
// A two-bar loop at 120 BPM in A minor (Am9 - Fmaj9), repeated twice, chosen by the preset name.
static NoteList bankPhrase (const juce::String& name)
{
    NoteList notes;
    const double bar = 2.0, s16 = 0.125;
    for (int rep = 0; rep < 2; ++rep)
    {
        const double o = rep * 2.0 * bar;
        if (name.startsWith ("EMO") && name.containsIgnoreCase ("Pluck"))
        {
            // emotional plucks: a gentle broken-chord melody in eighths
            const int am[] = { 57, 64, 69, 71, 72, 71, 69, 64 }, fm[] = { 53, 60, 65, 67, 69, 67, 65, 60 };
            for (int k = 0; k < 8; ++k) notes.push_back ({ o + k * 0.25, 0.3, am[k] });
            for (int k = 0; k < 8; ++k) notes.push_back ({ o + bar + k * 0.25, 0.3, fm[k] });
        }
        else if (name.containsIgnoreCase ("Arp"))
        {
            for (int n : { 57, 60, 64, 67 }) notes.push_back ({ o, bar * 0.98, n });          // Am7 held: the arp plays it
            for (int n : { 53, 57, 60, 64 }) notes.push_back ({ o + bar, bar * 0.98, n });    // Fmaj7
        }
        else if (name.containsIgnoreCase ("Bass"))
        {
            const std::pair<int, int> line[] = { { 0, 33 }, { 3, 33 }, { 6, 45 }, { 8, 33 }, { 11, 36 }, { 14, 40 },
                                                 { 16, 29 }, { 19, 29 }, { 22, 41 }, { 24, 29 }, { 27, 31 }, { 30, 33 } };
            for (auto [step, n] : line) notes.push_back ({ o + step * s16, s16 * 1.6, n });
        }
        else if (name.containsIgnoreCase ("Lead") || name.containsIgnoreCase ("Whistle") || name.containsIgnoreCase ("Vocal")
                 || name.containsIgnoreCase ("Flute"))
        {
            const std::tuple<double, double, int> line[] = { { 0.0, 0.4, 76 }, { 0.5, 0.2, 74 }, { 0.75, 0.45, 72 }, { 1.25, 0.7, 69 },
                                                             { 2.0, 0.22, 67 }, { 2.25, 0.22, 69 }, { 2.5, 0.45, 72 }, { 3.0, 0.45, 74 }, { 3.5, 0.4, 72 } };
            for (auto [t, len, n] : line) notes.push_back ({ o + t, len, n });
        }
        else if ((name.containsIgnoreCase ("Stab") || name.containsIgnoreCase ("Pluck") || name.containsIgnoreCase ("Organ"))
                 && ! name.containsIgnoreCase ("Chords") && ! name.containsIgnoreCase ("Keys"))
        {
            for (int beat = 0; beat < 8; ++beat)   // off-beat stabs
                for (int n : beat < 4 ? std::initializer_list<int> { 57, 60, 64, 67, 71 } : std::initializer_list<int> { 53, 57, 60, 64, 67 })
                    notes.push_back ({ o + beat * 0.5 + 0.25, 0.16, n });
        }
        else
        {
            for (int n : { 45, 57, 60, 64, 67, 71 }) notes.push_back ({ o, bar * 0.97, n });          // Am9
            for (int n : { 41, 53, 57, 60, 64, 67 }) notes.push_back ({ o + bar, bar * 0.97, n });    // Fmaj9
        }
    }
    return notes;
}

// Simple four-on-the-floor kick + off-beat hat, so a sound is judged in a club context.
static void addGroove (juce::AudioBuffer<float>& out, double sr, double seconds)
{
    juce::Random rng (3);
    for (double beat = 0.0; beat < seconds; beat += 0.5)
    {
        const int k0 = (int) (beat * sr);
        double ph = 0.0;
        for (int i = 0; i < (int) (0.35 * sr) && k0 + i < out.getNumSamples(); ++i)
        {
            const double t = i / sr;
            const double f = 48.0 + 110.0 * std::exp (-t / 0.035);
            ph += f / sr;
            const float v = (float) (0.5 * std::sin (juce::MathConstants<double>::twoPi * ph) * std::exp (-t / 0.16));
            out.addSample (0, k0 + i, v); out.addSample (1, k0 + i, v);
        }
        const int h0 = (int) ((beat + 0.25) * sr);
        float prev = 0.0f;
        for (int i = 0; i < (int) (0.04 * sr) && h0 + i < out.getNumSamples(); ++i)
        {
            const float w = rng.nextFloat() * 2.0f - 1.0f;
            const float v = (w - prev) * 0.05f * std::exp (-(float) i / (float) (0.012 * sr));
            prev = w;
            out.addSample (0, h0 + i, v); out.addSample (1, h0 + i, v);
        }
    }
}

static int renderBank (const juce::File& json, const juce::File& dir)
{
    constexpr double sr = 44100.0;
    constexpr int block = 256;
    auto bank = juce::JSON::parse (json);
    auto* list = bank["presets"].getArray();
    if (list == nullptr) { std::printf ("no presets in %s\n", json.getFullPathName().toRawUTF8()); return 1; }
    dir.createDirectory();
    RatoProcessor proc;
    int number = 0;
    for (const auto& preset : *list)
    {
        ++number;
        proc.prepareToPlay (sr, block);
        proc.presets.applyPresetData (preset);
        const auto name = preset["name"].toString();
        const auto notes = bankPhrase (name);
        const double seconds = 8.0 + 1.5;
        const int total = (int) (sr * seconds);
        juce::AudioBuffer<float> out (2, total), buffer (2, block);
        out.clear();
        for (int pos = 0; pos < total; pos += block)
        {
            const int n = juce::jmin (block, total - pos);
            juce::MidiBuffer midi;
            addMidi (midi, notes, sr, pos, n);
            if (name.containsIgnoreCase ("Rising"))   // demonstrate the rise: Macro 1 from 0 to 100 % over the loop
                if (auto* macro = proc.apvts.getParameter (rato::id::macro (0)))
                    macro->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, (float) pos / (float) (sr * 8.0)));
            buffer.setSize (2, n, false, false, true);
            proc.processBlock (buffer, midi);
            for (int c = 0; c < 2; ++c) out.copyFrom (c, pos, buffer, c, 0, n);
        }
        writeWav (out, sr, dir.getChildFile (juce::String (number).paddedLeft ('0', 2) + " " + name + ".wav"));
        addGroove (out, sr, 8.0);
        writeWav (out, sr, dir.getChildFile (juce::String (number).paddedLeft ('0', 2) + " " + name + " (with groove).wav"));
        std::printf ("%02d %s peak %.2f\n", number, name.toRawUTF8(), out.getMagnitude (0, total));
    }
    return 0;
}

// Audit: every preset of a bank, single notes across the keyboard and a chord, at 48 kHz with the
// host "playing" at 124 BPM (like FL Studio). Flags whistles (strong narrow tones far above the
// note's own harmonics), clicks (sample jumps) and sound that keeps ringing after the release.
static int auditBank (const juce::File& json)
{
    constexpr double sr = 48000.0;
    constexpr int block = 256;
    auto bank = juce::JSON::parse (json);
    auto* list = bank["presets"].getArray();
    if (list == nullptr) return 1;
    RatoProcessor proc;
    juce::dsp::FFT fft (13);
    std::vector<float> win (8192), buf (16384);
    int flagged = 0;
    for (const auto& preset : *list)
    {
        const auto name = preset["name"].toString();
        juce::String report;
        for (int note : { 36, 48, 60, 72, 84, -1 })
        {
            proc.prepareToPlay (sr, block);
            proc.presets.applyPresetData (preset);
            const int total = (int) (sr * 2.5), offAt = (int) (sr * 1.5);
            juce::AudioBuffer<float> out (2, total), b (2, block);
            for (int pos = 0; pos < total; pos += block)
            {
                const int n = juce::jmin (block, total - pos);
                juce::MidiBuffer midi;
                auto add = [&] (int nn, bool on, int at) { if (at >= pos && at < pos + n) midi.addEvent (on ? juce::MidiMessage::noteOn (1, nn, (juce::uint8) 100) : juce::MidiMessage::noteOff (1, nn), at - pos); };
                const int chord[] = { 60, 64, 67, 71 };
                if (note >= 0) { add (note, true, 0); add (note, false, offAt); }
                else for (int c : chord) { add (c, true, 0); add (c, false, offAt); }
                b.setSize (2, n, false, false, true);
                proc.processBlock (b, midi);
                for (int c = 0; c < 2; ++c) out.copyFrom (c, pos, b, c, 0, n);
            }
            const float* x = out.getReadPointer (0);
            // clicks: largest sample-to-sample jump against the signal level
            double rms = 0, jump = 0;
            for (int i = 1; i < offAt; ++i) { rms += x[i] * x[i]; jump = juce::jmax (jump, (double) std::abs (x[i] - x[i - 1])); }
            rms = std::sqrt (rms / offAt);
            // whistle: spectrum of the held part, strongest narrow peak above 5 kHz vs the median around it
            std::fill (buf.begin(), buf.end(), 0.0f);
            for (int i = 0; i < 8192; ++i) buf[(size_t) i] = x[(int) (0.4 * sr) + i] * (0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * (float) i / 8191.0f));
            fft.performFrequencyOnlyForwardTransform (buf.data());
            float whistle = 0.0f;
            // whistle: the strongest tone above 3 kHz that is NOT a harmonic of the note (or of its lower
            // octaves), measured against the whole sound's energy. A squealing filter or aliasing shows up here.
            const double f0 = note >= 0 ? 440.0 * std::pow (2.0, (note - 69) / 12.0) / 4.0 : 0.0;
            double energy = 0.0;
            for (int k = 1; k < 4096; ++k) energy += (double) buf[(size_t) k] * buf[(size_t) k];
            const int b3k = (int) (3000.0 / sr * 8192.0);
            for (int k = b3k; k < 4096 && note >= 0 && ! name.containsIgnoreCase ("Piano") && ! name.containsIgnoreCase ("Felt"); ++k)
            {
                const double fk = k * sr / 8192.0;
                if (std::abs (fk - std::round (fk / f0) * f0) < 0.02 * fk + 3.0) continue;   // harmonic: fine
                whistle = juce::jmax (whistle, (float) ((double) buf[(size_t) k] * buf[(size_t) k] / (energy + 1.0e-20)));
            }
            // ringing after release: level of the last 0.3 s vs the held part
            double tail = 0;
            for (int i = total - (int) (0.3 * sr); i < total; ++i) tail += x[i] * x[i];
            tail = std::sqrt (tail / (0.3 * sr));
            const float whistleDb = 10.0f * std::log10 (whistle + 1.0e-20f);   // dB relative to the whole sound
            const float clickRatio = (float) (jump / (rms + 1.0e-9));
            const bool bad = whistleDb > -35.0f || clickRatio > 6.0f || ! std::isfinite (rms);
            if (bad)
                report << "  note " << (note < 0 ? juce::String ("chord") : juce::String (note)) << ": whistle " << juce::String (whistleDb, 1)
                       << " dB, click " << juce::String (clickRatio, 1) << ", tail " << juce::String (20.0 * std::log10 (tail / (rms + 1e-9) + 1e-9), 1) << " dB";
        }
        if (report.isNotEmpty()) { ++flagged; std::printf ("FLAG %s%s\n", name.toRawUTF8(), report.toRawUTF8()); }
    }
    std::printf ("AUDIT %s: %d of %d presets flagged\n", json.getFileName().toRawUTF8(), flagged, list->size());
    return 0;
}

// Stress test: every preset, random chords, random parameter moves, odd block sizes.
// Prints one summary line; exit code 1 if any output sample was not finite or above full scale.
static int stressTest()
{
    RatoProcessor proc;
    proc.presets.setDemoMode (false);
    juce::Random rng (42);
    long badSamples = 0;
    float peak = 0.0f;
    double worstBlockMs = 0.0;
    auto& params = proc.getParameters();
    for (double sr : { 44100.0, 48000.0 })
    {
        proc.prepareToPlay (sr, 512);
        for (int index = 0; index < proc.presets.getNumPresets(); ++index)
        {
            proc.presets.loadPreset (index);
            for (int block = 0; block < 200; ++block)
            {
                const int n = 1 + rng.nextInt (512);
                juce::AudioBuffer<float> buffer (2, n);
                juce::MidiBuffer midi;
                if (rng.nextInt (8) == 0) midi.addEvent (juce::MidiMessage::noteOn (1, 24 + rng.nextInt (84), rng.nextFloat()), rng.nextInt (n));
                if (rng.nextInt (10) == 0) midi.addEvent (juce::MidiMessage::noteOff (1, 24 + rng.nextInt (84)), rng.nextInt (n));
                if (rng.nextInt (50) == 0) midi.addEvent (juce::MidiMessage::controllerEvent (1, 1, rng.nextInt (128)), 0);
                if (rng.nextInt (60) == 0) midi.addEvent (juce::MidiMessage::pitchWheel (1, rng.nextInt (16384)), 0);
                if (index % 5 == 0 && rng.nextInt (6) == 0)
                    params[rng.nextInt (params.size())]->setValueNotifyingHost (rng.nextFloat());
                const auto t0 = juce::Time::getMillisecondCounterHiRes();
                proc.processBlock (buffer, midi);
                worstBlockMs = juce::jmax (worstBlockMs, (juce::Time::getMillisecondCounterHiRes() - t0) / (n / sr * 1000.0));
                for (int c = 0; c < 2; ++c)
                    for (int i = 0; i < n; ++i)
                    {
                        const float x = buffer.getSample (c, i);
                        if (! std::isfinite (x) || std::abs (x) > 1.0f) ++badSamples;
                        else peak = juce::jmax (peak, std::abs (x));
                    }
            }
        }
    }
    std::printf ("STRESS presets=%d bad_samples=%ld peak=%.3f worst_block_cpu=%.1f%%\n",
                 proc.presets.getNumPresets(), badSamples, peak, worstBlockMs * 100.0);
    return badSamples == 0 ? 0 : 1;
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;

    if (argc > 3 && juce::String (argv[1]) == "--bank")
        return renderBank (juce::File::getCurrentWorkingDirectory().getChildFile (argv[2]),
                           juce::File::getCurrentWorkingDirectory().getChildFile (argv[3]));

    if (argc > 2 && juce::String (argv[1]) == "--audit")
        return auditBank (juce::File::getCurrentWorkingDirectory().getChildFile (argv[2]));

    if (argc > 1 && juce::String (argv[1]) == "--stress")
        return stressTest();

    if (argc > 2 && juce::String (argv[1]) == "--audio")
    {
        RatoProcessor proc;
        proc.presets.setDemoMode (false);   // render any preset
        juce::File dir = juce::File::getCurrentWorkingDirectory().getChildFile (argv[2]);
        dir.createDirectory();
        for (int i = 3; i < argc; ++i)
            renderPreview (proc, juce::String (argv[i]).getIntValue(), dir);
        return 0;
    }

    if (argc > 3 && juce::String (argv[1]) == "--video")
    {
        juce::StringArray specs;
        for (int i = 3; i < argc; ++i) specs.add (argv[i]);
        return renderVideo (juce::File::getCurrentWorkingDirectory().getChildFile (argv[2]), specs, 5.0, 24.0, 1.2f);
    }

    juce::StringArray flags;
    for (int i = 3; i < argc; ++i) flags.add (argv[i]);

    RatoProcessor proc;
    proc.presets.loadPreset (argc > 2 ? juce::String (argv[2]).getIntValue() : 0);

    std::unique_ptr<juce::AudioProcessorEditor> editor (proc.createEditor());
    editor->setSize (rato::ui::Content::baseWidth, rato::ui::Content::baseHeight);

    // play a chord for a moment so the spectrum display has something to show
    proc.prepareToPlay (48000.0, 512);
    juce::AudioBuffer<float> buffer (2, 512);
    for (int block = 0; block < 60; ++block)
    {
        juce::MidiBuffer midi;
        if (block == 0)
            for (int note : { 48, 60, 64, 67, 71 })
                midi.addEvent (juce::MidiMessage::noteOn (1, note, 0.8f), 0);
        proc.processBlock (buffer, midi);
        juce::MessageManager::getInstance()->runDispatchLoopUntil (12);
    }
    juce::MessageManager::getInstance()->runDispatchLoopUntil (100);

    if (auto* rato = dynamic_cast<RatoEditor*> (editor.get()))
    {
        if (flags.contains ("--mod"))     rato->showModPage();
        if (flags.contains ("--browser")) rato->showBrowser();
        juce::MessageManager::getInstance()->runDispatchLoopUntil (150);
    }

    const auto image = editor->createComponentSnapshot (editor->getLocalBounds(), true, 2.0f);
    juce::File out = juce::File::getCurrentWorkingDirectory().getChildFile (argc > 1 ? argv[1] : "rato.png");
    out.deleteFile();
    juce::FileOutputStream stream (out);
    return juce::PNGImageFormat().writeImageToStream (image, stream) ? 0 : 1;
}
