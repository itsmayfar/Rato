#include "PluginEditor.h"

namespace rato::ui
{
namespace
{
    const juce::String allSection = "All Presets", favSection = "Favourites", userSection = "User Presets";
    const juce::String packPrefix = "Pack: ";

    void styleList (juce::ListBox& list)
    {
        list.setColour (juce::ListBox::backgroundColourId, juce::Colours::transparentBlack);
        list.setColour (juce::ListBox::outlineColourId, juce::Colours::transparentBlack);
        list.setRowHeight (26);
        list.getVerticalScrollBar().setColour (juce::ScrollBar::thumbColourId, colour::ring);
    }
}

PresetBrowser::PresetBrowser (RatoProcessor& p) : proc (p)
{
    search.setFont (uiFont (14.0f));
    search.setTextToShowWhenEmpty ("Search presets...", colour::dim);
    search.setColour (juce::TextEditor::backgroundColourId, colour::bg);
    search.setColour (juce::TextEditor::outlineColourId, colour::ring);
    search.setColour (juce::TextEditor::focusedOutlineColourId, colour::red);
    search.setColour (juce::TextEditor::textColourId, colour::white);
    search.setColour (juce::TextEditor::highlightColourId, colour::red.withAlpha (0.4f));
    search.setColour (juce::CaretComponent::caretColourId, colour::red);
    search.setIndents (12, 7);
    search.onTextChange = [this] { applyFilter(); };
    search.onEscapeKey = [this] { setVisible (false); };
    search.addKeyListener (this);
    search.onReturnKey = [this] { if (! shown.isEmpty()) { load (juce::jmax (0, presetList.getSelectedRow())); setVisible (false); } };
    addAndMakeVisible (search);

    styleList (sectionList);
    styleList (presetList);
    sectionList.setModel (&sectionModel);
    presetList.setModel (this);
    addAndMakeVisible (sectionList);
    addAndMakeVisible (presetList);

    addAndMakeVisible (closeButton);
    addAndMakeVisible (folderButton);
    closeButton.onClick = [this] { setVisible (false); };
    folderButton.onClick = []
    {
        PresetManager::createLibraryFolders();
        PresetManager::getLibraryFolder().revealToUser();
    };
    setWantsKeyboardFocus (true);
}

void PresetBrowser::show()
{
    scan();
    setVisible (true);
    toFront (true);
    search.grabKeyboardFocus();

    // select the row of the preset that is loaded now
    const auto key = proc.presets.getCurrentKey();
    for (int r = 0; r < shown.size(); ++r)
        if (all.getReference (shown[r]).key == key)
        {
            const juce::ScopedValueSetter<bool> quiet (silentSelect, true);
            presetList.selectRow (r, false, true);
            presetList.scrollToEnsureRowIsOnscreen (r);
            break;
        }
}

void PresetBrowser::scan()
{
    auto& pm = proc.presets;
    all.clearQuick();
    sections = { allSection, favSection };

    for (int i = 0; i < pm.getNumPresets(); ++i)
    {
        const auto& p = pm.getPreset (i);
        all.add ({ p.name, p.category, "System", pm.keyForSystem (i), i, {}, pm.isAvailable (i) });
    }
    sections.addArray (pm.getCategories());

    auto addFiles = [this, &pm] (const juce::File& root, const juce::String& sectionName, bool packs)
    {
        for (const auto& entry : juce::RangedDirectoryIterator (root, true, "*.ratopreset", juce::File::findFiles))
        {
            const auto f = entry.getFile();
            auto category = f.getParentDirectory() == root ? juce::String() : f.getParentDirectory().getFileName();
            auto sec = sectionName;
            if (packs)
            {
                auto pack = f.getParentDirectory();
                while (pack.getParentDirectory() != root && pack.getParentDirectory() != pack)
                    pack = pack.getParentDirectory();
                sec = packPrefix + pack.getFileName();
                if (category == pack.getFileName()) category.clear();
            }
            all.add ({ f.getFileNameWithoutExtension(), category, sec, PresetManager::keyForFile (f), -1, f, ! pm.isDemoMode() });
            sections.addIfNotAlreadyThere (sec);
        }
    };
    if (! sections.contains (userSection)) sections.add (userSection);
    addFiles (PresetManager::getUserPresetFolder(), userSection, false);
    addFiles (PresetManager::getLegacyUserFolder(), userSection, false);
    for (const auto& root : PresetManager::getExpansionRoots())
        addFiles (root, {}, true);

    if (! sections.contains (section)) section = allSection;
    sectionList.updateContent();
    sectionList.selectRow (sections.indexOf (section), true, true);
    applyFilter();
}

void PresetBrowser::applyFilter()
{
    const auto words = juce::StringArray::fromTokens (search.getText().trim(), " ", {});
    auto& pm = proc.presets;
    shown.clearQuick();
    for (int i = 0; i < all.size(); ++i)
    {
        const auto& e = all.getReference (i);
        if (section == favSection && ! pm.isFavourite (e.key)) continue;
        if (section == userSection && e.section != userSection) continue;
        if (section.startsWith (packPrefix) && e.section != section) continue;
        if (section != allSection && section != favSection && section != userSection
            && ! section.startsWith (packPrefix) && ! (e.section == "System" && e.category == section)) continue;

        bool matches = true;
        for (const auto& w : words)
            if (! e.name.containsIgnoreCase (w) && ! e.category.containsIgnoreCase (w) && ! e.section.containsIgnoreCase (w))
                { matches = false; break; }
        if (matches) shown.add (i);
    }
    presetList.updateContent();
    const juce::ScopedValueSetter<bool> quiet (silentSelect, true);
    presetList.deselectAllRows();
    presetList.repaint();
    repaint();
}

void PresetBrowser::load (int row)
{
    if (! juce::isPositiveAndBelow (row, shown.size())) return;
    const auto& e = all.getReference (shown[row]);
    if (! e.available)
    {
        if (onActivateRequested) onActivateRequested();
        return;
    }
    proc.undoManager.beginNewTransaction();
    if (e.index >= 0) proc.presets.loadPreset (e.index);
    else              proc.presets.loadUserPreset (e.file);
    if (onPresetLoaded) onPresetLoaded();
    presetList.repaint();
}

void PresetBrowser::paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool selected)
{
    if (! juce::isPositiveAndBelow (row, shown.size())) return;
    const auto& e = all.getReference (shown[row]);
    const bool current = e.key == proc.presets.getCurrentKey();

    if (selected || current)
    {
        g.setColour (selected ? colour::red.withAlpha (0.22f) : juce::Colour (0xff1e1e1e));
        g.fillRoundedRectangle (juce::Rectangle<float> (2.0f, 1.0f, (float) w - 4.0f, (float) h - 2.0f), 5.0f);
    }

    // favourite star (click it to toggle)
    juce::Path star;
    star.addStar ({ 18.0f, (float) h * 0.5f }, 5, 3.0f, 7.0f, 0.0f);
    if (proc.presets.isFavourite (e.key)) { g.setColour (colour::red); g.fillPath (star); }
    else { g.setColour (colour::ring); g.strokePath (star, juce::PathStrokeType (1.1f)); }

    g.setColour (! e.available ? colour::dim.withAlpha (0.6f) : (current ? colour::white : colour::text));
    g.setFont (uiFont (14.0f, current));
    g.drawText (e.name, 38, 0, w - 260, h, juce::Justification::centredLeft, true);

    g.setColour (colour::dim);
    g.setFont (uiFont (11.0f));
    const auto where = e.section == "System" ? e.category.toUpperCase()
                     : (e.category.isNotEmpty() ? e.section.toUpperCase() + "  /  " + e.category.toUpperCase() : e.section.toUpperCase());
    g.drawText (e.available ? where : juce::String ("FULL VERSION"), w - 220, 0, 208, h, juce::Justification::centredRight, true);
}

