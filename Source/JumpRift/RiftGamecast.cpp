#include "RiftHUD.h"

#include "Dom/JsonObject.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "GenericPlatform/GenericWindow.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformFileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "UnrealClient.h"
#include "Widgets/SWindow.h"

#if PLATFORM_WINDOWS
#include "Windows/WindowsHWrapper.h"
#endif

namespace
{
    const FLinearColor Shell = FColor(72, 55, 63), Rim = FColor(41, 34, 47), Glass = FColor(21, 31, 40);
    const FLinearColor Paper = FColor(230, 219, 192), Aqua = FColor(139, 232, 212), Gold = FColor(251, 190, 113);
    constexpr int32 VisibleGames = 10;

    FString DolphinRoot() { return FPaths::ConvertRelativePathToFull(FPaths::ProjectContentDir() / TEXT("Duel/GamecastPS")); }
    FString GamecastRoot() { return FPaths::ConvertRelativePathToFull(FPaths::ProjectContentDir() / TEXT("Duel/Gamecast")); }
    FString SaveFolder() { return FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("Gamecast")); }
    FString DSGamecastRoot() { return FPaths::ConvertRelativePathToFull(FPaths::ProjectContentDir() / TEXT("Duel/Gamecast2")); }

#if PLATFORM_WINDOWS
    struct FGamecastSearch { DWORD Id; HWND Handle = nullptr; };
    BOOL CALLBACK FindGamecastWindow(HWND Window, LPARAM Param)
    {
        auto& Search = *reinterpret_cast<FGamecastSearch*>(Param);
        DWORD Owner = 0;
        GetWindowThreadProcessId(Window, &Owner);
        if (Owner != Search.Id || !IsWindowVisible(Window) || GetWindow(Window, GW_OWNER)) return 1;
        Search.Handle = Window;
        return 0;
    }
    BOOL CALLBACK HideGamecastToolbar(HWND Window, LPARAM)
    {
        wchar_t ClassName[96]{};
        GetClassNameW(Window, ClassName, UE_ARRAY_COUNT(ClassName));
        if (FCString::Stricmp(ClassName, TEXT("ToolbarWindow32")) == 0) ShowWindow(Window, SW_HIDE);
        return 1;
    }
    void SetGamecastKey(HWND Window, uint16& Mask, int32 Bit, WPARAM Key, bool bDown)
    {
        const uint16 Flag = uint16(1u << Bit);
        const bool bWasDown = (Mask & Flag) != 0;
        if (bWasDown == bDown) return;
        if (bDown) Mask |= Flag; else Mask &= ~Flag;
        PostMessageW(Window, bDown ? WM_KEYDOWN : WM_KEYUP, Key, bDown ? 0x00000001 : LONG_PTR(0xC0000001));
    }
#endif
}

void ARiftHUD::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    StopGamecast(true);
    Super::EndPlay(EndPlayReason);
}

bool ARiftHUD::LoadGamecast()
{
    if (!GamecastLibrary.IsEmpty()) return true;
    if (bDolphin)
    {
        TArray<FString> Files;
        for (const TCHAR* Pattern : { TEXT("*.ciso"), TEXT("*.wbfs"), TEXT("*.iso"), TEXT("*.rvz") })
            {
                TArray<FString> Matches;
                IFileManager::Get().FindFiles(Matches, *(DolphinRoot() / TEXT("Games") / Pattern), true, false);
                Files.Append(Matches);
            }
        Files.Sort();
        for (const FString& File : Files)
        {
            FString Title = FPaths::GetBaseFilename(File);
            int32 Region;
            if (Title.FindChar('(', Region)) Title = Title.Left(Region).TrimEnd();
            GamecastLibrary.Add({File, Title, FString(TEXT("gamecastps/")) + FPaths::GetBaseFilename(File)});
        }
        return !GamecastLibrary.IsEmpty();
    }
    const FString Root = bGamecast2 ? DSGamecastRoot() : GamecastRoot();
    const FString Extension = bGamecast2 ? TEXT(".nds") : TEXT(".gba");
    FString Source;
    TSharedPtr<FJsonObject> Library;
    if (!FFileHelper::LoadFileToString(Source, *(Root / TEXT("Library.json"))) ||
        !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Source), Library) || !Library) return false;
    for (const auto& Value : Library->GetArrayField(TEXT("games")))
    {
        const auto Item = Value->AsObject();
        const FString Name = Item->GetStringField(TEXT("file"));
        if (!Name.Equals(FPaths::GetCleanFilename(Name)) || Name.Contains(TEXT("\"")) || !Name.EndsWith(Extension)) continue;
        if (!FPaths::FileExists(Root / TEXT("Games") / Name)) continue;
        GamecastLibrary.Add({Name, Item->GetStringField(TEXT("title")), Item->GetStringField(TEXT("image"))});
    }
    return !GamecastLibrary.IsEmpty();
}

