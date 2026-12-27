#include "RiftHUD.h"

#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"

namespace
{
    const FLinearColor FocusColor = FColor(255, 206, 118);
    const FLinearColor KeyboardBg = FColor(18, 22, 34);
    FVector2D Center(const FBox2D& Bounds) { return (Bounds.Min + Bounds.Max) * 0.5; }
}

void ARiftHUD::PollGamepad(APlayerController* PC)
{
    PreviousPad = Pad;
    Pad = {};
    if (!PC || bAutoReview || bStoryReview || bMenuReview) return;
    const bool bNative = Gamepad.Read(Pad, Now);
    if (!bNative)
    {
        Pad.Stick = FVector2D(PC->GetInputAnalogKeyState(EKeys::Gamepad_LeftX), -PC->GetInputAnalogKeyState(EKeys::Gamepad_LeftY));
        Pad.Dpad = FIntPoint(int32(PC->IsInputKeyDown(EKeys::Gamepad_DPad_Right)) - int32(PC->IsInputKeyDown(EKeys::Gamepad_DPad_Left)),
            int32(PC->IsInputKeyDown(EKeys::Gamepad_DPad_Down)) - int32(PC->IsInputKeyDown(EKeys::Gamepad_DPad_Up)));
        Pad.bConfirm = PC->IsInputKeyDown(EKeys::Gamepad_FaceButton_Bottom);
        Pad.bBack = PC->IsInputKeyDown(EKeys::Gamepad_FaceButton_Right);
        Pad.bSecondary = PC->IsInputKeyDown(EKeys::Gamepad_FaceButton_Left);
        Pad.bMenu = PC->IsInputKeyDown(EKeys::Gamepad_FaceButton_Top);
        Pad.bStart = PC->IsInputKeyDown(EKeys::Gamepad_Special_Right);
        Pad.bL = PC->IsInputKeyDown(EKeys::Gamepad_LeftShoulder);
        Pad.bR = PC->IsInputKeyDown(EKeys::Gamepad_RightShoulder);
    }
    const bool bDrivingEmulator = View == EView::Gamecast && GamecastProcess.IsValid();
    if (bNative && !bDrivingEmulator && FSlateApplication::IsInitialized() && !FSlateApplication::Get().IsActive()) Pad = {};
    if (Pad.Stick.Size() < 0.25) Pad.Stick = {};
    if (Pad.Stick.Size() > 1.0) Pad.Stick.Normalize();
    if (bPadReview) UpdatePadReview();

    const bool bMouseMoved = Mouse.X >= 0 && Mouse.Y >= 0 && FVector2D::Distance(Mouse, LastRawMouse) > 2.0;
    LastRawMouse = Mouse;
    if (bTouchPressed || bMouseMoved || PC->WasInputKeyJustPressed(EKeys::LeftMouseButton)) bUsingGamepad = false;
    if (bPadReview || !Pad.Stick.IsNearlyZero() || Pad.Dpad != FIntPoint::ZeroValue || Pad.bConfirm || Pad.bBack || Pad.bSecondary || Pad.bMenu)
        bUsingGamepad = true;
    if (PadView != View)
    {
        PadView = View;
        PadFocus.Reset();
        bPadMapFocus = false;
        bPadKeyboard = false;
    }
    if (bUsingGamepad && PadFocus.IsSet()) Mouse = Center(PadFocus->Bounds);
}

