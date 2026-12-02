#include "PluginEditor.h"
#include "BinaryData.h"
#include "LicenseConfig.h"

namespace rato::ui
{
// ============================================================== fonts

namespace
{
    juce::Typeface::Ptr loadTypeface (const char* filenamePart)
    {
        for (int i = 0; i < BinaryData::namedResourceListSize; ++i)
        {
            if (juce::String (BinaryData::originalFilenames[i]).containsIgnoreCase (filenamePart))
            {
                int size = 0;
                if (auto* data = BinaryData::getNamedResource (BinaryData::namedResourceList[i], size))
                    return juce::Typeface::createSystemTypefaceFor (data, (size_t) size);
            }
        }
        return nullptr;
    }

    juce::Font fontFrom (const juce::Typeface::Ptr& tf, float height, bool bold = false)
    {
        auto options = juce::FontOptions (height, bold ? juce::Font::bold : juce::Font::plain);
        if (tf != nullptr)
            options = options.withTypeface (tf);
        return juce::Font (options);
    }
}

juce::Font scriptFont (float height) { static auto tf = loadTypeface ("Kaushan"); return fontFrom (tf, height); }
juce::Font brandFont (float height)  { static auto tf = loadTypeface ("Lexend");  return fontFrom (tf, height); }
// MAYFAR wordmark as vector paths: every letter shares one cap height and baseline,
// and each "A" is drawn as the brand's crossbar-free Λ with the font's own stem weight.
juce::Path wordmarkPath (const juce::Font& font, float tracking)
{
    auto glyphPath = [&font] (const juce::String& text)
    {
        juce::GlyphArrangement ga;
        ga.addLineOfText (font, text, 0.0f, 0.0f);
        juce::Path p;
        ga.createPath (p);
        return p;
    };

    // Stem weight = width of the vertical stroke of "I" measured at half height
    // (bounding-box width would include any serifs on the I).
    const auto iPath = glyphPath ("I");
    const auto ref = iPath.getBounds();
    const float top = ref.getY(), base = ref.getBottom();
    float stem = 0.0f;
    {
        const float y = ref.getCentreY();
        const float step = juce::jmax (0.01f, ref.getWidth() / 400.0f);
        int inside = 0;
        for (float x = ref.getX(); x <= ref.getRight(); x += step)
            if (iPath.contains (x, y)) ++inside;
        stem = juce::jlimit (0.5f, ref.getWidth(), (float) inside * step);
    }

    juce::Path out;
    float x = 0.0f;

    for (auto ch : juce::String ("MAYFAR"))
    {
        juce::Path letter;
        juce::Rectangle<float> b;

        if (ch == 'A')
        {
            const float w = glyphPath ("A").getBounds().getWidth();
            const float half = w * 0.5f;
            const float apex = stem * 0.62f;
            letter.startNewSubPath (0.0f, base);
            letter.lineTo (half - apex, top);
            letter.lineTo (half + apex, top);
            letter.lineTo (w, base);
            letter.lineTo (w - stem * 1.08f, base);
            letter.lineTo (half, top + stem * 2.3f);
            letter.lineTo (stem * 1.08f, base);
            letter.closeSubPath();
            b = { 0.0f, top, w, base - top };
        }
        else
        {
            letter = glyphPath (juce::String::charToString (ch));
            b = letter.getBounds();
        }

        letter.applyTransform (juce::AffineTransform::translation (x - b.getX(), 0.0f));
        out.addPath (letter);
        x += b.getWidth() + tracking;
    }
    return out;
}

// Letter-spaced text centred on its visible ink, so tracking never pushes it off-centre.
void drawTrackedCentred (juce::Graphics& g, const juce::String& text, const juce::Font& font, juce::Rectangle<float> area)
{
    juce::GlyphArrangement ga;
    ga.addLineOfText (font, text, 0.0f, 0.0f);
    juce::Path p;
    ga.createPath (p);
    const auto b = p.getBounds();
    p.applyTransform (juce::AffineTransform::translation (area.getCentreX() - b.getCentreX(), area.getCentreY() - b.getCentreY()));
    g.fillPath (p);
}

juce::Font uiFont (float height, bool bold) { return juce::Font (juce::FontOptions (height, bold ? juce::Font::bold : juce::Font::plain)); }

// ============================================================== look and feel

LookAndFeel::LookAndFeel()
{
    setColour (juce::PopupMenu::backgroundColourId, colour::panel);
    setColour (juce::PopupMenu::textColourId, colour::text);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, colour::red);
    setColour (juce::PopupMenu::highlightedTextColourId, colour::white);
    setColour (juce::PopupMenu::headerTextColourId, colour::dim);
    setColour (juce::ComboBox::textColourId, colour::white);
    setColour (juce::TextButton::textColourOffId, colour::text);
    setColour (juce::TextButton::textColourOnId, colour::white);
    setColour (juce::ToggleButton::textColourId, colour::text);
    setColour (juce::BubbleComponent::backgroundColourId, colour::bg);
    setColour (juce::BubbleComponent::outlineColourId, colour::red);
    setColour (juce::TooltipWindow::textColourId, colour::white);
}

void LookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                    float start, float end, juce::Slider& s)
{
    const auto bounds = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h);
    const float radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f - 3.0f;
    const auto c = bounds.getCentre();
    const float angle = start + pos * (end - start);
    const bool whiteAccent = (bool) s.getProperties()["whiteAccent"];
    const bool bipolar = (bool) s.getProperties()["bipolar"];
    const auto arcColour = whiteAccent ? colour::white : colour::red;
    const auto pointerColour = whiteAccent ? colour::red : colour::white;

    juce::Path track;
    track.addCentredArc (c.x, c.y, radius, radius, 0.0f, start, end, true);
    g.setColour (colour::border);
    g.strokePath (track, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    const float from = bipolar ? (start + end) * 0.5f : start;
    if (std::abs (angle - from) > 0.01f)
    {
        juce::Path value;
        value.addCentredArc (c.x, c.y, radius, radius, 0.0f, juce::jmin (from, angle), juce::jmax (from, angle), true);
        g.setColour (s.isEnabled() ? arcColour : colour::dim);
        g.strokePath (value, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    const float inner = radius * 0.72f;
    g.setColour (colour::knobFace);
    g.fillEllipse (c.x - inner, c.y - inner, inner * 2.0f, inner * 2.0f);
    g.setColour (s.isMouseOverOrDragging() ? colour::dim : colour::ring);
    g.drawEllipse (c.x - inner, c.y - inner, inner * 2.0f, inner * 2.0f, 1.0f);

    const auto tip = c.getPointOnCircumference (inner * 0.85f, angle);
    const auto base = c.getPointOnCircumference (inner * 0.2f, angle);
    g.setColour (pointerColour);
    g.drawLine ({ base, tip }, 2.0f);
}

void LookAndFeel::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box)
{
    const auto r = juce::Rectangle<float> (0, 0, (float) w, (float) h).reduced (0.5f);
    g.setColour (colour::bg);
    g.fillRoundedRectangle (r, 5.0f);
    g.setColour (box.isMouseOver() ? colour::dim : colour::ring);
    g.drawRoundedRectangle (r, 5.0f, 1.0f);

    juce::Path arrow;
    const float ax = (float) w - 12.0f, ay = (float) h * 0.5f;
    arrow.addTriangle (ax - 4.0f, ay - 2.0f, ax + 4.0f, ay - 2.0f, ax, ay + 3.0f);
    g.setColour (colour::red);
    g.fillPath (arrow);
}

void LookAndFeel::positionComboBoxText (juce::ComboBox& box, juce::Label& label)
{
    label.setBounds (4, 0, box.getWidth() - 20, box.getHeight());
    label.setFont (getComboBoxFont (box));
    label.setJustificationType (juce::Justification::centredLeft);
}

void LookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down)
{
    const auto r = b.getLocalBounds().toFloat().reduced (0.5f);
    if (b.getToggleState())
    {
        g.setColour (colour::red);
        g.fillRoundedRectangle (r, 5.0f);
        return;
    }
    g.setColour (down ? colour::border : colour::bg);
    g.fillRoundedRectangle (r, 5.0f);
    g.setColour (over ? colour::dim : colour::ring);
    g.drawRoundedRectangle (r, 5.0f, 1.0f);
}

void LookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool over, bool)
{
    const float d = 10.0f;
    const float cy = (float) b.getHeight() * 0.5f;
    const juce::Rectangle<float> led (2.0f, cy - d * 0.5f, d, d);

    if (b.getToggleState())
    {
        g.setColour (colour::red);
        g.fillEllipse (led);
    }
    g.setColour (b.getToggleState() ? colour::red : (over ? colour::dim : colour::ring));
    g.drawEllipse (led, 1.2f);

    g.setColour (b.getToggleState() ? colour::white : colour::text);
    g.setFont (uiFont (12.0f));
    g.drawText (b.getButtonText(), juce::Rectangle<float> (d + 8.0f, 0.0f, (float) b.getWidth() - d - 8.0f, (float) b.getHeight()),
                juce::Justification::centredLeft);
}

void LookAndFeel::drawPopupMenuBackground (juce::Graphics& g, int w, int h)
{
    g.fillAll (colour::panel);
    g.setColour (colour::border);
    g.drawRect (0, 0, w, h);
}

void LookAndFeel::drawBubble (juce::Graphics& g, juce::BubbleComponent&, const juce::Point<float>&, const juce::Rectangle<float>& body)
{
    g.setColour (colour::bg);
    g.fillRoundedRectangle (body, 4.0f);
    g.setColour (colour::red);
    g.drawRoundedRectangle (body, 4.0f, 1.0f);
}

// ============================================================== knob

Knob::Knob (juce::AudioProcessorValueTreeState& state, const juce::String& paramId, const juce::String& text, bool accentWhite)
    : caption (text)
{
    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    slider.getProperties().set ("whiteAccent", accentWhite);
    slider.setMouseDragSensitivity (220);
    addAndMakeVisible (slider);

    attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (state, paramId, slider);

    if (auto* param = state.getParameter (paramId))
    {
        slider.setDoubleClickReturnValue (true, (double) param->convertFrom0to1 (param->getDefaultValue()));
        slider.setTooltip (param->getName (64));
    }
}

void Knob::parentHierarchyChanged()
{
    if (auto* top = getTopLevelComponent(); top != nullptr && top != this)
        slider.setPopupDisplayEnabled (true, true, top, 800);
}

void Knob::resized()
{
    slider.setBounds (getLocalBounds().withTrimmedBottom (16));
}

