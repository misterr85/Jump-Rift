#include "RiftHUD.h"
#include "RiftRvsVisual.h"

#include "Engine/Engine.h"
#include "GameFramework/GameUserSettings.h"
#include "GameFramework/PlayerController.h"
#include "Framework/Application/SlateApplication.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"
#include "TimerManager.h"
#include "Kismet/KismetSystemLibrary.h"

namespace
{
    constexpr TCHAR UnlockAllCode[] = TEXT("ISUBBEDTORVSDUBZ");

    TArray<FIntPoint> DisplayResolutions(EWindowMode::Type Mode)
    {
        TArray<FIntPoint> Supported;
        if (Mode == EWindowMode::Fullscreen)
            UKismetSystemLibrary::GetSupportedFullscreenResolutions(Supported);
        const FIntPoint Presets[] = {{960, 540}, {1280, 720}, {1600, 900}, {1920, 1080},
            {2560, 1440}, {3200, 1800}, {3840, 2160}};
        TArray<FIntPoint> Choices;
        for (const FIntPoint Preset : Presets)
            if (Mode != EWindowMode::Fullscreen || Supported.Contains(Preset))
                Choices.Add(Preset);
        if (Choices.IsEmpty())
            for (const FIntPoint Resolution : Supported)
                if (Resolution.Y >= 540 && Resolution.X <= 3840 && Resolution.Y <= 2160)
                    Choices.AddUnique(Resolution);
        Choices.Sort([](FIntPoint A, FIntPoint B) { return A.Y == B.Y ? A.X < B.X : A.Y < B.Y; });
        return Choices;
    }

    void QueueDisplayChange(UWorld& World, EWindowMode::Type Mode, FIntPoint Resolution)
    {
        // The HUD dispatches clicks while the viewport canvas is still being drawn.
        World.GetTimerManager().SetTimerForNextTick([Mode, Resolution]()
        {
            if (UGameUserSettings* Settings = GEngine ? GEngine->GetGameUserSettings() : nullptr)
            {
                Settings->SetFullscreenMode(Mode);
                Settings->SetScreenResolution(Resolution);
                Settings->ApplyResolutionSettings(false);
                Settings->ConfirmVideoMode();
                Settings->SaveSettings();
            }
        });
    }

    const FLinearColor Night = FColor(13, 18, 24);
    const FLinearColor Stone = FColor(25, 34, 42);
    const FLinearColor Brass = FColor(235, 180, 105);
    const FLinearColor Paper = FColor(247, 237, 213);
    const FLinearColor Mist = FColor(181, 189, 196);
    const FLinearColor PortalColor = FColor(195, 166, 252);
    const FLinearColor Cleared = FColor(130, 217, 173);
    const TCHAR* AccentNames[] = {TEXT("Amber"), TEXT("Cyan"), TEXT("Crimson"), TEXT("Violet"), TEXT("Jade"), TEXT("Pearl")};

    FLinearColor Fade(FLinearColor Color, float Opacity)
    {
        Color.A = Opacity;
        return Color;
    }
}

void ARiftHUD::LoadOptions()
{
    FString Data;
    if (!FFileHelper::LoadFileToString(Data, *(FPaths::ProjectSavedDir() / TEXT("RiftOptions.txt")))) return;
    bCompactCinematics = Data.Contains(TEXT("cinematics=short"));
    bReduceFlashes = Data.Contains(TEXT("flashes=low"));
    bReducedMotion = Data.Contains(TEXT("motion=reduced"));
    bLowEffects = Data.Contains(TEXT("particles=low"));
    bFixedBackdrop = Data.Contains(TEXT("backdrop=fixed"));
    bPlainBoard = Data.Contains(TEXT("patterns=off"));
    bAttackCaptions = Data.Contains(TEXT("captions=on"));
    bUnlockAll = Data.Contains(TEXT("unlocks=yes"));
    bRedeemedRvsCard = Data.Contains(TEXT("rvs_reward=claimed"));
    ArtZoom = Data.Contains(TEXT("zoom=close")) ? 1.14f : 1.0f;
    FParse::Value(*Data, TEXT("music="), MusicVolume);
    FParse::Value(*Data, TEXT("effects="), FxVolume);
    FParse::Value(*Data, TEXT("voice="), VoiceVolume);
    MusicVolume = FMath::Clamp(MusicVolume, 0, 100);
    FxVolume = FMath::Clamp(FxVolume, 0, 100);
    FParse::Value(*Data, TEXT("storyvoice="), StoryVolume);
    StoryVolume = FMath::Clamp(StoryVolume, 0, 100);
    VoiceVolume = FMath::Clamp(VoiceVolume, 0, 100);
}

bool ARiftHUD::SaveOptions() const
{
    FString Data = FString::Printf(TEXT("cinematics=%s\nflashes=%s\nzoom=%s\nunlocks=%s\nmusic=%d\neffects=%d\nvoice=%d\nstoryvoice=%d\n"),
        bCompactCinematics ? TEXT("short") : TEXT("full"), bReduceFlashes ? TEXT("low") : TEXT("full"),
        ArtZoom > 1.0f ? TEXT("close") : TEXT("wide"), bUnlockAll ? TEXT("yes") : TEXT("no"), MusicVolume, FxVolume, VoiceVolume, StoryVolume);
    if (bReducedMotion) Data += TEXT("motion=reduced\n");
    if (bLowEffects) Data += TEXT("particles=low\n");
    if (bFixedBackdrop) Data += TEXT("backdrop=fixed\n");
    if (bPlainBoard) Data += TEXT("patterns=off\n");
    if (bAttackCaptions) Data += TEXT("captions=on\n");
    return FFileHelper::SaveStringToFile(
        bRedeemedRvsCard ? Data + TEXT("rvs_reward=claimed\n") : Data,
        *(FPaths::ProjectSavedDir() / TEXT("RiftOptions.txt")));
}

void ARiftHUD::SaveCampaign()
{
    if (!bStoryReview && !bMarketReview && !Campaign.Save()) Message(TEXT("Story save failed. Your progress is still active."));
}

FString ARiftHUD::SeriesName(int32 Index) const
{
    return Duel.Worlds.IsValidIndex(Index) ? Duel.Worlds[Index] : TEXT("Rift Core");
}

FString ARiftHUD::RivalName() const
{
    if (Overworld.Lore.IsValidIndex(ResidentOpponent)) return Overworld.Lore[ResidentOpponent].Name;
    return Encounter == INDEX_NONE ? Duel.Worlds[bPractice ? 2 : Rival] : Duel.Cards[Encounter].Name;
}