void PresetBrowser::listBoxItemClicked (int row, const juce::MouseEvent& e)
{
    if (! juce::isPositiveAndBelow (row, shown.size())) return;
    if (e.x < 34)   // the star
    {
        proc.presets.toggleFavourite (all.getReference (shown[row]).key);
        if (section == favSection) applyFilter();
        presetList.repaint();
    }
    // a click selects the row, and selecting a row auditions it (see selectedRowsChanged)
}

void PresetBrowser::listBoxItemDoubleClicked (int row, const juce::MouseEvent& e)
{
    if (e.x < 34) return;
    load (row);
    setVisible (false);
}

bool PresetBrowser::keyPressed (const juce::KeyPress& key)
{
    if (key == juce::KeyPress::escapeKey) { setVisible (false); return true; }
    if ((key == juce::KeyPress::downKey || key == juce::KeyPress::upKey) && ! shown.isEmpty())
    {
        const int row = juce::jlimit (0, shown.size() - 1,
                                      presetList.getSelectedRow() + (key == juce::KeyPress::downKey ? 1 : -1));
        presetList.selectRow (row);   // loads it
        return true;
    }
    return false;
}

void PresetBrowser::SectionModel::paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool selected)
{
    if (! juce::isPositiveAndBelow (row, owner.sections.size())) return;
    auto name = owner.sections[row];
    if (selected)
    {
        g.setColour (colour::red);
        g.fillRoundedRectangle (juce::Rectangle<float> (2.0f, 2.0f, (float) w - 4.0f, (float) h - 4.0f), 5.0f);
    }
    const bool header = name == allSection || name == favSection || name == userSection || name.startsWith (packPrefix);
    g.setColour (selected ? colour::white : (header ? colour::white : colour::text));
    g.setFont (uiFont (13.0f, header));
    if (name.startsWith (packPrefix)) name = name.fromFirstOccurrenceOf (packPrefix, false, false);
    g.drawText (name, 14, 0, w - 20, h, juce::Justification::centredLeft, true);
}

