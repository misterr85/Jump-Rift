#include "RiftHUD.h"

#include "Components/AudioComponent.h"
#include "GameFramework/PlayerController.h"

namespace
{
    constexpr double FootReach = 1.65;
    constexpr double BoatReach = 2.7;
}

FString ARiftHUD::SceneKey(const TCHAR* Moment) const
{
    return FString::Printf(TEXT("scene_%02d_%s"), Campaign.Chapter, Moment);
}

void ARiftHUD::AddStoryLine(const FString& Key, int32 Card)
{
    if (const FRiftStoryLine* Line = Overworld.Line(Key))
    {
        FRiftStoryLine& Added = StoryLines.Add_GetRef(*Line);
        Added.Card = Card != INDEX_NONE ? Card : Duel.Cards.IndexOfByPredicate([&Added](const FRiftCard& Candidate)
        {
            return Candidate.Kind == ERiftKind::Character &&
                (Candidate.Name == Added.Speaker || Candidate.Name.StartsWith(Added.Speaker + TEXT(" (")));
        });
    }
}

void ARiftHUD::PlayStoryLine()
{
    if (UAudioComponent* Playing = StoryVoice.Get()) Playing->Stop();
    StoryVoice.Reset();
    if (StoryLines.IsValidIndex(StoryLine) && !StoryLines[StoryLine].Voice.IsEmpty())
    {
        const FRiftStoryLine& Line = StoryLines[StoryLine];
        if (!StoryLines.IsValidIndex(StoryLine - 1) ||
            StoryLines[StoryLine - 1].Speaker != Line.Speaker)
            StoryLineAt = Now;
        const bool bFemale = Campaign.Market.bCustomLook ? Campaign.Market.Value(ERiftLook::Gender) != 0 : Campaign.Avatar % 2 != 0;
        StoryVoice = PlayClip(TEXT("Story/") + Line.Voice + (Line.bPlayer && bFemale ? TEXT("_f") : TEXT("")), StoryVolume * 0.0088f);
    }
}

void ARiftHUD::CloseStoryDialogue()
{
    if (UAudioComponent* Playing = StoryVoice.Get()) Playing->Stop();
    StoryVoice.Reset();
    StoryLines.Reset();
    StoryLine = 0;
    DialogRival = DialogChest = INDEX_NONE;
    bPortalBrief = false;
}

void ARiftHUD::BriefStory(bool bRepeat)
{
    const FString Key = SceneKey(TEXT("intro"));
    if (Campaign.bFinished || (!bRepeat && Campaign.HeardScenes.Contains(Key))) return;
    CloseStoryDialogue();
    AddStoryLine(Key);
    if (Campaign.Chapter == 0)
        StoryLines.Add({Campaign.Name.IsEmpty() ? TEXT("Traveler") : Campaign.Name,
            TEXT("I'll find out who put those counters on the pumps. Where should I start?"), TEXT("player_july_reply"), INDEX_NONE, true});
    if (!Campaign.HeardScenes.Contains(Key))
    {
        Campaign.HeardScenes.Add(Key);
        SaveCampaign();
    }
    PlayStoryLine();
}