TArray<int32> ARiftHUD::StoryDeck() const
{
    TArray<int32> Deck;
    for (const FString& Id : Campaign.DeckIds)
    {
        const int32 Index = Duel.Find(*Id);
        if (Index != INDEX_NONE) Deck.Add(Index);
    }
    return CanUseDeck(Deck) ? Deck : StarterForPlayer(4271);
}

void ARiftHUD::StartEncounter(int32 Id, bool bArcade, int32 Resident)
{
    if (!Duel.Cards.IsValidIndex(Id)) return;
    ResidentOpponent = Resident;
    auto RivalDeck = Duel.EncounterDeck(Id);
    if (RivalDeck.IsEmpty()) return;
    const int32 Personal = Id == Duel.Crew[2] ? Duel.Find(TEXT("crew-03-character")) : Id;
    if (Resident == INDEX_NONE && Duel.Cards.IsValidIndex(Personal) && Duel.Cards[Personal].Kind == ERiftKind::Character && Personal != Duel.Boss)
    {
        const FString Key = Duel.Cards[Personal].Id;
        int32& Rank = Campaign.Market.EncounterRanks.FindOrAdd(Key);
        Rank = FMath::Min(FMath::Max(Rank, FMath::Min(Campaign.Market.CharacterWins.FindRef(Key), 20)) + 1, 20);
        const int32 Ranked = Duel.RankedCard(Personal, Rank);
        for (int32& Card : RivalDeck)
            if (Card == Personal) Card = Ranked;
    }
    CloseStoryDialogue();
    bPractice = false;
    bResultRecorded = bEarnedCard = false;
    Encounter = Id;
    bArcadeEncounter = bArcade;
    Seed = FMath::Rand();
    Duel.Start(bArcade ? Draft : StoryDeck(), RivalDeck, false, Seed, Id);
    Opener.Reset(Seed);
    StartVersus();
    ResetSelection();
    LastBattle = {};
    FxAt = MotionAt = TheaterAt = -100.0;
    HintUntil = 0;
    HandEntered.Init(Now - 0.11, Duel.Seats[0].Hand.Num());
    if (Id == Duel.Boss)
    {
        for (int32 Frame = 0; Frame < RiftRvsVisual::IntroFrameCount; ++Frame)
            Texture(RiftRvsVisual::IntroKey(Frame));
        // Start the boss entrance after the first-turn challenge.
    }
    View = EView::Duel;
    SaveCampaign();
}

void ARiftHUD::ReturnStory()
{
    if (bArcadeEncounter) { Encounter = INDEX_NONE; bArcadeEncounter = false; }
    const int32 Won = View == EView::Duel && Duel.Winner == 0 && bEarnedCard ? Encounter : INDEX_NONE;
    if (View == EView::Duel && Duel.Winner == 0 && Encounter == Duel.Boss && !Campaign.bSawCredits)
    {
        CloseStoryDialogue();
        View = EView::Credits;
        bTrueCredits = false;
        StartStoryFilm(TEXT("rvs_victory"), 15);
        CreditsAt = Now;
        bPlayedResult = false;
        return;
    }
    ResetSelection();
    CloseStoryDialogue();
    Encounter = INDEX_NONE;
    View = EView::Story;
    ResidentOpponent = INDEX_NONE;
    ResetWorldCamera();
    if (Won == Duel.Crew[20])
    {
        if (!bStoryReview)
        {
            View = EView::Credits;
            bTrueCredits = true;
            StartStoryFilm(TEXT("finale"), 60);
            CreditsAt = Now;
            return;
        }
        AddStoryLine(Duel.Cards[Won].Id + TEXT("_won"), Won);
        AddStoryLine(SceneKey(TEXT("ending")), 1);
        PlayStoryLine();
    }
    else if (Won != INDEX_NONE)
    {
        AddStoryLine(Duel.Cards[Won].Id + TEXT("_won"), Won);
        PlayStoryLine();
    }
    SaveCampaign();
}

FLinearColor ARiftHUD::AvatarColor() const
{
    const FColor Colors[] = {FColor(248,188,105), FColor(106,226,239), FColor(251,111,125),
        FColor(201,157,252), FColor(109,224,169), FColor(239,238,224)};
    return Colors[Campaign.Accent];
}

ARiftHUD::FFrame ARiftHUD::MapBounds()
{
    return {0, 86, 1600, 814};
}

void ARiftHUD::UpdateStory(APlayerController* PC)
{
    const float Delta = FMath::Clamp(float(Now - LastFrame), 0.0f, 0.06f);
    LastFrame = Now;
    bMovingAvatar = false;
    if (!PC) return;
    if (View == EView::Creator && bNameFocus)
    {
        if ((PC->IsInputKeyDown(EKeys::LeftControl) || PC->IsInputKeyDown(EKeys::RightControl)) &&
            PC->WasInputKeyJustPressed(EKeys::A)) Campaign.Name.Reset();
        else
        {
            const bool bCaps = Campaign.Name.IsEmpty() || PC->IsInputKeyDown(EKeys::LeftShift) || PC->IsInputKeyDown(EKeys::RightShift);
            for (TCHAR Letter = TEXT('A'); Letter <= TEXT('Z'); ++Letter)
                if (Campaign.Name.Len() < 18 && PC->WasInputKeyJustPressed(FKey(FName(*FString::Chr(Letter)))))
                    Campaign.Name.AppendChar(bCaps ? Letter : FChar::ToLower(Letter));
        }
        if (PC->WasInputKeyJustPressed(EKeys::SpaceBar) && Campaign.Name.Len() < 18) Campaign.Name.AppendChar(TEXT(' '));
        if (PC->WasInputKeyJustPressed(EKeys::BackSpace) && !Campaign.Name.IsEmpty()) Campaign.Name.LeftChopInline(1);
        if (PC->WasInputKeyJustPressed(EKeys::Enter)) bNameFocus = false;
    }
    if (View == EView::Cheats && bCodeFocus)
    {
        const bool bCaps = FSlateApplication::Get().GetModifierKeys().AreCapsLocked();
        const bool bShift = PC->IsInputKeyDown(EKeys::LeftShift) || PC->IsInputKeyDown(EKeys::RightShift);
        for (TCHAR Letter = TEXT('A'); Letter <= TEXT('Z'); ++Letter)
            if (CheatCode.Len() < 18 && PC->WasInputKeyJustPressed(FKey(FName(*FString::Chr(Letter)))))
                CheatCode.AppendChar(bCaps != bShift ? Letter : FChar::ToLower(Letter));
        if (PC->WasInputKeyJustPressed(EKeys::BackSpace) && !CheatCode.IsEmpty()) CheatCode.LeftChopInline(1);
        if (PC->WasInputKeyJustPressed(EKeys::Enter)) HandleFront({{}, EAction::SubmitCode, 0, 0});
    }
    if (View == EView::Story) UpdateOverworld(PC, Delta);
}

