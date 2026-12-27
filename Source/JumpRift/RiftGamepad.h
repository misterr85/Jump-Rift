#pragma once

#include "CoreMinimal.h"

struct FRiftPadState
{
    uint32 Buttons = 0;
    FVector2D Stick = {};
    FIntPoint Dpad = {};
    bool bConfirm = false, bBack = false, bSecondary = false, bMenu = false, bPlayStation = false;
    bool bStart = false, bSelect = false, bL = false, bR = false;
};

class FRiftGamepad
{
public:
    ~FRiftGamepad();
    bool Read(FRiftPadState& State, double Now);

private:
    bool Initialize();
    bool bAttempted = false, bReady = false;
    double NextScan = 0;
    void* Library = nullptr;
    void* Gamepad = nullptr;
    bool (*Init)(uint32) = nullptr;
    void (*Quit)(uint32) = nullptr;
    uint32* (*GetGamepads)(int32*) = nullptr;
    void (*Free)(void*) = nullptr;
    void* (*Open)(uint32) = nullptr;
    void (*Close)(void*) = nullptr;
    bool (*Connected)(void*) = nullptr;
    void (*Update)() = nullptr;
    int32 (*Type)(void*) = nullptr;
    int16 (*Axis)(void*, int32) = nullptr;
    bool (*Button)(void*, int32) = nullptr;
};
