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
    editor->setSize (1100, 720);
    juce::MessageManager::getInstance()->runDispatchLoopUntil (400); // let the UI timers refresh once

    const auto image = editor->createComponentSnapshot (editor->getLocalBounds(), true, 2.0f);
    juce::File out = juce::File::getCurrentWorkingDirectory().getChildFile (argc > 1 ? argv[1] : "rato.png");
    out.deleteFile();
    juce::FileOutputStream stream (out);
    return juce::PNGImageFormat().writeImageToStream (image, stream) ? 0 : 1;
}