void Knob::paint (juce::Graphics& g)
{
    g.setColour (colour::text);
    g.setFont (uiFont (11.0f));
    g.drawText (caption, getLocalBounds().removeFromBottom (16), juce::Justification::centred);
}

// Approximate magnitude response of each filter mode, used by the filter display and the analyser.
float filterMagnitude (int mode, float f, float fc, float reso)
{
    const float q = 1.0f / juce::jmax (0.06f, 2.0f - 1.94f * reso);
    const float w = f / fc;
    const float den = std::sqrt ((1.0f - w * w) * (1.0f - w * w) + (w / q) * (w / q));
    const float den2 = std::sqrt ((1.0f - w * w) * (1.0f - w * w) + 2.0f * w * w);
    switch (mode)
    {
        case LP24: return (1.0f / den) * (1.0f / den2);
        case HP:   return (w * w / den) * (w * w / den2);
        case Ladder:
        {
            const float pole = 1.0f / std::pow (1.0f + w * w, 2.0f);
            const float bump = 1.0f + 3.5f * reso * std::exp (-std::pow (std::log2 (juce::jmax (1.0e-3f, w)) * 2.5f, 2.0f));
            return pole * bump;
        }
        case Formant:
        {
            static const float vowels[5][3] = { { 730, 1090, 2440 }, { 530, 1840, 2480 }, { 270, 2290, 3010 },
                                                { 570, 840, 2410 }, { 300, 870, 2240 } };
            static const float gains[3] = { 1.0f, 0.65f, 0.35f };
            const float pos = juce::jlimit (0.0f, 0.999f, (std::log2 (fc) - 6.32f) / 6.64f) * 4.0f;
            const int v0 = (int) pos;
            const float t = pos - (float) v0;
            const float fq = 5.0f + 15.0f * reso;
            float mag = 0.0f;
            for (int k = 0; k < 3; ++k)
            {
                const float fk = vowels[v0][k] + t * (vowels[v0 + 1][k] - vowels[v0][k]);
                const float r = f / fk;
                mag += gains[k] / std::sqrt (1.0f + fq * fq * (r - 1.0f / r) * (r - 1.0f / r));
            }
            return mag;
        }
        default:   return (w / q) / den * (2.0f - 1.94f * reso);   // BP
    }
}

// ============================================================== displays

Display::Display (juce::AudioProcessorValueTreeState& s, Kind k, int index) : state (s), kind (k), oscIndex (index)
{
    setInterceptsMouseClicks (false, false);
}

void Display::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (colour::bg);
    g.fillRoundedRectangle (r, 4.0f);
    g.setColour (colour::border);
    g.drawRoundedRectangle (r.reduced (0.5f), 4.0f, 1.0f);

    auto area = r.reduced (6.0f, 5.0f);
    juce::Path path;
    const int points = 120;
    auto toY = [&] (float v) { return area.getCentreY() - v * area.getHeight() * 0.5f; };
    auto toYUnit = [&] (float v) { return area.getBottom() - v * area.getHeight(); };
    juce::Colour stroke = colour::red;

    if (kind == Kind::Oscillator)
    {
        const int wave = (int) value (id::osc (oscIndex, "wave"));
        const float shape = value (id::osc (oscIndex, "shape"));
        const bool on = value (id::osc (oscIndex, "level")) > 0.0001f;
        stroke = on ? ((oscIndex % 2) == 0 ? colour::red : colour::white) : colour::ring;
        juce::Random rnd (7);

        for (int i = 0; i <= points; ++i)
        {
            const float x = (float) i / (float) points;
            const float t = std::fmod (x * 2.0f, 1.0f);
            const float tw = juce::MathConstants<float>::twoPi;
            float v = 0.0f;
            switch (wave)
            {
                case Saw:      v = std::tanh ((2.0f * t - 1.0f) * (1.0f + 3.0f * shape)) / std::tanh (1.0f + 3.0f * shape); break;
                case Supersaw: v = 0.6f * (2.0f * t - 1.0f) + 0.4f * (2.0f * std::fmod (t * 1.02f + 0.3f, 1.0f) - 1.0f); break;
                case Square:   v = t < 0.5f + 0.45f * shape ? 0.85f : -0.85f; break;
                case Sine:     v = std::sin (tw * t + shape * 1.5f * std::sin (tw * t)); break;
                case Triangle: v = 1.0f - 4.0f * std::abs (t - 0.5f); break;
                case Noise:    v = (rnd.nextFloat() * 2.0f - 1.0f) * (0.3f + 0.7f * (1.0f - shape)); break;
                case Wavetable:
                {
                    const float m = shape * 3.0f;
                    const int seg = juce::jmin (2, (int) m);
                    const float f = m - (float) seg;
                    const float sine = std::sin (tw * t), tri = 1.0f - 4.0f * std::abs (t - 0.5f), saw = 2.0f * t - 1.0f, sq = t < 0.5f ? 1.0f : -1.0f;
                    const float a = seg == 0 ? sine : (seg == 1 ? tri : saw);
                    const float b = seg == 0 ? tri  : (seg == 1 ? saw : sq);
                    v = a + f * (b - a);
                    break;
                }
                case Piano:    v = std::exp (-2.2f * x) * (std::sin (tw * t) + 0.35f * std::sin (2.0f * tw * t) * (0.5f + shape)
                                                           + 0.15f * std::sin (3.0f * tw * t)); break;
                default: break;
            }
            const auto px = area.getX() + x * area.getWidth();
            const auto py = toY (v * 0.85f);
            if (i == 0) path.startNewSubPath (px, py); else path.lineTo (px, py);
        }
    }
    else if (kind == Kind::Filter)
    {
        const int mode = (int) value (id::fltMode);
        const float fc = cutoffHz (value (id::fltCutoff));
        const float reso = value (id::fltReso);
        for (int i = 0; i <= points; ++i)
        {
            const float x = (float) i / (float) points;
            const float f = 20.0f * std::pow (1000.0f, x);
            const float mag = filterMagnitude (mode, f, fc, reso);
            const float db = juce::jlimit (-36.0f, 18.0f, juce::Decibels::gainToDecibels (mag, -60.0f));
            const auto px = area.getX() + x * area.getWidth();
            const auto py = toYUnit ((db + 36.0f) / 54.0f);
            if (i == 0) path.startNewSubPath (px, py); else path.lineTo (px, py);
        }
    }
    else if (kind == Kind::Envelope)
    {
        stroke = oscIndex >= 2 ? colour::red : colour::white;
        const juce::String* ids[4] = { &id::attack, &id::decay, &id::sustain, &id::release };
        if (oscIndex == 2) { ids[0] = &id::env2Attack; ids[1] = &id::env2Decay; ids[2] = &id::env2Sustain; ids[3] = &id::env2Release; }
        if (oscIndex == 3) { ids[0] = &id::env3Attack; ids[1] = &id::env3Decay; ids[2] = &id::env3Sustain; ids[3] = &id::env3Release; }
        const float a = envTimeSeconds (value (*ids[0])), d = envTimeSeconds (value (*ids[1]));
        const float s = value (*ids[2]), rel = envTimeSeconds (value (*ids[3]));
        const float hold = 0.25f * (a + d + rel) + 0.05f;
        const float total = a + d + hold + rel;
        auto px = [&] (float tSec) { return area.getX() + tSec / total * area.getWidth(); };
        path.startNewSubPath (px (0), toYUnit (0));
        path.lineTo (px (a), toYUnit (1.0f));
        path.quadraticTo (px (a + d * 0.2f), toYUnit (s), px (a + d), toYUnit (s));
        path.lineTo (px (a + d + hold), toYUnit (s));
        path.quadraticTo (px (a + d + hold + rel * 0.2f), toYUnit (0), px (total), toYUnit (0));
    }
    else // LFO
    {
        const bool second = oscIndex == 2;
        if (second) stroke = colour::white;
        const float amount = second ? 0.9f : juce::jmax (0.12f, value (id::lfoAmount));
        const int shape = (int) value (second ? id::lfo2Shape : id::lfoShape);
        const int sync = (int) value (second ? id::lfo2Sync : id::lfoSync);
        const float cycles = sync > 0 ? (float) juce::jlimit (1.0, 8.0, 4.0 / syncBeats (sync))
                                      : 1.0f + value (second ? id::lfo2Rate : id::lfoRate) * 5.0f;
        juce::Random rnd (3);
        float hold = 0.0f;
        int lastCycle = -1;
        for (int i = 0; i <= points; ++i)
        {
            const float x = (float) i / (float) points;
            const float ph = std::fmod (cycles * x, 1.0f);
            float v;
            switch (shape)
            {
                case 1:  v = 1.0f - 4.0f * std::abs (ph - 0.5f); break;
                case 2:  v = 1.0f - 2.0f * ph; break;
                case 3:  v = ph < 0.5f ? 1.0f : -1.0f; break;
                case 4:  if ((int) (cycles * x) != lastCycle) { lastCycle = (int) (cycles * x); hold = rnd.nextFloat() * 2.0f - 1.0f; } v = hold; break;
                default: v = std::sin (juce::MathConstants<float>::twoPi * ph); break;
            }
            const auto px = area.getX() + x * area.getWidth();
            const auto py = toY (amount * 0.9f * v);
            if (i == 0) path.startNewSubPath (px, py); else path.lineTo (px, py);
        }
    }

    g.saveState();
    g.reduceClipRegion (area.toNearestInt().expanded (1));
    g.setColour (stroke);
    g.strokePath (path, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.restoreState();
}

// ============================================================== activation panel

ActivationPanel::ActivationPanel (LicenseManager& lm) : license (lm)
{
    keyEditor.setFont (uiFont (15.0f));
    keyEditor.setJustification (juce::Justification::centred);
    keyEditor.setTextToShowWhenEmpty ("Paste your license key here", colour::dim);
    keyEditor.setColour (juce::TextEditor::backgroundColourId, colour::bg);
    keyEditor.setColour (juce::TextEditor::outlineColourId, colour::ring);
    keyEditor.setColour (juce::TextEditor::focusedOutlineColourId, colour::red);
    keyEditor.setColour (juce::TextEditor::textColourId, colour::white);
    keyEditor.setColour (juce::TextEditor::highlightColourId, colour::red.withAlpha (0.4f));
    keyEditor.setColour (juce::CaretComponent::caretColourId, colour::red);
    keyEditor.onReturnKey = [this] { activateButton.triggerClick(); };

    pasteButton.onClick = [this] { keyEditor.setText (juce::SystemClipboard::getTextFromClipboard().trim()); };
    activateButton.setToggleState (true, juce::dontSendNotification);   // red, primary
    activateButton.onClick = [this]
    {
        if (keyEditor.getText().trim().isEmpty()) { keyEditor.grabKeyboardFocus(); return; }
        reason.clear();
        license.activate (keyEditor.getText());
    };
    buyButton.onClick = [] { juce::URL (RATO_BUY_URL).launchInDefaultBrowser(); };
    closeButton.onClick = [this] { setVisible (false); };
    deactivateButton.onClick = [this] { license.deactivate(); };

    for (auto* c : std::initializer_list<juce::Component*> { &keyEditor, &pasteButton, &activateButton, &buyButton,
                                                              &closeButton, &deactivateButton })
        addAndMakeVisible (c);

    license.addChangeListener (this);
    update();
}

