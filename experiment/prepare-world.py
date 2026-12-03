"""Generate a minimal original pack for the native headless world probe."""
import json
import pathlib
import sys

here = pathlib.Path(__file__).resolve().parent
out = pathlib.Path(sys.argv[1])
out.mkdir(parents=True, exist_ok=True)
rules = json.loads((here / "rules.json").read_text())
# The engine tracks used population separately from remaining headroom.
for id_, kind in [("1000", 37), ("1001", 40)]:
    rules["units"][id_]["storage"] += [[11, 1, 2], [kind, 1, 2]]
# The native map layer setup expects a default land restriction at index 7
# if no legacy villager name is present. Supply the same original land rules.
rules["terrain_restrictions"] += [[1000, 0] for _ in range(6)]
# Original citizens use their own gather/build roles, not legacy job IDs.
for id_ in ("1002", "1003", "1004"):
    rules["units"][id_]["train_loc"] = 1000
for id_ in ("1000", "1001", "1002", "1003", "1004"):
    rules["units"][id_]["base_armour"] = 0
    rules["units"][id_]["rotation"] = 5
rules["units"]["1000"]["search_radius"] = 8
# Explicit attacks are tested before autonomous military behaviour.
rules["units"]["1001"]["search_radius"] = 6
def write(name, obj):
    (out / (name + ".json")).write_text(json.dumps(obj, indent=2) + "\n")
write("rules", rules)
names = ["CITIZEN", "CLUBWARRIOR", "SETTLEMENT", "SHELTER", "WARRIORLODGE", "BERRIES", "TIMBER"]
write("units", {str(1000+i): {"name": name} for i, name in enumerate(names)})
write("graphics", {})
write("terrain", {"slps": {"1": {"frames": 1}},
    "engine": {"Grass1": {"slp": 1, "terrain": 0}, "DeepWater": {"slp": 1, "terrain": 1}},
    "constants": {}, "player_ramps": [], "player_minimap": [], "scripts": {}, "object_art": {}, "gaia": {}})
interface = {}
for key, rule in rules["units"].items():
    interface[key] = {"name": rule["name"], "footprint": 3 if key == "1002" else (1 if key in ("1003", "1004") else 0),
                      "unit_type": rule["type"], "unit_class": rule["class"], "train_loc": rule.get("train_loc", -1),
                      "costs": [], "drop_sites": [1002] if key == "1000" else []}
write("interface", {"icon_slp": {}, "hud_slp_base": {}, "civs": [], "labels": {},
    "resource_names": ["Food", "Wood", "Gold", "Stone"], "units": interface})
