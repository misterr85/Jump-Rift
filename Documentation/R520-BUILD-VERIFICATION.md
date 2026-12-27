# R520 verification record

## Provenance

The project located at `I:\Codex\Codex\2026-11-11\i-need-to-make-this-a\outputs\JumpRift` was the only original JumpRift.uproject identified in the searched Codex tree. The November 19 workspace holds the R23 staging evidence under `m\outputs\JumpRift-Field\Stage23`. The November 11 parent Git repository reports main with no commits and an untracked project. There is no commit diff. All 36 source files match the archived R23 baseline. Treat the unversioned live Config and Content as a separate snapshot. Their modification history is unknown. The project version is 0.1.0. The adjacent JumpRift-Windows BUILD-INFO.json reports Beta 9.85, an older packaging label. Do not infer a new source revision from either label.

## Fresh R520 checks

- Copied Source, descriptor and Config into a separate Verify directory. UE 5.6.1 compiled and linked Win64 Development in 30 actions, exit 0, 68.71 seconds. UHT generated reflection code. No missing native includes. New executable SHA-256 was `0e91b92085fad29c4121f081bae6c355c0c917353c314225bd528c2d2ba2c417`.
- Copied the Windows runtime into TestRuntime without Duel, saves or PDBs. Staged the seven live JSON files and replaced only the test binary with the new build. Used a separate user directory and log. The null RHI, silent -RiftCheck run exited 0. It reported 400 base and 25 crew cards, ten resolved starters, 274 themed decks, 250 story encounters and the finale gates. Two missing-field and two null-string warnings remain. See Evidence/UE-excerpts.txt.
- The independent C++ and Python checks passed for backdrop selection, Folio, attack timing and cues. See Evidence/R520-portable.txt. No editor build, fresh cook, standalone package certification, console, Android, device, visual, listening or save migration test was performed. No local .umap, .uasset or Blueprint packages were present. There was no project plugin directory. Descriptor-disabled plugins were left unchanged.

## Historical evidence

The installed development executable matches the R23 record with SHA-256 `eda40591aada3035d4334beeab88064f934112be3f736f54352f8680b2b60b65`. Windows/JumpRift.exe is the bootstrap when using an existing full staged build. The game binary sits under JumpRift/Binaries/Win64. Preserve the sibling Engine folder and cooked containers on the authorized machine. The R23 excerpts, roster, timing, tests and asset-check evidence apply only to the earlier full installation. The November 13 UnrealPak log predates R23. No independent R24 through R519 implementation or package was identified in the checked sources.
