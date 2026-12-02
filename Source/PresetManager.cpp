#include "PresetManager.h"
#include "BinaryData.h"

namespace rato
{
namespace
{
    float num (const juce::var& v, float fallback)
    {
        return (v.isDouble() || v.isInt() || v.isInt64() || v.isBool()) ? (float) (double) v : fallback;
    }
}

PresetManager::PresetManager (juce::AudioProcessorValueTreeState& state) : apvts (state)
{
    auto json = juce::JSON::parse (juce::String::fromUTF8 (BinaryData::presets_json, BinaryData::presets_jsonSize));

    if (auto* list = json["presets"].getArray())
    {
        for (auto& p : *list)
        {
            Preset preset { p["name"].toString(), p["category"].toString(), p };
            presets.add (preset);
            categories.addIfNotAlreadyThere (preset.category);
        }
    }

    // 20 demo presets spread over the main categories
    const std::pair<const char*, int> demoPlan[] = {
        { "Emotional", 3 }, { "Deep House", 3 }, { "Bass", 2 }, { "EDM", 2 }, { "Pluck", 2 },
        { "Arp", 2 }, { "Pad", 2 }, { "Lead", 1 }, { "Keys", 1 }, { "Piano", 1 }, { "Brass", 1 } };
    for (const auto& [category, count] : demoPlan)
    {
        int taken = 0;
        for (int i = 0; i < presets.size() && taken < count; ++i)
            if (presets.getReference (i).category == category) { demoPresets.add (i); ++taken; }
    }

    favourites.addLines (favouritesFile().loadFileAsString());
    favourites.removeEmptyStrings();
}

juce::File PresetManager::favouritesFile()   { return getLibraryFolder().getChildFile ("Favorites.txt"); }

juce::String PresetManager::keyForSystem (int index) const
{
    if (! juce::isPositiveAndBelow (index, presets.size())) return {};
    return "System/" + presets.getReference (index).category + "/" + presets.getReference (index).name;
}

juce::String PresetManager::getCurrentKey() const
{
    return source == Source::System ? keyForSystem (currentIndex) : keyForFile (currentFile);
}

void PresetManager::toggleFavourite (const juce::String& key)
{
    if (key.isEmpty()) return;
    if (favourites.contains (key)) favourites.removeString (key);
    else                           favourites.add (key);
    getLibraryFolder().createDirectory();
    favouritesFile().replaceWithText (favourites.joinIntoString ("\n"));
}

void PresetManager::restoreLocation (int index, const juce::File& file)
{
    if (file.existsAsFile()) describeFile (file);
    else                     setCurrentIndexSilently (index);
    if (onPresetChanged) onPresetChanged();
}

void PresetManager::loadRandom (bool anyCategory)
{
    if (source != Source::System)
    {
        auto siblings = currentFile.getParentDirectory().findChildFiles (juce::File::findFiles, false, "*.ratopreset");
        siblings.removeFirstMatchingValue (currentFile);
        if (! siblings.isEmpty())
            loadUserPreset (siblings[random.nextInt (siblings.size())]);
        return;
    }
    const auto category = getCurrentCategory();
    juce::Array<int> pool;
    for (int i = 0; i < presets.size(); ++i)
        if (i != currentIndex && isAvailable (i) && (anyCategory || presets.getReference (i).category == category))
            pool.add (i);
    if (pool.isEmpty() && ! anyCategory)
    {
        loadRandom (true);
        return;
    }
    if (! pool.isEmpty())
        loadPreset (pool[random.nextInt (pool.size())]);
}

juce::String PresetManager::getCurrentName() const
{
    if (userPresetName.isNotEmpty()) return userPresetName;
    return juce::isPositiveAndBelow (currentIndex, presets.size()) ? presets[currentIndex].name : juce::String ("Init");
}

juce::String PresetManager::getCurrentCategory() const
{
    if (source != Source::System) return fileCategory;
    return juce::isPositiveAndBelow (currentIndex, presets.size()) ? presets[currentIndex].category : juce::String();
}

void PresetManager::setParam (const juce::String& paramId, float realValue)
{
    if (auto* param = apvts.getParameter (paramId))
        param->setValueNotifyingHost (param->convertTo0to1 (realValue));
}

void PresetManager::loadPreset (int index)
{
    if (! juce::isPositiveAndBelow (index, presets.size()) || ! isAvailable (index))
        return;

    currentIndex = index;
    userPresetName.clear();
    source = Source::System;
    currentFile = juce::File();
    applyPresetData (presets.getReference (index).data);
}

// Sets every parameter from one preset's JSON description.
void PresetManager::applyPresetData (const juce::var& d)
{

    if (auto* oscs = d["oscillators"].getArray())
    {
        for (int i = 0; i < numOscillators; ++i)
        {
            const auto o = i < oscs->size() ? oscs->getReference (i) : juce::var();
            setParam (id::osc (i, "wave"),  (float) juce::jmax (0, waveNames.indexOf (o["wave"].toString())));
            setParam (id::osc (i, "pitch"), num (o["pitch"], 0.0f));
            setParam (id::osc (i, "fine"),  num (o["fine"], 0.0f));
            setParam (id::osc (i, "shape"), num (o["shape"], 0.3f));
            setParam (id::osc (i, "level"), num (o["level"], 0.0f));
        }
    }

    const auto uni = d["unison"];
    setParam (id::uniVoices, num (uni["voices"], 1.0f));
    setParam (id::uniDetune, num (uni["detune"], 0.1f));
    setParam (id::uniWidth,  num (uni["width"], 0.4f));

    const auto f = d["filter"];
    setParam (id::fltMode,     (float) juce::jmax (0, filterModes.indexOf (f["mode"].toString())));
    setParam (id::fltCutoff,   num (f["cutoff"], 0.7f));
    setParam (id::fltReso,     num (f["resonance"], 0.2f));
    setParam (id::fltDrive,    num (f["drive"], 0.0f));
    setParam (id::fltEnv,      num (f["envAmount"], 0.3f));
    setParam (id::fltKeytrack, num (f["keytrack"], 0.5f));
    setParam (id::fltOn, f.hasProperty ("enabled") ? ((bool) f["enabled"] ? 1.0f : 0.0f) : 1.0f);

    const auto e = d["ampEnvelope"];
    setParam (id::attack,  num (e["attack"], 0.05f));
    setParam (id::decay,   num (e["decay"], 0.4f));
    setParam (id::sustain, num (e["sustain"], 0.7f));
    setParam (id::release, num (e["release"], 0.4f));

    const auto l = d["lfo"];
    setParam (id::lfoRate,   num (l["rate"], 0.4f));
    setParam (id::lfoAmount, num (l["amount"], 0.0f));
    setParam (id::lfoTarget, (float) juce::jmax (0, lfoTargets.indexOf (l["target"].toString())));

    const auto a = d["arp"];
    setParam (id::arpOn,      (bool) a["enabled"] ? 1.0f : 0.0f);
    setParam (id::arpRate,    (float) juce::jmax (0, arpRates.indexOf (a["rate"].toString())));
    setParam (id::arpOctaves, num (a["octaves"], 1.0f));

    setParam (id::mono,  (bool) d["mono"] ? 1.0f : 0.0f);
    setParam (id::glide, num (d["glide"], 0.0f));
    setParam (id::pitchEnvAmt, num (d["pitchEnv"]["amount"], 0.0f));
    setParam (id::pitchEnvDecay, num (d["pitchEnv"]["decay"], 0.2f));

    const auto v = d["velocity"];
    setParam (id::velAmp,    num (v["toAmp"], 0.4f));
    setParam (id::velCutoff, num (v["toCutoff"], 0.2f));

    const auto fx = d["fx"];
    setParam (id::fxReverb, num (fx["reverb"], 0.2f));
    setParam (id::fxSize,   num (fx["reverbSize"], 0.6f));
    setParam (id::fxDelay,  num (fx["delay"], 0.1f));
    setParam (id::fxChorus, num (fx["chorus"], 0.1f));
    setParam (id::fxDist,   num (fx["distortion"], 0.0f));
    setParam (id::fxMix,    num (fx["mix"], 0.5f));
    setParam (id::fxLowCut, num (fx["lowCut"], 120.0f));
    setParam (id::monoBass, num (fx["monoBass"], 0.0f));

    setParam (id::master, num (d["master"], 0.7f));

    // Env 2 drives the filter. Presets made before it existed used the amp times with zero sustain.
    const auto e2 = d["env2"];
    const bool hasEnv2 = e2.isObject();
    setParam (id::env2Attack,  hasEnv2 ? num (e2["attack"], 0.02f)  : num (e["attack"], 0.05f));
    setParam (id::env2Decay,   hasEnv2 ? num (e2["decay"], 0.35f)   : num (e["decay"], 0.4f));
    setParam (id::env2Sustain, hasEnv2 ? num (e2["sustain"], 0.0f)  : 0.0f);
    setParam (id::env2Release, hasEnv2 ? num (e2["release"], 0.3f)  : num (e["release"], 0.4f));
    const auto e3 = d["env3"];
    setParam (id::env3Attack,  num (e3["attack"], 0.0f));
    setParam (id::env3Decay,   num (e3["decay"], 0.4f));
    setParam (id::env3Sustain, num (e3["sustain"], 0.0f));
    setParam (id::env3Release, num (e3["release"], 0.3f));

    setParam (id::lfoShape, (float) juce::jmax (0, lfoShapes.indexOf (l["shape"].toString())));
    setParam (id::lfoSync,  (float) juce::jmax (0, lfoSyncs.indexOf (l["sync"].toString())));
    const auto l2 = d["lfo2"];
    setParam (id::lfo2Rate,  num (l2["rate"], 0.4f));
    setParam (id::lfo2Shape, (float) juce::jmax (0, lfoShapes.indexOf (l2["shape"].toString())));
    setParam (id::lfo2Sync,  (float) juce::jmax (0, lfoSyncs.indexOf (l2["sync"].toString())));
    setParam (id::lfoRetrig,  l.hasProperty ("retrigger")  ? ((bool) l["retrigger"]  ? 1.0f : 0.0f) : 1.0f);
    setParam (id::lfo2Retrig, l2.hasProperty ("retrigger") ? ((bool) l2["retrigger"] ? 1.0f : 0.0f) : 1.0f);

    const auto* macros = d["macros"].getArray();
    for (int i = 0; i < numMacros; ++i)
        setParam (id::macro (i), (macros != nullptr && i < macros->size()) ? num (macros->getReference (i), 0.0f) : 0.0f);

    const auto* slots = d["mod"].getArray();
    for (int i = 0; i < numModSlots; ++i)
    {
        const auto slot = (slots != nullptr && i < slots->size()) ? slots->getReference (i) : juce::var();
        setParam (id::modSrc (i), (float) juce::jmax (0, modSources.indexOf (slot["src"].toString())));
        setParam (id::modDst (i), (float) juce::jmax (0, modTargets.indexOf (slot["dst"].toString())));
        setParam (id::modAmt (i), num (slot["amount"], 0.0f));
    }

    if (onPresetChanged) onPresetChanged();
}

void PresetManager::next()
{
    if (source != Source::System) { stepFile (1); return; }
    if (! demoMode) { loadPreset ((currentIndex + 1) % presets.size()); return; }
    const int pos = demoPresets.indexOf (currentIndex);
    loadPreset (demoPresets[(pos + 1) % demoPresets.size()]);
}

void PresetManager::previous()
{
    if (source != Source::System) { stepFile (-1); return; }
    if (! demoMode) { loadPreset ((currentIndex + presets.size() - 1) % presets.size()); return; }
    const int pos = juce::jmax (0, demoPresets.indexOf (currentIndex));
    loadPreset (demoPresets[(pos + demoPresets.size() - 1) % demoPresets.size()]);
}

juce::File PresetManager::getLibraryFolder()
{
    return juce::File::getSpecialLocation (juce::File::userMusicDirectory).getChildFile ("RATO");
}

juce::File PresetManager::getUserPresetFolder()   { return getLibraryFolder().getChildFile ("User Presets"); }
juce::File PresetManager::getLegacyUserFolder()   { return juce::File::getSpecialLocation (juce::File::userMusicDirectory).getChildFile ("RATO Presets"); }

juce::Array<juce::File> PresetManager::getExpansionRoots()
{
   #if JUCE_WINDOWS
    const auto shared = juce::File::getSpecialLocation (juce::File::commonApplicationDataDirectory)   // C:\ProgramData
                            .getChildFile ("MAYFAR").getChildFile ("RATO").getChildFile ("Expansions");
   #else
    const auto shared = juce::File ("/Library/Application Support/MAYFAR/RATO/Expansions");
   #endif
    return { getLibraryFolder().getChildFile ("Expansions"), shared };
}

void PresetManager::createLibraryFolders()
{
    getUserPresetFolder().createDirectory();
    getLibraryFolder().getChildFile ("Expansions").createDirectory();
}

// Works out where a preset file lives (user / which expansion pack / which category folder).
void PresetManager::describeFile (const juce::File& file)
{
    currentFile = file;
    userPresetName = file.getFileNameWithoutExtension();
    fileCategory.clear();
    filePack.clear();
    source = Source::User;

    const auto parent = file.getParentDirectory();
    for (const auto& root : getExpansionRoots())
    {
        if (file.isAChildOf (root))
        {
            source = Source::Expansion;
            auto packDir = parent;
            while (packDir.getParentDirectory() != root && packDir.getParentDirectory() != packDir)
                packDir = packDir.getParentDirectory();
            filePack = packDir.getFileName();
            if (parent != packDir) fileCategory = parent.getFileName();
            return;
        }
    }
    if (parent != getUserPresetFolder() && parent != getLegacyUserFolder())
        fileCategory = parent.getFileName();
}

// Arrows step through the presets in the same folder as the current file preset.
void PresetManager::stepFile (int delta)
{
    auto siblings = currentFile.getParentDirectory().findChildFiles (juce::File::findFiles, false, "*.ratopreset");
    if (siblings.isEmpty()) return;
    siblings.sort();
    const int pos = juce::jmax (0, siblings.indexOf (currentFile));
    loadUserPreset (siblings[(pos + delta + siblings.size()) % siblings.size()]);
}

bool PresetManager::saveUserPreset (const juce::File& file)
{
    if (demoMode) return false;
    auto state = apvts.copyState();
    if (auto xml = state.createXml())
    {
        file.getParentDirectory().createDirectory();
        if (xml->writeTo (file))
        {
            describeFile (file);
            if (onPresetChanged) onPresetChanged();
            return true;
        }
    }
    return false;
}

bool PresetManager::loadUserPreset (const juce::File& file)
{
    if (demoMode) return false;
    if (auto xml = juce::XmlDocument::parse (file))
    {
        auto tree = juce::ValueTree::fromXml (*xml);
        if (! tree.hasType (apvts.state.getType()))
            return false;

        for (int i = 0; i < tree.getNumChildren(); ++i)
        {
            auto child = tree.getChild (i);
            const auto pid = child.getProperty ("id").toString();
            if (auto* param = apvts.getParameter (pid))
                param->setValueNotifyingHost (param->convertTo0to1 ((float) child.getProperty ("value")));
        }
        describeFile (file);
        if (onPresetChanged) onPresetChanged();
        return true;
    }
    return false;
}
} // namespace rato