void ARiftHUD::HandleFront(const FHit& Hit)
{
    switch (Hit.Action)
    {
        case EAction::Home:
            if (Campaign.bStarted && (View == EView::Story || (View == EView::Duel && Encounter != INDEX_NONE))) SaveCampaign();
            CloseStoryDialogue();
            View = EView::Home;
            break;
        case EAction::Story:
            if (!Campaign.bStarted)
            {
                bNameFocus = false;
                View = EView::Creator;
            }
            else
            {
                const bool bFromMenu = View == EView::Home;
                ReturnStory();
                if (bFromMenu) BriefStory();
            }
            break;
        case EAction::Arcade:
            if (bArcadeEncounter && Duel.Winner == 0)
                ArcadeStep = FMath::Min(ArcadeStep + 1, ArcadeUnlocked(ArcadeRoster()));
            bArcadeEncounter = false;
            Encounter = INDEX_NONE;
            Draft = CanUseDeck(UserDeck) ? UserDeck : StarterForPlayer(FMath::Rand());
            View = EView::Arcade;
            break;
        case EAction::Options: View = EView::Options; break;
        case EAction::Tutorial: View = EView::Tutorial; TutorialPage = LessonDetail = 0; break;
        case EAction::TutorialPage:
            if (Hit.A >= 300 && Hit.A <= 309)
            {
                if (TutorialPage != 3) break;
                if (Hit.A == 300) LessonDetail = 6;
                else if (LessonDetail == 6)
                {
                    switch (Hit.A)
                    {
                        case 301: Trials100.Move(-1); break;
                        case 302: Trials100.Move(1); break;
                        case 303: case 304: Trials100.Answer(Hit.A - 303); break;
                        case 305: Trials100.Move(0); break;
                        case 306: Trials100.Move(-20); break;
                        case 307: Trials100.Move(20); break;
                        case 308: Trials100.Seek(true); break;
                        case 309: Trials100.Seek(false); break;
                        default: break;
                    }
                }
                break;
            }
            if (TutorialPage == 3 && Hit.A == 200)
            {
                Lab40.Start(0);
                LessonDetail = 5;
                break;
            }
            if (Hit.A >= 210 && Hit.A < 226)
            {
                if (TutorialPage == 3 && LessonDetail == 5) Lab40.Press(Hit.A-210);
                break;
            }
            if (Hit.A >= 100 && Hit.A <= 104)
            {
                if (TutorialPage == 3) LessonDetail = Hit.A - 100;
                break;
            }
            LessonDetail = 0;
            TutorialPage = FMath::Clamp(TutorialPage + Hit.A, 0, 6);
            break;
        case EAction::CreditsNext:
            if (bTrueCredits && Now - CreditsAt >= 32)
            {
                bTrueCredits = false;
                View = EView::Story;
                ReturnStory();
            }
            else if (!bTrueCredits && Now - CreditsAt >= 7.8) FinishCredits();
            break;
        case EAction::Settings: View = EView::Settings; break;
        case EAction::Cheats: View = EView::Cheats; CheatCode.Reset(); CheatFeedback.Reset(); bCodeFocus = true; break;
        case EAction::CodeEdit: bCodeFocus = true; break;
        case EAction::SubmitCode:
            if (CheatCode.Equals(UnlockAllCode, ESearchCase::CaseSensitive))
            {
                bUnlockAll = true;
                CheatFeedback = TEXT("All cards unlocked.");
                if (!bStoryReview) SaveOptions();
            }
            else if (CheatCode.Equals(TEXT("OFCOURSEICHEAT"), ESearchCase::CaseSensitive))
            {
                Campaign.Market.AddCredits(85000000);
                CheatFeedback = TEXT("85,000,000 credits added.");
                SaveCampaign();
            }
            else if (CheatCode.Equals(TEXT("DRIP"), ESearchCase::CaseSensitive))
            {
                FRiftMarket Previous = Campaign.Market;
                if (Campaign.Market.ModelTokens == MAX_int32) CheatFeedback = TEXT("Token balance is full.");
                else
                {
                    ++Campaign.Market.ModelTokens;
                    CheatFeedback = CommitMarket(MoveTemp(Previous)) ? FString::Printf(TEXT("1 model token added. Balance: %d"), Campaign.Market.ModelTokens) : TEXT("Could not save the token. Try again.");
                }
            }
            else if (!bRedeemedRvsCard && CheatCode.Equals(TEXT("IAMROACHVS"), ESearchCase::CaseSensitive))
            {
                bRedeemedRvsCard = true;
                if (bStoryReview || SaveOptions()) CheatFeedback = TEXT("RVS Dub Master added to your card bank.");
                else
                {
                    bRedeemedRvsCard = false;
                    CheatFeedback = TEXT("Could not save the reward. Try again.");
                }
            }
            else CheatFeedback = TEXT("Code not recognized. Check the capitalization.");
            CheatCode.Reset();
            break;
        case EAction::OptionsDeck:
            Draft = CanUseDeck(UserDeck) ? UserDeck : StarterForPlayer(FMath::Rand());
            OverlayReturn = EView::Options;
            bBankOnly = true;
            bDeckOnly = false;
            Page = 0;
            View = EView::Deck;
            RefreshCollection();
            break;
        case EAction::Exit:
            if (Campaign.bStarted) SaveCampaign();
            FPlatformMisc::RequestExit(false);
            break;
        case EAction::Avatar: Campaign.Avatar = Hit.A; Campaign.Market.bCustomLook = false; bNameFocus = false; break;
        case EAction::Accent: Campaign.Accent = Hit.A; bNameFocus = false; break;
        case EAction::OriginChoice: Campaign.Origin = (Campaign.Origin + Hit.A + Duel.Worlds.Num()) % Duel.Worlds.Num(); break;
        case EAction::NameEdit: bNameFocus = true; break;
        case EAction::BeginStory:
            Campaign.New();
            LastLoreLines.Reset();
            LoreReplayMasks.Reset();
            for (const int32 Id : StarterForPlayer(FMath::Rand())) Campaign.DeckIds.Add(Duel.Cards[Id].Id);
            ReturnStory();
            if (bStoryReview) BriefStory();
            else StartStoryFilm(TEXT("world00"), 30, true);
            break;
        case EAction::StoryDeck:
            Draft = StoryDeck();
            Shelf = Campaign.Origin;
            Page = 0;
            OverlayReturn = EView::Story;
            View = EView::Deck;
            RefreshCollection();
            break;
        case EAction::MoreLore:
        case EAction::ResidentBattle:
        case EAction::ResidentAvatar:
        {
            if (!StoryLines.IsValidIndex(StoryLine)) break;
            const int32 Npc = StoryLines[StoryLine].LoreNpc;
            if (!Overworld.Lore.IsValidIndex(Npc)) break;
            if (Hit.Action == EAction::MoreLore) TalkLore(Npc);
            else if (Hit.Action == EAction::ResidentBattle)
                StartEncounter(Campaign.Chapter < 10 ? Campaign.Chapter*25 : Duel.Crew[0],false,Npc);
            else
            {
                EquipResident(Npc);
            }
            break;
        }
        case EAction::StoryBack: CloseStoryDialogue(); break;
        case EAction::ChapterBrief: BriefStory(true); break;
        case EAction::StoryZoom: WorldZoom = (WorldZoom + 1) % 3; break;
        case EAction::MapNode:
            if (View == EView::Story && !StoryModal() && CurrentArea().Nodes.IsValidIndex(Hit.A))
            {
                const auto& Node = CurrentArea().Nodes[Hit.A];
                const FVector2D At = WorldNodePosition(Node);
                if (Campaign.bSailing && Node.Kind != ERiftWorldNode::Dock) break;
                if (FVector2D::Distance(Campaign.Position, At) < (Campaign.bSailing ? 2.8 : 1.65))
                    UseWorldNode(Hit.A);
                else if (!Campaign.bSailing) MoveOnMap(At, Hit.A);
            }
            break;
        case EAction::WalkMap:
            if (View == EView::Story && !StoryModal()) MoveOnMap((Mouse - WorldMapStart) / WorldScale);
            break;
        case EAction::DialogueNext:
        if (StoryLines.IsValidIndex(StoryLine + 1)) { ++StoryLine; PlayStoryLine(); }
            else if (DialogRival == INDEX_NONE && !bPortalBrief) CloseStoryDialogue();
            break;
        case EAction::OpenChest:
            if (DialogChest != INDEX_NONE && Campaign.Chapter < FRiftCampaign::Chapters)
            {
                Campaign.OpenedChests.Add(Campaign.Chapter * FRiftCampaign::ChestsPerWorld + DialogChest);
                PlayFx(TEXT("loot"));
                SaveCampaign();
            }
            break;
        case EAction::BossSummon:
            if (Duel.Active == 0)
            {
                const int32 At = Duel.Seats[0].Hand.Find(Duel.Boss);
                if (Duel.SummonBoss(Now))
                {
                    if (HandEntered.IsValidIndex(At)) HandEntered.RemoveAt(At);
                    ResetSelection();
                }
            }
            break;
        case EAction::BossPay:
            BossPayment = FMath::Clamp(BossPayment + Hit.A, 0, 1000);
            break;
        case EAction::Challenge:
            if (Campaign.CanFight(DialogRival, Duel)) StartEncounter(DialogRival);
            break;
        case EAction::PreviousWorld:
            if (Campaign.Chapter > 0)
            {
                --Campaign.Chapter;
                Campaign.WorldRoom = 0;
                Campaign.Position = {};
                Campaign.bSailing = false;
                ReturnStory();
            }
            break;
        case EAction::NextWorld:
            if (bPortalBrief && Campaign.Advance(Duel))
            {
                ReturnStory();
                if (bStoryReview) BriefStory();
                else StartStoryFilm(FString::Printf(TEXT("world%02d"), Campaign.Chapter), 15, true);
                PlayFx(TEXT("teleport"));
            }
            break;
        case EAction::ArcadeRival:
            bCrewArcade = Hit.A == Duel.Worlds.Num();
            if (!bCrewArcade) Rival = Hit.A;
            ArcadeStep = ArcadeUnlocked(ArcadeRoster());
            break;
        case EAction::ArcadeStep:
            ArcadeStep = FMath::Clamp(ArcadeStep + Hit.A, 0, ArcadeUnlocked(ArcadeRoster()));
            break;
        case EAction::Cinematics: if (bReducedMotion || bReduceFlashes) break; bCompactCinematics = !bCompactCinematics; bSettingsUnsaved = !SaveOptions(); break;
        case EAction::Flashes: bReduceFlashes = !bReduceFlashes; bSettingsUnsaved = !SaveOptions(); break;
        case EAction::CameraZoom: ArtZoom = ArtZoom > 1.0f ? 1.0f : 1.14f; bSettingsUnsaved = !SaveOptions(); break;
        case EAction::MusicVolume: MusicVolume = MusicVolume > 0 ? FMath::Max(0, MusicVolume - 25) : 100; MusicKey.Reset(); bSettingsUnsaved = !SaveOptions(); break;
        case EAction::FxVolume: FxVolume = FxVolume > 0 ? FMath::Max(0, FxVolume - 25) : 100; bSettingsUnsaved = !SaveOptions(); break;
        case EAction::StoryVolume: StoryVolume = StoryVolume > 0 ? FMath::Max(0, StoryVolume - 25) : 100; bSettingsUnsaved = !SaveOptions(); break;
        case EAction::VoiceVolume: VoiceVolume = VoiceVolume > 0 ? FMath::Max(0, VoiceVolume - 25) : 100; bSettingsUnsaved = !SaveOptions(); break;
        case EAction::ReducedMotion: bReducedMotion = !bReducedMotion; bSettingsUnsaved = !SaveOptions(); break;
        case EAction::LowEffects: bLowEffects = !bLowEffects; bSettingsUnsaved = !SaveOptions(); break;
        case EAction::FixedBackdrop: bFixedBackdrop = !bFixedBackdrop; bSettingsUnsaved = !SaveOptions(); break;
        case EAction::PlainBoard: bPlainBoard = !bPlainBoard; bSettingsUnsaved = !SaveOptions(); break;
        case EAction::AttackCaptions: bAttackCaptions = !bAttackCaptions; bSettingsUnsaved = !SaveOptions(); break;
        case EAction::WindowMode:
            if (UGameUserSettings* Settings = GEngine->GetGameUserSettings())
            {
                const EWindowMode::Type Current = Settings->GetFullscreenMode();
                EWindowMode::Type Next = Current == EWindowMode::Windowed ? EWindowMode::WindowedFullscreen :
                    Current == EWindowMode::WindowedFullscreen ? EWindowMode::Fullscreen : EWindowMode::Windowed;
                FIntPoint Resolution = Settings->GetScreenResolution();
                if (Next == EWindowMode::Fullscreen)
                {
                    const TArray<FIntPoint> Choices = DisplayResolutions(Next);
                    if (Choices.IsEmpty()) Next = EWindowMode::Windowed;
                    else if (!Choices.Contains(Resolution)) Resolution = Choices.Last();
                }
                QueueDisplayChange(*GetWorld(), Next, Resolution);
            }
            break;
        case EAction::Resolution:
            if (UGameUserSettings* Settings = GEngine->GetGameUserSettings())
            {
                const EWindowMode::Type Mode = Settings->GetFullscreenMode();
                if (Mode == EWindowMode::WindowedFullscreen) break;
                const TArray<FIntPoint> Choices = DisplayResolutions(Mode);
                if (!Choices.IsEmpty())
                {
                    const int32 Current = Choices.Find(Settings->GetScreenResolution());
                    QueueDisplayChange(*GetWorld(), Mode, Choices[(Current + 1) % Choices.Num()]);
                }
            }
            break;
        default: break;
    }
}

