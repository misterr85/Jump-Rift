# Jump Rift R520 dependency audit

## Source coverage

Scanned 33 C++ source, header and inline files under `Source`. [R520-INCLUDES.csv](R520-INCLUDES.csv) records all 169 direct literal include directives with one-based line numbers, including conditional compilation branches.

| Classification | Directives | Distinct include names |
|---|---:|---:|
| project | 37 | 13 |
| engine | 131 | 50 |
| generated | 1 | 1 |
| missing | 0 | 0 |

Project paths were checked on disk. Engine names match expected UE headers, including the Windows wrapper on Windows. This scan did not resolve engine files against an installed SDK, expand macros or compile the game. UnrealHeaderTool generates `RiftHUD.generated.h` from `RiftHUD.h` during the build. Regenerate it locally.

`Source/JumpRift/RiftDraw.cpp` line 1120 includes `RiftLaunch.inl`. Keep that file beside the translation unit. Its SHA-256 is `a504fe8038277fd68792a12d032f59378eedc7d8bdd5f14727d09ec24866f21f`.

## Build requirements

Use Unreal Engine 5.6.1 with a compatible Win64 C++ toolchain and Windows SDK. The JumpRift and JumpRiftEditor targets select V5 build settings and Unreal5_6 include order. JumpRift.Build.cs uses explicit or shared precompiled headers.

- Public modules are Core, CoreUObject, Engine, InputCore, Json, ImageWrapper and ImageCore.
- Private modules are ApplicationCore, Slate, SlateCore, RenderCore and RHI.
- RiftDraw.cpp loads ImageWrapper at runtime. Check image decoding in a staged build as well as the editor.

## Runtime file access

Paths below are relative to the project. References describe expected inputs and do not certify that any assets are bundled or cleared for distribution.

| Source | Files or directories | Check |
|---|---|---|
| RiftRules.cpp, RiftOverworld.cpp | Content/Duel/Cards.json, Finale.json and story data under Content/Duel | Load a duel and a story encounter |
| RiftDraw.cpp, RiftHUD.cpp | Content/Duel/Type.json, Content/Duel/Art and nested video folders with frames.txt | Verify lettering, portraits and attack frames |
| RiftSound.cpp | Content/Duel/Audio with key-based WAV names | Verify playback on hit |
| RiftCampaign.cpp, RiftFront.cpp, RiftHUD.cpp | Saved/RiftCampaign.json, Saved/RiftOptions.txt and Saved/RiftDeck.txt | Use a writable, clean test profile |

Check staging rules for raw data files, including nested directories. A successful C++ build does not demonstrate runtime asset coverage.

## External binaries

RiftGamepad.cpp dynamically resolves SDL functions from `Content/Duel/Input/SDL3.dll`. Verify controller support separately with an approved matching binary on disk. The dynamic loader needs an accessible native file.

RiftGamecast.cpp contains optional process launch paths under `Content/Duel` for `GamecastPS/Dolphin-x64/Dolphin.exe`, `Gamecast2/DeSmuME/DeSmuME_0.9.13_x64.exe` and `Gamecast/mGBA/mgba-sdl.exe`. Exclude emulator directories, ROMs, BIOS files and uncleared third-party binaries from redistribution. Keep these launch features out of acceptance testing when their dependencies are absent.

## What travels with this snapshot

Part 07 contains SDL 3.4.16.0 and its original zlib license notice under Content/Duel/Input. Keep the notice. The native game compiled without this runtime DLL. A controller was not exercised. No third-party module is declared in the Build.cs beyond the Unreal dependencies above. No hardcoded drive path was found in Source or Config. The Android identifier in Config is project metadata. No signing keys are included.

The sibling Windows work tree holds authoring and release utilities. Tools/Legacy/work contains selected offline generators, a Windows test runner and Android build script. Use Python 3 with NumPy for build_rift_audio.py and build_world_foley.py, Pillow for build_overworld.py and the building generator. Optional prop sheets and newer map masters are absent. Preserve the packaged JSON even where a generator is available. Earlier generators can produce different revisions. The original machines also used C:/UE_5.6, Windows fonts, I:/JumpVerse Masters for magic GIFs and map landmarks, external art folders and F:/Summer-Codex-Workspace/Summer/using-these-4/audio for the two R20 source banks. None is a native compile dependency. See Tools/qa20/fxin/FX.csv for cue provenance. External scripts for publishing, replacing installed files, voice services, private input paths and third-party media processing have been left out. Use the documented UAT path in a clean copy. No custom launcher is required for the project.

The seven JSON files, original lettering, selected Folio art, original maps and verified audio travel with the private handoff. Read the inventories before invoking any media-based feature. Use a separate legally authorized local installation for any excluded optional content. No ROMs, firmware, emulator binaries, account data or private saves are supplied.
