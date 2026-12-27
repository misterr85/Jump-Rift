# Jump Rift

R520 integration candidate for Unreal Engine 5.6.1 on Windows. Commit 91d0273 preserves R23. The current branch adds native practice, roster and combat changes. See [candidate validation](Documentation/R520-CANDIDATE.md) for scope and open checks.

Open `JumpRift.uproject` from the repository root. The eight handoff packages are already extracted. Start with the [technical handoff](Documentation/R520-TECHNICAL-HANDOFF.md), [build instructions](Documentation/R520-BUILD-INSTRUCTIONS.md) and [integration notes](Documentation/R520-INTEGRATION-NOTES.md).

The original Windows verification passed the Win64 Development build and a headless combat and story check. See the [test record](Documentation/R520-BUILD-VERIFICATION.md). A full visual playthrough requires additional approved media. For example, the animation folders contain frame counts without video frames. Review [known issues](Documentation/R520-KNOWN-ISSUES.md), [missing files](Documentation/R520-MISSING-FILES.csv) and the [rights register](Documentation/R520-RIGHTS-REGISTER.csv) before adding assets.

Use a separate branch for integration. Keep saves, generated build files, private reference art and restricted third-party content outside version control. The historical inventories and validation report describe the original handoff.
