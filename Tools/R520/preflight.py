"""Check the R520 production catalog against the native review roster."""
import json
import re
from pathlib import Path

root = Path(__file__).resolve().parents[2]
duel = root / "Content/Duel"


def load(name):
    return json.loads((duel / (name + ".json")).read_bytes())


def require(ok, message):
    if not ok:
        raise SystemExit(message)


cards = load("Cards")
finale = load("Finale")
population = load("StoryPopulation")
require(len(cards["worlds"]) == 10 and len(cards["cards"]) == 400, "Unexpected card catalog")
catalog = cards["cards"] + finale["crew"] + finale["special_cards"]
ids = [item["id"] for item in catalog]
require(all(ids) and len(set(ids)) == len(ids), "Empty or duplicate card IDs")
fighters = [item["id"] for item in cards["cards"] if item["kind"] == "character"]
fighters.extend(item["id"] for item in finale["crew"] if item.get("kind") != "magic")
fighters.extend(item["id"] for item in finale["special_cards"])
fighters.append("rvs-8509")  # Native boss in FRiftDuel::Load
source = root / "Source/JumpRift/RiftRoster24.inl"
review = re.findall(r'TEXT\("([^"]+)"\)', source.read_text(encoding="utf-8"))
require(len(review) == 278 and sorted(review) == sorted(fighters), "Roster mismatch: " +
        str(sorted(set(review) ^ set(fighters))))
for name in ("StoryWorlds", "StoryBuildings"):
    require(len(load(name)["worlds"]) == 11, name + " chapter count")
require(len(population["npcs"]) == 110 and all(len(n["lines"]) == 10 for n in population["npcs"]),
        "Unexpected NPC count or dialogue length")
require(len({s["world"] for s in population["shops"]}) == len(population["shops"]) == 11,
        "Expected one shop per chapter")
require((duel / "Input/SDL3.dll").read_bytes()[:2] == b"MZ", "Missing Windows SDL3 image")
print("Catalog passed: 400 base cards, 278 fighters, 11 chapters, 110 NPCs, 11 shops")