void ARiftHUD::FrontHeader(const FString& Title, const FString& Subtitle)
{
    Box({0, 0, 1600, 91}, Fade(Night, 0.97f));
    Box({0, 90, 1600, 1}, Fade(Brass, 0.64f));
    Label(Title, 42, 18, 39, Paper);
    if (!Subtitle.IsEmpty()) Label(Subtitle, 42, 62, 14, Mist);
    Button({1403, 23, 153, 44}, TEXT("Main Menu"), EAction::Home);
}

void ARiftHUD::DrawHome()
{
    if (!DrawVideoFrames(TEXT("title"), {0, 0, 1600, 900}, Now - MenuOpenedAt, true))
        Picture(Texture(TEXT("title")) ? TEXT("title") : TEXT("arena"), {0, 0, 1600, 900}, FLinearColor::White, false, true);
    Picture(TEXT("fade"), {0, 0, 1600, 900}, Fade(FLinearColor::White, 0.76f));
    Picture(TEXT("side_fade"), {0, 0, 1600, 900}, Fade(FLinearColor::White, 0.78f));
    DrawMenuCardPreview();
    const FVector2D Icon(114, 112);
    Ring(Icon, 23, 23, Brass, 1.6f, 0.86f, -0.58f);
    Line(Icon - FVector2D(17, -12), Icon + FVector2D(17, -12), Brass, 2);
    Line(Icon - FVector2D(5, -22), Icon + FVector2D(5, -22), Brass, 2);
    Label(TEXT("JUMP"), 91, 143, 97, Paper, 0, true);
    Label(TEXT("RIFT"), 91, 229, 133, Paper, 0, true);
    Line({97, 363}, {511, 363}, Fade(Brass, 0.79f), 1.6f);

    Button({97, 406, 414, 65}, Campaign.bStarted ? TEXT("Continue Story") : TEXT("Story"), EAction::Story, 0, true, true);
    Button({97, 485, 414, 60}, TEXT("Arcade"), EAction::Arcade);
    Button({97, 558, 200, 60}, TEXT("Options"), EAction::Options);
    Button({311, 558, 200, 60}, TEXT("Shop"), EAction::Shop);
    Button({97, 633, 414, 42}, TEXT("Quit"), EAction::Exit);
    Label(TEXT("ver 1.0"), 42, 846, 18, Paper, 0, true);
    if (Campaign.bStarted)
        Label(FString::Printf(TEXT("%s  /  %s"), *Campaign.Name, Campaign.Place()), 98, 712, 18, Paper);
}