ActivationPanel::~ActivationPanel() { license.removeChangeListener (this); }

namespace
{
    // Gumroad keys look like XXXXXXXX-XXXXXXXX-XXXXXXXX-XXXXXXXX
    bool looksLikeLicenseKey (const juce::String& text)
    {
        const auto parts = juce::StringArray::fromTokens (text.trim(), "-", {});
        if (parts.size() != 4) return false;
        for (const auto& p : parts)
            if (p.length() != 8 || ! p.containsOnly ("0123456789ABCDEFabcdef")) return false;
        return true;
    }
}

void ActivationPanel::show (const juce::String& reasonText)
{
    reason = reasonText;
    // Copied the key from the purchase email? Fill it in automatically.
    if (! license.isActivated() && keyEditor.isEmpty())
    {
        const auto clip = juce::SystemClipboard::getTextFromClipboard().trim();
        if (looksLikeLicenseKey (clip))
            keyEditor.setText (clip.toUpperCase(), false);
    }
    update();
    setVisible (true);
    toFront (false);
    if (! license.isActivated())
        keyEditor.grabKeyboardFocus();
}

void ActivationPanel::update()
{
    const bool on = license.isActivated();
    const bool busy = license.isBusy();
    keyEditor.setVisible (! on);
    pasteButton.setVisible (! on);
    activateButton.setVisible (! on);
    buyButton.setVisible (! on);
    deactivateButton.setVisible (on);
    activateButton.setEnabled (! busy);
    activateButton.setButtonText (busy ? "Checking..." : "Activate");
    repaint();
}

void ActivationPanel::mouseUp (const juce::MouseEvent& e)
{
    if (! card.contains (e.getPosition()) && ! license.isBusy())
        setVisible (false);
}

void ActivationPanel::resized()
{
    card = getLocalBounds().withSizeKeepingCentre (500, 300);
    auto r = card.reduced (32, 0);
    r.removeFromTop (118);
    auto keyRow = r.removeFromTop (38);
    pasteButton.setBounds (keyRow.removeFromRight (70));
    keyRow.removeFromRight (8);
    keyEditor.setBounds (keyRow);
    r.removeFromTop (50);
    auto buttons = r.removeFromTop (34);
    const int w = (buttons.getWidth() - 2 * 10) / 3;
    activateButton.setBounds (buttons.removeFromLeft (w));
    buttons.removeFromLeft (10);
    buyButton.setBounds (buttons.removeFromLeft (w));
    buttons.removeFromLeft (10);
    closeButton.setBounds (buttons);
    deactivateButton.setBounds (card.getX() + 32, activateButton.getY(), 2 * w + 10, 34);
}

void ActivationPanel::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colours::black.withAlpha (0.78f));

    const auto c = card.toFloat();
    g.setColour (colour::panel);
    g.fillRoundedRectangle (c, 12.0f);
    g.setColour (colour::red.withAlpha (0.8f));
    g.drawRoundedRectangle (c.reduced (0.5f), 12.0f, 1.0f);

    const bool on = license.isActivated();
    auto r = card.reduced (32, 26);

    g.setColour (colour::red);
    g.setFont (scriptFont (38.0f));
    g.drawText ("Rato", r.removeFromTop (44), juce::Justification::centred);

    g.setColour (colour::white);
    g.setFont (uiFont (18.0f, true));
    g.drawText (on ? "Full version activated" : "Activate RATO", r.removeFromTop (26), juce::Justification::centred);

    g.setColour (colour::text);
    g.setFont (uiFont (13.0f));
    if (on)
    {
        r.removeFromTop (14);
        g.drawText ("All 565 presets and preset saving are unlocked.", r.removeFromTop (20), juce::Justification::centred);
        const auto mail = license.getEmail();
        if (mail.isNotEmpty())
        {
            g.setColour (colour::dim);
            g.drawText ("Licensed to " + mail, r.removeFromTop (20), juce::Justification::centred);
        }
    }
    else
    {
        g.drawText (reason.isNotEmpty() ? reason : juce::String ("Enter the license key from your purchase email to unlock all 565 presets."),
                    r.removeFromTop (22), juce::Justification::centred);
    }

    // status line under the key field
    const auto status = license.getStatusMessage();
    if (status.isNotEmpty())
    {
        const bool good = on || license.isBusy();
        g.setColour (good ? colour::text : colour::red);
        g.setFont (uiFont (12.0f));
        auto statusArea = juce::Rectangle<int> (card.getX() + 20, card.getY() + 166, card.getWidth() - 40, 40);
        if (on) statusArea = statusArea.withY (card.getY() + 190);
        g.drawFittedText (status, statusArea, juce::Justification::centred, 2);
    }
}

// ============================================================== toggle switch

void ToggleSwitch::setOn (bool shouldBeOn, bool animate)
{
    on = shouldBeOn;
    if (animate) startTimerHz (60);
    else { position = on ? 1.0f : 0.0f; repaint(); }
}

void ToggleSwitch::mouseUp (const juce::MouseEvent& e)
{
    if (! getLocalBounds().contains (e.getPosition())) return;
    setOn (! on, true);
    if (onChange) onChange (on);
}

void ToggleSwitch::timerCallback()
{
    const float target = on ? 1.0f : 0.0f;
    position += (target - position) * 0.35f;
    if (std::abs (target - position) < 0.01f) { position = target; stopTimer(); }
    repaint();
}

void ToggleSwitch::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (1.0f);
    const float h = r.getHeight();
    g.setColour (colour::ring.interpolatedWith (colour::red, position));
    g.fillRoundedRectangle (r, h * 0.5f);

    const float d = h - 4.0f;
    const float x = r.getX() + 2.0f + position * (r.getWidth() - d - 4.0f);
    g.setColour (juce::Colours::black.withAlpha (0.25f));
    g.fillEllipse (x, r.getY() + 3.0f, d, d);
    g.setColour (colour::white);
    g.fillEllipse (x, r.getY() + 2.0f, d, d);
}

// ============================================================== spectrum

Spectrum::Spectrum (RatoProcessor& p) : proc (p)
{
    setMouseCursor (juce::MouseCursor::LeftRightResizeCursor);
    startTimerHz (60);
}

juce::Rectangle<float> Spectrum::plotArea() const
{
    auto area = getLocalBounds().toFloat().reduced (14.0f, 10.0f);
    area.removeFromBottom (12.0f);
    return area;
}

float Spectrum::xForHz (float hz) const
{
    const auto a = plotArea();
    return a.getX() + a.getWidth() * std::log (juce::jlimit (30.0f, 18000.0f, hz) / 30.0f) / std::log (18000.0f / 30.0f);
}

float Spectrum::hzForX (float x) const
{
    const auto a = plotArea();
    return 30.0f * std::pow (18000.0f / 30.0f, juce::jlimit (0.0f, 1.0f, (x - a.getX()) / a.getWidth()));
}

void Spectrum::setParam (const juce::String& pid, float normalised)
{
    if (auto* param = proc.apvts.getParameter (pid))
        param->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, normalised));
}

void Spectrum::mouseDown (const juce::MouseEvent& e)
{
    if (proc.apvts.getRawParameterValue (id::fltOn)->load() < 0.5f) return;
    dragging = true;
    for (auto* pid : { &id::fltCutoff, &id::fltReso })
        if (auto* param = proc.apvts.getParameter (*pid)) param->beginChangeGesture();
    dragStartReso = proc.apvts.getRawParameterValue (id::fltReso)->load();
    mouseDrag (e);
}

void Spectrum::mouseDrag (const juce::MouseEvent& e)
{
    if (! dragging) return;
    // cutoff follows the mouse; the analyser axis maps 1:1 to the cutoff knob's frequency
    const float hz = hzForX ((float) e.x);
    setParam (id::fltCutoff, std::log (hz / 20.0f) / std::log (1000.0f));
    setParam (id::fltReso, dragStartReso - (float) e.getDistanceFromDragStartY() / 120.0f);
    repaint();
}

void Spectrum::mouseUp (const juce::MouseEvent&)
{
    if (! dragging) return;   // the drag never started (filter off)
    dragging = false;
    for (auto* pid : { &id::fltCutoff, &id::fltReso })
        if (auto* param = proc.apvts.getParameter (*pid)) param->endChangeGesture();
}

void Spectrum::mouseDoubleClick (const juce::MouseEvent&)
{
    for (auto* pid : { &id::fltCutoff, &id::fltReso })
        if (auto* param = proc.apvts.getParameter (*pid))
        {
            param->beginChangeGesture();
            param->setValueNotifyingHost (param->getDefaultValue());
            param->endChangeGesture();
        }
}

