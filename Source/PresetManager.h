#pragma once

#include "Params.h"
#include <juce_audio_processors/juce_audio_processors.h>

namespace rato
{
// Preset library:
//   System Presets  - the factory bank embedded in the plugin (presets.json)
//   Expansions      - preset packs, one folder per pack, category sub-folders inside:
//                       ~/Music/RATO/Expansions/<Pack>/<Category>/<Name>.ratopreset
//                       /Library/Application Support/MAYFAR/RATO/Expansions/... (installed by pack installers)
//   User Presets    - presets the user saves: ~/Music/RATO/User Presets[/<Folder>]/<Name>.ratopreset
class PresetManager
{
public:
    struct Preset
    {
        juce::String name, category;
        juce::var data;
    };

    explicit PresetManager (juce::AudioProcessorValueTreeState& state);

    int getNumPresets() const noexcept                    { return presets.size(); }

    // Demo mode: only a curated set of presets can be loaded until RATO is activated.
    void setDemoMode (bool demo) noexcept                 { demoMode = demo; }
    bool isDemoMode() const noexcept                      { return demoMode; }
    bool isAvailable (int index) const                    { return ! demoMode || demoPresets.contains (index); }
    const juce::Array<int>& getDemoPresets() const noexcept { return demoPresets; }
    int getNumAvailable() const noexcept                  { return demoMode ? demoPresets.size() : presets.size(); }
    const Preset& getPreset (int index) const             { return presets.getReference (index); }
    const juce::StringArray& getCategories() const noexcept { return categories; }

    int  getCurrentIndex() const noexcept                 { return currentIndex; }
    juce::String getCurrentName() const;
    juce::String getCurrentCategory() const;

    void loadPreset (int index);
    void applyPresetData (const juce::var& presetJson);   // parameters only (used by tools and loadPreset)
    void next();
    void previous();
    void loadRandom (bool anyCategory);   // another preset from the same category (or from anywhere)

    // Favourites, kept in ~/Music/RATO/Favorites.txt. Keys: "System/<Category>/<Name>" or a preset file path.
    juce::String keyForSystem (int index) const;
    static juce::String keyForFile (const juce::File& f)  { return f.getFullPathName(); }
    juce::String getCurrentKey() const;
    bool isFavourite (const juce::String& key) const      { return favourites.contains (key); }
    void toggleFavourite (const juce::String& key);
    const juce::StringArray& getFavourites() const noexcept { return favourites; }

    // Puts the preset name/location back (used by A/B compare) without touching parameters.
    void restoreLocation (int index, const juce::File& file);

    enum class Source { System, User, Expansion };
    Source getCurrentSource() const noexcept              { return source; }
    juce::String getCurrentPack() const                   { return filePack; }
    juce::File getCurrentFile() const                     { return currentFile; }

    static juce::File getLibraryFolder();                 // ~/Music/RATO
    static juce::File getUserPresetFolder();              // ~/Music/RATO/User Presets
    static juce::Array<juce::File> getExpansionRoots();   // folders that hold expansion packs
    static juce::File getLegacyUserFolder();              // ~/Music/RATO Presets (version 1.1)
    static void createLibraryFolders();

    bool saveUserPreset (const juce::File& file);
    bool loadUserPreset (const juce::File& file);         // any .ratopreset: user or expansion

    void setCurrentIndexSilently (int index)              { currentIndex = index; source = Source::System; userPresetName.clear(); }
    juce::String getUserPresetName() const                { return userPresetName; }  // non-empty for file presets

    std::function<void()> onPresetChanged;

private:
    void setParam (const juce::String& id, float realValue);

    juce::AudioProcessorValueTreeState& apvts;
    juce::Array<Preset> presets;
    juce::StringArray categories;
    juce::Array<int> demoPresets;
    juce::StringArray favourites;
    juce::Random random;
    static juce::File favouritesFile();
    bool demoMode = true;
    int currentIndex = 0;
    juce::String userPresetName, fileCategory, filePack;
    juce::File currentFile;
    Source source = Source::System;

    void describeFile (const juce::File& file);
    void stepFile (int delta);
};
} // namespace rato