void ARiftHUD::DrawCreator()
{
    Picture(TEXT("title"), {0, 0, 1600, 900}, Fade(FLinearColor::White, 0.38f), false, true);
    Box({0, 0, 1600, 900}, Fade(Night, 0.73f));
    FrontHeader(TEXT("Create Your Duelist"), TEXT("Choose how you will appear as you travel between worlds."));
    const FFrame Hero{45, 133, 592, 690};
    const FLinearColor Color = AvatarColor();
    Box(Hero, Fade(FColor(8, 10, 18), 0.98f));
    Picture(TEXT("avatar-suite/stage"), {53, 141, 576, 613}, FLinearColor(0.78, 0.76, 0.83, 1), false, true);
    DrawPlayerModel({53, 145, 576, 609}, Campaign.Market.bCustomLook ? Campaign.Market : FRiftMarket::Preset(Campaign.Avatar));
    Box({53, 736, 576, 78}, Fade(FColor(8, 10, 18), 0.98f));
    Stroke({53, 141, 576, 673}, Fade(Color, 0.85f), 2);
    Label(Campaign.Name.IsEmpty() ? TEXT("Traveler") : Campaign.Name, 77, 744, 31, Paper);
    Label(SeriesName(Campaign.Origin), 80, 786, 13, Color);
    Box({667, 133, 888, 690}, Fade(Stone, 0.96f));
    Stroke({667, 133, 888, 690}, Fade(Brass, 0.36f));
    Label(TEXT("NAME"), 698, 160, 14, Mist);
    const FFrame Name{698, 189, 827, 54};
    Box(Name, Night);
    Stroke(Name, Fade(bNameFocus ? Color : Mist, 0.64f));
    Label(Campaign.Name + (bNameFocus && FMath::Fmod(Now, 1.0) < 0.55 ? TEXT("_") : TEXT("")),
        716, 201, 25, Paper);
    Register(Name, EAction::NameEdit);

    Label(TEXT("APPEARANCE"), 698, 269, 14, Mist);
    Button({1176, 254, 349, 39}, TEXT("Customize Duelist"), EAction::Wardrobe, 0, true, Campaign.Market.bCustomLook);
    for (int32 I = 0; I < 6; ++I)
    {
        const FFrame R{698.0f + I * 138, 301, 125, 143};
        Box(R, Fade(Color, I == Campaign.Avatar || R.Has(Mouse) ? 0.20f : 0.08f));
        DrawDuelist(R, FRiftMarket::Preset(I), true);
        Stroke(R, Fade(I == Campaign.Avatar ? Color : Mist, I == Campaign.Avatar ? 0.95f : 0.40f), I == Campaign.Avatar ? 3 : 1);
        Register(R, EAction::Avatar, I);
    }
    Label(TEXT("DUELIST COLOR"), 698, 475, 14, Mist);
    const int32 SelectedAccent = Campaign.Accent;
    for (int32 I = 0; I < 6; ++I)
    {
        Campaign.Accent = I;
        const FFrame R{698.0f + I * 138, 510, 125, 43};
        Button(R, AccentNames[I], EAction::Accent, I, true, I == SelectedAccent);
        Box({R.X + 3, R.Y + 4, 4, R.H - 8}, AvatarColor());
    }
    Campaign.Accent = SelectedAccent;

    Label(TEXT("HOME WORLD"), 698, 589, 14, Mist);
    Button({698, 624, 83, 48}, TEXT("<"), EAction::OriginChoice, -1);
    Button({1450, 624, 75, 48}, TEXT(">"), EAction::OriginChoice, 1);
    Box({791, 624, 649, 48}, Night);
    Label(SeriesName(Campaign.Origin), 1115, 635, 21, Paper, 1);
    Label(TEXT("Your first deck draws 30 cards from your 50-card bank."), 698, 691, 15, Mist);
    Button({698, 733, 827, 56}, TEXT("Begin Story"), EAction::BeginStory, 0, true, true);
}

