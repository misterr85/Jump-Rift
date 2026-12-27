#include "RiftHUD.h"
#include "CanvasItem.h"
#include "Engine/Canvas.h"
#include "Engine/Texture2D.h"

namespace
{
    const FLinearColor Ink = FColor(16, 18, 29), Panel = FColor(28, 31, 47);
    const FLinearColor Gold = FColor(251, 189, 106), Paper = FColor(250, 236, 218), Mist = FColor(180, 191, 209);
    struct FLesson { const TCHAR* Title; const TCHAR* Text; };
    constexpr FLesson Lessons[] = {
        {TEXT("Choose a mode"), TEXT("Story starts with character creation and ten worlds to explore. Arcade has an opponent ladder for each world, including The RVS Crew. Start the Trigun practice match in Arcade to try the board with Vash already in play.")},
        {TEXT("Summon a character"), TEXT("Select a character from your hand and choose a free character slot. You can summon three times per turn. The higher printed ATK or DEF sets the cost. Up to 2,000 is free. 2,001–3,500 costs one ally and above 3,500 costs two. Select those allies first.")},
        {TEXT("Use magic and character abilities"), TEXT("Put magic in a Magic slot, then select it to activate it. Choose a target when prompted. Select a Theater in your hand and use the center slot to change arenas. To use Vash's ability, select him in Main Phase, choose Sacrifice Ally, then choose an ally.")},
        {TEXT("Attack and end your turn"), TEXT("Choose Enter Battle, select an allied attacker, then select a rival. ATK reduces the rival's remaining DEF. A card falls at zero unless an effect saves it. Attack LP directly when the rival field is empty. Choose End Turn to pass play.")},
        {TEXT("Explore and challenge rivals"), TEXT("Walk with WASD, arrows, or the left stick. Press E, A, or Cross near a rival, door, chest, or pier. Take the skiff across navigable water. Win all 25 duels in a world to open its next gate.")},
        {TEXT("Build and rank your deck"), TEXT("Open Deck Editor from Options. Select cards from your bank to build a 30–40 card deck. Merge ten spare rank-1 duplicates into an identical card to raise its rank. Each character rank adds 200 ATK and 200 DEF.")},
        {TEXT("Earn credits and visit the shop"), TEXT("Story and Arcade pay 100 credits per win and 25 per loss. Singles cost 550, 1100 or 1600 by tribute tier. Four-card packs cost 2200. Cosmetics and resident looks cost 1000. Standard character models cost 10000 before special unlocks.")},
    };
}