void PresetBrowser::SectionModel::selectedRowsChanged (int row)
{
    if (! juce::isPositiveAndBelow (row, owner.sections.size())) return;
    owner.section = owner.sections[row];
    owner.applyFilter();
}

void PresetBrowser::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colours::black.withAlpha (0.82f));
    const auto c = card.toFloat();
    g.setColour (colour::panel);
    g.fillRoundedRectangle (c, 10.0f);
    g.setColour (colour::border);
    g.drawRoundedRectangle (c.reduced (0.5f), 10.0f, 1.0f);

    g.setColour (colour::red);
    g.setFont (uiFont (13.0f, true).withExtraKerningFactor (0.08f));
    g.drawText ("PRESET BROWSER", card.getX() + 20, card.getY() + 18, 200, 20, juce::Justification::centredLeft);

    g.setColour (colour::border);
    g.drawVerticalLine (sectionList.getRight() + 8, (float) sectionList.getY(), (float) sectionList.getBottom());

    g.setColour (colour::dim);
    g.setFont (uiFont (11.0f));
    juce::String info = juce::String (shown.size()) + (shown.size() == 1 ? " preset" : " presets");
    if (proc.presets.isDemoMode()) info << "   -   demo: " << proc.presets.getDemoPresets().size() << " presets playable, activate for all";
    g.drawText (info, presetList.getX() + 6, card.getBottom() - 34, 500, 20, juce::Justification::centredLeft);
    g.drawText ("Click to audition  -  double-click to load and close  -  star = favourite",
                presetList.getRight() - 460, card.getBottom() - 34, 456, 20, juce::Justification::centredRight);

    if (shown.isEmpty())
    {
        g.setFont (uiFont (13.0f));
        g.drawText (section == favSection && search.isEmpty() ? "No favourites yet - click the star next to a preset"
                                                              : "Nothing found",
                    presetList.getBounds(), juce::Justification::centred);
    }
}

void PresetBrowser::resized()
{
    card = getLocalBounds().reduced (16, 10);
    auto r = card.reduced (16, 14);
    auto top = r.removeFromTop (30);
    closeButton.setBounds (top.removeFromRight (80));
    top.removeFromRight (8);
    folderButton.setBounds (top.removeFromRight (110));
    top.removeFromLeft (170);
    search.setBounds (top.removeFromLeft (juce::jmin (420, top.getWidth() - 20)));
    r.removeFromTop (12);
    r.removeFromBottom (36);
    sectionList.setBounds (r.removeFromLeft (200));
    r.removeFromLeft (16);
    presetList.setBounds (r);
}
} // namespace rato::ui
