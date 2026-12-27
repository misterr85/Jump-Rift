# Jump Rift | R520 handoff | Save compatibility

Source review of the supplied Source/JumpRift snapshot. No live save was opened or migrated. Resolve the runtime location with `FPaths::ProjectSavedDir()`. Close the game and back up the complete directory before testing with a copy. Keep player data out of source releases.

## File contracts

- **RiftCampaign.json** holds Story, Arcade victories and the shared market. `FRiftCampaign::Load` returns early for unreadable JSON, an invalid root or a missing or empty name. Name is truncated to 18 characters. Missing `started` defaults to true for an accepted save. Avatar and accent clamp to 0–5, origin to 0–9, chapter to 0–10 and castle_floor to 0–11.
- **RiftDeck.txt** holds the Arcade deck, one card ID per line. Load rejects empty or oversized files (>16 KiB), embedded NUL in the row scan, counts outside 30–40, unknown IDs and unusable decks. LF and CRLF work with or without a trailing newline. A missing file leaves the current deck alone.
- **RiftOptions.txt** holds cinematics, flashes, zoom, unlocks, music, effects, voice, storyvoice, motion, particles, backdrop, patterns, captions and the RVS reward claim. The four volume values clamp to 0–100. Save writes the file directly. Preserve it alongside campaign data so the claim flag stays consistent.
- **Gamecast/** is separate. RiftGamecast.cpp also uses Gamecast/Dolphin and Gamecast/Gamecast2 under Saved.

Campaign and Arcade deck writers stage GUID-suffixed temporary files beside their destinations, write UTF-8 without BOM, read back and compare case-sensitively. Windows uses MoveFileExW with replacement and write-through. Other platforms use Files.Move. Failed writes remove the temporary file. These files have independent commits. Campaign.Save reconstructs the JSON object from known fields, so an older writer can drop new fields. SaveCampaign reports failure while retaining active progress in memory.

## Progression and stable identifiers

1. `map_version` is a location gate. Only version 3 restores x, y, room and boat. Room has a minimum of zero. Preserve heard scene IDs, numeric lore_visits keys (counts 0–10), chests 0–59 and seen 0–250. Six chests per world use a shared integer namespace.
2. Story wins accept known Character IDs plus crew-03. Arcade wins accept IDs found by Duel.Find at load time. Each of ten regular chapters requires 25 victories. Load rechecks earlier chapters by card array position, rewinds to the first incomplete chapter and clears position, room and sailing. Reordering the first 250 cards changes these checks.
3. Chapter 10 is Rift Core. On its main floor the crew chain runs from index 9 down to 0. Guard indices 23 and 24 require index 8. The boss requires the chain plus both guards before credits. Castle floors above zero require saw_credits and use crew index floor + 9. Load clears the floor before credits and resets room to zero for a positive floor in chapter 10. Completion derives from victory over Crew[20]. Core progress counts Crew[0..20].
4. Campaign.New clears Story progress, position, travel, scenes, lore, deck, chests, discoveries, credits-viewed and finish flags. The method retains Arcade victories and market state. BeginStory then seeds a starter deck. Test this on a copy only.
5. Ordinary non-practice encounters award 100 credits for a win or 25 otherwise, once per recorded result. Non-resident wins grant an extra copy for every Arcade win or repeat Story win. The first Story win grants ownership via the victory flag. Character wins increment separately. crew-03 also grants a crew-03-character win and copy when present. Eligible non-resident, non-boss character encounters raise encounter rank at start to one above the higher of stored rank and character wins, capped at 20.

## Deck and market migration checks

Campaign deck accepts an empty array or 30–40 nonempty strings. A malformed array is rejected as a unit while other progress loads. Market.Load restores ranked cards from extra_cards before StoryDeck resolves IDs. StoryDeck skips unknown IDs and validates the remainder, falling back to StarterForPlayer(4271) if unusable. CanUseDeck requires ownership and at most one per base, stricter than Duel.LegalDeck alone.

Keep exact keys `modelTokens`, `credits`, `custom_look`, `wardrobe`, `look`, `extra_cards`, `character_wins`, `encounter_ranks`, `favorites`, `character_models` and `equipped_character_model`. Missing credits add 100 per retained Story victory. Negative token and credit balances clamp to zero. Rank-one extra counts can be −2, higher ranks require at least zero and the upper bound is 1,000,000. Encounter ranks clamp to 1–20. Equipped models require ownership except crew-21 with at least ten wins. Resident model IDs use the resident- prefix.

Before release, compare a copied profile across two save/relaunch cycles. Check chapter, castle, owned ranks, deck contents, wallets, models and reward flag. Separately test an old map version, a missing prior win, malformed Story deck, unknown Arcade ID and simulated write failure. Confirm the previous destination survives a failed staged write. These are proposed checks, not executed results.

Source anchors — RiftCampaign.cpp Load through CanFight, RiftMarket.cpp Load/Save, RiftHUD.cpp LoadDeck/SaveDeck and bResultRecorded, RiftFront.cpp LoadOptions through StartEncounter and CanUseDeck, RiftRules.cpp LegalDeck, RiftGamecast.cpp SaveFolder.
