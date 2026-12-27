// Training fixtures live in a separate resolver. They cannot add to the bank.
void ARiftHUD::LaunchFolio()
{
    Folio = FRiftDuel{};
    Folio.bBattle = true;
    Folio.Cards.SetNum(2);
    auto& Pen = Folio.Cards[0];
    Pen.Id = FString::Printf(TEXT("folio-%d"), FolioTrial);
    Pen.Name = TEXT("Courier"); Pen.Attack = TEXT("Nib strike");
    Pen.Atk = 2000; // 10% series bonus and a 200-point flat bonus
    Pen.Effect = FolioTrial == 1 ? ERiftEffect::Pierce : ERiftEffect::None;
    auto& Mask = Folio.Cards[1];
    Mask.Id = TEXT("folio-whiteout"); Mask.Base = 1;
    Mask.Name = TEXT("Whiteout"); Mask.Def = FolioTrial == 2 ? 3500 : 1600;
    auto& A = Folio.Seats[0].Units[0];
    A.Card = 0; A.FlatAttack = 200;
    auto& B = Folio.Seats[1].Units[0];
    B.Card = FolioTrial == 3 ? INDEX_NONE : 1;
    B.FlatDefense = FolioTrial == 2 ? 50 : 40; B.bWard = FolioTrial < 2;
    LastBattle = Folio.Attack(0, FolioTrial == 3 ? INDEX_NONE : 0);
    FxAt = Now; AttackVariation = ++StrikeNumber;
    StrikeAudio(0., true);
}