void ARiftHUD::Back()
{
    PendingMenuClick.Reset();
    if (View==EView::Deck && bImportOpen) { CloseDeckImport(); return; }
    if (View == EView::Duel && Duel.PendingSkill) { Duel.ResolveSkill(INDEX_NONE); SkillPage = 0; return; }
    if (bPadKeyboard) { bPadKeyboard = false; bNameFocus = bCodeFocus = false; PadFocus.Reset(); return; }
    if (View == EView::Gamecast) { HandleGamecast({{}, EAction::GamecastExit, 0, 0}); return; }
    if (View == EView::Deck || View == EView::Rules || View == EView::Grave) View = OverlayReturn;
    else if (View == EView::Wardrobe) View = WardrobeReturn;
    else if (View == EView::Shop) HandleMarket({{}, EAction::Close, 0, 0});
    else if (View == EView::Settings || View == EView::Cheats || View == EView::Tutorial) View = EView::Options;
    else if (View == EView::Credits) { if (Now - CreditsAt >= 7.8) FinishCredits(); }
    else if (View == EView::Story && StoryModal()) CloseStoryDialogue();
    else if (View == EView::Duel && (SelectedCard() != INDEX_NONE || Tributes)) ResetSelection();
    else if (View == EView::Duel && bArcadeEncounter) Click({{}, EAction::Arcade, 0, 0});
    else if (View == EView::Duel && Encounter != INDEX_NONE) ReturnStory();
    else if (View != EView::Home) HandleFront({{}, EAction::Home, 0, 0});
}