void ARiftHUD::OpenGamecast(int32 System)
{
#if !PLATFORM_WINDOWS
    Message(System == 1 ? TEXT("GAMECAST 2 is available in the Windows build.") :
        TEXT("GAMECAST is available in the Windows build."));
    return;
#endif
    if (!GamecastProcess.IsValid())
    {
        bGamecast2 = System == 1;
        bDolphin = System == 2;
        GamecastLibrary.Reset();
        GamecastSelection = 0;
        GamecastPage = 0;
    }
    if (!LoadGamecast())
    {
        Message(bGamecast2 ? TEXT("GAMECAST 2 could not find its DS game library.") : TEXT("GAMECAST could not find its game library."));
        return;
    }
    CloseStoryDialogue();
    SaveCampaign();
    View = EView::Gamecast;
    GamecastBootAt = Now;
    HintUntil = 0;
    PlayFx(TEXT("gamecast"));
}

void ARiftHUD::LaunchGamecast()
{
    if (GamecastProcess.IsValid() || !GamecastLibrary.IsValidIndex(GamecastSelection)) return;
    const FString Root = bGamecast2 ? DSGamecastRoot() : GamecastRoot();
    if (bDolphin)
    {
        const FString Working = DolphinRoot() / TEXT("Dolphin-x64");
        const FString Exe = Working / TEXT("Dolphin.exe");
        const FString Disc = DolphinRoot() / TEXT("Games") / GamecastLibrary[GamecastSelection].File;
        const FString User = SaveFolder() / TEXT("Dolphin");
        if (!IFileManager::Get().MakeDirectory(*User, true) || !FPaths::FileExists(Exe) || !FPaths::FileExists(Disc))
        {
            Message(TEXT("The installed Dolphin emulator, disc, or save folder is unavailable."));
            return;
        }
        const FString Args = FString::Printf(TEXT("-b -u \"%s\" -C Dolphin.Display.Fullscreen=False -C Dolphin.Display.RenderToMain=False -C Dolphin.Interface.ConfirmStop=False -e \"%s\""), *User, *Disc);
        GamecastWindowAt = Now;
        GamecastProcess = FPlatformProcess::CreateProc(*Exe, *Args, false, false, false, &GamecastProcessId, 0, *Working, nullptr);
        if (!GamecastProcess.IsValid()) Message(TEXT("The installed Dolphin emulator could not start."));
        return;
    }
    const FString RomSource = Root / TEXT("Games") / GamecastLibrary[GamecastSelection].File;
    const FString Saves = bGamecast2 ? SaveFolder() / TEXT("Gamecast2") : SaveFolder();
    const FString Working = bGamecast2 ? Root / TEXT("DeSmuME") : Root / TEXT("mGBA");
    const FString Exe = bGamecast2 ? Working / TEXT("DeSmuME_0.9.13_x64.exe") : Working / TEXT("mgba-sdl.exe");
    FString Rom = RomSource;
#if PLATFORM_WINDOWS
    if (bGamecast2)
    {
        const FString RomFolder = Saves / TEXT("Games");
        IFileManager::Get().MakeDirectory(*RomFolder, true);
        Rom = RomFolder / GamecastLibrary[GamecastSelection].File;
        if (!FPaths::FileExists(Rom) && !CreateHardLinkW(*Rom, *RomSource, nullptr))
            FPlatformFileManager::Get().GetPlatformFile().CopyFile(*Rom, *RomSource);
    }
#endif
    if (!FPaths::FileExists(Exe) || !FPaths::FileExists(Rom) || !IFileManager::Get().MakeDirectory(*Saves, true))
    {
        Message(bGamecast2 ? TEXT("DeSmuME, the game file, or its save folder is unavailable.") : TEXT("mGBA, the game file, or the save folder is unavailable."));
        return;
    }
    const FString Args = bGamecast2 ? FString::Printf(TEXT("\"%s\""), *Rom) :
        FString::Printf(TEXT("-3 -C \"savegamePath=%s\" -C \"savestatePath=%s\" -C \"screenshotPath=%s\" -C \"volume=%d\" \"%s\""),
            *Saves, *Saves, *Saves, FMath::RoundToInt(MusicVolume * 2.56f), *Rom);
    const FString RunDirectory = bGamecast2 ? Saves : Working;
#if PLATFORM_WINDOWS
    if (bGamecast2)
    {
        const FString Ini = Working / TEXT("desmume.ini");
        WritePrivateProfileStringW(L"Video", L"LCDsLayout", L"1", *Ini);
        WritePrivateProfileStringW(L"Video", L"Window Force Ratio", L"1", *Ini);
        WritePrivateProfileStringW(L"Display", L"ScreenGap", L"0", *Ini);
    }
#endif
    GamecastProcess = FPlatformProcess::CreateProc(*Exe, *Args, false, false, false, &GamecastProcessId, 0, *RunDirectory, nullptr);
    GamecastWindowAt = Now;
    if (!GamecastProcess.IsValid()) Message(bGamecast2 ? TEXT("DeSmuME could not start.") : TEXT("mGBA could not start."));
    else UE_LOG(LogTemp, Display, TEXT("RIFT_GAMECAST: %s launched %s"), bGamecast2 ? TEXT("DeSmuME") : TEXT("mGBA"), *GamecastLibrary[GamecastSelection].Title);
}