void ARiftHUD::DrawFolio(APlayerController* PC)
{
    const bool QA = !FieldReview.IsEmpty();
    const bool Snap = QA && Now >= NextShot;
    if (Snap)
    {
        if (ShotIndex >= 12) { FPlatformMisc::RequestExit(false); return; }
        FolioTrial = ShotIndex / 3;
        LaunchFolio();
        FxAt = Now - (ShotIndex % 3 == 0 ? .32 : ShotIndex % 3 == 1 ? .51 : 1.18);
        NextShot = Now + .32;
    }
    const float T = LastBattle.bValid ? float(Now - FxAt) : -1.f;
    const bool Busy = T >= 0 && T < 1.14f;
    const bool Contact = T >= .42f;
    const bool Direct = FolioTrial == 3;
    const bool Quiet = bReduceFlashes || bReducedMotion;
    const FLinearColor Red = FColor(255,119,62);
    if (Busy) StrikeAudio(T);
    Picture(TEXT("folio/Folio-Theater"), {0,-42,1600,900}, White);
    Box({0,0,1600,82},Ink);
    Label(TEXT("JUMP RIFT"),36,18,43,Ivory);
    Label(TEXT("FOLIO   /   ATTACK TRIALS"),800,25,31,Gold,1);
    const FFrame ExitRect{1350,13,210,54};
    Box(ExitRect,ExitRect.Has(Mouse)?Gold:Panel);
    Label(TEXT("Back  /  Esc"),1455,26,25,ExitRect.Has(Mouse)?Ink:Ivory,1);
    auto Plate = [&](float X, FString Name, FString Value, FLinearColor Color)
    {
        Box({X,90,392,83},Alpha(Ink,.96f));
        Box({X,90,7,83},Color);
        Label(Name,X+24,98,23,Color);
        Label(Value,X+24,125,36,Ivory);
    };
    Plate(30,TEXT("Courier"),TEXT("2,400 ATK"),Red);
    const int32 Value = Direct ? (Contact ? Folio.Seats[1].LP : 20000) :
        Contact ? Folio.Def(1,0) : FolioTrial==2 ? 3900 : 1800;
    Plate(1178,Direct ? TEXT("Rival  /  Empty field") : FolioTrial<2 && !Contact ? TEXT("Whiteout   +   Ward") : TEXT("Whiteout"),
        FString::Printf(TEXT("%d %s"),Value,Direct ? TEXT("LP") : TEXT("DEF")),Cyan);
    const bool Cast = T >= .16f && T < (bReducedMotion ? .72f : .58f);
    const bool Windup = T >= 0 && T < (bReducedMotion ? .16f : .70f);
    auto Shadow = [&](float X,float W){ Picture(TEXT("glow"),{X-W,570,2*W,68},Alpha(FLinearColor::Black,.97f)); };
    Shadow(Cast && !bReducedMotion ? 394 : 331,Cast && !bReducedMotion ? 335 : 265);
    if (Cast) Picture(TEXT("folio/Courier-Cast"),{147,212,615,410},White);
    else if (Windup) Picture(TEXT("folio/Courier-Draw"),{148,228,380,380},White);
    else Picture(TEXT("folio/Courier"),{133,201,405,405},White);
    const float Opacity = FolioTrial==1 && Contact ?
        (bReducedMotion ? (T < .72f ? .38f : 0.f) : Quiet ? 0.f : 1-FMath::SmoothStep(.49f,.72f,T)) : 1.f;
    if (!Direct && Opacity > 0)
    {
        Shadow(1230,252);
        if (Contact && T < (bReducedMotion ? .72f : .74f)) Picture(TEXT("folio/Whiteout-Guard"),{1022,194,450,417},Alpha(White,Opacity));
        else Picture(TEXT("folio/Whiteout"),{1058,166,405,443},Alpha(White,Opacity));
    }
    if (Busy) FieldStrike(T, FVector2D(755,390),FVector2D(FolioTrial<2?1050:1220,323),Red);
    if(Busy && bAttackCaptions)
    {
        Box({65,180,322,31},Ink);
        Fit(!Contact ? TEXT("Courier / Launch") : LastBattle.bWardSaved ? TEXT("Courier / Ward saved") :
            LastBattle.Fallen!=INDEX_NONE ? TEXT("Courier / Knockout") : TEXT("Courier / Impact"),
            {71,183,310,25},19,Ivory,1);
    }
    const TCHAR* Names[]={TEXT("Ink seal"),TEXT("Gilded point"),TEXT("Cross stroke"),TEXT("Skywriter")};
    const TCHAR* TrialTags[]={TEXT("01   Ward"),TEXT("02   Pierce"),TEXT("03   Standard"),TEXT("04   Direct")};
    const TCHAR* Prompts[]={TEXT("Can a lethal strike break a Ward?"),TEXT("Try the same hit with Pierce."),TEXT("Chip away at a stronger defender."),TEXT("The last defender has fallen. Strike life points.")};
    const TCHAR* Results[]={TEXT("Ward spent   /   Whiteout survives at 1 DEF"),TEXT("Ward pierced   /   Whiteout falls at 0 DEF"),TEXT("2,400 DEF lost   /   1,500 DEF remains"),TEXT("Direct hit   /   17,600 LP remains")};
    Box({0,625,1600,275},Ink);
    Box({0,625,1600,3},Gold);
    Fit(Contact?Results[FolioTrial]:Prompts[FolioTrial],{100,646,1400,56},37,Ivory,1);
    const bool Clicked = bTouchPressed || PC->WasInputKeyJustPressed(EKeys::LeftMouseButton);
    int32 Choice=FolioTrial;
    for(int32 I=0;I<4;I++)
    {
        const FFrame Tab{36+I*384.f,713,364,104};
        Box(Tab,FolioTrial==I?FLinearColor(FColor(67,39,28)):Panel);
        Stroke(Tab,FolioTrial==I||Tab.Has(Mouse)?Red:Ash,FolioTrial==I?4:1);
        Label(TrialTags[I],Tab.X+20,724,22,Gold);
        Label(Names[I],Tab.X+20,758,34,Ivory);
        if (Clicked && Tab.Has(Mouse)) Choice=I;
    }
    const FFrame Go{1062,830,490,58};
    Box(Go,Go.Has(Mouse)?Ivory:Red);
    Label(Busy?TEXT("Skip"):TEXT("Strike   /   Space"),1307,844,28,Ink,1);
    Label(Busy ? TEXT("Enter or Space    Skip") : TEXT("Left / Right    Choose trial     +     Enter    Strike"),48,847,24,Ash);
    if (QA)
    {
        if (Snap)
        {
            const int32 Expected[] = {1,0,1500,17600};
            if (!LastBattle.bValid || (Contact && Value != Expected[FolioTrial])) { UE_LOG(LogTemp,Error,TEXT("Folio outcome mismatch")); FPlatformMisc::RequestExitWithStatus(false,1); return; }
            CaptureReview(FieldReview / FString::Printf(TEXT("trial%02d.png"),ShotIndex),
                EView::Home,bFolio && FolioTrial==ShotIndex/3 && Contact==(ShotIndex%3!=0));
            ++ShotIndex;
        }
        return;
    }
    if (!MotionDir.IsEmpty()) return;
    auto KeyDown = [PC](const FKey& K){return PC->WasInputKeyJustPressed(K);};
    if (KeyDown(EKeys::Escape)||KeyDown(EKeys::Gamepad_FaceButton_Right)||(Clicked && ExitRect.Has(Mouse)))
    { bFolio=false; LastBattle={}; FxAt=-100; PreviousPad=Pad; return; }
    if (KeyDown(EKeys::Left)||KeyDown(EKeys::Gamepad_DPad_Left)) Choice=(FolioTrial+3)%4;
    if (KeyDown(EKeys::Right)||KeyDown(EKeys::Gamepad_DPad_Right)) Choice=(FolioTrial+1)%4;
    if (!Busy && Choice!=FolioTrial){ FolioTrial=Choice; LastBattle={}; }
    if ((Clicked && Go.Has(Mouse))||KeyDown(EKeys::SpaceBar)||KeyDown(EKeys::Enter)||KeyDown(EKeys::Gamepad_FaceButton_Bottom))
    { if(Busy) { FxAt=Now-2; CancelStrikeAudio(); } else LaunchFolio(); }
}