void Spectrum::timerCallback()
{
    if (! active)
    {
        while (proc.pullScopeSamples (incoming.data(), (int) incoming.size()) > 0) {}   // keep the queue fresh
        repaint();   // filter curve still follows the knobs
        return;
    }

    // append new output samples to the analysis history
    for (;;)
    {
        const int n = proc.pullScopeSamples (incoming.data(), (int) incoming.size());
        if (n <= 0) break;
        if (n >= fftSize)
            std::copy (incoming.begin() + (n - fftSize), incoming.begin() + n, history.begin());
        else
        {
            std::move (history.begin() + n, history.end(), history.begin());
            std::copy (incoming.begin(), incoming.begin() + n, history.end() - n);
        }
    }

    std::fill (fftData.begin(), fftData.end(), 0.0f);
    std::copy (history.begin(), history.end(), fftData.begin());
    window.multiplyWithWindowingTable (fftData.data(), (size_t) fftSize);
    fft.performFrequencyOnlyForwardTransform (fftData.data());

    const float sr = (float) juce::jmax (8000.0, proc.getScopeSampleRate());
    const float binHz = sr / (float) fftSize;
    const float norm = 4.0f / (float) fftSize;        // full-scale sine -> about 0 dB with a Hann window
    bool changed = false;

    for (int b = 0; b < numBars; ++b)
    {
        const float f0 = 30.0f * std::pow (18000.0f / 30.0f, (float) b / (float) numBars);
        const float f1 = 30.0f * std::pow (18000.0f / 30.0f, (float) (b + 1) / (float) numBars);
        const int lo = juce::jlimit (1, fftSize / 2 - 1, (int) (f0 / binHz));
        const int hi = juce::jlimit (lo, fftSize / 2 - 1, (int) (f1 / binHz));
        float mag = 0.0f;
        for (int k = lo; k <= hi; ++k)
            mag = juce::jmax (mag, fftData[(size_t) k]);

        // gentle tilt so highs read like a mixing analyser (+3 dB per octave)
        const float tilt = 3.0f * std::log2 (juce::jmax (30.0f, 0.5f * (f0 + f1)) / 1000.0f);
        const float db = juce::Decibels::gainToDecibels (mag * norm, -100.0f) + tilt;
        const float target = juce::jlimit (0.0f, 1.0f, (db + 60.0f) / 54.0f);   // -60 dB floor, top at -6 dB

        auto& level = levels[(size_t) b];
        const float next = target > level ? level + (target - level) * 0.6f : juce::jmax (target, level - 0.025f);
        if (std::abs (next - level) > 0.0005f) changed = true;
        level = next;

        auto& peak = peaks[(size_t) b];
        if (level >= peak) { peak = level; peakHold[(size_t) b] = 30; }
        else if (peakHold[(size_t) b] > 0) --peakHold[(size_t) b];
        else peak = juce::jmax (level, peak - 0.012f);
        if (peak > 0.001f) changed = true;
    }

    juce::ignoreUnused (changed);
    repaint();
}

void Spectrum::setActive (bool shouldBeActive)
{
    active = shouldBeActive;
    if (! active) { levels.fill (0.0f); peaks.fill (0.0f); history.fill (0.0f); }
    repaint();
}

void Spectrum::paint (juce::Graphics& g)
{
    const auto area = plotArea();
    auto xFor = [this] (float hz) { return xForHz (hz); };
    g.setFont (uiFont (9.0f));
    for (auto [hz, label] : { std::pair<float, const char*> { 100.0f, "100" }, { 1000.0f, "1k" }, { 10000.0f, "10k" } })
    {
        const float x = xFor (hz);
        g.setColour (colour::border);
        g.drawVerticalLine ((int) x, area.getY(), area.getBottom());
        g.setColour (colour::dim);
        g.drawText (label, juce::Rectangle<float> (x - 20.0f, area.getBottom() + 1.0f, 40.0f, 11.0f), juce::Justification::centred);
    }

    const float slot = area.getWidth() / (float) numBars;
    const float barW = juce::jmax (1.0f, slot - 2.0f);
    const juce::ColourGradient grad (colour::red.brighter (0.15f), area.getX(), area.getY(),
                                     colour::red.darker (0.9f), area.getX(), area.getBottom(), false);

    if (! active)
    {
        g.setColour (colour::dim);
        drawTrackedCentred (g, "ANALYZER OFF", uiFont (11.0f).withExtraKerningFactor (0.3f), area);
    }

    for (int b = 0; active && b < numBars; ++b)
    {
        const float x = area.getX() + (float) b * slot + 1.0f;
        const float h = levels[(size_t) b] * area.getHeight();
        if (h > 0.5f)
        {
            g.setGradientFill (grad);
            g.fillRoundedRectangle (x, area.getBottom() - h, barW, h, 1.5f);
        }
        const float p = peaks[(size_t) b];
        if (p > 0.12f)   // no peak caps on the noise floor
        {
            g.setColour (colour::white.withAlpha (0.85f));
            g.fillRect (x, area.getBottom() - p * area.getHeight() - 2.0f, barW, 1.5f);
        }
    }

    if (proc.apvts.getRawParameterValue (id::fltOn)->load() < 0.5f)
    {
        g.setColour (colour::dim);
        g.setFont (uiFont (10.0f, true));
        g.drawText ("FILTER OFF", juce::Rectangle<float> (area.getRight() - 90.0f, area.getY(), 90.0f, 14.0f), juce::Justification::centredRight);
        return;
    }

    // ---- filter curve overlay: shows exactly what the Cutoff / Reso knobs do ----
    auto value = [this] (const juce::String& pid) { return proc.apvts.getRawParameterValue (pid)->load(); };
    const int mode = (int) value (id::fltMode);
    const float fc = cutoffHz (value (id::fltCutoff));
    const float reso = value (id::fltReso);

    juce::Path curve;
    const int points = 160;
    for (int i = 0; i <= points; ++i)
    {
        const float x = area.getX() + area.getWidth() * (float) i / (float) points;
        const float f = hzForX (x);
        const float mag = filterMagnitude (mode, f, fc, reso);
        const float db = juce::jlimit (-48.0f, 18.0f, juce::Decibels::gainToDecibels (mag, -100.0f));
        const float y = area.getY() + area.getHeight() * (1.0f - (db + 48.0f) / 66.0f);
        if (i == 0) curve.startNewSubPath (x, y); else curve.lineTo (x, y);
    }

    juce::Path fill (curve);
    fill.lineTo (area.getRight(), area.getBottom());
    fill.lineTo (area.getX(), area.getBottom());
    fill.closeSubPath();
    g.setColour (colour::white.withAlpha (0.05f));
    g.fillPath (fill);
    g.setColour (colour::white.withAlpha (dragging || isMouseOver() ? 0.95f : 0.7f));
    g.strokePath (curve, juce::PathStrokeType (1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // cutoff handle + readout
    const float cx = xForHz (fc);
    g.setColour (colour::red.withAlpha (0.5f));
    g.drawVerticalLine ((int) cx, area.getY(), area.getBottom());
    const float cy = juce::jlimit (area.getY() + 5.0f, area.getBottom() - 5.0f, area.getY() + area.getHeight() * (1.0f - 48.0f / 66.0f));
    g.setColour (colour::red);
    g.fillEllipse (cx - 5.0f, cy - 5.0f, 10.0f, 10.0f);
    g.setColour (colour::white);
    g.drawEllipse (cx - 5.0f, cy - 5.0f, 10.0f, 10.0f, 1.2f);

    const auto hzText = fc < 1000.0f ? juce::String (juce::roundToInt (fc)) + " Hz" : juce::String (fc / 1000.0f, 1) + " kHz";
    g.setFont (uiFont (11.0f, true));
    const float tx = cx > area.getRight() - 70.0f ? cx - 66.0f : cx + 8.0f;
    g.drawText ("CUTOFF  " + hzText, juce::Rectangle<float> (tx, area.getY(), 120.0f, 14.0f),
                cx > area.getRight() - 70.0f ? juce::Justification::centredRight : juce::Justification::centredLeft);
}

// ============================================================== preset bar

void StarButton::paintButton (juce::Graphics& g, bool over, bool)
{
    const auto r = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (colour::bg);
    g.fillRoundedRectangle (r, 5.0f);
    g.setColour (over ? colour::dim : colour::ring);
    g.drawRoundedRectangle (r, 5.0f, 1.0f);

    juce::Path star;
    star.addStar (r.getCentre(), 5, 3.4f, 8.0f, 0.0f);
    if (getToggleState())
    {
        g.setColour (colour::red);
        g.fillPath (star);
    }
    else
    {
        g.setColour (over ? colour::white : colour::dim);
        g.strokePath (star, juce::PathStrokeType (1.2f, juce::PathStrokeType::curved));
    }
}

PresetBar::PresetBar (RatoProcessor& p) : proc (p)
{
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    refresh();
}

void PresetBar::refresh()
{
    auto& pm = proc.presets;
    const auto name = pm.getCurrentName();
    const juce::String dot (juce::CharPointer_UTF8 ("  \xc2\xb7  "));
    juce::String info;

    switch (pm.getCurrentSource())
    {
        case PresetManager::Source::System:
            info << "SYSTEM" << dot << pm.getCurrentCategory().toUpperCase() << "  -  ";
            if (pm.isDemoMode())
                info << "DEMO " << juce::String (pm.getDemoPresets().indexOf (pm.getCurrentIndex()) + 1).paddedLeft ('0', 2)
                     << " / " << pm.getDemoPresets().size();
            else
                info << juce::String (pm.getCurrentIndex() + 1).paddedLeft ('0', 3) << " / " << pm.getNumPresets();
            break;
        case PresetManager::Source::Expansion:
            info << pm.getCurrentPack().toUpperCase();
            if (pm.getCurrentCategory().isNotEmpty()) info << dot << pm.getCurrentCategory().toUpperCase();
            break;
        case PresetManager::Source::User:
            info << "USER";
            if (pm.getCurrentCategory().isNotEmpty()) info << dot << pm.getCurrentCategory().toUpperCase();
            break;
    }

    if (name != shownName || info != shownInfo)
    {
        shownName = name;
        shownInfo = info;
        repaint();
    }
}

void PresetBar::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (juce::Colour (0xff121212));
    g.fillRoundedRectangle (r, 8.0f);
    g.setColour (isMouseOver (true) ? colour::ring : colour::border);
    g.drawRoundedRectangle (r, 8.0f, 1.0f);

    const float cy = r.getCentreY();
    juce::Path left, right;
    left.addTriangle (18.0f, cy, 27.0f, cy - 7.0f, 27.0f, cy + 7.0f);
    right.addTriangle (r.getRight() - 18.0f, cy, r.getRight() - 27.0f, cy - 7.0f, r.getRight() - 27.0f, cy + 7.0f);
    g.setColour (colour::red);
    g.fillPath (left);
    g.fillPath (right);

    auto text = getLocalBounds().reduced (40, 5);
    g.setColour (colour::dim);
    drawTrackedCentred (g, shownInfo, uiFont (10.0f).withExtraKerningFactor (0.15f),
                        text.removeFromTop (text.getHeight() / 2 - 2).toFloat().withTrimmedTop (4.0f));
    g.setColour (colour::white);
    g.setFont (uiFont (17.0f, true));
    g.drawFittedText (shownName, text, juce::Justification::centredTop, 1);
}

void PresetBar::mouseUp (const juce::MouseEvent& e)
{
    if (e.x < 40)                       proc.presets.previous();
    else if (e.x > getWidth() - 40)     proc.presets.next();
    else if (e.mods.isPopupMenu() || onBrowseRequested == nullptr) showMenu();
    else                                onBrowseRequested();
    refresh();
}

void PresetBar::showMenu()
{
    auto& pm = proc.presets;
    const bool demo = pm.isDemoMode();
    auto files = std::make_shared<juce::Array<juce::File>>();   // menu id 10000 + n -> preset file
    juce::PopupMenu menu;

    if (demo)
    {
        menu.addSectionHeader ("DEMO  -  " + juce::String (pm.getDemoPresets().size()) + " of "
                               + juce::String (pm.getNumPresets()) + " presets");
        menu.addItem (20002, "Activate RATO to unlock all presets");
        menu.addSeparator();
    }

    // ---- System Presets > Category > Preset ----
    juce::PopupMenu system;
    for (const auto& category : pm.getCategories())
    {
        juce::PopupMenu sub;
        for (int i = 0; i < pm.getNumPresets(); ++i)
            if (pm.getPreset (i).category == category)
                sub.addItem (i + 1, pm.getPreset (i).name, pm.isAvailable (i),
                             pm.getCurrentSource() == PresetManager::Source::System && i == pm.getCurrentIndex());
        system.addSubMenu (category, sub);
    }
    menu.addSubMenu ("System Presets", system);

    // folders become sub-menus, .ratopreset files become items
    std::function<void (juce::PopupMenu&, const juce::File&, int)> addFolder;
    addFolder = [&] (juce::PopupMenu& target, const juce::File& dir, int depth)
    {
        auto subDirs = dir.findChildFiles (juce::File::findDirectories, false);
        subDirs.sort();
        for (const auto& d : subDirs)
        {
            if (depth > 3) break;
            juce::PopupMenu sub;
            addFolder (sub, d, depth + 1);
            if (sub.getNumItems() > 0)
                target.addSubMenu (d.getFileName(), sub, ! demo);
        }
        auto presetFiles = dir.findChildFiles (juce::File::findFiles, false, "*.ratopreset");
        presetFiles.sort();
        for (const auto& f : presetFiles)
        {
            files->add (f);
            target.addItem (10000 + files->size() - 1, f.getFileNameWithoutExtension(), ! demo, pm.getCurrentFile() == f);
        }
    };

    // ---- Expansions > Pack > Category > Preset ----
    juce::PopupMenu expansions;
    for (const auto& root : PresetManager::getExpansionRoots())
    {
        auto packs = root.findChildFiles (juce::File::findDirectories, false);
        packs.sort();
        for (const auto& pack : packs)
        {
            juce::PopupMenu packMenu;
            addFolder (packMenu, pack, 1);
            if (packMenu.getNumItems() > 0)
                expansions.addSubMenu (pack.getFileName(), packMenu, ! demo);
        }
    }
    if (expansions.getNumItems() == 0)
        expansions.addItem (20010, "No expansions installed yet", false);
    menu.addSubMenu ("Expansions", expansions);

    // ---- User Presets > [Folder] > Preset ----
    juce::PopupMenu user;
    addFolder (user, PresetManager::getUserPresetFolder(), 1);
    addFolder (user, PresetManager::getLegacyUserFolder(), 1);
    if (user.getNumItems() == 0)
        user.addItem (20011, demo ? "Saving presets is part of the full version" : "No user presets yet - use Save", false);
    menu.addSubMenu ("User Presets", user);

    menu.addSeparator();
    menu.addItem (20001, "Open RATO presets folder");

    menu.setLookAndFeel (&getLookAndFeel());
    juce::Component::SafePointer<PresetBar> safe (this);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this),
                        [safe, files] (int result)
    {
        if (safe == nullptr || result == 0) return;
        auto& presets = safe->proc.presets;

        if (result == 20002)
        {
            if (safe->onActivateRequested) safe->onActivateRequested();
            return;
        }
        if (result == 20001)
        {
            PresetManager::createLibraryFolders();
            PresetManager::getLibraryFolder().revealToUser();
        }
        else if (result >= 10000 && result - 10000 < files->size())
            presets.loadUserPreset ((*files)[result - 10000]);
        else if (result < 10000)
            presets.loadPreset (result - 1);

        safe->refresh();
    });
}