void ARiftHUD::StopGamecast(bool bForce)
{
    if (!GamecastProcess.IsValid()) return;
    if (FPlatformProcess::IsProcRunning(GamecastProcess))
    {
#if PLATFORM_WINDOWS
        if (HWND Window = static_cast<HWND>(GamecastWindow); Window && IsWindow(Window))
            PostMessageW(Window, WM_CLOSE, 0, 0);
        else if (bForce)
        {
            FGamecastSearch Search{GamecastProcessId};
            EnumWindows(FindGamecastWindow, reinterpret_cast<LPARAM>(&Search));
            if (Search.Handle) PostMessageW(Search.Handle, WM_CLOSE, 0, 0);
        }
#endif
        if (!bForce) return;
        for (int32 I = 0; I < 24 && FPlatformProcess::IsProcRunning(GamecastProcess); ++I) FPlatformProcess::SleepNoStats(0.025f);
        if (FPlatformProcess::IsProcRunning(GamecastProcess)) FPlatformProcess::TerminateProc(GamecastProcess);
    }
    FPlatformProcess::CloseProc(GamecastProcess);
    GamecastProcess.Reset();
    GamecastWindow = nullptr;
    GamecastProcessId = 0;
    GamecastKeyMask = 0;
    bGamecastF12Down = false;
}