TArray<int32> ARiftHUD::ArcadeRoster() const
{
    return ArcadeRoster(bCrewArcade);
}

TArray<int32> ARiftHUD::ArcadeRoster(bool bCrew) const
{
    TArray<int32> Roster;
    if (bCrew)
    {
        for (int32 Index = 9; Index >= 0; --Index)
        {
            Roster.Add(Duel.Crew[Index]);
            if (Index == 8)
            {
                Roster.Add(Duel.Crew[23]);
                Roster.Add(Duel.Crew[24]);
            }
        }
        for (int32 Index = 10; Index <= 20; ++Index) Roster.Add(Duel.Crew[Index]);
        Roster.Add(Duel.Boss);
    }
    else
    {
        for (int32 Index = 0; Index < FRiftCampaign::Encounters; ++Index)
            Roster.Add(Rival * FRiftCampaign::Encounters + Index);
    }
    return Roster;
}

int32 ARiftHUD::ArcadeUnlocked(const TArray<int32>& Roster) const
{
    int32 Unlocked = 0;
    while (Unlocked + 1 < Roster.Num() && Campaign.ArcadeVictories.Contains(Duel.Cards[Roster[Unlocked]].Id))
        ++Unlocked;
    return Unlocked;
}

void ARiftHUD::DrawArcade()
{
    Picture(TEXT("arena"), {0, 0, 1600, 900}, Fade(FLinearColor::White, 0.80f), false, true);
    Box({0, 0, 1600, 900}, Fade(Night, 0.56f));
    FrontHeader(TEXT("Arcade"), TEXT("Win each duel to unlock the next opponent."));
    const FFrame Arena{554, 139, 1001, 589};
    const auto Roster = ArcadeRoster();
    const int32 Unlocked = ArcadeUnlocked(Roster);
    ArcadeStep = FMath::Clamp(ArcadeStep, 0, Unlocked);
    const int32 Opponent = Roster[ArcadeStep];
    const FString ArenaArt = bCrewArcade ? FString(TEXT("overworld/rvs-arcade-preview")) : FString::Printf(TEXT("world%d_0"), Rival);
    Picture(ArenaArt, Arena, FLinearColor::White, false, true);
    Picture(TEXT("fade"), {554, 436, 1001, 292}, Fade(FLinearColor::White, 0.91f));
    Stroke(Arena, Fade(Brass, 0.64f));
    Fit(Duel.Cards[Opponent].Name, {585, 590, 935, 60}, 42, Paper);
    CardFace(Opponent, {1180, 170, 290, 395}, true, false, true);
    if (FFrame{276,765,240,57}.Has(Mouse))
    {
        Box(Arena, Night);
        Picture(TEXT("folio/Folio-Duel"), {554,139,1001,400}, FLinearColor::White);
        Label(TEXT("Folio Trials"),585,555,35,Paper);
        Label(TEXT("Practice Ward, Pierce, standard and direct hits."),585,605,23,Brass);
        Stroke(Arena, Brass);
    }
    Button({585, 659, 115, 42}, TEXT("Previous"), EAction::ArcadeStep, -1, ArcadeStep > 0);
    Button({1415, 659, 110, 42}, TEXT("Next"), EAction::ArcadeStep, 1, ArcadeStep < Unlocked);
    Label(FString::Printf(TEXT("Opponent %d / %d"), ArcadeStep + 1, Roster.Num()), 724, 672, 17, Brass);
    for (int32 I = 0; I < Duel.Worlds.Num(); ++I)
        Button({44, 139.0f + I * 51, 472, 43}, SeriesName(I), EAction::ArcadeRival, I, true, !bCrewArcade && Rival == I);
    Button({44, 649, 472, 43}, TEXT("The RVS Crew"), EAction::ArcadeRival, Duel.Worlds.Num(), true, bCrewArcade);
    Button({44, 765, 222, 57}, TEXT("Practice Duel"), EAction::Practice);
    Button({276, 765, 240, 57}, TEXT("Folio Trials"), EAction::Practice, 1, true, true);
    Button({554, 765, 360, 57}, TEXT("Deck Workshop"), EAction::Deck);
    Button({931, 765, 624, 57}, TEXT("Start Arcade Duel"), EAction::Launch, 0, CanUseDeck(Draft), true);
}