void ARiftHUD::BeginRival(int32 Card)
{
    if (!Duel.Cards.IsValidIndex(Card)) return;
    if (!Campaign.CanFight(Card, Duel))
    {
        Message(TEXT("This challenge is locked. Defeat the earlier crew first."));
        return;
    }
    CloseStoryDialogue();
    DialogRival = Card;
    if (Card == Duel.Boss)
    {
        const FRiftWorldArea& Area = CurrentArea();
        const FRiftWorldNode* BossNode = Area.Nodes.FindByPredicate([this](const FRiftWorldNode& Node)
        {
            return Node.Kind == ERiftWorldNode::Rival && Campaign.RivalAt(Node.Id, Duel) == Duel.Boss;
        });
        if (BossNode && FVector2D::Distance(Campaign.Position, BossNode->At) < 3.0)
        {
            const FVector2D Offsets[] = {{-2.5, 2.0}, {2.5, 2.0}, {0.0, 3.2}, {-3.2, 0.0}, {3.2, 0.0}};
            for (const FVector2D Offset : Offsets)
            {
                const FVector2D Candidate = BossNode->At + Offset;
                if (!Area.Fits(Candidate, false)) continue;
                Campaign.Position = Candidate;
                ResetWorldCamera();
                break;
            }
        }
        AddStoryLine(SceneKey(TEXT("boss_open")), Card);
        AddStoryLine(SceneKey(TEXT("boss_reveal")), Card);
        StoryLines.Add({Campaign.Name.IsEmpty() ? TEXT("Traveler") : Campaign.Name,
            TEXT("I heard every world refuse your count. The people on that list get to decide what happens to them."), TEXT("player_core_reply"), INDEX_NONE, true});
        AddStoryLine(SceneKey(TEXT("boss_reply")), Card);
    }
    else
    {
        const TCHAR* Moment = Campaign.Victories.Contains(Duel.Cards[Card].Id) ? TEXT("_won") : TEXT("_before");
        AddStoryLine(Duel.Cards[Card].Id + Moment, Card);
    }
    if (Card == Duel.Boss && !bStoryReview) StartStoryFilm(TEXT("rvs_entrance"), 30);
    else PlayStoryLine();
}

void ARiftHUD::ResetWorldCamera()
{
    const FRiftWorldArea& Area = CurrentArea();
    if (!Area.Fits(Campaign.Position, Campaign.bSailing))
    {
        Campaign.Position = Area.Spawn();
        Campaign.bSailing = false;
    }
    WorldCamera = Campaign.Position;
    WorldPath.Reset();
    PathNode = INDEX_NONE;
    bMovingAvatar = false;
    HintUntil = 0;
    AreaChangedAt = Now;
}

bool ARiftHUD::WorldNodeVisible(const FRiftWorldNode& Node) const
{
    if (Node.Kind == ERiftWorldNode::Spawn) return false;
    if (Node.Kind != ERiftWorldNode::Rival) return true;
    const int32 Card = Campaign.RivalAt(Node.Id, Duel);
    return Campaign.Discovered.Contains(Card) || Campaign.Victories.Contains(Duel.Cards[Card].Id) ||
        FVector2D::Distance(WorldNodePosition(Node), Campaign.Position) < 8.2;
}

FVector2D ARiftHUD::WorldNodePosition(const FRiftWorldNode& Node, FVector2D* Facing, int32* Frame) const
{
    if (Facing) *Facing = Campaign.Position - Node.At;
    if (Frame) *Frame = 0;
    if (Node.PatrolEnd.IsNearlyZero()) return Node.At;
    const FVector2D Travel = Node.PatrolEnd - Node.At;
    const double TravelTime = Travel.Size() / 1.18;
    const double Leg = TravelTime + 1.15;
    const double Time = FMath::Fmod(PatrolClock + Node.Id * 0.79, 2 * Leg);
    const bool bReturning = Time >= Leg;
    const double Local = bReturning ? Time - Leg : Time;
    const double Alpha = FMath::Clamp(Local / TravelTime, 0.0, 1.0);
    const FVector2D At = Node.At + Travel * (bReturning ? 1 - Alpha : Alpha);
    const bool bMoving = Local < TravelTime;
    const FVector2D Relative = Campaign.Position - At;
    if (Facing) *Facing = bMoving ? (bReturning ? -Travel : Travel) : Relative.SizeSquared() < 10 ? Relative : FVector2D(0, 1);
    if (Frame && bMoving) *Frame = FMath::FloorToInt(Local * 7.0) % 4;
    return At;
}

