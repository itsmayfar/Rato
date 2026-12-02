#pragma once

#include "PluginProcessor.h"
#include <juce_audio_utils/juce_audio_utils.h>

namespace rato::ui
{
namespace colour
{
    const juce::Colour bg       { 0xff0b0b0b };
    const juce::Colour panel    { 0xff161616 };
    const juce::Colour border   { 0xff2a2a2a };
    const juce::Colour ring     { 0xff3a3a3a };
    const juce::Colour knobFace { 0xff1c1c1c };
    const juce::Colour red      { 0xffe10600 };
    const juce::Colour white    { 0xffffffff };
    const juce::Colour text     { 0xffcfcfcf };
    const juce::Colour dim      { 0xff8a8a8a };
}

juce::Font scriptFont (float height);
juce::Font brandFont (float height);
juce::Font uiFont (float height, bool bold = false);
juce::Path wordmarkPath (const juce::Font& font, float tracking);

class LookAndFeel : public juce::LookAndFeel_V4
{
public:
    LookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float start, float end, juce::Slider&) override;
    void drawComboBox (juce::Graphics&, int w, int h, bool down, int bx, int by, int bw, int bh, juce::ComboBox&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override { return uiFont (12.0f); }
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool over, bool down) override;
    juce::Font getTextButtonFont (juce::TextButton&, int) override { return uiFont (12.0f); }
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool over, bool down) override;
    void drawPopupMenuBackground (juce::Graphics&, int w, int h) override;
    juce::Font getPopupMenuFont() override { return uiFont (14.0f); }
    void drawBubble (juce::Graphics&, juce::BubbleComponent&, const juce::Point<float>&, const juce::Rectangle<float>&) override;
    juce::Font getSliderPopupFont (juce::Slider&) override { return uiFont (12.0f); }
};

// A rotary knob with its caption underneath, attached to one parameter.
class Knob : public juce::Component
{
public:
    Knob (juce::AudioProcessorValueTreeState&, const juce::String& paramId, const juce::String& caption,
          bool accentWhite = false);
    void resized() override;
    void paint (juce::Graphics&) override;
    void parentHierarchyChanged() override;
    juce::Slider slider;

private:
    juce::String caption;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
};

// Small read-only scope that draws what a section is doing.
class Display : public juce::Component
{
public:
    enum class Kind { Oscillator, Filter, Envelope, Lfo };
    Display (juce::AudioProcessorValueTreeState&, Kind, int oscIndex = 0);
    void paint (juce::Graphics&) override;

private:
    juce::AudioProcessorValueTreeState& state;
    Kind kind;
    int oscIndex;
    float value (const juce::String& pid) const { return state.getRawParameterValue (pid)->load(); }
};

// Full-window overlay with the license key form (or the license details once activated).
class ActivationPanel : public juce::Component, private juce::ChangeListener
{
public:
    explicit ActivationPanel (LicenseManager&);
    ~ActivationPanel() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseUp (const juce::MouseEvent&) override;
    void show (const juce::String& reasonText = {});

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override { update(); }
    void update();

    LicenseManager& license;
    juce::TextEditor keyEditor;
    juce::TextButton pasteButton { "Paste" }, activateButton { "Activate" }, buyButton { "Buy RATO" },
                     closeButton { "Close" }, deactivateButton { "Deactivate this computer" };
    juce::String reason;
    juce::Rectangle<int> card;
};

// Small on/off switch with a sliding thumb (animated).
class ToggleSwitch : public juce::Component, private juce::Timer
{
public:
    ToggleSwitch() { setMouseCursor (juce::MouseCursor::PointingHandCursor); }
    void setOn (bool shouldBeOn, bool animate);
    bool isOn() const noexcept { return on; }
    std::function<void (bool)> onChange;
    void paint (juce::Graphics&) override;
    void mouseUp (const juce::MouseEvent&) override;

private:
    void timerCallback() override;
    bool on = true;
    float position = 1.0f;   // 0 = off, 1 = on (thumb position)
};

