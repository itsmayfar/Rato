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