// ============================================================== main content

Content::Content (RatoProcessor& p)
    : proc (p), apvts (p.apvts), presetBar (p),
      master (apvts, id::master, "Master"),
      spectrum (p),
      analyserCutoff (apvts, id::fltCutoff, "Cutoff"),
      filterDisplay (apvts, Display::Kind::Filter),
      envDisplay (apvts, Display::Kind::Envelope),
      lfoDisplay (apvts, Display::Kind::Lfo),
      cutoff (apvts, id::fltCutoff, "Cutoff"), reso (apvts, id::fltReso, "Reso"),
      drive (apvts, id::fltDrive, "Drive"), fenv (apvts, id::fltEnv, "Env"),
      attack (apvts, id::attack, "Attack", true), decay (apvts, id::decay, "Decay", true),
      sustain (apvts, id::sustain, "Sustain", true), release (apvts, id::release, "Release", true),
      lfoRate (apvts, id::lfoRate, "Rate"), lfoAmount (apvts, id::lfoAmount, "Amount", true),
      uniVoices (apvts, id::uniVoices, "Voices"), uniDetune (apvts, id::uniDetune, "Detune", true),
      uniWidth (apvts, id::uniWidth, "Width"),
      glide (apvts, id::glide, "Glide"), arpOctaves (apvts, id::arpOctaves, "Octaves", true),
      velAmp (apvts, id::velAmp, "Vel > Amp"), velCutoff (apvts, id::velCutoff, "Vel > Cut", true),
      keytrack (apvts, id::fltKeytrack, "Keytrack"),
      pitchEnvAmt (apvts, id::pitchEnvAmt, "Pitch Env"), pitchEnvDecay (apvts, id::pitchEnvDecay, "P. Decay", true),
      reverb (apvts, id::fxReverb, "Reverb"), size (apvts, id::fxSize, "Size", true),
      delay (apvts, id::fxDelay, "Delay"), chorusKnob (apvts, id::fxChorus, "Chorus", true),
      dist (apvts, id::fxDist, "Distort"), lowCut (apvts, id::fxLowCut, "Low Cut", true),
      mix (apvts, id::fxMix, "Mix"), monoBass (apvts, id::monoBass, "Mono Lo", true),
      env2Display (apvts, Display::Kind::Envelope, 2), env3Display (apvts, Display::Kind::Envelope, 3),
      lfo1ModDisplay (apvts, Display::Kind::Lfo, 1), lfo2Display (apvts, Display::Kind::Lfo, 2),
      env2A (apvts, id::env2Attack, "Attack"), env2D (apvts, id::env2Decay, "Decay"),
      env2S (apvts, id::env2Sustain, "Sustain"), env2R (apvts, id::env2Release, "Release"),
      env3A (apvts, id::env3Attack, "Attack", true), env3D (apvts, id::env3Decay, "Decay", true),
      env3S (apvts, id::env3Sustain, "Sustain", true), env3R (apvts, id::env3Release, "Release", true),
      lfo1RateM (apvts, id::lfoRate, "Rate"), lfo1AmountM (apvts, id::lfoAmount, "Amount", true),
      lfo2RateK (apvts, id::lfo2Rate, "Rate", true),
      keyboard (p.keyboardState, juce::MidiKeyboardComponent::horizontalKeyboard),
      browser (p),
      activation (*p.license)
{
    addAndMakeVisible (presetBar);
    addAndMakeVisible (spectrum);
    addAndMakeVisible (analyserCutoff);
    addAndMakeVisible (analyserSwitch);
    {
        analyserSwitch.setOn (apvts.getRawParameterValue (id::fltOn)->load() > 0.5f, false);
        analyserSwitch.onChange = [this] (bool isOn)
        {
            // OFF = the filter is bypassed, as if it were not used at all; ON restores the preset's cutoff
            if (auto* param = apvts.getParameter (id::fltOn))
            {
                param->beginChangeGesture();
                param->setValueNotifyingHost (isOn ? 1.0f : 0.0f);
                param->endChangeGesture();
            }
        };
    }
    addAndMakeVisible (activateButton);
    activateButton.onClick = [this] { activation.show(); };
    presetBar.onActivateRequested = [this] { activation.show(); };
    addAndMakeVisible (browseButton);
    addAndMakeVisible (saveButton);
    addAndMakeVisible (master);
    browseButton.onClick = [this] { browser.show(); };
    presetBar.onBrowseRequested = [this] { browser.show(); };
    browser.onPresetLoaded = [this] { presetBar.refresh(); };
    browser.onActivateRequested = [this] { activation.show ("Activate RATO to unlock every preset."); };
    saveButton.onClick = [this] { savePreset(); };

    // ---- macros ----
    for (int i = 0; i < numMacros; ++i)
    {
        macros[(size_t) i] = std::make_unique<Knob> (apvts, id::macro (i), "Macro " + juce::String (i + 1), (i % 2) == 1);
        macros[(size_t) i]->slider.addMouseListener (this, false);
        addAndMakeVisible (*macros[(size_t) i]);
    }

    // ---- toolbar ----
    for (auto* b : { &undoButton, &redoButton, &aButton, &bButton, &copyButton, &randomButton })
    {
        b->setClickingTogglesState (false);
        addAndMakeVisible (b);
    }
    addAndMakeVisible (starButton);
    undoButton.setTooltip ("Undo the last change");
    redoButton.setTooltip ("Redo");
    aButton.setTooltip ("Compare: sound A");
    bButton.setTooltip ("Compare: sound B (starts as a copy of A)");
    copyButton.setTooltip ("Copy the sound you hear now into the other slot");
    randomButton.setTooltip ("Random preset from the same category  (Shift-click: from any category)");
    starButton.setTooltip ("Add this preset to your favourites");
    undoButton.onClick = [this] { proc.undoManager.undo(); };
    redoButton.onClick = [this] { proc.undoManager.redo(); };
    aButton.onClick = [this] { proc.selectAB (0); presetBar.refresh(); };
    bButton.onClick = [this] { proc.selectAB (1); presetBar.refresh(); };
    copyButton.onClick = [this] { proc.copyToOtherSlot(); };
    randomButton.onClick = [this]
    {
        proc.undoManager.beginNewTransaction();
        proc.presets.loadRandom (juce::ModifierKeys::currentModifiers.isShiftDown());
        presetBar.refresh();
    };
    starButton.onClick = [this] { proc.presets.toggleFavourite (proc.presets.getCurrentKey()); };

    for (int i = 0; i < numOscillators; ++i)
    {
        auto& o = oscs[(size_t) i];
        const bool white = (i % 2) == 1;
        o.wave = std::make_unique<juce::ComboBox>();
        o.wave->addItemList (waveNames, 1);
        o.waveAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (apvts, id::osc (i, "wave"), *o.wave);
        o.display = std::make_unique<Display> (apvts, Display::Kind::Oscillator, i);
        o.pitch = std::make_unique<Knob> (apvts, id::osc (i, "pitch"), "Pitch", white);
        o.fine  = std::make_unique<Knob> (apvts, id::osc (i, "fine"),  "Fine",  ! white);
        o.shape = std::make_unique<Knob> (apvts, id::osc (i, "shape"), "Shape", white);
        o.level = std::make_unique<Knob> (apvts, id::osc (i, "level"), "Level", ! white);
        o.pitch->slider.getProperties().set ("bipolar", true);
        o.fine->slider.getProperties().set ("bipolar", true);
        for (juce::Component* c : { (juce::Component*) o.wave.get(), (juce::Component*) o.display.get(),
                                    (juce::Component*) o.pitch.get(), (juce::Component*) o.fine.get(),
                                    (juce::Component*) o.shape.get(), (juce::Component*) o.level.get() })
            addAndMakeVisible (c);
    }

    const char* shortNames[] = { "LP24", "HP", "BP", "LAD", "VOX" };
    for (int i = 0; i < (int) filterButtons.size(); ++i)
    {
        auto& b = filterButtons[(size_t) i];
        b.setButtonText (shortNames[i]);
        b.setTooltip (filterModes[i]);
        b.setClickingTogglesState (false);
        b.onClick = [this, i]
        {
            if (auto* param = apvts.getParameter (id::fltMode))
                param->setValueNotifyingHost (param->convertTo0to1 ((float) i));
        };
        addAndMakeVisible (b);
    }

    lfoTarget.addItemList (lfoTargets, 1);
    lfoTargetAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (apvts, id::lfoTarget, lfoTarget);
    arpRate.addItemList (arpRates, 1);
    arpRateAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (apvts, id::arpRate, arpRate);
    monoAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (apvts, id::mono, monoButton);
    arpAttachment  = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (apvts, id::arpOn, arpButton);

    for (juce::Component* c : std::initializer_list<juce::Component*> {
             &filterDisplay, &envDisplay, &lfoDisplay, &cutoff, &reso, &drive, &fenv, &keytrack,
             &attack, &decay, &sustain, &release, &lfoRate, &lfoAmount, &lfoTarget,
             &uniVoices, &uniDetune, &uniWidth, &monoButton, &glide, &arpButton, &arpRate, &arpOctaves,
             &velAmp, &velCutoff, &pitchEnvAmt, &pitchEnvDecay, &reverb, &size, &delay, &chorusKnob, &dist, &lowCut, &mix, &monoBass, &keyboard })
        addAndMakeVisible (c);

    keyboard.setColour (juce::MidiKeyboardComponent::whiteNoteColourId, colour::white);
    keyboard.setColour (juce::MidiKeyboardComponent::blackNoteColourId, colour::bg);
    keyboard.setColour (juce::MidiKeyboardComponent::keySeparatorLineColourId, juce::Colour (0xff9a9a9a));
    keyboard.setColour (juce::MidiKeyboardComponent::keyDownOverlayColourId, colour::red);
    keyboard.setColour (juce::MidiKeyboardComponent::mouseOverKeyOverlayColourId, colour::red.withAlpha (0.35f));
    keyboard.setColour (juce::MidiKeyboardComponent::shadowColourId, juce::Colours::transparentBlack);
    keyboard.setColour (juce::MidiKeyboardComponent::upDownButtonBackgroundColourId, colour::panel);
    keyboard.setColour (juce::MidiKeyboardComponent::upDownButtonArrowColourId, colour::red);
    keyboard.setWantsKeyboardFocus (false);
    keyboard.setAvailableRange (36, 96);   // 5 octaves, the useful playing range
    keyboard.setOctaveForMiddleC (5);   // same note names as FL Studio (middle C = C5)

    setSize (baseWidth, baseHeight);
    // ---------------- MOD page ----------------
    auto combo = [this] (juce::ComboBox& box, const juce::StringArray& items, const juce::String& pid)
    {
        box.addItemList (items, 1);
        comboAttachments.push_back (std::make_unique<ComboAttachment> (apvts, pid, box));
    };
    for (auto* b : { &lfo1Retrig, &lfo2Retrig })
    {
        b->setClickingTogglesState (true);
        b->setTooltip ("On: the LFO restarts with every note.  Off: one free-running LFO for all notes (smooth movement across arps and chords).");
        addAndMakeVisible (b);
    }
    lfo1RetrigAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (apvts, id::lfoRetrig, lfo1Retrig);
    lfo2RetrigAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (apvts, id::lfo2Retrig, lfo2Retrig);
    combo (lfo1Shape, lfoShapes, id::lfoShape);
    combo (lfo1Sync, lfoSyncs, id::lfoSync);
    combo (lfo1TargetM, lfoTargets, id::lfoTarget);
    combo (lfo2Shape, lfoShapes, id::lfo2Shape);
    combo (lfo2Sync, lfoSyncs, id::lfo2Sync);

    for (int i = 0; i < numModSlots; ++i)
    {
        auto& slot = modSlots[(size_t) i];
        slot.source.addItemList (modSources, 1);
        slot.target.addItemList (modTargets, 1);
        slot.sourceAttachment = std::make_unique<ComboAttachment> (apvts, id::modSrc (i), slot.source);
        slot.targetAttachment = std::make_unique<ComboAttachment> (apvts, id::modDst (i), slot.target);
        slot.amount.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        slot.amount.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        slot.amount.getProperties().set ("bipolar", true);
        slot.amount.setDoubleClickReturnValue (true, 0.0);
        slot.amount.setPopupDisplayEnabled (true, true, this, 800);
        slot.amountAttachment = std::make_unique<SliderAttachment> (apvts, id::modAmt (i), slot.amount);
        modPageComponents.insert (modPageComponents.end(), { &slot.source, &slot.target, &slot.amount });
    }
    modPageComponents.insert (modPageComponents.end(), {
        &env2Display, &env3Display, &lfo1ModDisplay, &lfo2Display, &env2A, &env2D, &env2S, &env2R,
        &env3A, &env3D, &env3S, &env3R, &lfo1RateM, &lfo1AmountM, &lfo2RateK,
        &lfo1Shape, &lfo1Sync, &lfo1TargetM, &lfo2Shape, &lfo2Sync, &lfo1Retrig, &lfo2Retrig });
    for (auto* c : modPageComponents) addChildComponent (c);

    synthPage = { &filterDisplay, &envDisplay, &lfoDisplay, &filterButtons[0], &filterButtons[1], &filterButtons[2], &filterButtons[3], &filterButtons[4],
                  &cutoff, &reso, &drive, &fenv, &keytrack, &attack, &decay, &sustain, &release, &lfoRate, &lfoAmount,
                  &lfoTarget, &uniVoices, &uniDetune, &uniWidth, &monoButton, &arpButton, &arpRate, &glide, &arpOctaves,
                  &pitchEnvAmt, &pitchEnvDecay, &velAmp, &velCutoff, &reverb, &size, &delay, &chorusKnob, &dist, &lowCut, &mix, &monoBass };

    for (auto* tab : { &synthTab, &modTab })
    {
        tab->setClickingTogglesState (false);
        addAndMakeVisible (tab);
    }
    synthTab.onClick = [this] { setPage (false); };
    modTab.onClick = [this] { setPage (true); };
    setPage (false);

    addChildComponent (browser);
    addChildComponent (activation);
    proc.license->recheckIfDue();
    startTimerHz (30);
}

