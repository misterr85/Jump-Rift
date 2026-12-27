#pragma once

#include "CoreMinimal.h"

namespace RiftRvsVisual
{
    inline constexpr int32 IntroFrameCount = 12;
    inline constexpr float IntroFrameSeconds = 0.14f;
    inline constexpr float FullIntroSeconds = IntroFrameCount * IntroFrameSeconds;
    inline constexpr float ShortIntroSeconds = 0.62f;

    inline FString IntroKey(int32 Frame)
    {
        return FString::Printf(TEXT("rvs_mask_intro%02d"), Frame);
    }

    inline int32 PowerForm(int32 Power)
    {
        return FMath::Clamp(Power / 1000 - 8, 0, 4);
    }

    inline FLinearColor FormAccent(int32 Form)
    {
        static const FColor Colors[] = {FColor(255, 131, 66), FColor(255, 209, 99),
            FColor(111, 230, 143), FColor(255, 90, 121), FColor(109, 178, 255)};
        return FLinearColor(Colors[Form]);
    }
}
