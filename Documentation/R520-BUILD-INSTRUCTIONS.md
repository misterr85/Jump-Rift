# Rebuilding on Windows

Use a new local folder such as `D:\JR520\Project`. Keep the Windows installation and its saves separate. Restore all authorized parts before launching. A Core-only checkout supports source review and native compilation. Read R520-MISSING-FILES.csv before testing visual features.

Use Unreal Engine 5.6.1 (installed build 44394996, compatible 43139311, ++UE5+Release-5.6). The descriptor selects 5.6. Install Visual Studio 2022 with Game development with C++, MSVC v143 and the Windows SDK. The verified machine used compiler 14.44.35229, tools folder 14.44.35207 and SDK 10.0.22621.0. UBT warned that this compiler was outside its preferred set. Use the UE bundled .NET tools. Do not convert the project.

From PowerShell in the directory containing JumpRift.uproject, run the following. Adjust the engine location and choose a fresh archive and test directory.

```powershell
$ue = 'C:\UE_5.6\Engine\Build\BatchFiles'
$p = (Resolve-Path .\JumpRift.uproject).Path
& "$ue\Build.bat" JumpRift Win64 Development "-Project=$p" -WaitMutex -NoHotReloadFromIDE -MaxParallelActions=6
if ($LASTEXITCODE) { throw 'Game target failed' }
& "$ue\Build.bat" JumpRiftEditor Win64 Development "-Project=$p" -WaitMutex -NoHotReloadFromIDE
if ($LASTEXITCODE) { throw 'Editor target failed' }
$archive = 'D:\JR520\Archive01'
& "$ue\RunUAT.bat" BuildCookRun "-project=$p" -nop4 -platform=Win64 -clientconfig=Development -build -cook -stage -pak -iostore -package -archive "-archivedirectory=$archive" -unattended -utf8output
if ($LASTEXITCODE) { throw 'Packaging failed' }
$exe = "$archive\Windows\JumpRift\Binaries\Win64\JumpRift.exe"
$test = 'D:\JR520\Check01'
New-Item -ItemType Directory -Path $test -ErrorAction Stop
$r = Start-Process $exe -WorkingDirectory (Split-Path $exe) -ArgumentList "JumpRift -RiftCheck -nullrhi -nosound -unattended -NoSplash -UserDir=$test -abslog=$test\check.log" -Wait -PassThru
if ($r.ExitCode -or !(Select-String "$test\check.log" -SimpleMatch 'RIFT_CHECK PASS:')) { throw 'Check failed' }
```

Only the game target and headless logic check were executed in the new Windows verification. The editor and UAT steps are reproduction instructions. Use the platform directory reported by UAT if it differs. Confirm that Engine/Maps/Entry is cooked, that the module loads and that Content/Duel is loose. Config/DefaultGame.ini declares the whole Duel folder as NonUFS. Do not package from a machine copy containing unapproved extras. Check SDL3.dll, Type.json, the two type atlases and the seven JSON files against the manifest. For interactive play after asset restoration, launch the archived Windows/JumpRift.exe with a clean -UserDir. Start with a disposable profile. Check title, battle, Story, Arcade, shop and controller navigation.

## Independent checks

Use Python 3 and g++ with C++20 on Linux. In a scratch directory copy Source and the qa20 and qa21 folders from Tools into the same root. Run the following from that root.

```sh
python3 qa20/backdrop.py
python3 qa20/test_fighter.py
python3 qa21/audio.py
g++ -std=c++20 -I Source/JumpRift qa21/strike.cpp -o strike
./strike
```

The tests use mock drawing and audio calls. The font compiler uses Pillow and fontTools. Its output goes to a separate Duel directory. Historical tools under Tools/Legacy/work assume a sibling outputs/JumpRift under Legacy. Run only in a disposable copy. They can overwrite earlier catalogs and media. Test-RiftBuild.ps1 expects ripgrep and an existing packaged build. Build-JumpRift-Android.ps1 needs Android support and a configured SDK. Neither is required for the native Windows target.