void ARiftHUD::DrawSettings()
{
    Picture(TEXT("title"), {0, 0, 1600, 900}, Fade(FLinearColor::White, 0.45f), false, true);
    Box({0, 0, 1600, 900}, Fade(Night, 0.64f));
    FrontHeader(TEXT("Game Settings"), TEXT("Select a value to change it. Changes apply immediately."));
    Button({1241, 23, 152, 44}, TEXT("Options"), EAction::Options);
    const UGameUserSettings* Settings = GEngine->GetGameUserSettings();
    const FIntPoint Res = Settings ? Settings->GetScreenResolution() : FIntPoint(1600, 900);
    const EWindowMode::Type Mode = Settings ? Settings->GetFullscreenMode() : EWindowMode::Windowed;
    const bool bBorderless = Mode == EWindowMode::WindowedFullscreen;
    const bool bForceShort = bReducedMotion || bReduceFlashes;
    const auto Panel = [this](float X, const TCHAR* Heading)
    {
        Box({X, 134, 710, 630}, Fade(Stone, 0.98f));
        Stroke({X, 134, 710, 630}, Fade(Brass, 0.49f));
        Box({X, 134, 710, 3}, Brass);
        Label(Heading, X+32, 157, 29, Brass);
        Line({X+32, 202}, {X+678, 202}, Fade(Brass, 0.43f));
    };
    const auto Row = [this](float X, int32 Index, const TCHAR* Name, const FString& Value, EAction Action, bool Enabled=true)
    {
        const float Y = 217.f + Index * 76.f;
        Fit(Name, {X+32, Y+14, 309, 30}, 23, Paper);
        Button({X+364, Y, 314, 52}, Value, Action, 0, Enabled);
        if (Index < 6) Line({X+32, Y+64}, {X+678, Y+64}, Fade(Mist, 0.19f));
    };
    constexpr float Left = 76.f, Right = 814.f;
    Panel(Left, TEXT("Display and sound"));
    Panel(Right, TEXT("Battle presentation"));
    // Android supplies its own fullscreen surface and resolution.
    if (!PLATFORM_ANDROID)
    {
        Row(Left, 0, TEXT("Window Mode"), bBorderless ? TEXT("Borderless Fullscreen") :
            Mode == EWindowMode::Fullscreen ? TEXT("Fullscreen") : TEXT("Windowed"), EAction::WindowMode);
        Row(Left, 1, TEXT("Resolution"), bBorderless ? FString(TEXT("Desktop resolution")) :
            FString::Printf(TEXT("%d × %d"), Res.X, Res.Y), EAction::Resolution, !bBorderless);
    }
    else
    {
        Label(TEXT("Device display"), Left+32, 234, 23, Paper);
        Label(TEXT("Android manages fullscreen and resolution."), Left+32, 281, 19, Mist);
    }
    Row(Left, 2, TEXT("Duel Camera"), ArtZoom > 1.0f ? TEXT("Close") : TEXT("Wide"), EAction::CameraZoom);
    Row(Left, 3, TEXT("Music"), FString::Printf(TEXT("%d%%"), MusicVolume), EAction::MusicVolume);
    Row(Left, 4, TEXT("Sound Effects"), FString::Printf(TEXT("%d%%"), FxVolume), EAction::FxVolume);
    Row(Left, 5, TEXT("Card Voices"), FString::Printf(TEXT("%d%%"), VoiceVolume), EAction::VoiceVolume);
    Row(Left, 6, TEXT("Story Dialogue"), FString::Printf(TEXT("%d%%"), StoryVolume), EAction::StoryVolume);
    Row(Right, 0, TEXT("Attack Cinematics"), bForceShort || bCompactCinematics ? TEXT("Short") : TEXT("Full"),
        EAction::Cinematics, !bForceShort);
    Row(Right, 1, TEXT("Attack Motion"), bReducedMotion ? TEXT("Reduced") : TEXT("Full"), EAction::ReducedMotion);
    Row(Right, 2, TEXT("Screen Flashes"), bReduceFlashes ? TEXT("Reduced") : TEXT("Full"), EAction::Flashes);
    Row(Right, 3, TEXT("Attack Effects"), bLowEffects ? TEXT("Low") : TEXT("Full"), EAction::LowEffects);
    Row(Right, 4, TEXT("Theater Camera"), bPlainBoard ? TEXT("No backdrop") :
        bFixedBackdrop || bReducedMotion ? TEXT("Fixed") : TEXT("Follow camera"), EAction::FixedBackdrop, !bPlainBoard && !bReducedMotion);
    Row(Right, 5, TEXT("Board Background"), bPlainBoard ? TEXT("Plain") : TEXT("Theater"), EAction::PlainBoard);
    Row(Right, 6, TEXT("Attack Captions"), bAttackCaptions ? TEXT("On") : TEXT("Off"), EAction::AttackCaptions);
    Box({76, 782, 1448, 57}, Fade(Night, 0.97f));
    Fit(bSettingsUnsaved ? TEXT("Settings changed for this session only. Could not save preferences.") :
        bForceShort ? TEXT("Reduced motion or flashes keep attacks short. Reduced motion also holds the Theater still.") :
        TEXT("Fixed framing keeps the backdrop at its original scale when you change the duel camera."),
        {94, 798, 1412, 30}, 21, bSettingsUnsaved ? Brass : Paper, 1);
}

void ARiftHUD::UpdateStoryReview()
{
    if (!bStoryReview || bAvatarReview || bFilmReview || Now < ReviewAt) return;
    const FString Dir = FPaths::ConvertRelativePathToFull(LastScreenRequest);
    IFileManager::Get().MakeDirectory(*Dir, true);
    const auto Shot = [this,&Dir](const TCHAR* Name, EView Expected, bool bState=true)
    {
        CaptureReview(Dir / Name, Expected, bState);
    };
    ReviewAt = Now + 0.75;
    switch (ReviewStep++)
    {
        case 0: Shot(TEXT("01-main-menu.png"), EView::Home); break;
        case 1: Campaign = FRiftCampaign{}; View = EView::Creator; break;
        case 2: Shot(TEXT("02-creator.png"), EView::Creator); break;
        case 3: HandleFront({{}, EAction::BeginStory, 0, 0}); break;
        case 4: Shot(TEXT("03-chapter.png"), EView::Story, StoryLines.IsValidIndex(StoryLine)); break;
        case 5: HandleFront({{}, EAction::StoryBack, 0, 0}); break;
        case 6: Shot(TEXT("04-exploration.png"), EView::Story, !StoryModal()); break;
        case 7: BeginRival(0); break;
        case 8: Shot(TEXT("05-challenge.png"), EView::Story, DialogRival==0); break;
        case 9: StartEncounter(0); break;
        case 10: Shot(TEXT("06-story-duel.png"), EView::Duel, Encounter==0 && !bArcadeEncounter); break;
        case 11:
            Campaign.Chapter = FRiftCampaign::Chapters;
            bCompactCinematics = false;
            StartEncounter(Duel.Boss);
            Duel.EndTurn();
            Duel.Turn = 4;
            Duel.Seats[1].DrawPhases = 4;
            Duel.SummonBoss(Now - 0.5);
            AiAt = Now + 50;
            ReviewAt = Now + 0.37;
            break;
        case 12: Shot(TEXT("07a-rvs-entrance.png"), EView::Duel, Encounter==Duel.Boss); ReviewAt = Now + 0.68; break;
        case 13: Shot(TEXT("07b-rvs-entrance.png"), EView::Duel, Encounter==Duel.Boss); break;
        case 14: Shot(TEXT("07c-rvs-orange.png"), EView::Duel, Encounter==Duel.Boss); break;
        case 15: Duel.BeginBattle(); break;
        case 16: Shot(TEXT("07-rvs-boss.png"), EView::Duel, Encounter==Duel.Boss && Duel.bBattle); break;
        case 17: BeginImpact(Duel.AiBattle()); ReviewAt = Now + 0.36; break;
        case 18: Shot(TEXT("07d-rvs-attack.png"), EView::Duel, Encounter==Duel.Boss && LastBattle.bValid); break;
        case 19: HandleFront({{}, EAction::Arcade, 0, 0}); break;
        case 20: Shot(TEXT("08-arcade.png"), EView::Arcade); break;
        case 21: View = EView::Options; break;
        case 22: Shot(TEXT("09-options.png"), EView::Options); break;
        case 23: Campaign.Chapter = 0; ReturnStory(); DialogChest = 0; break;
        case 24: Shot(TEXT("10-chest.png"), EView::Story, DialogChest==0 && !Campaign.OpenedChests.Contains(0)); break;
        case 25: HandleFront({{}, EAction::OpenChest, 0, 0}); break;
        case 26: Shot(TEXT("11-chest-open.png"), EView::Story, DialogChest==0 && Campaign.OpenedChests.Contains(0)); break;
        case 27: HandleFront({{}, EAction::OptionsDeck, 0, 0}); break;
        case 28: Shot(TEXT("12-card-bank.png"), EView::Deck, bBankOnly && !bDeckOnly); break;
        case 29: HandleFront({{}, EAction::Cheats, 0, 0}); CheatCode = FString(UnlockAllCode).ToLower(); HandleFront({{}, EAction::SubmitCode, 0, 0}); break;
        case 30: Shot(TEXT("13-cheat-case.png"), EView::Cheats, !CheatFeedback.IsEmpty()); break;
        case 31: CheatCode = UnlockAllCode; HandleFront({{}, EAction::SubmitCode, 0, 0}); break;
        case 32: Shot(TEXT("14-cheat-applied.png"), EView::Cheats, bUnlockAll); break;
        case 33: HandleFront({{}, EAction::Arcade, 0, 0}); Click({{}, EAction::Launch, 0, 0}); break;
        case 34: Shot(TEXT("15-arcade-duel.png"), EView::Duel, bArcadeEncounter); break;
        default: FPlatformMisc::RequestExit(false); break;
    }
}


