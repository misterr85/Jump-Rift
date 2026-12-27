# R520 native integration candidate

The initial checkout at 91d0273 matched all 736 files in the supplied eight-part SHA-256 manifest. The historical inventories cover the baseline. This branch leaves Content, Config, target files and dependencies unchanged.

The native additions cover the 278-fighter review, attack forecasts and presentation, tutorial exercises, reactions B001–B020 and isolated challenges B021–B200. Later browser prototypes remain outside this native integration. Practice scores are session-local. No save migration is intended.

## Portable checks

From the repository root on Linux with Python 3, GNU sed and GCC supporting C++20 and sanitizers, run `bash Tools/R520/test.sh`. This checks catalog structure, compiles combat functions with engine substitutes, exercises the simulated rules and renders trial controls against a substitute canvas. It cannot validate Unreal reflection, input focus, frame timing or audio.

## Windows acceptance

Use a clean checkout and the toolchain in [build instructions](R520-BUILD-INSTRUCTIONS.md). Run in PowerShell from the project root.

```powershell
.\Tools\R520\Validate.ps1 -EngineRoot 'C:\UE_5.6' -SocketCheck
```

The script builds both targets and packages Win64 Development into a fresh temporary directory. It prints the evidence location and checks the packaged process exit codes and log markers. The optional socket pass requires a graphical session. Keep the generated logs and executable hash with the test record.

The packaged -RiftCheck now tests both choices in every challenge, duplicate submissions, retry scoring and wraparound. A failed trial reports its B number and fails the overall check. Require RIFT_TRIALS PASS with 180 cases and zero failures, RIFT_CHECK R25 PASS and the final RIFT_CHECK PASS. Require 1,668 socket checks with zero failures.

Before release, repeat the [technical handoff](R520-TECHNICAL-HANDOFF.md) deck and portrait reviews, exercise the fourth tutorial page with mouse and controller, check attack timing with sound and reduced motion, and compare a disposable save before and after practice. Check [omitted media](R520-MISSING-FILES.csv) against the installed content. Counts alone cannot verify missing animation frames or portrait fidelity.

The Windows build, packaged runtime checks and manual reviews are pending. The earlier Windows record applies only to the baseline.

### Practice review

Open How To Play, lesson 4, then Rule challenges. Answer two trials incorrectly. Review misses should cycle between them, including across the end of the deck. A correct retry removes that trial from review while keeping the original score. Unanswered skips every attempted trial. Each shortcut disables when its count reaches zero. Solving every trial displays a completion message. These counts last for the current HUD session only.