void ARiftHUD::TickGamecast(APlayerController* PC)
{
    if (!GamecastProcess.IsValid()) return;
    if (!FPlatformProcess::IsProcRunning(GamecastProcess))
    {
        StopGamecast();
        return;
    }
#if PLATFORM_WINDOWS

    if (!GEngine || !GEngine->GameViewport) return;
    const TSharedPtr<SWindow> Window = GEngine->GameViewport->GetWindow();
    if (!Window || !Window->GetNativeWindow()) return;
    const HWND Parent = static_cast<HWND>(Window->GetNativeWindow()->GetOSWindowHandle());
    if (!Parent) return;
    if (!GamecastWindow)
    {
        FGamecastSearch Search{GamecastProcessId};
        EnumWindows(FindGamecastWindow, reinterpret_cast<LPARAM>(&Search));
        if (!Search.Handle)
        {
            if (Now - GamecastWindowAt > (bDolphin ? 60.0 : 7.0))
            {
                StopGamecast(true);
                Message(bDolphin ? TEXT("Dolphin did not open a game display.") : bGamecast2 ? TEXT("DeSmuME did not open a display window.") : TEXT("mGBA did not open a display window."));
            }
            return;
        }
        const LONG_PTR Style = GetWindowLongPtrW(Search.Handle, GWL_STYLE);
        SetWindowLongPtrW(Search.Handle, GWL_STYLE,
            (Style & ~(WS_CHILD | WS_CAPTION | WS_THICKFRAME | WS_SYSMENU | WS_MINIMIZEBOX | WS_MAXIMIZEBOX)) | WS_POPUP | WS_VISIBLE);
        const LONG_PTR Extended = GetWindowLongPtrW(Search.Handle, GWL_EXSTYLE);
        SetWindowLongPtrW(Search.Handle, GWL_EXSTYLE, (Extended & ~WS_EX_APPWINDOW) | WS_EX_TOOLWINDOW);
        // A borderless owned window keeps mGBA's SDL swap chain visible above Unreal's back buffer.
        SetWindowLongPtrW(Search.Handle, GWLP_HWNDPARENT, reinterpret_cast<LONG_PTR>(Parent));
        GamecastWindow = Search.Handle;
        if (bDolphin) SetForegroundWindow(Search.Handle);
        if (bGamecast2)
        {
            SetMenu(Search.Handle, nullptr);
            EnumChildWindows(Search.Handle, HideGamecastToolbar, 0);
            SetForegroundWindow(Search.Handle);
            UE_LOG(LogTemp, Display, TEXT("RIFT_GAMECAST: DeSmuME focused for GAMECAST 2."));
        }
        UE_LOG(LogTemp, Display, TEXT("RIFT_GAMECAST: emulator attached to CRT viewport."));
    }
    const HWND Child = static_cast<HWND>(GamecastWindow);
    if (!IsWindow(Child)) { GamecastWindow = nullptr; GamecastWindowAt = Now; return; }
    if (!bDolphin)
    {
        const bool bUp = Pad.Dpad.Y < 0 || Pad.Stick.Y < -0.45f;
        const bool bDown = Pad.Dpad.Y > 0 || Pad.Stick.Y > 0.45f;
        const bool bLeft = Pad.Dpad.X < 0 || Pad.Stick.X < -0.45f;
        const bool bRight = Pad.Dpad.X > 0 || Pad.Stick.X > 0.45f;
        SetGamecastKey(Child, GamecastKeyMask, 0, VK_UP, bUp);
        SetGamecastKey(Child, GamecastKeyMask, 1, VK_DOWN, bDown);
        SetGamecastKey(Child, GamecastKeyMask, 2, VK_LEFT, bLeft);
        SetGamecastKey(Child, GamecastKeyMask, 3, VK_RIGHT, bRight);
        SetGamecastKey(Child, GamecastKeyMask, 4, 'X', Pad.bConfirm);
        SetGamecastKey(Child, GamecastKeyMask, 5, 'Z', Pad.bBack && !Pad.bStart);
        SetGamecastKey(Child, GamecastKeyMask, 6, 'S', bGamecast2 && Pad.bSecondary);
        SetGamecastKey(Child, GamecastKeyMask, 7, 'A', bGamecast2 && Pad.bMenu);
        SetGamecastKey(Child, GamecastKeyMask, 8, VK_RETURN, Pad.bStart && !Pad.bBack);
        SetGamecastKey(Child, GamecastKeyMask, 9, bGamecast2 ? VK_RSHIFT : VK_BACK, Pad.bSelect);
        SetGamecastKey(Child, GamecastKeyMask, 10, bGamecast2 ? 'Q' : 'A', Pad.bL);
        SetGamecastKey(Child, GamecastKeyMask, 11, bGamecast2 ? 'W' : 'S', Pad.bR);
        const bool bF12 = (GetAsyncKeyState(VK_F12) & 0x8000) != 0;
        if (bF12 && !bGamecastF12Down) { StopGamecast(); return; }
        bGamecastF12Down = bF12;
    }

    if (bDolphin && (GetAsyncKeyState(VK_F12) & 0x8000)) { StopGamecast(); return; }
    const float Left = bDolphin ? 245.0f : bGamecast2 ? 247.0f : 290.0f;
    const float Top = bDolphin ? 150.0f : bGamecast2 ? 265.5f : 153.0f;
    const float ViewWidth = bDolphin ? 988.0f : bGamecast2 ? 984.0f : 888.0f;
    const float ViewHeight = bDolphin ? 594.0f : bGamecast2 ? 369.0f : 592.0f;
    POINT ScreenAt{LONG(FMath::RoundToInt(Origin.X + Left * Scale)), LONG(FMath::RoundToInt(Origin.Y + Top * Scale))};
    POINT Desired = ScreenAt;
    ClientToScreen(Parent, &Desired);
    RECT Current{};
    GetWindowRect(Child, &Current);
    const int32 W = FMath::RoundToInt(ViewWidth * Scale), H = FMath::RoundToInt(ViewHeight * Scale);
    if (Current.left != Desired.x || Current.top != Desired.y || Current.right - Current.left != W || Current.bottom - Current.top != H)
        SetWindowPos(Child, HWND_TOP, Desired.x, Desired.y, W, H, SWP_NOACTIVATE | SWP_FRAMECHANGED | SWP_SHOWWINDOW);
    if (PC && PC->WasInputKeyJustPressed(EKeys::F12)) StopGamecast();
#endif
}