void ARiftHUD::TalkLore(int32 Npc)
{
    if (!Overworld.Lore.IsValidIndex(Npc)) return;
    const FRiftLoreNpc& Resident = Overworld.Lore[Npc];
    int32& Visits = Campaign.LoreVisits.FindOrAdd(Npc);
    int32 Line = Visits;
    if (!Visits)
        ++Visits;
    else
    {
        const uint16 All = (1u << Resident.Lines.Num()) - 1;
        uint16& Mask = LoreReplayMasks.FindOrAdd(Npc);
        const int32 Last = LastLoreLines.FindRef(Npc);
        if (!Mask) Mask = All;
        TArray<int32, TInlineAllocator<10>> Choices;
        for (int32 Index = 0; Index < Resident.Lines.Num(); ++Index)
            if ((Mask & (1u << Index)) && (Mask == (1u << Index) || Index != Last)) Choices.Add(Index);
        Line = Choices[FMath::RandHelper(Choices.Num())];
        Mask &= ~(1u << Line);
    }
    LastLoreLines.Add(Npc, Line);
    CloseStoryDialogue();
    StoryLines.Add({Resident.Name, Resident.Lines[Line], FRiftOverworld::LoreKey(Npc, Line), INDEX_NONE, false, Npc});
    PlayStoryLine();
    SaveCampaign();
}

int32 ARiftHUD::NearbyWorldNode() const
{
    const auto& Nodes = CurrentArea().Nodes;
    double Closest = Campaign.bSailing ? BoatReach : FootReach;
    int32 Near = INDEX_NONE;
    for (int32 I = 0; I < Nodes.Num(); ++I)
    {
        const FRiftWorldNode& Node = Nodes[I];
        if (Campaign.bSailing ? Node.Kind != ERiftWorldNode::Dock : !WorldNodeVisible(Node)) continue;
        const double Range = FVector2D::Distance(Campaign.Position, WorldNodePosition(Node));
        if (Range >= Closest) continue;
        Closest = Range;
        Near = I;
    }
    return Near;
}

void ARiftHUD::InteractAtStoryPosition()
{
    if (View != EView::Story || StoryModal()) return;
    if (const int32 Node = NearbyWorldNode(); Node != INDEX_NONE)
    {
        WorldPath.Reset();
        PathNode = INDEX_NONE;
        UseWorldNode(Node);
    }
}

void ARiftHUD::MoveOnMap(FVector2D Goal, int32 Node)
{
    const auto& Area = CurrentArea();
    if (!Area.Fits(Goal, Campaign.bSailing))
        Goal = {FMath::FloorToDouble(Goal.X) + 0.5, FMath::FloorToDouble(Goal.Y) + 0.5};
    if (!Area.Fits(Goal, Campaign.bSailing)) return;
    auto Route = Area.Path(Campaign.Position, Goal, Campaign.bSailing);
    if (Route.IsEmpty())
    {
        if (Node != INDEX_NONE || FVector2D::Distance(Campaign.Position, Goal) > 3)
            Message(Campaign.bSailing ? TEXT("Approach a pier to disembark.") : TEXT("Find a path or take a skiff from the dock."));
        return;
    }
    WorldPath = MoveTemp(Route);
    PathNode = Node;
    RepathAt = Now + 0.22;
}

