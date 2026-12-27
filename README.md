# Jump Rift

Private R520 integration baseline for Unreal Engine 5.6.1 on Windows. The native source matches R23. Later work through R519 requires a separate comparison before merging.

Open `JumpRift.uproject` from the repository root. The eight handoff packages are already extracted. Start with the [technical handoff](Documentation/R520-TECHNICAL-HANDOFF.md), [build instructions](Documentation/R520-BUILD-INSTRUCTIONS.md) and [integration notes](Documentation/R520-INTEGRATION-NOTES.md).

The original Windows verification passed the Win64 Development build and a headless combat and story check. See the [test record](Documentation/R520-BUILD-VERIFICATION.md). A full visual playthrough requires additional approved media. For example, the animation folders contain frame counts without video frames. Review [known issues](Documentation/R520-KNOWN-ISSUES.md), [missing files](Documentation/R520-MISSING-FILES.csv) and the [rights register](Documentation/R520-RIGHTS-REGISTER.csv) before adding assets.

Use a separate branch for integration. Keep saves, generated build files, private reference art and restricted third-party content outside version control. The historical inventories and validation report describe the original handoff.
