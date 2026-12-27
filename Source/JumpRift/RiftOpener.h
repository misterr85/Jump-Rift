#pragma once

#include "CoreMinimal.h"

struct FRiftOpener
{
    bool bPending = false, bTiming = false;
    double StartAt = -1, ResultAt = -1;
    int32 MashRate = 10, MashPresses = 0, LastSweep = -1;
    TArray<int32> Stops;
    int32 RivalValues[3] = {};
    double RivalTimes[3] = {};

    void Reset(int32 Seed)
    {
        *this = {};
        FRandomStream Random(Seed);
        bPending = true;
        bTiming = Random.RandRange(0, 1) == 1;
        MashRate = Random.RandRange(10, 23);
        const int32 Accuracy = Random.RandRange(61, 100);
        for (int32 I = 0; I < 3; ++I)
        {
            RivalValues[I] = FMath::Clamp(Accuracy + Random.RandRange(-6, 6), 61, 100);
            const int32 Sweep = 2 * I + Random.RandRange(0, 1);
            RivalTimes[I] = (Sweep + RivalValues[I] / 100.0) * 0.5;
        }
    }

    static int32 Meter(double Elapsed)
    {
        return FMath::Clamp(FMath::RoundToInt(FMath::Frac(Elapsed * 2.0) * 100.0), 0, 100);
    }

    void Press(double Elapsed, int32 Count)
    {
        if (Count <= 0 || Elapsed < 0 || Elapsed >= 3) return;
        if (!bTiming) { MashPresses += Count; return; }
        const int32 Sweep = FMath::FloorToInt(Elapsed * 2);
        if (Stops.Num() < 3 && LastSweep != Sweep)
        {
            Stops.Add(Meter(Elapsed));
            LastSweep = Sweep;
        }
    }

    int32 Score() const
    {
        if (!bTiming) return MashPresses;
        int32 Total = 0;
        for (int32 Stop : Stops) Total += Stop;
        return Total;
    }

    int32 RivalScore(double Elapsed) const
    {
        if (!bTiming) return FMath::FloorToInt(FMath::Clamp(Elapsed, 0.0, 3.0) * MashRate);
        int32 Total = 0;
        for (int32 I = 0; I < 3; ++I) if (Elapsed >= RivalTimes[I]) Total += RivalValues[I];
        return Total;
    }
};