bool ARiftHUD::HandleGamecast(const FHit& Hit)
{
    switch (Hit.Action)
    {
        case EAction::GamecastRow:
            GamecastSelection = Hit.A;
            return true;
        case EAction::GamecastPage:
            GamecastPage = FMath::Clamp(GamecastPage + Hit.A, 0, (GamecastLibrary.Num() - 1) / VisibleGames);
            GamecastSelection = GamecastPage * VisibleGames;
            return true;
        case EAction::GamecastPlay:
            LaunchGamecast();
            return true;
        case EAction::GamecastExit:
            if (GamecastProcess.IsValid())
            {
                StopGamecast(true);
                if (Hit.A == 0) return true;
            }
            ReturnStory();
            return true;
        default:
            return false;
    }
}

void ARiftHUD::DrawGamecast()
{
    Picture(bGamecast2 ? TEXT("gamecast2/cabinet") : TEXT("gamecast/cabinet"), {0, 0, 1600, 900});
    if (bDolphin) Box({245,150,988,594}, FColor(58,25,91));
    Label(bDolphin ? TEXT("Gamecast PS Series X") : bGamecast2 ? TEXT("GAMECAST 2") : TEXT("GAMECAST"), 738, 780, 15, Paper, 1);
    if (bDolphin) Label(TEXT("DOLPHIN"), 1328, 174, 17, Gold, 1);
    else if (bGamecast2)
        Label(TEXT("NINTENDO DS"), 1328, 174, 17, Gold, 1);
    else
    {
        Label(TEXT("GAME BOY"), 1335, 166, 14, Gold, 1);
        Label(TEXT("ADVANCE"), 1335, 184, 14, Gold, 1);
    }
    if (GamecastProcess.IsValid())
    {
        Label(bDolphin ? TEXT("PLAYING IN DOLPHIN") : bGamecast2 ? TEXT("DUAL-SCREEN CARTRIDGE") : TEXT("TUNING CARTRIDGE"), 739, 414, 27, Aqua, 1);
        Button({1074, 793, 173, 35}, TEXT("Stop Game"), EAction::GamecastExit);
        Button({884, 793, 173, 35}, TEXT("Power Off"), EAction::GamecastExit, 1);
        Fit(GamecastLibrary[GamecastSelection].Title, {275, 800, 658, 30}, 17, Paper);
        Label(bDolphin ? TEXT("F12 returns to the disc library.") : bGamecast2 ? TEXT("F12 or controller Back + Start returns to the library. Click to focus; mouse simulates touch." ) : TEXT("Click to focus. F12 or controller Back + Start returns to the library."), 800, 858, 15, Paper, 1);
        if (bGamecast2)
        {
            Label(TEXT("TOP SCREEN"), 490, 227, 17, Aqua, 1);
            Label(TEXT("TOUCH SCREEN"), 984, 227, 17, Aqua, 1);


        }
        return;
    }
    const double Boot = Now - GamecastBootAt;
    if (Boot < 2.30)
    {
        const float Open = FMath::Clamp(float(Boot) / 0.43f, 0.0f, 1.0f);
        const float Title = FMath::Clamp(float(Boot - 0.25) * 4, 0.0f, 1.0f);
        Box({261,168,958,568}, bDolphin ? FColor(52,22,80) : FColor(17, 37, 49));
        Box({265,449 - 260 * Open,950,520 * Open}, bDolphin ? FColor(77,36,110) : FColor(24, 62, 66));
        Ring({737,425},127,60,FColor(92, 173, 165),2,0.9f,float(Boot));
        Label(bDolphin ? TEXT("Gamecast PS Series X") : bGamecast2 ? TEXT("GAMECAST 2") : TEXT("GAMECAST"), 737, 372, bDolphin ? 56 : 88, FLinearColor(0.49, 0.89, 0.76, Title), 1, true);
        Label(bDolphin ? TEXT("DOLPHIN SYSTEM") : bGamecast2 ? TEXT("DUAL-SCREEN SYSTEM") : TEXT("CARTRIDGE SYSTEM"), 739, 487, 16, Paper, 1);
        Box({535,551,408,2}, FColor(54, 96, 98));
        Box({535,551,float(408 * FMath::Min(Boot / 2.25,1.0)),2}, Aqua);
        Button({1074, 793, 173, 35}, TEXT("Power Off"), EAction::GamecastExit);
    }
    else
    {
        Label(bDolphin ? TEXT("Gamecast PS Series X Library") : bGamecast2 ? TEXT("GAMECAST 2 Library") : TEXT("Game Library"), 274, 164, 31, Paper);
        const FString Count = bDolphin ? FString::Printf(TEXT("%d DISCS"), GamecastLibrary.Num()) : bGamecast2 ? FString::Printf(TEXT("%d DS GAMES"), GamecastLibrary.Num()) :
            FString::Printf(TEXT("%d CARTRIDGES"), GamecastLibrary.Num());
        Label(Count, 1199, 175, 15, Aqua, 2);
        Box({273, 211, 925, 1}, Aqua);
        const int32 Start = GamecastPage * VisibleGames;
        for (int32 I = 0; I < VisibleGames && GamecastLibrary.IsValidIndex(Start + I); ++I)
        {
            const int32 Id = Start + I;
            const FFrame Row{275, 226 + I * 41.0f, 484, 37};
            const bool bHover = Row.Has(Mouse);
            const bool bFocus = bUsingGamepad && PadFocus.IsSet() && PadFocus->Action == EAction::GamecastRow && PadFocus->A == Id;
            if (bHover || bFocus) GamecastSelection = Id;
            const bool bOn = GamecastSelection == Id;
            Box(Row, bOn ? FColor(38, 83, 84) : I % 2 ? FColor(30, 43, 55) : FColor(25, 39, 51));
            if (bOn) Box({Row.X, Row.Y + 2, 3, Row.H - 4}, Aqua);
            Fit(GamecastLibrary[Id].Title, {Row.X + 15, Row.Y + 4, Row.W - 32, 28}, 17, bOn ? Aqua : Paper);
            Register(Row, EAction::GamecastRow, Id);
        }
        const FGamecastGame& Game = GamecastLibrary[GamecastSelection];
        const FFrame Preview = bGamecast2 ? FFrame{882, 228, 218, 270} : FFrame{789, 228, 405, 270};
        Box({778, 218, 427, 295}, FColor(10, 14, 21));
        Picture(Game.Image, Preview, FLinearColor::White, false, !bGamecast2);
        Stroke(Preview, Aqua, 2);
        Paragraph(Game.Title, bGamecast2 ? FFrame{786, 514, 414, 61} : FFrame{787, 514, 405, 86}, 25, Paper);
        Button({786, bGamecast2 ? 589.0f : 606.0f, 408, 48}, bDolphin ? TEXT("Play Disc") : bGamecast2 ? TEXT("Play DS Game") : TEXT("Play Cartridge"), EAction::GamecastPlay, 0, true, true);
        Button({274, 670, 119, 40}, TEXT("Previous"), EAction::GamecastPage, -1, GamecastPage > 0);
        Label(FString::Printf(TEXT("%d / %d"), GamecastPage + 1, (GamecastLibrary.Num() + VisibleGames - 1) / VisibleGames),
            509, 678, 15, Aqua, 1);
        Button({639, 670, 119, 40}, TEXT("Next"), EAction::GamecastPage, 1,
            (GamecastPage + 1) * VisibleGames < GamecastLibrary.Num());
        Button({1074, 793, 173, 35}, TEXT("Power Off"), EAction::GamecastExit);
        if (Now < HintUntil) Fit(Hint, {269, 799, 783, 30}, 16, Gold);
        Label(bDolphin ? TEXT("Select a disc and press Play Disc.") : bGamecast2 ? TEXT("Choose a game to preview it. Press Play DS Game to start." ) : TEXT("Choose a game to preview it. Press Play Cartridge to start."), 800, 858, 15, Paper, 1);
    }
    for (int32 Y = 150; Y < 744; Y += 4)
        if (!bGamecast2 || (Y < 214 || Y > 513))
            Box({245, float(Y), 988, 1}, FLinearColor(0.01f, 0.02f, 0.025f, 0.10f));
}

