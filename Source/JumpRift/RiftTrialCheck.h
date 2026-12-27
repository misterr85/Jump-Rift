#pragma once
#include "RiftChallenges.h"

namespace RiftTrials
{
// Return the first failing B number. Sessions are local to keep practice progress intact.
inline int CheckAll()
{
    static_assert(Total == 180);
    Session Run;
    Session Review;
    for (int Index = 0; Index < Total; ++Index)
    {
        const int Number = Index + 21;
        const Challenge& Item = Challenges[Index];
        bool ValidLeft = true;
        bool ValidRight = true;
        const int LeftValue = Simulate(Number, false, ValidLeft);
        const int RightValue = Simulate(Number, true, ValidRight);
        if (!ValidLeft || !ValidRight || LeftValue != Item.firstValue ||
            RightValue != Item.secondValue || LeftValue == RightValue || Run.index != Index)
            return Number;
        const int Winner = RightValue > LeftValue ? 1 : 0;
        if (!Run.Answer(Winner) || Run.Answer(1 - Winner) || Run.score != Index + 1)
            return Number;
        Run.Move(0);
        if (!Run.Answer(1 - Winner) || Run.attempts != Index + 1 || Run.score != Index + 1)
            return Number;
        if (Run.pending != 0 || Review.index != Index || !Review.Answer(1 - Winner) ||
            Review.pending != 1 || !Review.Seek(true) || Review.index != Index ||
            !Review.Answer(Winner) || Review.pending != 0 || Review.score != 0 ||
            Review.attempts != Index + 1 || Review.Seek(false) != (Index + 1 < Total))
            return Number;
        Run.Move(1);
    }
    return Run.index == 0 ? 0 : Total + 20;
}
}
