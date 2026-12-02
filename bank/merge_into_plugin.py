"""Puts finished new-bank categories into the plugin's preset library (Resources/presets.json).
Each bank file replaces every preset of its category, at the same position in the list."""
import json, os, sys
here = os.path.dirname(os.path.abspath(__file__))
lib_path = os.path.join(here, "..", "Resources", "presets.json")
lib = json.load(open(lib_path))
for name in sys.argv[1:]:
    bank = json.load(open(os.path.join(here, name + ".json")))["presets"]
    category = bank[0]["category"]
    presets = lib["presets"]
    first = next(i for i, p in enumerate(presets) if p["category"] == category)
    kept = [p for p in presets if p["category"] != category]
    lib["presets"] = kept[:first] + bank + kept[first:]
    print(f"{category}: {sum(p['category'] == category for p in presets)} old -> {len(bank)} new; library now {len(lib['presets'])}")
json.dump(lib, open(lib_path, "w"), indent=1)
