# R520 integration notes

## Establish a reproducible baseline

Restore the authorized parts into a clean working copy using their recorded relative paths. Compare [source](R520-SOURCE-INVENTORY.csv) and [asset](R520-ASSET-INVENTORY.csv) inventories, then resolve [missing files](R520-MISSING-FILES.csv) and [permissions](R520-RIGHTS-REGISTER.csv). Keep optional restricted libraries and media outside the copy. Archive an unchanged baseline before making changes. Label the revision from evidence and preserve any independent development branch until a file-level comparison is complete.

Use the [technical handoff](R520-TECHNICAL-HANDOFF.md) for the runtime flow and test arguments. Run the existing checks before changing the catalog. Save initial logs and visual captures alongside the executable hash, engine build, GPU, display mode and audio device. The following are proposed integration procedures. No game changes are part of these notes.

## Register a card

1. Start in `Source/JumpRift/RiftRules.cpp`, function `FRiftDuel::Load`. `Content/Duel/Cards.json` must contain ten worlds and 400 base cards with 25 characters, 12 magic and three field cards per series. Make an initial test by editing an existing record in a disposable copy. Preserve its ID and slot for a compatible revision. A genuinely new identity requires a unique ID and a migration strategy for removed or reordered IDs.
2. Supply id, name, series, value, kind and effect. Use the existing character spelling, magic or field. Unrecognized kinds fall through to character. Check the Effects map explicitly as FindRef can return a default. For characters supply atk and defense in the range 500–5000 and a nonempty title. Optional keys include variant, ability, art, sprite, voice, sacrifice_ally, attribute and fusion.
3. Additional slots require revising the count checks and every dependent index before loading. Inspect `RiftRules.cpp` starter and encounter decks, `RiftSkills.cpp` AssignSkills, `RiftFront.cpp` ArcadeRoster, `RiftCampaign.cpp` RivalAt, shop filters, deck import and test fixtures. Validate unique IDs across all sources including the reserved boss ID rvs-8509. Resolve existing saves by ID and rank. Never silently reuse a retired ID for a different purchase.
4. For a new mechanic update ERiftEffect in `RiftRules.h`, parsing, printed text, target rules, Apply, Forecast and AI choices. Exercise invalid targets, direct and spread hits, wards, revival, ties and pending skill choices. LegalDeck expects 30–40 cards with up to three copies per base and one boss. Also check CanUseDeck for ownership.

## Register a fighter and media

- `Content/Duel/Finale.json` has a separate contract. Crew count must be 25. Crew uses move and def while special_cards uses title and defense. Check animation_frames, animation_ms, post_frames and post_ms against actual files. Crew order is referenced directly by ArcadeRoster. Preserve the magic entry crew-03 and its separate playable counterpart crew-03-character.
- In `Source/JumpRift/RiftDraw.cpp`, CardArt first uses the base card's explicit art key, then looks for character_<id> under `Content/Duel/Art/`. R23 uses CardCrops and dialogue/<id>.png for 05-c08, 06-c00, 07-c00, 08-c00, 09-c01 and 09-c08. A higher-priority portrait can mask a crop. Check DrawCardArt at deck thumbnail and preview sizes, then relaunch after asset changes because ArtExists caches misses.
- Supply the actual sprite keys used by DrawUnit. For each pose measure the muzzle, blade tip or palm as percentages from the top left of the full unflipped frame, including transparent padding. Register each extensionless key in `Source/JumpRift/RiftLaunch.inl` via RiftLaunchPoints. Use the existing idle/00-c00 entry as a format example. Inspect both facings at release, after zoom and on a second attack. Check for a stale origin when alternating sides.
- Set the base ID family in `Source/JumpRift/RiftFamily.h` as needed. Verify post/<base-id>_000 onward and the optional attack manifest under Art/video/attacks/<base-id>/. Check the sound keys in `Source/JumpRift/RiftSound.cpp` against `Content/Duel/Audio/`. Test voice, release, hit and fall separately, then rapid skip with CancelStrikeAudio. Compare training and live attacks under full and reduced motion.

## Add a world

Treat this as a coordinated schema change. Series 10 is already used by the boss and crew. Establish separate, stable identifiers before allocating an eleventh regular series.

1. Update the worlds array, per-kind counts, total and reserved series handling in RiftRules.cpp. Audit `Source/JumpRift/RiftCampaign.h` constants Chapters, Encounters, ChestsPerWorld, BuildingCount and CastleRooms. Migrate completion, castle access and chest indices for old profiles.
2. Coordinate `Content/Duel/StoryBuildings.json`, `StoryPopulation.json`, `StoryDialogue.json` and `Finale.json` with `Source/JumpRift/RiftOverworld.cpp`. Current Load expects 11 map chapters including the finale, 110 NPCs with ten lines each, one shop per chapter and 528 dialogue keys before crew dialogue. Update checks and data together. Verify each spawn, exit, patrol and shop with Fits, Passes and Path.
3. Review SeriesName, StoryDeck, ArcadeRoster, campaign gates, shop selection, world art fallback and music references. Test first entry, loss, rematch, last rival, credits, castle return, Arcade unlocks and save reload across the new boundary.

## Profile the remaining transition risk

Compare first title-to-board entry after a process restart with repeat entries at the same frame cap. Repeat with -RiftDefaultQueue and retain VSync settings. Align events.csv to ticks.csv, frames.csv and presents.csv. If ticks stall, inspect synchronous file reads and game-thread uploads. If only presentation stalls, capture a GPU trace before changing queue depth. Correlate mix.csv with release and contact and confirm audible onset with an actual recording. Mixer callbacks alone do not measure speaker latency. Record regressions by scenario and retain the original evidence for comparison.