void Content::timerCallback()
{
    const bool filterOn = apvts.getRawParameterValue (id::fltOn)->load() > 0.5f;
    if (analyserSwitch.isOn() != filterOn) analyserSwitch.setOn (filterOn, true);
    for (juce::Component* c : std::initializer_list<juce::Component*> { &analyserCutoff, &cutoff, &reso, &drive, &fenv, &keytrack,
                                                                         &filterButtons[0], &filterButtons[1], &filterButtons[2], &filterButtons[3], &filterButtons[4] })
        c->setEnabled (filterOn);
    filterDisplay.setAlpha (filterOn ? 1.0f : 0.35f);

    const bool licensed = proc.license->isActivated();
    activateButton.setButtonText (licensed ? "ACTIVATED" : "ACTIVATE");
    activateButton.setToggleState (! licensed, juce::dontSendNotification);   // red while in demo

    presetBar.refresh();

    // a new undo step whenever no mouse button is held (a knob drag is one step, a preset change another)
    if (! juce::ModifierKeys::currentModifiers.isAnyMouseButtonDown())
        proc.undoManager.beginNewTransaction();
    undoButton.setEnabled (proc.undoManager.canUndo());
    redoButton.setEnabled (proc.undoManager.canRedo());
    aButton.setToggleState (proc.getABSlot() == 0, juce::dontSendNotification);
    bButton.setToggleState (proc.getABSlot() == 1, juce::dontSendNotification);
    copyButton.setButtonText (proc.getABSlot() == 0 ? "A > B" : "B > A");
    starButton.setToggleState (proc.presets.isFavourite (proc.presets.getCurrentKey()), juce::dontSendNotification);
    for (int i = 0; i < numMacros; ++i)
    {
        const auto tip = macroAssignments (i);
        macros[(size_t) i]->slider.setTooltip (tip.isEmpty() ? "Right-click to assign Macro " + juce::String (i + 1) + " to a parameter"
                                                              : "Macro " + juce::String (i + 1) + "  >  " + tip + "   (right-click to change)");
    }

    const int mode = (int) apvts.getRawParameterValue (id::fltMode)->load();
    for (int i = 0; i < (int) filterButtons.size(); ++i)
        filterButtons[(size_t) i].setToggleState (i == mode, juce::dontSendNotification);

    const bool arpOn = apvts.getRawParameterValue (id::arpOn)->load() > 0.5f;
    arpRate.setEnabled (arpOn);
    arpOctaves.setEnabled (arpOn);
    glide.setEnabled (apvts.getRawParameterValue (id::mono)->load() > 0.5f);

    for (auto& o : oscs) o.display->repaint();
    filterDisplay.repaint();
    envDisplay.repaint();
    lfoDisplay.repaint();
}