// Real-time spectrum of RATO's output, drawn as a full-width bar analyser.
class Spectrum : public juce::Component, private juce::Timer
{
public:
    explicit Spectrum (RatoProcessor&);
    void paint (juce::Graphics&) override;
    void setActive (bool shouldBeActive);
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;

private:
    void timerCallback() override;
    juce::Rectangle<float> plotArea() const;
    float xForHz (float hz) const;
    float hzForX (float x) const;
    void setParam (const juce::String& pid, float normalised);
    float dragStartReso = 0.0f;
    bool dragging = false, active = true;

    static constexpr int fftOrder = 11, fftSize = 1 << fftOrder, numBars = 96;
    RatoProcessor& proc;
    juce::dsp::FFT fft { fftOrder };
    juce::dsp::WindowingFunction<float> window { (size_t) fftSize, juce::dsp::WindowingFunction<float>::hann };
    std::array<float, fftSize> history {};
    std::array<float, fftSize * 2> fftData {};
    std::array<float, 4096> incoming {};
    std::array<float, numBars> levels {}, peaks {};
    std::array<int, numBars> peakHold {};
};

// Star that marks the current preset as a favourite.
class StarButton : public juce::Button
{
public:
    StarButton() : juce::Button ("Favourite") { setMouseCursor (juce::MouseCursor::PointingHandCursor); }
    void paintButton (juce::Graphics&, bool over, bool down) override;
};

class PresetBar : public juce::Component
{
public:
    explicit PresetBar (RatoProcessor&);
    void paint (juce::Graphics&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void showMenu();
    void refresh();
    std::function<void()> onActivateRequested, onBrowseRequested;

private:
    RatoProcessor& proc;
    juce::String shownName, shownInfo;
};

// Full preset browser: sections on the left, searchable list on the right, favourites.
class PresetBrowser : public juce::Component, private juce::ListBoxModel, private juce::KeyListener
{
public:
    explicit PresetBrowser (RatoProcessor&);
    void show();
    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;
    bool keyPressed (const juce::KeyPress& k, juce::Component*) override { return keyPressed (k); }
    std::function<void()> onPresetLoaded, onActivateRequested;

private:
    struct Entry
    {
        juce::String name, category, section, key;
        int index = -1;          // system preset index, or -1 for a file
        juce::File file;
        bool available = true;
    };
    void scan();
    void applyFilter();
    void load (int row);

    // the right-hand list
    int getNumRows() override { return shown.size(); }
    void paintListBoxItem (int row, juce::Graphics&, int w, int h, bool selected) override;
    void listBoxItemClicked (int row, const juce::MouseEvent&) override;
    void selectedRowsChanged (int row) override { if (! silentSelect) load (row); }
    bool silentSelect = false;
    void listBoxItemDoubleClicked (int row, const juce::MouseEvent&) override;
    void returnKeyPressed (int row) override { load (row); setVisible (false); }

    // the section list on the left
    struct SectionModel : juce::ListBoxModel
    {
        PresetBrowser& owner;
        explicit SectionModel (PresetBrowser& o) : owner (o) {}
        int getNumRows() override { return owner.sections.size(); }
        void paintListBoxItem (int row, juce::Graphics&, int w, int h, bool selected) override;
        void selectedRowsChanged (int row) override;
    } sectionModel { *this };

    RatoProcessor& proc;
    juce::Array<Entry> all;
    juce::Array<int> shown;
    juce::StringArray sections;   // "All", "Favourites", categories, "User", packs
    juce::String section = "All";
    juce::TextEditor search;
    juce::ListBox sectionList, presetList;
    juce::TextButton closeButton { "CLOSE" }, folderButton { "Open folder" };
    juce::Rectangle<int> card;
};

class Content : public juce::Component, private juce::Timer
{
public:
    explicit Content (RatoProcessor&);
    void paint (juce::Graphics&) override;
    void resized() override;
    void setPage (bool showModPage);
    void showBrowser (bool shouldShow)  { if (shouldShow) browser.show(); else browser.setVisible (false); }
    static constexpr int baseWidth = 1100, baseHeight = 900;

private:
    void timerCallback() override;
    void mouseDown (const juce::MouseEvent&) override;
    void savePreset();
    void panel (juce::Graphics&, juce::Rectangle<int>, const juce::String& title) const;

    RatoProcessor& proc;
    juce::AudioProcessorValueTreeState& apvts;

