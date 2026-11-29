// Renders the RATO editor to a PNG so the interface can be reviewed from CI.
// Usage: RatoSnapshot <output.png> [presetIndex]
#include "PluginProcessor.h"
#include "PluginEditor.h"

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;

    RatoProcessor proc;
    proc.presets.loadPreset (argc > 2 ? juce::String (argv[2]).getIntValue() : 0);

    std::unique_ptr<juce::AudioProcessorEditor> editor (proc.createEditor());
    editor->setSize (1100, 800);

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

    const auto image = editor->createComponentSnapshot (editor->getLocalBounds(), true, 2.0f);
    juce::File out = juce::File::getCurrentWorkingDirectory().getChildFile (argc > 1 ? argv[1] : "rato.png");
    out.deleteFile();
    juce::FileOutputStream stream (out);
    return juce::PNGImageFormat().writeImageToStream (image, stream) ? 0 : 1;
}