void ARiftHUD::UpdateGamecastReview()
{
    if (Now < ReviewAt) return;
    const FString Dir = FPaths::ConvertRelativePathToFull(LastScreenRequest);
    IFileManager::Get().MakeDirectory(*Dir, true);
    const auto Shot = [this,&Dir](const TCHAR* Name, EView Expected, bool bState=true)
    {
        CaptureReview(Dir / Name, Expected, bState);
    };
    const bool bBoot=!GamecastProcess.IsValid() && Now-GamecastBootAt<2.30;
    const bool bLibrary=!GamecastProcess.IsValid() && !bBoot && !GamecastLibrary.IsEmpty();
    ReviewAt = Now + 0.48;
    if (FParse::Param(FCommandLine::Get(), TEXT("RiftPSReview")))
    {
        if (ReviewStep == 0)
        {
            OpenGamecast(2);
            ReviewAt = Now + 3.0;
        }
        else if (ReviewStep == 1)
        {
            Shot(TEXT("ps-library.png"), EView::Gamecast, bDolphin && bLibrary);
        }
        else if (ReviewStep == 2)
        {
            LaunchGamecast();
            ReviewAt = Now + 20.0;
        }
        else
        {
            const bool bPassed = GamecastLibrary.Num() == 26 && GamecastWindow && GamecastProcess.IsValid() && FPlatformProcess::IsProcRunning(GamecastProcess);
            UE_LOG(LogTemp, Display, TEXT("RIFT_PS_REVIEW: %s, games=%d"), bPassed ? TEXT("PASS") : TEXT("FAIL"), GamecastLibrary.Num());
            StopGamecast(true);
            bGamecastReview = false;
            FPlatformMisc::RequestExitWithStatus(false, bPassed ? 0 : 1);
        }
        ++ReviewStep;
        return;
    }
    switch (ReviewStep++)
    {
        case 0:
            Campaign = FRiftCampaign{};
            Campaign.New();
            Campaign.Chapter = FMath::Clamp(WorldReviewChapter, 0, FRiftCampaign::Chapters - 1);
            Campaign.WorldRoom = Overworld.Chapters[Campaign.Chapter].IndexOfByPredicate([](const FRiftWorldArea& Area)
            {
                return Area.Name == TEXT("Your Home");
            });
            if (Campaign.WorldRoom == INDEX_NONE) { FPlatformMisc::RequestExitWithStatus(false, 1); return; }
            ReturnStory();
            break;
        case 1: Shot(TEXT("01-home.png"), EView::Story, !GamecastProcess.IsValid() && CurrentArea().Name==TEXT("Your Home")); break;
        case 2: OpenGamecast(); ReviewAt = Now + 0.72; break;
        case 3: Shot(TEXT("02-startup.png"), EView::Gamecast, !bDolphin && !bGamecast2 && bBoot); ReviewAt = Now + 1.85; break;
        case 4: Shot(TEXT("03-library.png"), EView::Gamecast, !bDolphin && !bGamecast2 && bLibrary); break;
        case 5:
            GamecastSelection = 15;
            GamecastPage = 1;
            LaunchGamecast();
            ReviewAt = Now + 10.5;
            break;
        case 6:
            UE_LOG(LogTemp, Display, TEXT("RIFT_GAMECAST_REVIEW %s: games=%d"), GamecastWindow ? TEXT("PASS") : TEXT("FAIL"), GamecastLibrary.Num());
            HandleGamecast({{}, EAction::GamecastExit, 1, 0});
            UE_LOG(LogTemp, Display, TEXT("RIFT_GAMECAST_HOME %s"),
                View == EView::Story && CurrentArea().Name == TEXT("Your Home") && !GamecastProcess.IsValid() ? TEXT("PASS") : TEXT("FAIL"));
            break;
        case 7: Shot(TEXT("04-home-return.png"), EView::Story, !GamecastProcess.IsValid() && CurrentArea().Name==TEXT("Your Home")); break;
        case 8: OpenGamecast(true); ReviewAt = Now + 0.72; break;
        case 9: Shot(TEXT("05-gamecast-2-startup.png"), EView::Gamecast, bGamecast2 && bBoot); ReviewAt = Now + 1.85; break;
        case 10:
            bGamecast2 = true;
            GamecastLibrary.Reset();
            bReady &= LoadGamecast() && GamecastLibrary.Num() == 31;
            Shot(TEXT("06-gamecast-2-library.png"), EView::Gamecast, bGamecast2 && bLibrary && GamecastLibrary.Num()==31);
            break;
        case 11:
            GamecastSelection = 22;
            GamecastPage = 2;
            LaunchGamecast();
            ReviewAt = Now + 10.5;
            break;
        case 12:
            UE_LOG(LogTemp, Display, TEXT("RIFT_GAMECAST_2_REVIEW %s: dual-screen=%d games=%d emulator-window=%d"),
                GamecastWindow && FPlatformProcess::IsProcRunning(GamecastProcess) ? TEXT("PASS") : TEXT("FAIL"),
                bGamecast2, GamecastLibrary.Num(), GamecastWindow != nullptr);
            Shot(TEXT("07-gamecast-2-play.png"), EView::Gamecast, bGamecast2 && GamecastProcess.IsValid() && GamecastWindow && FPlatformProcess::IsProcRunning(GamecastProcess));
            ReviewAt = Now + 0.55;
            break;
        case 13:
            HandleGamecast({{}, EAction::GamecastExit, 1, 0});
            UE_LOG(LogTemp, Display, TEXT("RIFT_GAMECAST_2_HOME %s"),
                View == EView::Story && CurrentArea().Name == TEXT("Your Home") && !GamecastProcess.IsValid() ? TEXT("PASS") : TEXT("FAIL"));
            ReviewAt = Now + 0.75;
            break;
        case 14: Shot(TEXT("08-back-home.png"), EView::Story, !GamecastProcess.IsValid() && CurrentArea().Name==TEXT("Your Home")); break;
        default: FPlatformMisc::RequestExit(false); break;
    }
}