void ARiftHUD::UpdateGamepad()
{
    if (!bUsingGamepad) return;
    if (View == EView::Shop && ShopCelebration != 0 && Now - ShopCelebrateAt < 3.2)
    {
        if ((Pad.bConfirm && !PreviousPad.bConfirm) || (Pad.bBack && !PreviousPad.bBack)) ShopCelebration = 0;
        return;
    }
    if (View == EView::Gamecast && GamecastProcess.IsValid() && Pad.bBack && Pad.bStart &&
        (!PreviousPad.bBack || !PreviousPad.bStart))
    {
        StopGamecast();
        return;
    }
    if (View == EView::Gamecast && GamecastProcess.IsValid()) return;
    const bool bFreeMap = View == EView::Story && !StoryModal();
    if (bFreeMap)
    {
        if (!Pad.Stick.IsNearlyZero()) { bPadMapFocus = false; PadFocus.Reset(); }
        if (Pad.Dpad != FIntPoint::ZeroValue) bPadMapFocus = true;
    }
    if (Pad.bBack && !PreviousPad.bBack)
    {
        if (bFreeMap && bPadMapFocus) { bPadMapFocus = false; PadFocus.Reset(); }
        else Back();
        return;
    }
    if (bFreeMap && !bPadMapFocus)
    {
        if (Pad.bConfirm && !PreviousPad.bConfirm) InteractAtStoryPosition();
        if (Pad.bMenu && !PreviousPad.bMenu) Click({{}, EAction::StoryDeck, 0, 0});
        Label(Pad.bPlayStation ? TEXT("Left stick Move   /   Cross Interact   /   D-pad Menu") :
            TEXT("Left stick Move   /   A Interact   /   D-pad Menu"), 800, 859, 17, FocusColor, 1, true);
        return;
    }
    if (View == EView::Duel && !Locked() && Pad.bSecondary && !PreviousPad.bSecondary)
    {
        EnterBattle();
        PadFocus.Reset();
        return;
    }

    const auto Eligible = [this](const FHit& Hit)
    {
        if (Hit.Action == EAction::WalkMap || Hit.Action == EAction::MapNode)
            return false;
        if (View != EView::Duel) return true;
        if (Hit.Action == EAction::Unit)
        {
            if (Duel.Active || Duel.Winner != INDEX_NONE) return false;
            const int32 Card = Duel.Seats[Hit.A].Units[Hit.B].Card;
            if (bChoosingSacrifice) return Hit.A == 0 && Duel.CanSacrificeAlly(SelectedUnit, Hit.B);
            if (SelectedMagic != INDEX_NONE)
                return Card != INDEX_NONE && Hit.A == int32(Duel.Cards[Duel.Seats[0].Magic[SelectedMagic]].TargetsEnemy());
            if (Duel.bBattle) return Hit.A == 0 ? Duel.CanAttack(Hit.B) : SelectedUnit != INDEX_NONE && Card != INDEX_NONE;
            if (Hit.A != 0) return false;
            if (SelectedHand == INDEX_NONE) return Card != INDEX_NONE;
            const FRiftCard& Choice = Duel.Cards[SelectedCard()];
            if (Choice.Kind != ERiftKind::Character || !Duel.Seats[0].CanSummon()) return false;
            const int32 Paid = ((Tributes & 1) != 0) + ((Tributes & 2) != 0) + ((Tributes & 4) != 0);
            return Paid < Choice.Tributes() ? (CanMarkTribute(Choice, Hit.B) || (Tributes & (1 << Hit.B))) :
                Card == INDEX_NONE || (Tributes & (1 << Hit.B));
        }
        if (Hit.Action == EAction::Magic)
            return Hit.A == 0 && !Duel.Active && !Duel.bBattle &&
                (Duel.Seats[0].Magic[Hit.B] != INDEX_NONE || (SelectedHand != INDEX_NONE && Duel.Cards[SelectedCard()].Kind == ERiftKind::Magic));
        if (Hit.Action == EAction::Field) return SelectedHand != INDEX_NONE && Duel.Cards[SelectedCard()].Kind == ERiftKind::Field;
        if (Hit.Action == EAction::Hand) return !Duel.Active && !Duel.bBattle;
        return true;
    };
    const FHit* Selected = nullptr;
    for (const FHit& Hit : Hits)
    {
        if (!Eligible(Hit)) continue;
        if (!Selected || (View == EView::Duel && Hit.Action == EAction::Hand && Selected->Action != EAction::Hand)) Selected = &Hit;
        if (PadFocus.IsSet() && Hit.Action == PadFocus->Action && Hit.A == PadFocus->A && Hit.B == PadFocus->B)
        {
            Selected = &Hit;
            break;
        }
    }
    if (!Selected) { PadFocus.Reset(); return; }

    FIntPoint Direction = Pad.Dpad;
    if (Direction == FIntPoint::ZeroValue && !bFreeMap && Pad.Stick.Size() > 0.48)
        Direction = FMath::Abs(Pad.Stick.X) > FMath::Abs(Pad.Stick.Y) ?
            FIntPoint(Pad.Stick.X > 0 ? 1 : -1, 0) : FIntPoint(0, Pad.Stick.Y > 0 ? 1 : -1);
    if (Direction != FIntPoint::ZeroValue && (Direction != HeldPadDirection || Now >= NextPadRepeat))
    {
        NextPadRepeat = Now + (Direction != HeldPadDirection ? 0.28 : 0.12);
        const FVector2D From = Center(Selected->Bounds);
        const FVector2D Axis = FVector2D(Direction).GetSafeNormal();
        double Best = TNumericLimits<double>::Max();
        const FHit* Next = Selected;
        for (const FHit& Hit : Hits)
        {
            if (&Hit == Selected || !Eligible(Hit)) continue;
            const FVector2D Offset = Center(Hit.Bounds) - From;
            const double Forward = FVector2D::DotProduct(Offset, Axis);
            if (Forward < 10.0) continue;
            const double Lateral = FMath::Abs(FVector2D::CrossProduct(Offset, Axis));
            const double Rank = Forward + Lateral * 2.3;
            if (Rank < Best) { Best = Rank; Next = &Hit; }
        }
        if (Next != Selected) PlayFx(TEXT("hover"), 0.68f);
        Selected = Next;
    }
    HeldPadDirection = Direction;
    PadFocus = *Selected;
    const FBox2D& B = Selected->Bounds;
    const FVector2D D = B.GetSize();
    const bool bTall = D.Y > 140;
    const double Top = bTall && Selected->Action == EAction::Unit ? B.Max.Y - 72.0 : B.Min.Y;
    Stroke({float(B.Min.X) - 3, float(Top) - 3, float(D.X) + 6, float(B.Max.Y - Top) + 6}, FocusColor, 2);
    if (View != EView::Duel)
        Label(Pad.bPlayStation ? TEXT("D-pad Select   /   Cross Confirm   /   Circle Back") :
            TEXT("D-pad Select   /   A Confirm   /   B Back"), 800, 870, 15, FocusColor, 1, true);

    if (!Pad.bConfirm || PreviousPad.bConfirm) return;
    CursorSelection = {Center(B), Now};
    if (Selected->Action == EAction::NameEdit || Selected->Action == EAction::CodeEdit)
    {
        bPadKeyboard = bPadUppercase = true;
        bPadName = Selected->Action == EAction::NameEdit;
        PadFocus.Reset();
        return;
    }
    if (Selected->bMenuButton) ClickMenuButton(*Selected);
    else Click(*Selected);
}