void ARiftHUD::UpdateOverworld(APlayerController* PC, float Delta)
{
    if (StoryModal()) return;
    PatrolClock += Delta;
    const bool Right = PC->IsInputKeyDown(EKeys::D) || PC->IsInputKeyDown(EKeys::Right);
    const bool Left = PC->IsInputKeyDown(EKeys::A) || PC->IsInputKeyDown(EKeys::Left);
    const bool Down = PC->IsInputKeyDown(EKeys::S) || PC->IsInputKeyDown(EKeys::Down);
    const bool Up = PC->IsInputKeyDown(EKeys::W) || PC->IsInputKeyDown(EKeys::Up);
    const FVector2D Keys(int32(Right) - int32(Left), int32(Down) - int32(Up));
    FVector2D Move = Keys.IsNearlyZero() && bUsingGamepad ? Pad.Stick : Keys.GetSafeNormal();
    const bool bSprint = PC->IsInputKeyDown(EKeys::LeftShift) || PC->IsInputKeyDown(EKeys::RightShift) || PC->IsInputKeyDown(EKeys::Gamepad_LeftThumbstick);
    const double Speed = Campaign.bSailing ? 7.8 : 5.7 * (bSprint ? 3.0 : 1.0);
    const double Step = Speed * Delta;
    const auto& Area = CurrentArea();
    if (!Move.IsNearlyZero())
    {
        WorldPath.Reset();
        PathNode = INDEX_NONE;
        Move *= Step;
    }
    else if (PathNode != INDEX_NONE && Area.Nodes.IsValidIndex(PathNode))
    {
        const auto& Node = Area.Nodes[PathNode];
        const FVector2D Target = WorldNodePosition(Node);
        if (FVector2D::Distance(Campaign.Position, Target) < FootReach)
        {
            const int32 Index = PathNode;
            WorldPath.Reset();
            PathNode = INDEX_NONE;
            UseWorldNode(Index);
            return;
        }
        if (!Node.PatrolEnd.IsNearlyZero() && Now >= RepathAt)
        {
            RepathAt = Now + 0.22;
            WorldPath = Area.Path(Campaign.Position, Target, Campaign.bSailing);
        }
    }
    if (Move.IsNearlyZero() && !WorldPath.IsEmpty())
    {
        while (!WorldPath.IsEmpty() && FVector2D::Distance(Campaign.Position, WorldPath.Last()) < 0.055)
            WorldPath.Pop(EAllowShrinking::No);
        if (WorldPath.IsEmpty())
        {
            PathNode = INDEX_NONE;
            return;
        }
        const FVector2D To = WorldPath.Last() - Campaign.Position;
        Move = To.GetSafeNormal() * FMath::Min(To.Size(), Step);
    }
    bMovingAvatar = false;
    if (!Move.IsNearlyZero())
    {
        WorldFacing = Move.GetSafeNormal();
        const FVector2D Prior = Campaign.Position;
        const int32 Steps = FMath::Max(1, FMath::CeilToInt(Move.Size() / 0.25));
        const FVector2D Stride = Move / Steps;
        for (int32 I = 0; I < Steps; ++I)
        {
            const FVector2D X = Campaign.Position + FVector2D(Stride.X, 0);
            if (Area.Fits(X, Campaign.bSailing)) Campaign.Position = X;
            const FVector2D Y = Campaign.Position + FVector2D(0, Stride.Y);
            if (Area.Fits(Y, Campaign.bSailing)) Campaign.Position = Y;
        }
        const double Moved = FVector2D::Distance(Prior, Campaign.Position);
        bMovingAvatar = Moved > 0.0001;
        if (bMovingAvatar)
        {
            const int32 PriorStep = FMath::FloorToInt(WalkClock * 2.3);
            WalkClock += Moved;
            const int32 NewStep = FMath::FloorToInt(WalkClock * 2.3);
            if (!Campaign.bSailing && PriorStep != NewStep)
                PlayFx(FString::Printf(TEXT("step%d"), NewStep % 3), 0.18f);
        }
    }
    WorldCamera = FMath::Lerp(WorldCamera, Campaign.Position, FMath::Min(1.0, Delta * 10.5));
    for (const FRiftWorldNode& Node : Area.Nodes)
        if (Node.Kind == ERiftWorldNode::Rival && FVector2D::Distance(Campaign.Position, WorldNodePosition(Node)) < 8.2)
            Campaign.Discovered.Add(Campaign.RivalAt(Node.Id, Duel));
    if (PC->WasInputKeyJustPressed(EKeys::E)) InteractAtStoryPosition();
}