void ARiftHUD::DrawTutorial()
{
    Picture(TEXT("title"), {0,0,1600,900}, FLinearColor(0.40,0.37,0.48,1), false, true);
    Box({0,0,1600,900}, FLinearColor(0.018,0.022,0.039,0.81));
    FrontHeader(TEXT("How To Play"), FString::Printf(TEXT("LESSON %d / %d"), TutorialPage + 1, UE_ARRAY_COUNT(Lessons)));
    Button({1240, 23, 153, 44}, TEXT("Options"), EAction::Options);
    const FLesson& Lesson = Lessons[TutorialPage];
    Box({38,128,1524,645}, Panel);
    Stroke({38,128,1524,645}, Gold);
    const FFrame Capture{62,153,1037,583};
    Picture(FString::Printf(TEXT("tutorial/%d"), TutorialPage), Capture, FLinearColor::White, false, true);
    Stroke(Capture, FLinearColor(0.72,0.52,0.38,0.80), 2);
    Fit(Lesson.Title, {1130,162,400,83}, 30, Gold);
    Paragraph(Lesson.Text, {1130,272,386,364}, 22, Paper);
    if (TutorialPage == 3 && LessonDetail < 5)
    {
        Button({1128,646,194,48}, TEXT("Target DEF"), EAction::TutorialPage, 101, true, LessonDetail == 1);
        Button({1330,646,194,48}, TEXT("End Turn"), EAction::TutorialPage, 102, true, LessonDetail == 2);
        Button({1128,702,194,48}, TEXT("Ward test"), EAction::TutorialPage, 103, true, LessonDetail >= 3);
        Button({1330,702,194,48}, TEXT("Full board"), EAction::TutorialPage, 100, true, LessonDetail == 0);
        if (LessonDetail == 1 || LessonDetail == 2)
        {
            const bool Target25 = LessonDetail == 1;
            UTexture2D* Board25 = Texture(TEXT("tutorial/3"));
            if (Board25 && Board25->GetResource())
            {
                // Normalized windows on the 1600 x 900 lesson board.
                const FVector2D Begin25 = Target25 ? FVector2D(900,355) : FVector2D(1120,630);
                const FVector2D Size25 = Target25 ? FVector2D(640,360) : FVector2D(480,270);
                const FVector2D Frame25(1600,900);
                FCanvasTileItem Tile25(Origin + FVector2D(Capture.X,Capture.Y)*Scale,Board25->GetResource(),
                    FVector2D(Capture.W,Capture.H)*Scale,Begin25/Frame25,(Begin25+Size25)/Frame25,FLinearColor::White);
                Tile25.BlendMode = SE_BLEND_Translucent;
                Canvas->DrawItem(Tile25);
                Box({62,153,1037,60},Ink);
                Fit(Target25 ? TEXT("DEF / Read the current value before the maximum") :
                    TEXT("End Turn / Pass play to your rival"), {84,163,995,42},31,Paper,1);
            }
        }
        if (LessonDetail >= 3)
        {
            Box(Capture,Ink);
            Fit(TEXT("1,500 ATK   /   1,200 remaining DEF"), {86,195,989,64},45,Paper,1);
            Fit(TEXT("Which defender stays on the board?"),{86,268,989,48},31,Gold,1);
            for (int32 L=0; L<2; ++L)
            {
                const float X25 = 105.f + 495.f*L;
                Box({X25,350,454,228},Panel);
                Fit(L ? TEXT("With Ward") : TEXT("No protection"),{X25,375,454,40},30,Paper,1);
                Fit(LessonDetail == 3 ? TEXT("1,200 DEF") : L ? TEXT("1 DEF / Ward spent") : TEXT("0 DEF / Falls"),
                    {X25+10,442,434,60},36,L ? Gold : Paper,1);
                Box({X25+42,526,370,12},Ink);
                if (LessonDetail == 3 || L) Box({X25+42,526,LessonDetail == 3 ? 370.f : 4.f,12},Gold);
            }
            Button({365,617,422,64},LessonDetail == 3 ? TEXT("Reveal result") : TEXT("Try again"),
                EAction::TutorialPage,LessonDetail == 3 ? 104 : 103,true,true);
        }
    }
    if (TutorialPage == 3)
    {
        Button({270,797,300,49}, TEXT("Reaction practice"), EAction::TutorialPage, 200);
        if (LessonDetail == 5)
        {
            const auto& G40=Lab40.Game;
            Box({38,128,1524,645},Panel);
            Fit(UTF8_TO_TCHAR(Lab40.Title()),{60,143,1480,47},32,Gold,1);
            for (int32 S40=0;S40<2;++S40)
            {
                const float Y40=202.f+S40*96.f;
                Box({72,Y40,1456,88},Ink);
                Fit(FString::Printf(TEXT("%s %d / %d LP"),G40.Active==S40?TEXT("Turn"):TEXT("Seat"),
                    S40+1,G40.Life[S40]),{84,Y40+17,300,54},27,G40.Active==S40?Gold:Paper,1);
                for (int32 L40=0;L40<2;++L40)
                {
                    const auto& F40=G40.Board[S40][L40];
                    const float X40=400.f+L40*555.f;
                    const FString Stats40=F40.Id?FString::Printf(TEXT("Lane %d / ID %d / %s / %d ATK / %d DEF"),
                        L40+1,F40.Id,F40.Spent?TEXT("spent"):TEXT("ready"),F40.Attack(),F40.Defense()):FString(TEXT("Empty"));
                    Fit(Stats40,{X40,Y40+19,535,50},23,F40.Id && F40.Id==G40.Selected?Gold:Paper,1);
                }
            }
            Fit(UTF8_TO_TCHAR(G40.Note),{60,410,1480,40},29,Paper,1);
            Fit(FString::Printf(TEXT("Strike %d   /   Source %d   /   Target %d   /   Power %d   /   Hits %d"),
                G40.Serial,G40.Source,G40.Target,G40.Impact,G40.Hits),{60,456,1480,36},21,Mist,1);
            for (int32 J40=0;J40<Lab40.Buttons;++J40)
                if (*Lab40.Caption(J40))
                    Button({82.f+(J40%4)*365.f,508.f+(J40/4)*61.f,348,53},UTF8_TO_TCHAR(Lab40.Caption(J40)),
                        EAction::TutorialPage,210+J40);
            Button({1030,797,284,49},TEXT("Back to lesson"),EAction::TutorialPage,100);
        }
    }
    if (TutorialPage == 3 && LessonDetail != 5)
    {
        if (LessonDetail != 6)
            Button({1030,797,284,49},TEXT("Rule challenges"),EAction::TutorialPage,300);
        else
        {
            Box({38,128,1524,645}, Panel);
            const auto& Trial100 = Trials100.Current();
            const int32 Index100 = Trials100.index;
            const bool Done100 = Trials100.picked >= 0;
            static const TCHAR* const Topics100[] = {TEXT("Formation"), TEXT("Summoning"), TEXT("Attack tactics"),
                TEXT("Ward and DEF"), TEXT("Set Magic"), TEXT("Theaters"), TEXT("Draw strategy"), TEXT("Crew tactics"), TEXT("Boss counterplay")};
            Fit(FString::Printf(TEXT("R%d   /   B%03d   /   %s"),41+Index100/2,21+Index100,Topics100[Index100/20]),
                {84,160,960,44},32,Gold);
            Fit(FString::Printf(TEXT("Score %d / %d   /   %d of 180"),Trials100.score,Trials100.attempts,Index100+1),
                {1040,166,440,36},24,Mist,2);
            Box({84,230,1432,172},Ink);
            Paragraph(UTF8_TO_TCHAR(Trial100.question),{112,254,1360,112},34,Paper);
            Fit(FString(TEXT("Maximize  /  ")) + UTF8_TO_TCHAR(Trial100.metric),{110,354,1360,36},24,Gold);
            for (int32 Side100=0;Side100<2;++Side100)
            {
                const float X100=84.f+Side100*730.f;
                const char* Caption100=Side100?Trial100.right:Trial100.left;
                Button({X100,431,702,74},UTF8_TO_TCHAR(Caption100),EAction::TutorialPage,303+Side100,
                    !Done100,Trials100.picked==Side100);
                if (Done100)
                {
                    const int32 Value100=Side100?Trial100.secondValue:Trial100.firstValue;
                    const bool Best100=Value100==FMath::Max(Trial100.firstValue,Trial100.secondValue);
                    Fit(FString::Printf(TEXT("%d   /   %s"),Value100,Best100?TEXT("Best result"):TEXT("Other result")),
                        {X100,518,702,54},30,Best100?Gold:Paper,1);
                }
            }
            const int32 Unseen100 = RiftTrials::Total - Trials100.attempts;
            Button({84,584,330,54},FString::Printf(TEXT("Review misses (%d)"),Trials100.pending),
                EAction::TutorialPage,308,Trials100.pending > 0);
            Button({1162,584,330,54},FString::Printf(TEXT("Unanswered (%d)"),Unseen100),
                EAction::TutorialPage,309,Unseen100 > 0);
            const TCHAR* Progress100 = !Unseen100 && !Trials100.pending
                ? TEXT("All 180 solved! Your first-choice score is final.")
                : Trials100.seen[Index100] && !Trials100.mastered[Index100]
                    ? TEXT("Retry and choose the best result to clear this miss.")
                    : TEXT("Only your first choice counts toward your score.");
            Fit(Progress100,{430,591,716,36},22,Mist,1);
            Button({84,672,252,56},TEXT("Back 20"),EAction::TutorialPage,306);
            Button({362,672,252,56},TEXT("Previous trial"),EAction::TutorialPage,301);
            Button({640,672,252,56},TEXT("Retry"),EAction::TutorialPage,305,Done100);
            Button({918,672,252,56},TEXT("Next trial"),EAction::TutorialPage,302,true,true);
            Button({1196,672,296,56},TEXT("Forward 20"),EAction::TutorialPage,307);
            Button({1030,797,284,49},TEXT("Back to lesson"),EAction::TutorialPage,100);
        }
    }
    Button({62,797,187,49}, TEXT("Previous"), EAction::TutorialPage, -1, TutorialPage > 0);
    Label(FString::Printf(TEXT("%d / %d"), TutorialPage + 1, UE_ARRAY_COUNT(Lessons)), 799, 807, 23, Mist, 1);
    Button({1345,797,186,49}, TEXT("Next"), EAction::TutorialPage, 1, TutorialPage + 1 < UE_ARRAY_COUNT(Lessons), true);
}

