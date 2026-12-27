# Jump Rift • R520 technical handoff

R520 names the integration effort. The identified working baseline is R23 for Windows on UE 5.6.1. No verified R519 lineage or post-R23 change list was established. Use [build verification](R520-BUILD-VERIFICATION.md) for the scope of actual validation. The following describes source behavior and repeatable checks.

## Follow one match through the code

Paths below are relative to the folder containing JumpRift.uproject. Bare C++ filenames refer to `Source/JumpRift/`. The game uses a native module with runtime files under `Content/Duel/`. Preserve the directory layout when staging. The game reads JSON, image sequences and WAVs by filename.

1. `RiftHUD.cpp` contains `ARiftMode::BeginPlay` and `ARiftHUD::BeginPlay`. Readiness requires `Duel.Load()`, `LoadGlyphs()` and `Overworld.Load()`. A story file error can therefore block a duel. Start diagnosis at these three loaders before debugging rendering.
2. `RiftRules.cpp` builds `FRiftDuel` from `Cards.json`, calls `AssignSkills` in `RiftSkills.cpp`, inserts the RVS boss, then parses crew and special cards from `Finale.json`. `Find` looks up a persistent ID. `RankedCard` and `RestoreCard` handle ranked variants. Treat integer indices as local to the current catalog. See [integration notes](R520-INTEGRATION-NOTES.md) before changing order or counts.
3. `RiftFront.cpp` handles front-end choices in `HandleFront`, constructs story decks in `StoryDeck` and starts matches in `StartEncounter`. `RiftHUD.cpp` translates selections through `SelectHand`, `SelectZone`, `PlayMagic`, `EnterBattle`, `Attack` and `EndTurn`. `UpdateAi` drives the opponent. Keep legality and outcomes in `FRiftDuel`, shared by both sides.
4. `FRiftDuel::Summon`, `SetMagic`, `ActivateMagic`, `PlayField` and `Apply` mutate state. Check `TriggerSkill` and `ResolveSkill` for pending choices. `Forecast` previews attacks. `Attack` validates the source and target before spending the attacker. A direct hit uses INDEX_NONE, normally requires an empty opposing board and caps life loss at remaining LP. Skill 19 can bypass the empty-board restriction. Spread attacks use half power across occupied lanes and select the strongest foe for the primary visual. Inspect ward, immunity and revival handling in `Attack` and `Destroy` before interpreting zero defense as a kill.
5. The returned `FRiftBattle` records resolved outcomes. `BeginImpact` takes the valid result and stores `LastBattle`. The renderer plays that result. Skips, retries of a draw call and audiovisual delays must never apply damage a second time. `MagicImpact` has its own presentation path.

## HUD, frames and audio

`RiftHUD.h` holds view and interaction state. `ARiftHUD::DrawHUD` dispatches views and handles updates including result bookkeeping. `RiftDraw.cpp` draws the board, units, hand, actions, effects and previews on the Canvas using a 1600 × 900 design space. `Register` and `Button` connect drawn controls to actions. Check `RiftPadUi.cpp` for navigation and `RiftMenu.cpp` for menu motion. `LoadGlyphs` reads `Content/Duel/Type.json`. `TextWidth`, `Label`, `Fit` and `Paragraph` use the custom glyph metrics. Missing characters can render as question marks.

`QueueArt` resolves keys under `Content/Duel/Art/`, preferring PNG to JPG. Workers decompress to BGRA8. A game-thread callback checks the weak HUD reference and active clip before texture creation. Pending requests are capped at 56. Inspect `WarmBoard`, `DrawBackdrop` and `DrawVideoFrames` when tracing cold title-to-board entry. Arena and preview queues have distinct lifetimes. Windows VSync normally requests r.OneFrameThreadLag=0. Compare with `-RiftDefaultQueue` before changing queue policy.