int32 ARiftHUD::CardStock(int32 Id) const
{
    if (!Duel.Cards.IsValidIndex(Id)) return 0;
    const FRiftCard& Card = Duel.Cards[Id];
    int32 Copies = Campaign.Market.Copies.FindRef(Card.Id);
    if (Id == Duel.Boss && bRedeemedRvsCard) ++Copies;
    if (Card.Rank > 1) return Copies;
    Copies += StarterBank.Contains(Id);
    if (Campaign.Victories.Contains(Card.Id) ||
        ((Id == Duel.Crew[21] || Id == Duel.Crew[22]) && Campaign.Victories.Contains(Duel.Cards[Duel.Crew[4]].Id))) ++Copies;
    if (Id == Duel.TwinEmbraceCard && Campaign.Victories.Contains(Duel.Cards[Duel.Crew[4]].Id)) ++Copies;
    if (Id == Duel.FishermanCard && Campaign.Victories.Contains(Duel.Cards[Duel.Crew[20]].Id)) ++Copies;
    if (Card.Kind == ERiftKind::Magic && Card.Series < FRiftCampaign::Chapters)
    {
        const int32 Chest = Card.Series * FRiftCampaign::ChestsPerWorld + FCString::Atoi(*Card.Id.Right(2)) / 2;
        Copies += Campaign.OpenedChests.Contains(Chest);
    }
    if (Card.Kind == ERiftKind::Field && Card.Variant > 0)
    {
        bool bCleared = true;
        for (int32 I = 0; I < FRiftCampaign::Encounters && bCleared; ++I)
            bCleared = Campaign.Victories.Contains(Duel.Cards[Card.Series * 25 + I].Id);
        Copies += bCleared;
    }
    return FMath::Max(0, Copies);
}

int32 ARiftHUD::OwnCopies(int32 Id) const
{
    const int32 Stock = CardStock(Id);
    if (!bUnlockAll || !Duel.Cards.IsValidIndex(Id) || Duel.Cards[Id].Rank > 1) return Stock;
    return FMath::Max(Stock, Id == Duel.Boss ? 1 : 3);
}

TArray<int32> ARiftHUD::StarterForPlayer(int32 StarterSeed) const
{
    TArray<int32> Deck = Duel.RandomStarter(StarterSeed);
    for (int32& Id : Deck)
    {
        if (OwnCopies(Id)) continue;
        for (int32 Variant = Duel.Cards.Num() - 1; Variant > Duel.Boss; --Variant)
            if (Duel.Cards[Variant].Base == Id && OwnCopies(Variant))
            {
                Id = Variant;
                break;
            }
    }
    return Deck;
}

bool ARiftHUD::CanUseDeck(const TArray<int32>& Deck) const
{
    if (!Duel.LegalDeck(Deck)) return false;
    TMap<int32, int32> Copies;
    for (const int32 Id : Deck)
        if (++Copies.FindOrAdd(Duel.Cards[Id].Base) > 1 || OwnCopies(Id) < 1) return false;
    return true;
}

void ARiftHUD::DrawOptions()
{
    Picture(TEXT("title"), {0, 0, 1600, 900}, Fade(FLinearColor::White, 0.68f), false, true);
    Box({0, 0, 1600, 900}, Fade(Night, 0.57f));
    FrontHeader(TEXT("Options"), FString());
    Button({88, 227, 530, 81}, TEXT("Deck Editor"), EAction::OptionsDeck, 0, true, true);
    Button({88, 326, 530, 74}, TEXT("Game Settings"), EAction::Settings);
    Button({88, 418, 530, 74}, TEXT("Cheats"), EAction::Cheats);
    Button({88, 602, 530, 74}, TEXT("Tutorial  /  How To Play"), EAction::Tutorial);
}

void ARiftHUD::DrawCheats()
{
    Picture(TEXT("title"), {0, 0, 1600, 900}, Fade(FLinearColor::White, 0.38f), false, true);
    Box({0, 0, 1600, 900}, Fade(Night, 0.66f));
    FrontHeader(TEXT("Cheats"), FString());
    Button({1241, 23, 152, 44}, TEXT("Options"), EAction::Options);
    Box({429, 231, 742, 348}, Stone);
    Stroke({429, 231, 742, 348}, Fade(Brass, 0.69f));
    Label(TEXT("ENTER A CODE"), 471, 271, 23, Paper);
    Box({471, 324, 658, 61}, Night);
    Stroke({471, 324, 658, 61}, Fade(bCodeFocus ? Brass : Mist, 0.63f));
    const FString Display = CheatCode + (bCodeFocus && FMath::Fmod(Now, 1.0) < 0.55 ? TEXT("_") : TEXT(""));
    Label(Display, 493, 340, 28, Paper);
    Register({471, 324, 658, 61}, EAction::CodeEdit);
    Label(CheatFeedback.IsEmpty() && bUnlockAll ? TEXT("All cards are unlocked.") : CheatFeedback, 471, 407, 17, bUnlockAll ? Cleared : Brass);
    Button({471, 471, 658, 54}, TEXT("Apply Code"), EAction::SubmitCode, 0, !CheatCode.IsEmpty(), true);
    const auto CrewRoster = ArcadeRoster(true);
    const bool bCrewCleared = !CrewRoster.IsEmpty() && !CrewRoster.ContainsByPredicate([this](int32 Card)
        { return !Campaign.ArcadeVictories.Contains(Duel.Cards[Card].Id); });
    Label(bCrewCleared ? FString(UnlockAllCode) + TEXT(" unlocks all cards.") :
        TEXT("Defeat the entire RVS Crew in Arcade to reveal the card unlock code."), 800, 535, 15, Mist, 1);
    Label(TEXT("OFCOURSEICHEAT adds 85,000,000 credits per use."), 800, 555, 15, Mist, 1);
}