void Content::setPage (bool showModPage)
{
    modPage = showModPage;
    for (auto* c : synthPage) c->setVisible (! modPage);
    for (auto* c : modPageComponents) c->setVisible (modPage);
    synthTab.setToggleState (! modPage, juce::dontSendNotification);
    modTab.setToggleState (modPage, juce::dontSendNotification);
    repaint();
}

juce::String Content::macroAssignments (int macroIndex) const
{
    juce::StringArray names;
    for (int s = 0; s < numModSlots; ++s)
        if ((int) apvts.getRawParameterValue (id::modSrc (s))->load() == SrcMacro1 + macroIndex)
        {
            const int dst = (int) apvts.getRawParameterValue (id::modDst (s))->load();
            if (dst > 0) names.addIfNotAlreadyThere (modTargets[dst]);
        }
    return names.joinIntoString (", ");
}

void Content::mouseDown (const juce::MouseEvent& e)
{
    if (! e.mods.isPopupMenu()) return;
    for (int i = 0; i < numMacros; ++i)
        if (e.eventComponent == &macros[(size_t) i]->slider)
            showMacroMenu (i);
}

// Right-click on a macro: route it to a target through a free mod matrix slot.
void Content::showMacroMenu (int macroIndex)
{
    const int src = SrcMacro1 + macroIndex;
    auto slotFor = [this, src] (int dst)
    {
        for (int s = 0; s < numModSlots; ++s)
            if ((int) apvts.getRawParameterValue (id::modSrc (s))->load() == src
                && (int) apvts.getRawParameterValue (id::modDst (s))->load() == dst)
                return s;
        return -1;
    };
    int freeSlots = 0;
    for (int s = 0; s < numModSlots; ++s)
        if ((int) apvts.getRawParameterValue (id::modSrc (s))->load() == SrcNone) ++freeSlots;

    juce::PopupMenu menu;
    menu.addSectionHeader ("MACRO " + juce::String (macroIndex + 1) + "  >  ASSIGN TO");
    for (int dst = 1; dst < NumTargets; ++dst)
    {
        const bool assigned = slotFor (dst) >= 0;
        menu.addItem (dst, modTargets[dst], assigned || freeSlots > 0, assigned);
    }
    menu.addSeparator();
    menu.addItem (1000, "Clear Macro " + juce::String (macroIndex + 1) + " assignments", macroAssignments (macroIndex).isNotEmpty());
    if (freeSlots == 0) menu.addItem (1001, "Mod matrix is full - free a slot on the MOD page", false);

    auto setParam = [this] (const juce::String& pid, float value)
    {
        if (auto* param = apvts.getParameter (pid))
            param->setValueNotifyingHost (param->convertTo0to1 (value));
    };
    menu.setLookAndFeel (&getLookAndFeel());
    juce::Component::SafePointer<Content> safe (this);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (macros[(size_t) macroIndex].get()),
                        [safe, src, slotFor, setParam] (int result)
    {
        if (safe == nullptr || result == 0) return;
        safe->proc.undoManager.beginNewTransaction();
        if (result == 1000)
        {
            for (int s = 0; s < numModSlots; ++s)
                if ((int) safe->apvts.getRawParameterValue (id::modSrc (s))->load() == src)
                {
                    setParam (id::modSrc (s), 0.0f);
                    setParam (id::modDst (s), 0.0f);
                    setParam (id::modAmt (s), 0.0f);
                }
            return;
        }
        if (const int existing = slotFor (result); existing >= 0)
        {
            // already assigned: selecting it again removes it
            setParam (id::modSrc (existing), 0.0f);
            setParam (id::modDst (existing), 0.0f);
            setParam (id::modAmt (existing), 0.0f);
            return;
        }
        for (int s = 0; s < numModSlots; ++s)
            if ((int) safe->apvts.getRawParameterValue (id::modSrc (s))->load() == SrcNone)
            {
                setParam (id::modSrc (s), (float) src);
                setParam (id::modDst (s), (float) result);
                setParam (id::modAmt (s), 0.5f);
                return;
            }
    });
}

void Content::savePreset()
{
    if (proc.presets.isDemoMode())
    {
        activation.show ("Saving your own presets is part of the full version.");
        return;
    }

    PresetManager::createLibraryFolders();
    auto folder = PresetManager::getUserPresetFolder();
    chooser = std::make_unique<juce::FileChooser> ("Save RATO preset",
                                                   folder.getChildFile (proc.presets.getCurrentName() + ".ratopreset"),
                                                   "*.ratopreset");
    juce::Component::SafePointer<Content> safe (this);
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                              | juce::FileBrowserComponent::warnAboutOverwriting,
                          [safe] (const juce::FileChooser& fc)
    {
        if (safe == nullptr) return;
        auto file = fc.getResult();
        if (file == juce::File()) return;
        safe->proc.presets.saveUserPreset (file.withFileExtension ("ratopreset"));
        safe->presetBar.refresh();
    });
}

void Content::panel (juce::Graphics& g, juce::Rectangle<int> r, const juce::String& title) const
{
    g.setColour (colour::panel);
    g.fillRoundedRectangle (r.toFloat(), 8.0f);
    g.setColour (colour::border);
    g.drawRoundedRectangle (r.toFloat().reduced (0.5f), 8.0f, 1.0f);
    g.setColour (colour::red);
    g.setFont (uiFont (13.0f, true).withExtraKerningFactor (0.08f));
    g.drawText (title, r.getX() + 14, r.getY() + 8, 160, 18, juce::Justification::centredLeft);
}

void Content::paint (juce::Graphics& g)
{
    g.fillAll (colour::bg);

    // header
    {
        juce::Graphics::ScopedSaveState s (g);
        g.addTransform (juce::AffineTransform::rotation (-0.07f, 100.0f, 40.0f));
        g.setColour (colour::red);
        g.setFont (scriptFont (52.0f));
        g.drawText ("Rato", 26, 0, 170, 74, juce::Justification::centredLeft);
    }

    g.setColour (colour::border);
    g.drawHorizontalLine (78, 16.0f, (float) getWidth() - 16.0f);

    // analyser panel with its cutoff knob and on/off switch on the right
    panel (g, spectrumBounds, {});
    g.setColour (colour::border);
    g.drawVerticalLine (analyserControls.getX(), (float) spectrumBounds.getY() + 10.0f, (float) spectrumBounds.getBottom() - 10.0f);
    g.setColour (colour::dim);
    drawTrackedCentred (g, "FILTER", uiFont (9.0f).withExtraKerningFactor (0.25f),
                        juce::Rectangle<float> ((float) analyserControls.getX() + 8.0f, (float) analyserSwitch.getY(),
                                                (float) (analyserSwitch.getX() - analyserControls.getX() - 12), (float) analyserSwitch.getHeight()));

    // macros + toolbar
    panel (g, macroBounds, {});
    panel (g, toolBounds, {});
    g.setColour (colour::red);
    g.setFont (uiFont (13.0f, true).withExtraKerningFactor (0.08f));
    g.drawText ("MACROS", macroBounds.getX() + 14, macroBounds.getY(), 80, macroBounds.getHeight(), juce::Justification::centredLeft);
    g.setColour (colour::border);
    for (auto* c : std::initializer_list<juce::Component*> { &undoButton, &aButton, &starButton })
        g.drawVerticalLine (c->getX() - 11, (float) toolBounds.getY() + 16.0f, (float) toolBounds.getBottom() - 16.0f);

    for (int i = 0; i < numOscillators; ++i)
        panel (g, oscBounds[(size_t) i], "OSC " + juce::String (i + 1));
    if (! modPage)
    {
        panel (g, filterBounds, "FILTER");
        panel (g, envBounds, "AMP ENVELOPE");
        panel (g, lfoBounds, "LFO");
        panel (g, uniBounds, "UNISON");
        panel (g, voiceBounds, "VOICE  /  ARP");
        panel (g, fxBounds, "FX");
    }
    else
    {
        panel (g, env2Bounds, "ENV 2  -  FILTER");
        panel (g, env3Bounds, "ENV 3  -  MOD");
        panel (g, lfo1Bounds, "LFO 1");
        panel (g, lfo2Bounds, "LFO 2");
        panel (g, matrixBounds, "MOD MATRIX");
        g.setFont (uiFont (10.0f));
        for (int i = 0; i < numModSlots; ++i)
        {
            const auto b = modSlots[(size_t) i].source.getBounds();
            g.setColour (colour::dim);
            g.drawText (juce::String (i + 1), b.getX() - 18, b.getY(), 14, b.getHeight(), juce::Justification::centredRight);
            g.setColour (colour::red);
            g.drawText (">", modSlots[(size_t) i].target.getX() - 12, b.getY(), 10, b.getHeight(), juce::Justification::centred);
        }
        g.setColour (colour::dim);
        g.drawText ("use in the matrix", lfo2Bounds.getX() + 14, lfo2Bounds.getBottom() - 70, lfo2Bounds.getWidth() - 100, 50,
                    juce::Justification::centredLeft);
    }

    // footer: "MADE BY" above the MAYFAR wordmark, both centred on the window
    const auto f = footerBounds.toFloat();
    const float madeByH = 8.0f, gapH = 9.0f, wordH = 17.0f;
    const float top = f.getCentreY() - (madeByH + gapH + wordH) * 0.5f;
    const float cx = (float) getWidth() * 0.5f;

    g.setColour (colour::dim);
    drawTrackedCentred (g, "MADE BY", uiFont (10.0f).withExtraKerningFactor (0.4f),
                        { cx - 100.0f, top, 200.0f, madeByH });

    auto word = wordmarkPath (brandFont (40.0f), 22.0f);
    const auto wb = word.getBounds();
    const float scale = wordH / wb.getHeight();
    word.applyTransform (juce::AffineTransform::translation (-wb.getCentreX(), -wb.getY())
                             .scaled (scale)
                             .translated (cx, top + madeByH + gapH));
    g.setColour (juce::Colour (0xffe6e6e6));
    g.fillPath (word);

   #ifdef JucePlugin_VersionString
    g.setColour (colour::dim.withAlpha (0.7f));
    g.setFont (uiFont (10.0f));
    g.drawText ("v" JucePlugin_VersionString, footerBounds.withTrimmedLeft (4), juce::Justification::centredLeft);
   #endif
}