void ARiftHUD::DrawGamepadKeyboard()
{
    Hits.Reset();
    Box({0, 0, 1600, 900}, FLinearColor(0, 0, 0, 0.72f));
    Box({344, 190, 912, 500}, KeyboardBg);
    Stroke({344, 190, 912, 500}, FocusColor, 2);
    Label(bPadName ? TEXT("Duelist Name") : TEXT("Cheat Code"), 381, 221, 33, FocusColor);
    Label((bPadName ? Campaign.Name : CheatCode) + TEXT("_"), 381, 282, 27, FLinearColor::White);
    for (int32 Key = 0; Key < 26; ++Key)
    {
        const TCHAR Character = (bPadUppercase ? TEXT('A') : TEXT('a')) + Key;
        Button({381.0f + (Key % 9) * 92, 344.0f + (Key / 9) * 63, 82, 53},
            FString::Chr(Character), EAction::PadKey, Key);
    }
    const FString Labels[] = {TEXT("Space"), TEXT("Delete"), TEXT("Shift"), TEXT("Clear"), TEXT("Done")};
    for (int32 Key = 0; Key < UE_ARRAY_COUNT(Labels); ++Key)
        Button({381.0f + Key * 166, 558, 153, 56}, Labels[Key], EAction::PadKey, 26 + Key, Key != 0 || bPadName, Key == 4);
}

void ARiftHUD::UsePadKey(int32 Key)
{
    if (!bPadKeyboard) return;
    FString& Value = bPadName ? Campaign.Name : CheatCode;
    if (Key >= 0 && Key < 26 && Value.Len() < 18) Value.AppendChar((bPadUppercase ? TEXT('A') : TEXT('a')) + Key);
    else if (Key == 26 && bPadName && Value.Len() < 18) Value.AppendChar(TEXT(' '));
    else if (Key == 27 && !Value.IsEmpty()) Value.LeftChopInline(1);
    else if (Key == 28) bPadUppercase = !bPadUppercase;
    else if (Key == 29) Value.Reset();
    else if (Key == 30)
    {
        bPadKeyboard = false;
        PadFocus.Reset();
        if (!bPadName && !CheatCode.IsEmpty()) HandleFront({{}, EAction::SubmitCode, 0, 0});
    }
}

void ARiftHUD::UpdatePadReview()
{
    Pad = {};
    if (Now < ReviewAt) return;
    ReviewAt = Now + 0.36;
    bool bPass = true;
    switch (ReviewStep++)
    {
        case 0: Campaign = FRiftCampaign{}; Pad.Dpad.Y = 1; break;
        case 1: Pad.bConfirm = true; break;
        case 2: bPass = View == EView::Arcade; Pad.bBack = true; break;
        case 3: bPass = View == EView::Home; Pad.bConfirm = true; break;
        case 4:
            bPass = View == EView::Creator;
            PadFocus = FHit{{}, EAction::NameEdit, 0, 0};
            Pad.bConfirm = true;
            break;
        case 5: bPass = bPadKeyboard; UsePadKey(29); break;
        case 6: Pad.bConfirm = true; break;
        case 7: bPass = Campaign.Name == TEXT("A"); Pad.bBack = true; break;
        default:
            bPass = !bPadKeyboard && View == EView::Creator;
            UE_LOG(LogTemp, Display, TEXT("RIFT_PAD_REVIEW: %s"), bPass ? TEXT("PASS") : TEXT("FAIL"));
            FPlatformMisc::RequestExitWithStatus(false, bPass ? 0 : 1);
            return;
    }
    if (!bPass)
    {
        UE_LOG(LogTemp, Error, TEXT("RIFT_PAD_REVIEW: failed at step %d"), ReviewStep - 1);
        FPlatformMisc::RequestExitWithStatus(false, 1);
    }
}