- `BeginImpact` prequeues post frames, increments variation per side and base card, and advances `StrikeNumber`. Attack clip length comes from `Content/Duel/Art/video/attacks/<base-id>/frames.txt` at 12 fps, clamped to 240 frames. Normal lead is the greater of 1.15 seconds and clip duration. Compact cinematics, reduced motion or reduced flashes skip the lead.
- `DrawUnit` transforms the current sprite's percentage anchor from `RiftLaunch.inl` into the displayed rectangle, accounting for facing and scale. The masked boss has a facing exception. At release it locks `LaunchOrigin` for that strike. `DrawEffects` uses `FieldStrike` in `RiftField.inl`. The release, contact and finish beats are approximately 0.16, 0.42 and 1.14 seconds after the lead. Inspect the separate `RiftFolio.inl` training path too. Both files are included by `RiftDraw.cpp`.
- `RiftFamily.h` maps base IDs through `RiftFamily::CueFor` to Blade, Lance, Volley, Orbit, Shock, Rush, Meteor or Spark. `RiftSound.cpp` resolves keys under `Content/Duel/Audio/`. `StrikeAudio` anticipates release and contact by 18 ms and schedules the fall cue around 0.64 seconds when applicable. Check cancellation on skip. These are programmed times. Device and display latency require measurement.

## Story, Arcade and persistence

`FRiftOverworld::Load` in `RiftOverworld.cpp` joins StoryBuildings, StoryPopulation, StoryDialogue and Finale JSON. `RiftWorldPlay.cpp` and `RiftWorldUi.cpp` handle exploration and presentation. `FRiftCampaign::CanFight`, `RivalAt`, `Advance`, `CastleRival` and `FloorCleared` in `RiftCampaign.cpp` govern encounters, chapter progress and post-credits castle access. `ReturnStory` handles transitions including credits. Arcade uses `ArcadeRoster(bool)` with contiguous 25-rival blocks or an explicit crew sequence ending in the boss. `ArcadeUnlocked` walks successive IDs in ArcadeVictories. Story victories and Arcade wins are separate.

`DrawHUD` guards result handling with bResultRecorded. Eligible non-practice encounters grant 100 credits for a win or 25 for a loss. Check the encounter and review flags before reproducing rewards. Character wins, owned copies and Arcade victories have separate conditions. `RiftMarket.h` defines prices and thresholds. `FRiftMarket::OpenPack` spends 2,200 credits on a valid pack. `RiftShop.cpp` uses `CommitMarket` to restore the prior market snapshot if campaign persistence fails outside review modes. `SaveCampaign` warns when ordinary progress remains in memory after a failed write.

Files live under FPaths::ProjectSavedDir(). `FRiftCampaign::Save` embeds `FRiftMarket::Save` in RiftCampaign.json and stages a temporary replacement. `Load` restores state against the loaded catalog and derives legacy missing credits from story victories. `LoadDeck` and `SaveDeck` in RiftHUD.cpp own RiftDeck.txt. `LoadOptions` and `SaveOptions` in RiftFront.cpp own RiftOptions.txt. Restore a matched set with the game closed into an isolated test profile and relaunch. Check equipped items, balances, unlocks, legal deck and options before saving again. See [save compatibility](R520-SAVE-COMPATIBILITY.md).

## Rebuild and regression checks

Follow [build instructions](R520-BUILD-INSTRUCTIONS.md) for the Windows toolchain, project path and commands. Build the Win64 Development game target with UBT, then use RunUAT BuildCookRun to cook, stage, package and archive to a new directory. Confirm staged Duel files and run the packaged executable. Use separate writable absolute paths without spaces for each run and pass `-UserDir=<isolated-directory>`. Keep logs and screenshots. An exit code alone cannot certify these checks.

| Additional arguments | Inspect |
|---|---|
| `-RiftCheck -nullrhi -nosound -unattended -NoSplash` | RIFT_CHECK PASS from the logic suite |
| `-RiftSocketCheck -nosound` | RIFT_SOCKET PASS, R23 reference 1,668 checks across 278 fighters, zero failures |
| `-RiftReview=<dir> -RiftDeckCheck` | RIFT_WORKSHOP PASS and deck captures |
| `-RiftReview=<dir> -RiftPortraitCheck` | RIFT_PORTRAIT PASS and six portraits |
| `-RiftMotion=<dir> -RiftTitleCheck -VSync -AudioMixer -EnableAudio` | MotionReview writes ticks, presents, frames, events and mix CSVs. Omit title flag for training. Use -RiftTimingOnly for timing runs. |

Retain the R20 accessibility and audio controls, R21 queue behavior, R22 sprite anchors and R23 portrait crops when merging. Known constraints include fixed catalog counts, ordinal indexing, manually authored origins and potentially expensive texture uploads. Socket checks cannot certify visual alignment or sound sync. See [known issues](R520-KNOWN-ISSUES.md) and [dependencies](R520-DEPENDENCIES.md) before release testing.
