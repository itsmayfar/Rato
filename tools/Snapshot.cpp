// Renders the RATO editor to a PNG so the interface can be reviewed from CI.
// Usage: RatoSnapshot <output.png> [presetIndex]
//        RatoSnapshot --audio <outputDir> <presetIndex>...   (renders short WAV previews)
#include "PluginProcessor.h"
#include "PluginEditor.h"

static void renderPreview (RatoProcessor& proc, int index, const juce::File& dir)
{
    constexpr double sr = 44100.0;
    constexpr int block = 256;
    proc.presets.loadPreset (index);
    proc.prepareToPlay (sr, block);

    const auto& preset = proc.presets.getPreset (index);
    const bool bass = preset.category == "Bass" || preset.category == "Sub Bass";
    const bool drum = preset.category == "World";
    const bool pluck = preset.category == "Pluck" || preset.name.endsWith ("Pluck");

    // note events: { start seconds, length seconds, note }
    std::vector<std::tuple<double, double, int>> notes;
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

    const int total = (int) (sr * 6.0);
    juce::AudioBuffer<float> out (2, total), buffer (2, block);
    out.clear();
    for (int pos = 0; pos < total; pos += block)
    {
        const int n = juce::jmin (block, total - pos);
        juce::MidiBuffer midi;
        for (auto [start, len, note] : notes)
        {
            const int on = (int) (start * sr) - pos, off = (int) ((start + len) * sr) - pos;
            if (on >= 0 && on < n)  midi.addEvent (juce::MidiMessage::noteOn (1, note, 0.85f), on);
            if (off >= 0 && off < n) midi.addEvent (juce::MidiMessage::noteOff (1, note), off);
        }
        buffer.setSize (2, n, false, false, true);
        proc.processBlock (buffer, midi);
        for (int c = 0; c < 2; ++c) out.copyFrom (c, pos, buffer, c, 0, n);
    }

    auto file = dir.getChildFile (juce::String (index + 1).paddedLeft ('0', 3) + " " + preset.name + ".wav");
    file.deleteFile();
    juce::WavAudioFormat wav;
    if (auto writer = std::unique_ptr<juce::AudioFormatWriter> (wav.createWriterFor (new juce::FileOutputStream (file), sr, 2, 24, {}, 0)))
        writer->writeFromAudioSampleBuffer (out, 0, total);
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;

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

    RatoProcessor proc;
    proc.presets.loadPreset (argc > 2 ? juce::String (argv[2]).getIntValue() : 0);

    std::unique_ptr<juce::AudioProcessorEditor> editor (proc.createEditor());
    editor->setSize (1100, 826);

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

    if (argc > 3 && juce::String (argv[3]) == "--mod")
        if (auto* rato = dynamic_cast<RatoEditor*> (editor.get()))
        {
            rato->showModPage();
            juce::MessageManager::getInstance()->runDispatchLoopUntil (100);
        }

    const auto image = editor->createComponentSnapshot (editor->getLocalBounds(), true, 2.0f);
    juce::File out = juce::File::getCurrentWorkingDirectory().getChildFile (argc > 1 ? argv[1] : "rato.png");
    out.deleteFile();
    juce::FileOutputStream stream (out);
    return juce::PNGImageFormat().writeImageToStream (image, stream) ? 0 : 1;
}
