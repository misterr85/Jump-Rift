# Jump Rift | R520 handoff | Project structure

This map covers the supplied Source tree. R520 identifies the handoff. The source tree alone does not establish a packaged build or installed engine patch level.

## Unreal targets and ownership

`Source/JumpRift.Target.cs` and `Source/JumpRiftEditor.Target.cs` select Game and Editor respectively. Both use build settings V5, Unreal5_6 include order and the JumpRift module. Under `Source/JumpRift/`, JumpRift.cpp registers the primary game module. JumpRift.Build.cs selects explicit or shared PCHs. Public dependencies are Core, CoreUObject, Engine, InputCore, Json, ImageWrapper and ImageCore. Private dependencies are ApplicationCore, Slate, SlateCore, RenderCore and RHI.

ARiftMode selects ARiftHUD and sets DefaultPawnClass to null. RiftHUD.h declares shared state. Many .cpp files implement methods of the same HUD class. Inspect the declaration and the implementation together before moving state or splitting work.

| Area | Source under Source/JumpRift/ | Where to start |
|---|---|---|
| Runtime and input dispatch | RiftHUD.h, RiftHUD.cpp | Mode startup, view routing, deck persistence, duel result bookkeeping and review switches |
| Duel simulation | RiftRules.h/.cpp, RiftSkills.cpp | Card definitions, validation, duel start and skill resolution |
| Attack presentation | RiftDraw.cpp, RiftFamily.h, RiftOpener.h, RiftRvsVisual.h | Canvas drawing, base-ID attack cues, opener state and RVS intro timing |
| Front end | RiftFront.cpp, RiftMenu.cpp, RiftTutorial.cpp | Options, Story and Arcade entry, encounter setup, menus and tutorial |
| World | RiftOverworld.h/.cpp, RiftWorldPlay.cpp, RiftWorldUi.cpp, RiftAvatar.cpp | World data, interactions, UI and avatar drawing |
| Progress and economy | RiftCampaign.h/.cpp, RiftMarket.h/.cpp, RiftShop.cpp | Campaign gates, persistence, inventory and purchases |
| Controls | RiftGamepad.h/.cpp, RiftPadUi.cpp, RiftCursor.cpp | Controller handling, pad UI and cursor |
| Audio and external game launch | RiftSound.cpp, RiftGamecast.cpp | Sound handling and Gamecast paths, launch and windows |

RiftHUD.cpp includes RiftDeckText.inl directly. RiftDraw.cpp includes RiftLaunch.inl, RiftField.inl and RiftFolio.inl. Keep these files with their parent translation units in patch bundles.

## Change and verification paths

- **Board entry and VSync** — Start at ARiftMode::BeginPlay in RiftHUD.cpp. On Windows outside the editor, with r.VSync enabled and the lag variable available, the code requests r.OneFrameThreadLag = 0 and logs RIFT_QUEUE. The -RiftDefaultQueue switch bypasses that override. Compare the same packaged scene and display settings with and without the switch. This branch alone does not establish a timing improvement.
- **Attack art and sound** — Follow encounter setup in RiftFront.cpp, the duel state in RiftRules.cpp, then the HUD drawing and sound paths. RiftFamily::CueFor uses stable IDs for Blade, Lance, Volley, Orbit, Shock, Rush, Meteor and Spark. RiftHUD.cpp reads Content/Duel/Art/video/attacks/<BaseId>/frames.txt and checks Content/Duel/Art/video/intro/06/frames.txt. Check both display sides and reduced-motion settings before signing off.
- **Persistence** — Startup loads options, campaign and then Arcade deck. Review R520-SAVE-COMPATIBILITY.md before changing IDs, card ordering or ownership. Gamecast content roots under Content/Duel are Gamecast, Gamecast2 and GamecastPS. Runtime user data belongs under ProjectSavedDir.
