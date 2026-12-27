#include "RiftHUD.h"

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
        {TEXT("Earn credits and visit the shop"), TEXT("Win Story or Arcade duels for 100 credits each. Shop sells singles, four-card packs, and cosmetics. Equip your purchases in Wardrobe to change how your Story character looks.")},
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
