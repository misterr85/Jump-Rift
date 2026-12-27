#include "RiftGamepad.h"

#include "HAL/PlatformProcess.h"
#include "Misc/Paths.h"

namespace { constexpr uint32 GamepadSubsystem = 0x00002000; }

FRiftGamepad::~FRiftGamepad()
{
    if (Gamepad) Close(Gamepad);
    if (bReady) Quit(GamepadSubsystem);
    if (Library) FPlatformProcess::FreeDllHandle(Library);
}

bool FRiftGamepad::Initialize()
{
    if (bAttempted) return bReady;
    bAttempted = true;
#if PLATFORM_WINDOWS
    const FString Path = FPaths::ConvertRelativePathToFull(FPaths::ProjectContentDir() / TEXT("Duel/Input/SDL3.dll"));
    if (!FPaths::FileExists(Path)) return false;
    Library = FPlatformProcess::GetDllHandle(*Path);
    if (!Library) return false;
    const auto Bind = [this](auto& Entry, const TCHAR* Name)
    {
        Entry = reinterpret_cast<std::remove_reference_t<decltype(Entry)>>(FPlatformProcess::GetDllExport(Library, Name));
        return Entry != nullptr;
    };
    if (!Bind(Init, TEXT("SDL_InitSubSystem")) || !Bind(Quit, TEXT("SDL_QuitSubSystem")) ||
        !Bind(GetGamepads, TEXT("SDL_GetGamepads")) || !Bind(Free, TEXT("SDL_free")) ||
        !Bind(Open, TEXT("SDL_OpenGamepad")) || !Bind(Close, TEXT("SDL_CloseGamepad")) ||
        !Bind(Connected, TEXT("SDL_GamepadConnected")) || !Bind(Update, TEXT("SDL_UpdateGamepads")) ||
        !Bind(Type, TEXT("SDL_GetGamepadType")) || !Bind(Axis, TEXT("SDL_GetGamepadAxis")) ||
        !Bind(Button, TEXT("SDL_GetGamepadButton"))) return false;
    if (auto SetHint = reinterpret_cast<bool (*)(const char*, const char*)>(FPlatformProcess::GetDllExport(Library, TEXT("SDL_SetHint"))))
        SetHint("SDL_JOYSTICK_ALLOW_BACKGROUND_EVENTS", "1");
    bReady = Init(GamepadSubsystem);
    if (bReady) UE_LOG(LogTemp, Display, TEXT("RIFT_PAD: SDL gamepad support initialized."));
#endif
    return bReady;
}

bool FRiftGamepad::Read(FRiftPadState& State, double Now)
{
    if (!Initialize()) return false;
    Update();
    if (Gamepad && !Connected(Gamepad)) { Close(Gamepad); Gamepad = nullptr; }
    if (!Gamepad && Now >= NextScan)
    {
        NextScan = Now + 0.75;
        int32 Count = 0;
        uint32* Ids = GetGamepads(&Count);
        for (int32 I = 0; Ids && I < Count && !Gamepad; ++I) Gamepad = Open(Ids[I]);
        if (Ids) Free(Ids);
    }
    if (!Gamepad) return false;
    State.Stick = FVector2D(Axis(Gamepad, 0), Axis(Gamepad, 1)) / 32768.0;
    for (int32 I = 0; I <= 25; ++I) if (Button(Gamepad,I)) State.Buttons |= 1u << I;
    if (Axis(Gamepad,4) > 16384) State.Buttons |= 1u << 26;
    if (Axis(Gamepad,5) > 16384) State.Buttons |= 1u << 27;
    State.bConfirm = Button(Gamepad, 0);
    State.bBack = Button(Gamepad, 1);
    State.bSecondary = Button(Gamepad, 2);
    State.bMenu = Button(Gamepad, 3);
    State.bSelect = Button(Gamepad, 4);
    State.bStart = Button(Gamepad, 6);
    State.bL = Button(Gamepad, 9);
    State.bR = Button(Gamepad, 10);
    State.Dpad = FIntPoint(int32(Button(Gamepad, 14)) - int32(Button(Gamepad, 13)),
        int32(Button(Gamepad, 12)) - int32(Button(Gamepad, 11)));
    const int32 ControllerType = Type(Gamepad);
    State.bPlayStation = ControllerType >= 4 && ControllerType <= 6;
    return true;
}
