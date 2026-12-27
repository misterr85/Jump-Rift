#include "RiftHUD.h"

void ARiftHUD::DrawCursorTrail(FVector2D Pointer)
{
    const FLinearColor Gold = FColor(255, 190, 93);
    const FLinearColor Pearl = FColor(255, 250, 222);
    const float Softness = bReduceFlashes ? 0.40f : 1.0f;
    const auto Tint = [Softness](FLinearColor Color, float Alpha)
    {
        Color.A = Alpha * Softness;
        return Color;
    };
    const auto Star = [this, &Tint, Pearl](FVector2D C, float Radius, float Fade, float Angle)
    {
        const FVector2D Axis(FMath::Cos(Angle), FMath::Sin(Angle));
        const FVector2D Across(-Axis.Y, Axis.X);
        Line(C - Axis * Radius, C + Axis * Radius, Tint(Pearl, Fade), 1.3f);
        Line(C - Across * Radius * 0.65f, C + Across * Radius * 0.65f, Tint(Pearl, Fade * 0.85f), 1.0f);
    };
    CursorTrail.RemoveAll([this](const FCursorSample& Sample) { return Now - Sample.At > 0.40; });
    if (!bUsingGamepad && Pointer.X >= 0 && Pointer.Y >= 0 && Pointer.X < 1600 && Pointer.Y < 900)
    {
        if (CursorTrail.IsEmpty()) CursorTrail.Add({Pointer, Now});
        else
        {
            const FVector2D Previous = CursorTrail.Last().Point;
            const double Distance = FVector2D::Distance(Previous, Pointer);
            if (Distance > 245) CursorTrail.Reset();
            if (Distance >= 7)
            {
                const int32 Steps = Distance > 245 ? 1 : FMath::Clamp(FMath::FloorToInt(Distance / 10), 1, 7);
                for (int32 I = 1; I <= Steps; ++I)
                    CursorTrail.Add({FMath::Lerp(Previous, Pointer, double(I) / Steps), Now - 0.008 * (Steps - I)});
            }
        }
    }
    if (CursorTrail.Num() > 24) CursorTrail.RemoveAt(0, CursorTrail.Num() - 24);
    for (int32 I = 1; I < CursorTrail.Num(); ++I)
    {
        const FCursorSample& A = CursorTrail[I - 1];
        const FCursorSample& B = CursorTrail[I];
        const float T = FMath::Clamp(1.0f - float(Now - B.At) / 0.40f, 0.0f, 1.0f);
        const float Fade = T * T;
        Line(A.Point, B.Point, Tint(Gold, 0.29f * Fade), 2.8f * Fade + 0.55f);
        Line(A.Point, B.Point, Tint(Pearl, 0.48f * Fade), 0.8f);
        if (I % (bReduceFlashes ? 6 : 3) == 0)
        {
            const float Twinkle = 0.68f + 0.32f * FMath::Sin(float(Now * 18.0 + B.At * 29.0));
            const float Halo = 4.0f + 8.0f * Fade;
            Picture(TEXT("glow"), {float(B.Point.X) - Halo, float(B.Point.Y) - Halo, Halo * 2, Halo * 2},
                Tint(Gold, Fade * 0.62f));
            Star(B.Point + FVector2D(0, 4 * (I % 2 ? 1 : -1)), (2.0f + 3.2f * Fade) * Twinkle, Fade * 0.74f, I * 0.45f);
        }
    }

    const float Progress = float(Now - CursorSelection.At) / 0.48f;
    if (Progress < 0 || Progress >= 1) return;
    const float Fade = FMath::Square(1.0f - Progress);
    const float Spread = FMath::InterpEaseOut(8.0f, 54.0f, Progress, 2.0f);
    const FVector2D C = CursorSelection.Point;
    Picture(TEXT("glow"), {float(C.X) - Spread, float(C.Y) - Spread, Spread * 2, Spread * 2}, Tint(Gold, 0.8f * Fade));
    const int32 Count = bReduceFlashes ? 4 : 9;
    for (int32 I = 0; I < Count; ++I)
    {
        const float Angle = I * 2.39996f;
        const FVector2D Travel(FMath::Cos(Angle), FMath::Sin(Angle));
        const FVector2D Point = C + Travel * (Spread * (0.58f + 0.09f * (I % 5)));
        Star(Point, (5.6f + 1.2f * (I % 3)) * (0.7f + 0.3f * Fade), Fade, Angle + Progress);
    }
}
