// Exercise the exact UI and dispatch fragments with small stand-ins, without Unreal.
#include "RiftChallenges.h"
#include <algorithm>
#include <cassert>
#include <cstdio>
#include <string>
#define TEXT(x) x
#define UTF8_TO_TCHAR(x) x
using TCHAR = char;
using int32 = int;
struct FString : std::string
{
    using std::string::string;
    FString(const std::string &s) : std::string(s) {}
    template <class... Args> static FString Printf(const char *fmt, Args... args)
    {
        char line[512];
        std::snprintf(line, sizeof line, fmt, args...);
        return line;
    }
};
namespace FMath
{
inline int Max(int a, int b) { return std::max(a, b); }
} // namespace FMath
struct Frame
{
    float x, y, w, h;
};
enum class EAction
{
    TutorialPage
};
struct Probe
{
    int TutorialPage = 3, LessonDetail = 0;
    int Gold = 1, Paper = 2, Mist = 3, Panel = 4, Ink = 5;
    RiftTrials::Session Trials100;
    bool active[400]{};
    void Box(Frame, int) {}
    void Fit(FString, Frame, int, int, int = 0) {}
    void Paragraph(FString, Frame, int, int) {}
    void Button(Frame r, FString, EAction, int code, bool enabled = true, bool = false)
    {
        assert(r.x >= 0 && r.y >= 0 && r.x + r.w <= 1600 && r.y + r.h <= 900);
        active[code] = enabled;
    }
    void render()
    {
        for (bool &x : active)
            x = false;
#include "challenge.inl"
    }
    void press(int code)
    {
        render();
        assert(active[code]);
        struct HitType
        {
            int A;
        } Hit{code};
        switch (EAction::TutorialPage)
        {
        case EAction::TutorialPage:
#include "challenge_actions.inl"
            if (code == 100)
                LessonDetail = 0;
            break;
        }
    }
};
int main()
{
    Probe review;
    review.press(300);
    review.render();
    assert(!review.active[308] && review.active[309]);
    auto best = [&]() {
        const auto& item = review.Trials100.Current();
        return item.secondValue > item.firstValue ? 304 : 303;
    };
    review.press(best() == 303 ? 304 : 303);
    review.press(309);
    assert(review.Trials100.index == 1);
    review.press(best() == 303 ? 304 : 303);
    review.press(308);
    assert(review.Trials100.index == 0 && review.Trials100.pending == 2);
    review.press(best());
    review.press(305);
    review.press(best() == 303 ? 304 : 303);
    assert(review.Trials100.pending == 1);
    review.press(308);
    assert(review.Trials100.index == 1);
    review.press(308);
    review.press(best());
    review.render();
    assert(!review.active[308] && review.Trials100.score == 0 && review.Trials100.attempts == 2);
    review.press(301);
    review.press(309);
    assert(review.Trials100.index == 2);

    Probe p;
    p.press(300);
    p.press(306);
    assert(p.Trials100.index == 160);
    p.press(307);
    for (int i = 0; i < 180; ++i)
    {
        assert(p.Trials100.index == i);
        p.press(303);
        p.render();
        assert(!p.active[303] && !p.active[304]);
        p.press(305);
        p.press(304);
        p.press(302);
    }
    assert(p.Trials100.attempts == 180 && p.Trials100.index == 0);
    p.render();
    assert(!p.active[309] && !p.active[308] && p.Trials100.pending == 0);
    assert(!p.Trials100.Seek(true) && !p.Trials100.Seek(false));
    puts("Miss review, unanswered navigation, wraparound and first-choice scoring passed");
    p.press(301);
    assert(p.Trials100.index == 179);
    p.press(100);
    assert(p.LessonDetail == 0);
    puts("180 menu cases, 360 choices, disabled choices, previous/next, 20-step jumps, return and "
         "button bounds passed with UI substitutes");
}