void ARiftHUD::FinishCredits()
{
    Campaign.bSawCredits = true;
    SaveCampaign();
    ReturnStory();
    Message(TEXT("Factory elevator online. Find it on the ground floor."));
}

void ARiftHUD::DrawCredits()
{
    const double T = Now - CreditsAt;
    Box({0,0,1600,900}, Ink);
    if (bTrueCredits)
    {
        const int32 Shot = FMath::Min(15, int32(T / 2));
        Picture(FString::Printf(TEXT("storycredits/%02d"), Shot), {0,0,1600,900}, FLinearColor::White, false, true);
        Box({0,0,1600,900}, FLinearColor(0.015,0.012,0.030,0.50));
        Box({0,0,520,900}, FLinearColor(0.015,0.012,0.030,0.82));
        const float Y = 830 - float(T) * 29;
        Label(TEXT("JUMP RIFT"), 65, Y, 57, Gold);
        Label(TEXT("THE JUMPVERSE RESTORED"), 65, Y + 90, 24, Paper);
        Label(TEXT("Story Campaign"), 65, Y + 206, 21, Mist);
        Label(Campaign.Name, 65, Y + 245, 34, Paper);
        Label(TEXT("Duel design, art and voices"), 65, Y + 375, 21, Mist);
        Label(TEXT("Jump Rift"), 65, Y + 414, 34, Paper);
        Label(TEXT("Thank you for playing"), 65, Y + 640, 29, Gold);
        if (T >= 32) Button({1210,795,310,54}, TEXT("Return to Story"), EAction::CreditsNext, 0, true, true);
        return;
    }
    if (T < 6.4)
    {
        Picture(FString::Printf(TEXT("storycredits/%02d"), FMath::Min(3, int32(T / 1.6))),
            {0,0,1600,900}, FLinearColor::White, false, true);
        Box({0,0,1600,900}, FLinearColor(0.017,0.014,0.027,0.69));
        const float Y = 686 - T * 94;
        Label(TEXT("JUMP RIFT"), 800, Y, 64, Gold, 1);
        Label(TEXT("THE HALF COUNT"), 800, Y + 95, 31, Paper, 1);
        Label(TEXT("Story, voices and duel design"), 800, Y + 207, 23, Mist, 1);
        Label(TEXT("The JumpVerse coalition"), 800, Y + 248, 29, Paper, 1);
        Label(TEXT("Thank you for playing"), 800, Y + 370, 34, Gold, 1);
    }
    else if (T < 7.8)
    {
        const float Strength = bReduceFlashes ? 0.22f : 0.55f;
        for (int32 I = 0; I < 18; ++I)
        {
            const float X = float(FMath::Fmod(I * 163 + T * 1800, 1490.0));
            Box({X, float(39 + I * 47), float(65 + I * 31), float(1 + I % 9)},
                FLinearColor(I % 2 ? 0.66f : 0.10f, 0.20f, 0.41f, Strength));
        }
    }
    else
    {
        const FString MessageText = TEXT("it's never that easy. Take the elevator down to save the JumpVerse.");
        if (!bPlayedResult)
        {
            bPlayedResult = true;
            PlayClip(TEXT("Story/castle_intercept"), VoiceVolume * 0.009f);
        }
        Box({210,280,1180,318}, Panel);
        Stroke({210,280,1180,318}, Gold, 2);
        Label(TEXT("INCOMING MESSAGE"), 800, 315, 19, Gold, 1);
        Paragraph(MessageText, {264,385,1050,105}, 30, Paper);
        Button({609,517,382,50}, TEXT("Return to the Factory"), EAction::CreditsNext, 0, true, true);
    }
}