void Content::resized()
{
    const int margin = 16, gap = 12;
    auto knobRow = [] (juce::Rectangle<int> area, std::initializer_list<juce::Component*> items)
    {
        const int w = area.getWidth() / (int) items.size();
        for (auto* c : items)
            c->setBounds (area.removeFromLeft (w).withSizeKeepingCentre (juce::jmin (w, 62), area.getHeight()));
    };

    // header
    activation.setBounds (getLocalBounds());
    browser.setBounds (getLocalBounds().withTrimmedTop (82));
    spectrumBounds = { margin, 90, getWidth() - 2 * margin, 92 };
    {
        auto r = spectrumBounds;
        analyserControls = r.removeFromRight (124);
        spectrum.setBounds (r);
        auto c = analyserControls.reduced (8, 6);
        analyserCutoff.setBounds (c.removeFromTop (60).withSizeKeepingCentre (62, 60));
        c.removeFromTop (2);
        auto row = c.removeFromTop (16);
        analyserSwitch.setBounds (row.removeFromRight (30).translated (-6, 0));
    }
    activateButton.setBounds (176, 26, 118, 26);
    presetBar.setBounds ((getWidth() - 360) / 2, 14, 360, 50);
    browseButton.setBounds (presetBar.getRight() + 16, 26, 68, 26);
    saveButton.setBounds (browseButton.getRight() + 8, 26, 58, 26);
    master.setBounds (getWidth() - margin - 70, 6, 62, 66);

    // macros + toolbar strip
    const int stripY = spectrumBounds.getBottom() + gap, stripH = 64;
    macroBounds = { margin, stripY, 470, stripH };
    toolBounds  = { margin + 470 + gap, stripY, getWidth() - 2 * margin - 470 - gap, stripH };
    {
        auto inner = macroBounds.reduced (10, 2);
        inner.removeFromLeft (84);
        knobRow (inner, { macros[0].get(), macros[1].get(), macros[2].get(), macros[3].get() });
    }
    {
        auto row = toolBounds.reduced (16, 0).withSizeKeepingCentre (toolBounds.getWidth() - 32, 28);
        auto place = [&row] (juce::Component& c, int w, int gapAfter) { c.setBounds (row.removeFromLeft (w)); row.removeFromLeft (gapAfter); };
        place (synthTab, 62, 6);
        place (modTab, 52, 22);
        place (undoButton, 58, 6);
        place (redoButton, 58, 22);
        place (aButton, 30, 4);
        place (bButton, 30, 6);
        place (copyButton, 58, 22);
        randomButton.setBounds (row.removeFromRight (86));
        row.removeFromRight (6);
        starButton.setBounds (row.removeFromRight (30));
    }

    // oscillator row
    const int oscW = (getWidth() - 2 * margin - 3 * gap) / 4;
    for (int i = 0; i < numOscillators; ++i)
    {
        auto r = juce::Rectangle<int> (margin + i * (oscW + gap), stripY + stripH + gap, oscW, 156);
        oscBounds[(size_t) i] = r;
        auto& o = oscs[(size_t) i];
        auto inner = r.reduced (12, 8);
        auto top = inner.removeFromTop (44);
        o.wave->setBounds (top.getX() + 2, top.getY() + 22, 96, 20);
        o.display->setBounds (top.removeFromRight (oscW - 130).withTrimmedTop (2));
        knobRow (inner.withTrimmedTop (8), { o.pitch.get(), o.fine.get(), o.shape.get(), o.level.get() });
    }

    // second row
    int x = margin;
    const int rowY = oscBounds[0].getBottom() + gap, rowH = 156;
    filterBounds = { x, rowY, 330, rowH };  x += 330 + gap;
    envBounds    = { x, rowY, 300, rowH };  x += 300 + gap;
    lfoBounds    = { x, rowY, 206, rowH };  x += 206 + gap;
    uniBounds    = { x, rowY, getWidth() - margin - x, rowH };

    {
        auto inner = filterBounds.reduced (12, 8);
        auto top = inner.removeFromTop (20);
        top.removeFromLeft (64);
        for (auto& b : filterButtons) { b.setBounds (top.removeFromLeft (top.getWidth() / juce::jmax (1, (int) (&filterButtons.back() - &b) + 1)).reduced (2, 0)); }
        filterDisplay.setBounds (inner.removeFromTop (38).withTrimmedTop (4));
        knobRow (inner.withTrimmedTop (8), { &cutoff, &reso, &drive, &fenv, &keytrack });
    }
    {
        auto inner = envBounds.reduced (12, 8);
        inner.removeFromTop (20);
        envDisplay.setBounds (inner.removeFromTop (38).withTrimmedTop (4));
        knobRow (inner.withTrimmedTop (8), { &attack, &decay, &sustain, &release });
    }
    {
        auto inner = lfoBounds.reduced (12, 8);
        auto top = inner.removeFromTop (20);
        lfoTarget.setBounds (top.removeFromRight (90));
        lfoDisplay.setBounds (inner.removeFromTop (38).withTrimmedTop (4));
        knobRow (inner.withTrimmedTop (8), { &lfoRate, &lfoAmount });
    }
    {
        auto inner = uniBounds.reduced (12, 8);
        inner.removeFromTop (34);
        knobRow (inner.withTrimmedTop (16), { &uniVoices, &uniDetune, &uniWidth });
    }

    // third row
    const int row3Y = rowY + rowH + gap, row3H = 118;
    voiceBounds = { margin, row3Y, 470, row3H };
    fxBounds    = { margin + 470 + gap, row3Y, getWidth() - 2 * margin - 470 - gap, row3H };
    {
        auto inner = voiceBounds.reduced (12, 8);
        inner.removeFromTop (22);
        auto toggles = inner.removeFromLeft (110);
        monoButton.setBounds (toggles.removeFromTop (26));
        arpButton.setBounds (toggles.removeFromTop (26));
        arpRate.setBounds (toggles.removeFromTop (26).reduced (0, 3).withWidth (90));
        knobRow (inner, { &glide, &arpOctaves, &pitchEnvAmt, &pitchEnvDecay, &velAmp, &velCutoff });
    }
    {
        auto inner = fxBounds.reduced (12, 8);
        inner.removeFromTop (22);
        knobRow (inner, { &reverb, &size, &delay, &chorusKnob, &dist, &lowCut, &mix, &monoBass });
    }

    // ---------------- MOD page layout (same area as rows 2 and 3) ----------------
    {
        int mx = margin;
        env2Bounds = { mx, rowY, 300, rowH }; mx += 300 + gap;
        env3Bounds = { mx, rowY, 300, rowH }; mx += 300 + gap;
        lfo1Bounds = { mx, rowY, 216, rowH }; mx += 216 + gap;
        lfo2Bounds = { mx, rowY, getWidth() - margin - mx, rowH };
        matrixBounds = { margin, row3Y, getWidth() - 2 * margin, row3H };

        auto envPanel = [&] (juce::Rectangle<int> b, Display& d, std::initializer_list<juce::Component*> knobs)
        {
            auto inner = b.reduced (12, 8);
            inner.removeFromTop (20);
            d.setBounds (inner.removeFromTop (38).withTrimmedTop (4));
            knobRow (inner.withTrimmedTop (8), knobs);
        };
        envPanel (env2Bounds, env2Display, { &env2A, &env2D, &env2S, &env2R });
        envPanel (env3Bounds, env3Display, { &env3A, &env3D, &env3S, &env3R });

        auto lfoPanel = [&] (juce::Rectangle<int> b, Display& d, juce::ComboBox& shape, juce::ComboBox& sync, juce::Button& retrig)
        {
            auto inner = b.reduced (12, 8);
            auto top = inner.removeFromTop (20);
            sync.setBounds (top.removeFromRight (62));
            top.removeFromRight (6);
            shape.setBounds (top.removeFromRight (72));
            top.removeFromRight (6);
            retrig.setBounds (top.removeFromRight (54));
            d.setBounds (inner.removeFromTop (38).withTrimmedTop (4));
            return inner.withTrimmedTop (8);
        };
        auto l1 = lfoPanel (lfo1Bounds, lfo1ModDisplay, lfo1Shape, lfo1Sync, lfo1Retrig);
        lfo1TargetM.setBounds (l1.removeFromLeft (76).withSizeKeepingCentre (76, 22));
        knobRow (l1, { &lfo1RateM, &lfo1AmountM });
        auto l2 = lfoPanel (lfo2Bounds, lfo2Display, lfo2Shape, lfo2Sync, lfo2Retrig);
        lfo2RateK.setBounds (l2.removeFromRight (62));

        auto inner = matrixBounds.reduced (12, 8);
        inner.removeFromTop (22);
        const int colW = inner.getWidth() / 4, rowHgt = inner.getHeight() / 2;
        for (int i = 0; i < numModSlots; ++i)
        {
            auto cell = juce::Rectangle<int> (inner.getX() + (i % 4) * colW, inner.getY() + (i / 4) * rowHgt, colW, rowHgt).reduced (4, 2);
            cell.removeFromLeft (18);
            auto& slot = modSlots[(size_t) i];
            slot.amount.setBounds (cell.removeFromRight (34).withSizeKeepingCentre (34, 34));
            const int comboW = (cell.getWidth() - 18) / 2;
            slot.source.setBounds (cell.removeFromLeft (comboW).withSizeKeepingCentre (comboW, 22));
            cell.removeFromLeft (14);
            slot.target.setBounds (cell.removeFromLeft (comboW).withSizeKeepingCentre (comboW, 22));
        }
    }

    // keyboard + footer
    const int kbY = row3Y + row3H + gap;
    keyboard.setBounds (margin, kbY, getWidth() - 2 * margin, 74);
    const int whiteKeys = 36;
    keyboard.setKeyWidth ((float) keyboard.getWidth() / (float) whiteKeys);
    keyboard.setScrollButtonsVisible (false);
    footerBounds = { margin, kbY + 74 + 8, getWidth() - 2 * margin, getHeight() - (kbY + 74 + 8) - 6 };
}
} // namespace rato::ui

// ============================================================== editor

RatoEditor::RatoEditor (RatoProcessor& p) : AudioProcessorEditor (p), content (p)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (content);

    using C = rato::ui::Content;
    setResizable (true, true);
    setResizeLimits (C::baseWidth / 2, C::baseHeight / 2, C::baseWidth * 2, C::baseHeight * 2);
    if (auto* c = getConstrainer())
        c->setFixedAspectRatio ((double) C::baseWidth / (double) C::baseHeight);
    setSize (1000, (int) std::round (1000.0 * C::baseHeight / C::baseWidth));
}

RatoEditor::~RatoEditor()
{
    setLookAndFeel (nullptr);
}

void RatoEditor::resized()
{
    using C = rato::ui::Content;
    const float scale = (float) getWidth() / (float) C::baseWidth;
    content.setTransform (juce::AffineTransform::scale (scale));
    content.setBounds (0, 0, C::baseWidth, C::baseHeight);
}