bool ARiftHUD::UseDock(const FRiftWorldNode& Node)
{
    if (Campaign.bSailing)
    {
        Campaign.Position = Node.At;
        Campaign.bSailing = false;
        PlayFx(TEXT("dock"));
        SaveCampaign();
        return true;
    }
    for (int32 I = 1; I < 5; ++I)
    {
        const FVector2D At(Node.At.X + I * Node.Side, FMath::FloorToDouble(Node.At.Y) + 0.5);
        if (!CurrentArea().Fits(At, true)) continue;
        Campaign.bSailing = true;
        Campaign.Position = At;
        WorldFacing = {double(Node.Side), 0};
        PlayFx(TEXT("dock"));
        SaveCampaign();
        return true;
    }
    return false;
}

void ARiftHUD::UseWorldNode(int32 Index)
{
    const FRiftWorldNode Node = CurrentArea().Nodes[Index];
    if (!WorldNodeVisible(Node)) return;
    switch (Node.Kind)
    {
        case ERiftWorldNode::Lore:
            TalkLore(Node.Id);
            break;
        case ERiftWorldNode::Shop:
            WorldPath.Reset();
            PathNode = INDEX_NONE;
            bMovingAvatar = false;
            HandleMarket({{}, EAction::Shop, 0, 0});
            break;
        case ERiftWorldNode::Rival:
            BeginRival(Campaign.RivalAt(Node.Id, Duel));
            break;
        case ERiftWorldNode::Chest:
            DialogChest = Node.Id;
            PlayFx(TEXT("confirm"), 0.75f);
            break;
        case ERiftWorldNode::Door:
            Campaign.WorldRoom = Campaign.Chapter == FRiftCampaign::Chapters ? Node.Target - (FRiftCampaign::CastleRooms - 1) : Node.Target;
            Campaign.Position = CurrentArea().Spawn();
            ResetWorldCamera();
            PlayFx(TEXT("door"));
            SaveCampaign();
            break;
        case ERiftWorldNode::Exit:
        {
            const int32 Previous = Campaign.Chapter == FRiftCampaign::Chapters ?
                FRiftCampaign::CastleRooms - 1 + Campaign.WorldRoom : Campaign.WorldRoom;
            Campaign.WorldRoom = Node.Target > 0 && Campaign.Chapter == FRiftCampaign::Chapters
                ? Node.Target - (FRiftCampaign::CastleRooms - 1) : FMath::Max(0,Node.Target);
            Campaign.Position = CurrentArea().Spawn();
            for (const FRiftWorldNode& Door : CurrentArea().Nodes)
                if (Door.Kind == ERiftWorldNode::Door && Door.Target == Previous) { Campaign.Position = Door.At; break; }
            ResetWorldCamera();
            PlayFx(TEXT("door"));
            SaveCampaign();
            break;
        }
        case ERiftWorldNode::Dock:
            UseDock(Node);
            break;
        case ERiftWorldNode::Gate:
            if (Campaign.Progress(Duel) != FRiftCampaign::Encounters)
                Message(FString::Printf(TEXT("Portal sealed. %d witnesses still hold fragments."),
                    FRiftCampaign::Encounters - Campaign.Progress(Duel)));
            else
            {
                CloseStoryDialogue();
                HintUntil = 0;
                AddStoryLine(SceneKey(TEXT("clear")));
                bPortalBrief = true;
                PlayStoryLine();
            }
            break;
        case ERiftWorldNode::Signal:
            CloseStoryDialogue();
            AddStoryLine(SceneKey(TEXT("signal")), Duel.Boss);
            PlayStoryLine();
            break;
        case ERiftWorldNode::Console:
            OpenGamecast(Node.Id);
            break;
        case ERiftWorldNode::Lift:
            if (Campaign.CastleFloor >= 11) { Message(TEXT("You have reached the bottom of the factory.")); break; }
            if (!Campaign.FloorCleared(Duel))
            {
                Message(Campaign.CastleFloor == 0 ? TEXT("The elevator has no power.") : TEXT("Defeat this floor's crew member first."));
                break;
            }
            ++Campaign.CastleFloor;
            Campaign.Position = CurrentArea().Spawn();
            ResetWorldCamera();
            PlayFx(TEXT("teleport"));
            SaveCampaign();
            break;
        default: break;
    }
}