    PresetBar presetBar;
    juce::TextButton activateButton, browseButton { "Browse" }, saveButton { "Save" };
    Knob master;

    // ---- macros + toolbar (shown on both pages) ----
    std::array<std::unique_ptr<Knob>, numMacros> macros;
    juce::TextButton undoButton { "UNDO" }, redoButton { "REDO" }, aButton { "A" }, bButton { "B" },
                     copyButton { "COPY" }, randomButton { "RANDOM" };
    StarButton starButton;
    juce::Rectangle<int> macroBounds, toolBounds;
    void showMacroMenu (int macroIndex);
    juce::String macroAssignments (int macroIndex) const;
    juce::TooltipWindow tooltips { this, 700 };

    struct OscSection
    {
        std::unique_ptr<juce::ComboBox> wave;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> waveAttachment;
        std::unique_ptr<Display> display;
        std::unique_ptr<Knob> pitch, fine, shape, level;
    };
    std::array<OscSection, numOscillators> oscs;

    Spectrum spectrum;
    Knob analyserCutoff;
    ToggleSwitch analyserSwitch;
    juce::Rectangle<int> spectrumBounds, analyserControls;
    Display filterDisplay, envDisplay, lfoDisplay;
    std::array<juce::TextButton, 5> filterButtons;
    Knob cutoff, reso, drive, fenv, attack, decay, sustain, release, lfoRate, lfoAmount;
    juce::ComboBox lfoTarget;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> lfoTargetAttachment;

    Knob uniVoices, uniDetune, uniWidth;
    juce::ToggleButton monoButton { "Mono" }, arpButton { "Arp" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> monoAttachment, arpAttachment;
    juce::ComboBox arpRate;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> arpRateAttachment;
    Knob glide, arpOctaves, velAmp, velCutoff, keytrack, pitchEnvAmt, pitchEnvDecay;
    Knob reverb, size, delay, chorusKnob, dist, lowCut, mix, monoBass;

    // ---- MOD page ----
    using ComboAttachment = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    juce::TextButton synthTab { "SYNTH" }, modTab { "MOD" };
    bool modPage = false;
    Display env2Display, env3Display, lfo1ModDisplay, lfo2Display;
    Knob env2A, env2D, env2S, env2R, env3A, env3D, env3S, env3R, lfo1RateM, lfo1AmountM, lfo2RateK;
    juce::ComboBox lfo1Shape, lfo1Sync, lfo1TargetM, lfo2Shape, lfo2Sync;
    juce::TextButton lfo1Retrig { "RETRIG" }, lfo2Retrig { "RETRIG" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> lfo1RetrigAttachment, lfo2RetrigAttachment;
    std::vector<std::unique_ptr<ComboAttachment>> comboAttachments;
    struct ModSlot
    {
        juce::ComboBox source, target;
        juce::Slider amount;
        std::unique_ptr<ComboAttachment> sourceAttachment, targetAttachment;
        std::unique_ptr<SliderAttachment> amountAttachment;
    };
    std::array<ModSlot, numModSlots> modSlots;
    std::vector<juce::Component*> synthPage, modPageComponents;
    juce::Rectangle<int> env2Bounds, env3Bounds, lfo1Bounds, lfo2Bounds, matrixBounds;

    juce::MidiKeyboardComponent keyboard;
    std::unique_ptr<juce::FileChooser> chooser;
    PresetBrowser browser;
    ActivationPanel activation;   // last, so it sits on top of everything

    // section bounds (computed in resized, used by paint)
    std::array<juce::Rectangle<int>, numOscillators> oscBounds;
    juce::Rectangle<int> filterBounds, envBounds, lfoBounds, uniBounds, voiceBounds, fxBounds, footerBounds;
};
} // namespace rato::ui

class RatoEditor : public juce::AudioProcessorEditor
{
public:
    explicit RatoEditor (RatoProcessor&);
    ~RatoEditor() override;
    void resized() override;
    void paint (juce::Graphics& g) override { g.fillAll (rato::ui::colour::bg); }
    void showModPage (bool mod = true)  { content.setPage (mod); }
    void showBrowser (bool show = true) { content.showBrowser (show); }

private:
    rato::ui::LookAndFeel lnf;
    rato::ui::Content content;
};
