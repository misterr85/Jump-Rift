#include "RiftRules.h"

#include "Dom/JsonObject.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

bool FRiftCard::TargetsEnemy() const
{
    return Effect == ERiftEffect::Weaken || Effect == ERiftEffect::Stun;
}

bool FRiftCard::TargetsUnit() const
{
    return TargetsEnemy() || Effect == ERiftEffect::Boost || Effect == ERiftEffect::Guard || Effect == ERiftEffect::Ward;
}

FString FRiftCard::PrintedDescription() const
{
    if (!RuleText.IsEmpty()) return RuleText;
    if (bSacrificeAlly) return TEXT("Summon: Ward. Once per turn, sacrifice an ally and gain its current ATK and remaining DEF.");
    const TCHAR* Timing = Kind == ERiftKind::Character ? TEXT("On summon: ") : TEXT("");
    switch (Effect)
    {
        case ERiftEffect::Boost: return FString::Printf(TEXT("%s+%d ATK."), Timing, Value);
        case ERiftEffect::Guard: return FString::Printf(TEXT("%s+%d DEF."), Timing, Value);
        case ERiftEffect::Burn: return FString::Printf(TEXT("%sdeal %d damage to the rival."), Timing, Value);
        case ERiftEffect::Heal: return FString::Printf(TEXT("%srestore %d LP."), Timing, Value);
        case ERiftEffect::Draw: return FString::Printf(TEXT("%sdraw %d."), Timing, Value);
        case ERiftEffect::Ward: return FString(Timing) + TEXT("survive one lethal hit with 1 DEF.");
        case ERiftEffect::Weaken: return FString::Printf(TEXT("%s-%d ATK to %s."), Timing, Value,
            Kind == ERiftKind::Character ? TEXT("the strongest rival") : TEXT("a rival"));
        case ERiftEffect::Stun: return FString(Timing) + (Kind == ERiftKind::Character ?
            TEXT("strongest rival skips its next battle phase.") : TEXT("target skips its next battle phase."));
        case ERiftEffect::Pierce: return TEXT("Attacks bypass Ward.");
        case ERiftEffect::Field: return TEXT("All characters from this series gain 20% ATK and DEF.");
        case ERiftEffect::Boss: return TEXT("From draw phase four, Special Summon from anywhere. Deal 1,000 LP per opposing hand or field card, whichever is higher. Immune to destruction. Pay up to 1,000 LP each battle phase for 12x that amount as ATK and DEF.");
        case ERiftEffect::TwinEmbrace: return TEXT("Fusion: 2 Shim Bel Ushi monsters. On Fusion Summon, choose up to 2 opposing monsters; they must attack this turn if able. Once per turn: return an opposing card to hand, then draw 1. If this Fusion leaves the field, Special Summon Shim and Bel from your Graveyard with effects negated.");
        case ERiftEffect::Fisherman: return TEXT("On summon, copy face-up non-Water characters onto your field as Water characters. Gain 1,000 ATK and DEF for each other Water character. Cannot be destroyed while another card remains on your side of the field. Unaffected by card effects while 2 or more Water characters are on your field.");
        default: return {};
    }
}

int32 FRiftSeat::CountUnits() const
{
    int32 Count = 0;
    for (const FRiftUnit& Unit : Units) Count += Unit.Card != INDEX_NONE;
    return Count;
}

int32 FRiftSeat::OpenUnit() const
{
    for (int32 Slot = 0; Slot < 3; ++Slot) if (Units[Slot].Card == INDEX_NONE) return Slot;
    return INDEX_NONE;
}

int32 FRiftSeat::OpenMagic() const
{
    for (int32 Slot = 0; Slot < 3; ++Slot) if (Magic[Slot] == INDEX_NONE) return Slot;
    return INDEX_NONE;
}

bool FRiftDuel::Load()
{
    FString Source;
    TSharedPtr<FJsonObject> Root;
    if (!FFileHelper::LoadFileToString(Source, *(FPaths::ProjectContentDir() / TEXT("Duel/Cards.json"))) ||
        !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Source), Root) || !Root.IsValid()) return false;
    for (const auto& World : Root->GetArrayField(TEXT("worlds"))) Worlds.Add(World->AsString());
    const TMap<FString, ERiftEffect> Effects{
        {TEXT("boost"), ERiftEffect::Boost}, {TEXT("guard"), ERiftEffect::Guard}, {TEXT("burn"), ERiftEffect::Burn},
        {TEXT("heal"), ERiftEffect::Heal}, {TEXT("draw"), ERiftEffect::Draw}, {TEXT("ward"), ERiftEffect::Ward},
        {TEXT("weaken"), ERiftEffect::Weaken}, {TEXT("stun"), ERiftEffect::Stun}, {TEXT("pierce"), ERiftEffect::Pierce},
        {TEXT("field"), ERiftEffect::Field}, {TEXT("twin_embrace"), ERiftEffect::TwinEmbrace},
        {TEXT("fisherman"), ERiftEffect::Fisherman}
    };
    TSet<FString> Ids;
    int32 Counts[10][3] = {};
    if (Worlds.Num() != 10) return false;
    for (const auto& Entry : Root->GetArrayField(TEXT("cards")))
    {
        const auto Object = Entry->AsObject();
        if (!Object.IsValid()) return false;
        FRiftCard Card;
        Card.Id = Object->GetStringField(TEXT("id"));
        Card.Name = Object->GetStringField(TEXT("name"));
        Card.Series = Object->GetIntegerField(TEXT("series"));
        Card.Value = Object->GetIntegerField(TEXT("value"));
        if (!Worlds.IsValidIndex(Card.Series) || Card.Id.IsEmpty() || Ids.Contains(Card.Id)) return false;
        Ids.Add(Card.Id);
        const FString Kind = Object->GetStringField(TEXT("kind"));
        Card.Kind = Kind == TEXT("magic") ? ERiftKind::Magic : Kind == TEXT("field") ? ERiftKind::Field : ERiftKind::Character;
        Card.Effect = Effects.FindRef(Object->GetStringField(TEXT("effect")));
        Object->TryGetNumberField(TEXT("atk"), Card.Atk);
        Object->TryGetNumberField(TEXT("defense"), Card.Def);
        Object->TryGetNumberField(TEXT("variant"), Card.Variant);
        Object->TryGetStringField(TEXT("title"), Card.Attack);
        Object->TryGetStringField(TEXT("ability"), Card.Ability);
        Object->TryGetStringField(TEXT("art"), Card.Art);
        Object->TryGetStringField(TEXT("sprite"), Card.Sprite);
        Object->TryGetStringField(TEXT("voice"), Card.Voice);
        Object->TryGetBoolField(TEXT("sacrifice_ally"), Card.bSacrificeAlly);
        Object->TryGetStringField(TEXT("attribute"), Card.Attribute);
        Object->TryGetBoolField(TEXT("fusion"), Card.bFusion);
        if (Card.Kind == ERiftKind::Character &&
            (Card.Atk < 500 || Card.Atk > 5000 || Card.Def < 500 || Card.Def > 5000 || Card.Attack.IsEmpty())) return false;
        ++Counts[Card.Series][static_cast<int32>(Card.Kind)];
        Card.Base = Cards.Num();
        Cards.Add(MoveTemp(Card));
    }
    for (const auto& Count : Counts)
        if (Count[0] != 25 || Count[1] != 12 || Count[2] != 3) return false;
    if (Cards.Num() != 400) return false;
    AssignSkills();
    FRiftCard Master;
    Master.Id = TEXT("rvs-8509");
    Master.Name = TEXT("RVS Dub Master");
    Master.Series = 10;
    Master.Attack = TEXT("Rift Breaker");
    Master.Ability = TEXT("One of One");
    Master.Art = TEXT("rvs");
    Master.Sprite = TEXT("rvs0");
    Master.Effect = ERiftEffect::Boss;
    Master.Base = Cards.Num();
    Boss = Cards.Add(MoveTemp(Master));
    TSharedPtr<FJsonObject> Finale;
    if (!FFileHelper::LoadFileToString(Source, *(FPaths::ProjectContentDir() / TEXT("Duel/Finale.json"))) ||
        !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Source), Finale) || !Finale) return false;
    for (const auto& Item : Finale->GetArrayField(TEXT("crew")))
    {
        const auto Data = Item->AsObject();
        FRiftCard Card;
        Card.Id = Data->GetStringField(TEXT("id"));
        Card.Name = Data->GetStringField(TEXT("name"));
        Card.Attack = Data->GetStringField(TEXT("move"));
        Data->TryGetStringField(TEXT("ability"), Card.Ability);
        if (Card.Ability.IsEmpty()) Card.Ability = TEXT("Castle Factory");
        Data->TryGetStringField(TEXT("rule_text"), Card.RuleText);
        Card.Atk = Data->GetIntegerField(TEXT("atk"));
        Card.Def = Data->GetIntegerField(TEXT("def"));
        Card.Series = 10;
        Card.Art = Data->GetStringField(TEXT("art"));
        Card.Value = Data->GetIntegerField(TEXT("value"));
        Card.Effect = Effects.FindRef(Data->GetStringField(TEXT("effect")));
        Data->TryGetStringField(TEXT("attribute"), Card.Attribute);
        Data->TryGetStringField(TEXT("sprite"), Card.Sprite);
        double AnimationFrames = 0, AnimationMs = 120;
        Data->TryGetNumberField(TEXT("animation_frames"), AnimationFrames);
        Data->TryGetNumberField(TEXT("animation_ms"), AnimationMs);
        Data->TryGetNumberField(TEXT("post_frames"), Card.PostFrames);
        Data->TryGetNumberField(TEXT("post_ms"), Card.PostMs);
        Card.AnimationFrames = int32(AnimationFrames);
        Card.AnimationMs = int32(AnimationMs);
        FString Kind;
        if (Data->TryGetStringField(TEXT("kind"), Kind) && Kind == TEXT("magic")) Card.Kind = ERiftKind::Magic;
        Card.Base = Cards.Num();
        Crew.Add(Cards.Add(MoveTemp(Card)));
    }
    if (Crew.Num() != 25) return false;
    for (const auto& Item : Finale->GetArrayField(TEXT("special_cards")))
    {
        const auto Data = Item->AsObject();
        FRiftCard Card;
        Card.Id = Data->GetStringField(TEXT("id"));
        Card.Name = Data->GetStringField(TEXT("name"));
        Card.Attack = Data->GetStringField(TEXT("title"));
        Card.Ability = Data->GetStringField(TEXT("ability"));
        Card.RuleText = Data->GetStringField(TEXT("rule_text"));
        Card.Art = Data->GetStringField(TEXT("art"));
        Card.Sprite = Data->GetStringField(TEXT("sprite"));
        Data->TryGetStringField(TEXT("attribute"), Card.Attribute);
        Data->TryGetStringField(TEXT("rule_text"), Card.RuleText);
        Card.Atk = Data->GetIntegerField(TEXT("atk"));
        Card.Def = Data->GetIntegerField(TEXT("defense"));
        Card.Series = 10;
        Card.Kind = ERiftKind::Character;
        Card.Effect = Effects.FindRef(Data->GetStringField(TEXT("effect")));
        Data->TryGetBoolField(TEXT("fusion"), Card.bFusion);
        double AnimationFrames = 0, AnimationMs = 120;
        Data->TryGetNumberField(TEXT("animation_frames"), AnimationFrames);
        Data->TryGetNumberField(TEXT("animation_ms"), AnimationMs);
        Data->TryGetNumberField(TEXT("post_frames"), Card.PostFrames);
        Data->TryGetNumberField(TEXT("post_ms"), Card.PostMs);
        Card.AnimationFrames = int32(AnimationFrames);
        Card.AnimationMs = int32(AnimationMs);
        Card.Base = Cards.Num();
        const int32 Index = Cards.Add(MoveTemp(Card));
        if (Cards[Index].Effect == ERiftEffect::TwinEmbrace) TwinEmbraceCard = Index;
        else if (Cards[Index].Effect == ERiftEffect::Fisherman) FishermanCard = Index;
    }
    return true;
}

int32 FRiftDuel::Find(const TCHAR* Id) const
{
    return Cards.IndexOfByPredicate([Id](const FRiftCard& Card) { return Card.Id == Id; });
}

int32 FRiftDuel::RankedCard(int32 Base, int32 Rank)
{
    if (!Cards.IsValidIndex(Base) || Cards[Base].Base != Base || Rank < 1 || Rank > Cards[Base].RankLimit())
        return INDEX_NONE;
    if (Rank == 1) return Base;
    const FString Id = Cards[Base].Id + TEXT("@") + FString::FromInt(Rank);
    const int32 Existing = Find(*Id);
    if (Existing != INDEX_NONE) return Existing;
    FRiftCard Card = Cards[Base];
    Card.Id = Id;
    Card.Rank = Rank;
    if (Card.Kind == ERiftKind::Character)
    {
        Card.Atk += (Rank - 1) * 200;
        Card.Def += (Rank - 1) * 200;
    }
    else if (Card.Kind == ERiftKind::Magic)
        Card.Value = FMath::RoundToInt(Card.Value * (100 + 15 * (Rank - 1)) / 100.0);
    return Cards.Add(MoveTemp(Card));
}

int32 FRiftDuel::RestoreCard(const FString& Id)
{
    FString BaseId, Rank;
    if (!Id.Split(TEXT("@"), &BaseId, &Rank)) return Find(*Id);
    if (!Rank.IsNumeric()) return INDEX_NONE;
    const int32 Card = RankedCard(Find(*BaseId), FCString::Atoi(*Rank));
    return Cards.IsValidIndex(Card) && Cards[Card].Id == Id ? Card : INDEX_NONE;
}

TArray<int32> FRiftDuel::Starter(int32 Series) const
{
    TArray<int32> Free, Tribute, HighTribute, Magic, Theaters, Deck;
    for (int32 Index = 0; Index < Boss; ++Index)
    {
        const FRiftCard& Card = Cards[Index];
        if (Card.Series != Series) continue;
        if (Card.Kind == ERiftKind::Magic) Magic.Add(Index);
        else if (Card.Kind == ERiftKind::Field) Theaters.Add(Index);
        else if (Card.Tributes() == 0) Free.Add(Index);
        else if (Card.Tributes() == 1) Tribute.Add(Index);
        else HighTribute.Add(Index);
    }
    for (int32 Index = 0; Free.Num() < 8 && Index < Boss; ++Index)
        if (Cards[Index].Kind == ERiftKind::Character && Cards[Index].Tributes() == 0) Free.AddUnique(Index);
    for (int32 Index = 0; Index < 8; ++Index) { Deck.Add(Free[Index]); Deck.Add(Free[Index]); }
    for (int32 Index = 0; Index < 8; ++Index)
    {
        if (Tribute.Num()) Deck.Add(Tribute[Index % Tribute.Num()]);
        else Deck.Add(Free[(Index + 4) % Free.Num()]);
    }
    for (int32 Index = 0; Index < 2; ++Index)
        Deck.Add(HighTribute.Num() ? HighTribute[Index % HighTribute.Num()] : Free[Free.Num() - 1 - Index]);
    for (int32 Index = 0; Index < 8; ++Index) Deck.Add(Magic[Index]);
    Deck.Add(Theaters[0]);
    Deck.Add(Theaters[1]);
    return Deck;
}

bool FRiftDuel::LegalDeck(const TArray<int32>& Deck) const
{
    if (Deck.Num() < 30 || Deck.Num() > 40) return false;
    TMap<int32, int32> Copies;
    for (const int32 Card : Deck)
        if (!Cards.IsValidIndex(Card) || ++Copies.FindOrAdd(Cards[Card].Base) > (Card == Boss ? 1 : 3)) return false;
    return true;
}

void FRiftDuel::Start(TArray<int32> PlayerDeck, TArray<int32> RivalDeck, bool bShowcase, int32 Seed, int32 Featured, bool bScriptedHand)
{
    Seats[0] = FRiftSeat{};
    Seats[1] = FRiftSeat{};
    PendingSkill = 0; SkillChoices.Reset(); OrderedCards.Reset(); SkillRng.Initialize(Seed);
    History.Reset();
    AudioCues.Reset();
    Active = 0;
    RivalAce = Featured;
    Turn = 1;
    Winner = Field = INDEX_NONE;
    bBattle = false;
    Seats[0].Deck = MoveTemp(PlayerDeck);
    Seats[1].Deck = MoveTemp(RivalDeck);
    FRandomStream RNG(Seed);
    for (auto& Seat : Seats)
        for (int32 Last = Seat.Deck.Num() - 1; Last > 0; --Last) Seat.Deck.Swap(Last, RNG.RandRange(0, Last));
    if (bShowcase)
    {
        const auto Place = [this](int32 Side, int32 Slot, const TCHAR* Id)
        {
            const int32 Card = Find(Id);
            Seats[Side].Deck.RemoveSingle(Card);
            Seats[Side].Units[Slot].Card = Card;
        };
        Place(0, 0, TEXT("00-c00"));
        Place(0, 1, TEXT("00-c03"));
        Place(1, 0, TEXT("02-c00"));
        Place(1, 1, TEXT("02-c01"));
        Seats[0].Units[0].bWard = true;
        const TCHAR* Opening[] = {TEXT("00-c01"), TEXT("00-c02"), TEXT("00-m00"), TEXT("00-m04"), TEXT("00-f00")};
        for (const TCHAR* Id : Opening)
        {
            if (!bScriptedHand && Seats[0].Hand.Num() == 2) break;
            const int32 Card = Find(Id);
            Seats[0].Deck.RemoveSingle(Card);
            Seats[0].Hand.Add(Card);
        }
    }
    else Draw(0, 2);
    Draw(1, bScriptedHand ? 5 : 2);
    Log(bShowcase ? TEXT("Practice duel. Your field is ready.") : TEXT("Each duelist drew two opening cards."));
}

void FRiftDuel::Draw(int32 Side, int32 Count, bool bRequired)
{
    FRiftSeat& Seat = Seats[Side];
    for (int32 Index = 0; Index < Count; ++Index)
    {
        if (Seat.Deck.IsEmpty())
        {
            return;
        }
        const int32 Card = Seat.Deck.Pop();
        if (Index == 0) AudioCues.Add({ERiftCue::Draw});
        if (Seat.Hand.Num() < 9) Seat.Hand.Add(Card);
        else
        {
            DiscardToGrave(Side, Card);
            Log(Cards[Card].Name + TEXT(" went to the graveyard (hand full)."));
        }
    }
}

void FRiftDuel::FirstDraw(int32 Side)
{
    if ((Side != 0 && Side != 1) || Seats[0].DrawPhases || Seats[1].DrawPhases) return;
    Active = Side;
    ++Seats[Side].DrawPhases;
    Draw(Side);
    Log(Side ? TEXT("Rival goes first and draws.") : TEXT("You go first and draw."));
}

bool FRiftDuel::MustAttack(int32 Side, int32 Slot) const
{
    // Check before Battle too, so ending Main cannot bypass a legal marked attack.
    if (Side < 0 || Side >= 2 || Slot < 0 || Slot >= 3 || Winner != INDEX_NONE || Seats[Side].bSkipBattle) return false;
    const auto& Unit = Seats[Side].Units[Slot];
    return Unit.bTwinMustAttack && Unit.Card != INDEX_NONE && !Unit.bSpent && Unit.Stun == 0 && Atk(Side,Slot) > 0;
}

void FRiftDuel::EndTurn()
{
    if (Winner != INDEX_NONE) return;
    // Validate all lanes before decrementing any stun or clearing a mark.
    for (int32 Slot=0; Slot<3; ++Slot)
        if (MustAttack(Active,Slot))
        {
            Log(TEXT("Twin Embrace requires its marked monsters to attack before the turn ends."));
            return;
        }
    for (auto& Unit : Seats[Active].Units)
    {
        Unit.Stun = FMath::Max(0, Unit.Stun - 1);
        Unit.bTwinMustAttack = false;
    }
    for (auto& Seat : Seats)
        for (auto& Unit : Seat.Units) Unit.bEvadedThisTurn = false;
    ReturnBorrowed();
    Seats[Active].bSkipBattle = false;
    Active = 1 - Active;
    if (Seats[Active].bSkipTurn) { Seats[Active].bSkipTurn = false; Active = 1 - Active; }
    if (Seats[Active].Deck.IsEmpty() && !Seats[1 - Active].Deck.IsEmpty())
    {
        Log(TEXT("The duelist with an empty deck skips their turn."));
        Active = 1 - Active;
    }
    if (Seats[0].Deck.IsEmpty() && Seats[1].Deck.IsEmpty())
    {
        Winner = Seats[0].LP == Seats[1].LP ? 2 : Seats[0].LP > Seats[1].LP ? 0 : 1;
        Log(TEXT("Both decks are empty. Remaining Life Points decide the duel."));
        return;
    }
    if (Active == 0) ++Turn;
    bBattle = false;
    Seats[Active].Summons = 0;
    Seats[Active].bMilledThisTurn = false;
    for (auto& Unit : Seats[Active].Units) Unit.bSpent = Unit.bSacrificeUsed = Unit.bTwinEffectUsed = Unit.bRecoveredThisTurn = false;
    ++Seats[Active].DrawPhases;
    if (Seats[Active].bSkipDraw) { Seats[Active].bSkipDraw = false; Log(TEXT("Draw skipped.")); return; }
    Draw(Active, 1, true);
    if (Winner == INDEX_NONE) Log(Active == 0 ? TEXT("You drew a card.") : TEXT("Rival drew a card."));
}

int32 FRiftDuel::SeriesBonusPercent(int32 Side, int32 Series) const
{
    const FRiftSeat& Seat = Seats[Side];
    const auto Matches = [this, Series](int32 Id)
    {
        return Cards.IsValidIndex(Id) && Cards[Id].Series == Series;
    };
    int32 Count = FieldOwner == Side && Matches(Field) ? 1 : 0;
    for (const FRiftUnit& Unit : Seat.Units) Count += Matches(Unit.Card);
    for (int32 Id : Seat.Magic) Count += Matches(Id);
    return 10 * FMath::Min(6, Count);
}

int32 FRiftDuel::Atk(int32 Side, int32 Slot) const
{
    const FRiftUnit& Unit = Seats[Side].Units[Slot];
    if (!Cards.IsValidIndex(Unit.Card)) return 0;
    if (Unit.Card == Boss) return Unit.BossPower;
    const FRiftCard& Card = Cards[Unit.Card];
    if (Unit.bZeroAttack) return 0;
    const int32 Bonus = Field != INDEX_NONE && Card.Series == Cards[Field].Series ? Card.Atk * (HasSkill(Side, Slot, 7) ? 2 : 1) / 5 : 0;
    const int32 Power = FMath::Max(0, Card.Atk + Bonus + Unit.AtkBonus - Unit.Weakness);
    return int32(FMath::Clamp<int64>(int64(Power) + int64(Power) * SeriesBonusPercent(Side, Card.Series) / 100 + Unit.FlatAttack, 0, 100000000));
}

int32 FRiftDuel::Def(int32 Side, int32 Slot) const
{
    return FMath::Max(0, MaxDef(Side, Slot) - Seats[Side].Units[Slot].DefDamage);
}

int32 FRiftDuel::MaxDef(int32 Side, int32 Slot) const
{
    const FRiftUnit& Unit = Seats[Side].Units[Slot];
    if (!Cards.IsValidIndex(Unit.Card)) return 0;
    if (Unit.Card == Boss) return Unit.BossPower;
    const FRiftCard& Card = Cards[Unit.Card];
    if (Unit.bOneDefense) return 1;
    const int32 Power = Card.Def + Unit.DefBonus + (Field != INDEX_NONE && Card.Series == Cards[Field].Series ? Card.Def * (HasSkill(Side, Slot, 7) ? 2 : 1) / 5 : 0);
    return int32(FMath::Clamp<int64>(int64(Power) + int64(Power) * SeriesBonusPercent(Side, Card.Series) / 100 + Unit.FlatDefense, 0, 100000000));
}

int32 FRiftDuel::Strongest(int32 Side, bool bUseDefense) const
{
    int32 Best = INDEX_NONE, Rating = -1;
    for (int32 Slot = 0; Slot < 3; ++Slot)
    {
        const FRiftUnit& Unit = Seats[Side].Units[Slot];
        if (Unit.Card == INDEX_NONE) continue;
        const int32 Power = bUseDefense ? Def(Side, Slot) : Atk(Side, Slot);
        if (Power > Rating) { Best = Slot; Rating = Power; }
    }
    return Best;
}

void FRiftDuel::Damage(int32 Side, int32 Value)
{
    FRiftSeat& Seat = Seats[Side];
    Seat.LP = FMath::Max(0, Seat.LP - Value);
    if (Seat.LP == 0) Winner = 1 - Side;
}

void FRiftDuel::Apply(const FRiftCard& Card, int32 Side, int32 TargetSide, int32 TargetSlot)
{
    FRiftUnit* Unit = TargetSlot != INDEX_NONE ? &Seats[TargetSide].Units[TargetSlot] : nullptr;
    int32 Water = 0;
    for (int32 Owner = 0; Owner < 2; ++Owner)
        for (const FRiftUnit& Candidate : Seats[Owner].Units)
            if (Candidate.Card != INDEX_NONE && (Candidate.bWaterOverride || Cards[Candidate.Card].Attribute.Equals(TEXT("water"), ESearchCase::IgnoreCase))) ++Water;
    if (Unit && Unit->Card != INDEX_NONE && (Unit->bEffectsNegated ||
        (Side != TargetSide && Cards[Cards[Unit->Card].Base].Id == TEXT("crew-scooby")))) return;
    if (Unit && Unit->Card != INDEX_NONE && Cards[Unit->Card].Effect == ERiftEffect::Fisherman && Water >= 2 && &Cards[Unit->Card] != &Card) return;
    int32 Value = Card.Value * (Card.Kind == ERiftKind::Magic && HasSkill(TargetSide, TargetSlot, 7) ? 2 : 1);
    if (Unit && Unit->Card != INDEX_NONE && Card.Kind == ERiftKind::Magic && Cards[Unit->Card].Series == Card.Series)
        Value = (Value * 105 + 50) / 100;

    switch (Card.Effect)
    {
        case ERiftEffect::Boost: if (Unit) Unit->AtkBonus += Value; break;
        case ERiftEffect::Guard: if (Unit) Unit->DefBonus += Value; break;
        case ERiftEffect::Ward: if (Unit) { Unit->bWard = true; if (Card.Kind == ERiftKind::Magic && HasSkill(TargetSide,TargetSlot,7)) Unit->bSecondWard = true; } break;
        case ERiftEffect::Weaken: if (Unit) Unit->Weakness += Value; break;
        case ERiftEffect::Stun: if (Unit) Unit->Stun = Card.Kind == ERiftKind::Magic && HasSkill(TargetSide,TargetSlot,7) ? 2 : 1; break;
        case ERiftEffect::Burn: Damage(1 - Side, Value); break;
        case ERiftEffect::Heal: Seats[Side].LP = FMath::Min(FRiftSeat::StartingLP, Seats[Side].LP + Value); break;
        case ERiftEffect::Draw: Draw(Side, Value); break;
        case ERiftEffect::TwinEmbrace:
        {
            int32 Marked = 0;
            while (Marked < 2)
            {
                int32 Best = INDEX_NONE, Rating = MIN_int32;
                for (int32 Slot = 0; Slot < 3; ++Slot)
                {
                    const FRiftUnit& Target = Seats[1 - Side].Units[Slot];
                    if (Target.Card == INDEX_NONE || Target.bTwinMustAttack || Cards[Cards[Target.Card].Base].Id == TEXT("crew-scooby")) continue;
                    const int32 Power = Atk(1 - Side, Slot);
                    if (Power > Rating) { Best = Slot; Rating = Power; }
                }
                if (Best == INDEX_NONE) break;
                Seats[1 - Side].Units[Best].bTwinMustAttack = true;
                ++Marked;
            }
            Log(FString::Printf(TEXT("Twin Embrace marked %d rival monster%s to attack this turn."), Marked, Marked == 1 ? TEXT("") : TEXT("s")));
            break;
        }
        case ERiftEffect::Fisherman:
        {
            if (!Unit) break;
            int32 OtherWater = 0;
            for (int32 Slot = 0; Slot < 3; ++Slot)
            {
                const FRiftUnit& Candidate = Seats[Side].Units[Slot];
                if (Slot != TargetSlot && Candidate.Card != INDEX_NONE &&
                    (Candidate.bWaterOverride || Cards[Candidate.Card].Attribute.Equals(TEXT("water"), ESearchCase::IgnoreCase))) ++OtherWater;
            }
            Unit->WaterBonus += OtherWater * 1000;
            Unit->AtkBonus += OtherWater * 1000;
            Unit->DefBonus += OtherWater * 1000;
            TArray<int32> ToCopy;
            for (int32 Owner = 0; Owner < 2; ++Owner)
                for (int32 Slot = 0; Slot < 3; ++Slot)
                {
                    const FRiftUnit& Candidate = Seats[Owner].Units[Slot];
                    if (Candidate.Card != INDEX_NONE && Candidate.Card != Unit->Card && !Candidate.bWaterOverride &&
                        !Cards[Candidate.Card].Attribute.Equals(TEXT("water"), ESearchCase::IgnoreCase))
                        ToCopy.Add(Candidate.Card);
                }
            int32 Copies = 0;
            for (const int32 Source : ToCopy)
            {
                const int32 Open = Seats[Side].OpenUnit();
                if (Open == INDEX_NONE || Seats[Side].CountUnits() >= SlotLimit(Side) || !Seats[Side].CanSummon()) break;
                FRiftUnit Clone;
                Clone.Card = Source;
                Clone.Entered = Unit->Entered;
                Clone.bWaterOverride = true;
                Seats[Side].Units[Open] = Clone;
                ++Seats[Side].Summons;
                AudioCues.Add({ERiftCue::Summon, Source});
                ++Copies;
            }
            Log(FString::Printf(TEXT("The Lurking Fisherman copied %d character%s and gained %d ATK / DEF."),
                Copies, Copies == 1 ? TEXT("") : TEXT("s"), OtherWater * 1000));
            break;
        }
        default: break;
    }
}

void FRiftDuel::Destroy(int32 Side, int32 Slot, bool bCue)
{
    FRiftSeat& Seat = Seats[Side];
    if (Seat.Units[Slot].Card == INDEX_NONE || Seat.Units[Slot].Card == Boss) return;
    const int32 Removed = Seat.Units[Slot].Card;
    if (Def(Side, Slot) == 0 && HasSkill(Side, Slot, 8) && !Seat.Units[Slot].bPrideUsed)
    {
        Seat.Units[Slot].bPrideUsed = true;
        Seat.Units[Slot].DefDamage = 0;
        return;
    }
    if (Cards[Removed].Effect == ERiftEffect::Fisherman)
    {
        bool bHasSetCard = false;
        for (const int32 MagicCard : Seat.Magic) bHasSetCard |= MagicCard != INDEX_NONE;
        const bool bHasCover = Seat.CountUnits() > 1 || bHasSetCard || (Field != INDEX_NONE && FieldOwner == Side);
        if (bHasCover) return;
    }
    if (bCue) AudioCues.Add({ERiftCue::Defeat, Removed});
    const int32 Owner = Seat.Units[Slot].BorrowedFrom;
    Seats[Owner == INDEX_NONE ? Side : Owner].Grave.Add(Removed);
    Seat.Units[Slot] = FRiftUnit{};
    if (bCue || bBattle)
        for (int32 Lane = 0; Lane < 3; ++Lane)
        {
            if (!HasSkill(Side, Lane, 22)) continue;
            auto& Fallen = Seat.Units[Lane].FallenAllies;
            Fallen.Add(Removed);
            if (Fallen.Num() < 2) continue;
            for (int32 Id : Fallen)
            {
                int32 Open = Seat.OpenUnit();
                if (Open == INDEX_NONE || Seat.CountUnits() >= SlotLimit(Side) || !Seat.Grave.RemoveSingle(Id)) continue;
                auto& Ally = Seat.Units[Open];
                Ally.Card = Id; Ally.AtkBonus = -Cards[Id].Atk / 2; Ally.DefBonus = -Cards[Id].Def / 2;
            }
            Fallen.Reset();
        }
    if (Cards[Removed].Effect == ERiftEffect::TwinEmbrace)
    {
        for (const int32 Twin : {Crew[21], Crew[22]})
        {
            const int32 GraveIndex = Seat.Grave.Find(Twin);
            const int32 Open = Seat.OpenUnit();
            if (GraveIndex == INDEX_NONE || Open == INDEX_NONE || Seat.CountUnits() >= SlotLimit(Side)) continue;
            Seat.Grave.RemoveAt(GraveIndex);
            Seat.Units[Open].Card = Twin;
            Seat.Units[Open].Entered = 0.0;
            Seat.Units[Open].bEffectsNegated = true;
            AudioCues.Add({ERiftCue::Summon, Twin});
            Log(Cards[Twin].Name + TEXT(" returned from the Graveyard with its effects negated."));
        }
    }
}

bool FRiftDuel::Summon(int32 Hand, int32 Zone, uint8 Tributes, double Time)
{
    FRiftSeat& Seat = Seats[Active];
    if (Winner != INDEX_NONE || bBattle || !Seat.CanSummon() || !Seat.Hand.IsValidIndex(Hand) || Zone < 0 || Zone >= 3) return false;
    const int32 Id = Seat.Hand[Hand];
    const FRiftCard& Card = Cards[Id];
    if (Card.Kind != ERiftKind::Character || Id == Boss || (Tributes & ~7) != 0) return false;
    int32 Paid = 0;
    bool bPaidShim = false, bPaidBel = false;
    for (int32 Slot = 0; Slot < 3; ++Slot)
    {
        if (!(Tributes & (1 << Slot))) continue;
        if (Seat.Units[Slot].Card == INDEX_NONE || Seat.Units[Slot].Card == Boss) return false;
        bPaidShim |= Seat.Units[Slot].Card == Crew[21];
        bPaidBel |= Seat.Units[Slot].Card == Crew[22];
        ++Paid;
    }
    if (Seat.CountUnits() - Paid >= SlotLimit(Active)) return false;
    if (Card.Skill == 11)
    {
        int32 Remaining = 0;
        for (int32 I = 0; I < 3; ++I) Remaining += !(Tributes & (1 << I)) && HasSkill(Active,I,11);
        if (Remaining >= 2) return false;
    }
    if (Paid != Card.Tributes() || (Card.bFusion && (!bPaidShim || !bPaidBel)) ||
        (Seat.Units[Zone].Card != INDEX_NONE && !(Tributes & (1 << Zone)))) return false;
    for (int32 Slot = 0; Slot < 3; ++Slot) if (Tributes & (1 << Slot)) Destroy(Active, Slot, false);
    Seat.Hand.RemoveAt(Hand);
    ++Seat.Summons;
    FRiftUnit& Unit = Seat.Units[Zone];
    Unit.Card = Id;
    Unit.Entered = Time;
    const int32 Enemy = 1 - Active;
    Apply(Card, Active, Card.TargetsEnemy() ? Enemy : Active, Card.TargetsEnemy() ? Strongest(Enemy) : Zone);
    AudioCues.Add({ERiftCue::Summon, Id});
    Log(Card.Name + TEXT(" summoned."));
    TriggerSkill(Id, Zone);
    return true;
}

bool FRiftDuel::UseTwinReturn(int32 SourceSlot, int32 TargetCode)
{
    if (Winner != INDEX_NONE || bBattle || SourceSlot < 0 || SourceSlot >= 3 || TargetCode < 0 || TargetCode >= 6) return false;
    FRiftSeat& Owner = Seats[Active];
    FRiftUnit& Source = Owner.Units[SourceSlot];
    if (Source.Card != TwinEmbraceCard || Source.bTwinEffectUsed) return false;
    const int32 EnemySide = 1 - Active;
    FRiftSeat& Enemy = Seats[EnemySide];
    if (Enemy.Hand.Num() >= 9) return false;
    int32 Returned = INDEX_NONE;
    if (TargetCode < 3)
    {
        FRiftUnit& Target = Enemy.Units[TargetCode];
        if (Target.Card == INDEX_NONE) return false;
        if (Cards[Cards[Target.Card].Base].Id == TEXT("crew-scooby")) return false;
        Returned = Target.Card;
        Target = FRiftUnit{};
    }
    else
    {
        const int32 Slot = TargetCode - 3;
        if (Enemy.Magic[Slot] == INDEX_NONE) return false;
        Returned = Enemy.Magic[Slot];
        Enemy.Magic[Slot] = INDEX_NONE;
    }
    Enemy.Hand.Add(Returned);
    Source.bTwinEffectUsed = true;
    AudioCues.Add({ERiftCue::Use, Source.Card});
    Draw(Active, 1);
    Log(Cards[Source.Card].Name + TEXT(" returned ") + Cards[Returned].Name + TEXT(" to hand; you drew 1."));
    return true;
}

bool FRiftDuel::SetMagic(int32 Hand, int32 Zone)
{
    FRiftSeat& Seat = Seats[Active];
    if (Winner != INDEX_NONE || bBattle || !Seat.Hand.IsValidIndex(Hand) || Zone < 0 || Zone >= 3 ||
        Seat.Magic[Zone] != INDEX_NONE || Cards[Seat.Hand[Hand]].Kind != ERiftKind::Magic) return false;
    Seat.Magic[Zone] = Seat.Hand[Hand];
    Seat.Hand.RemoveAt(Hand);
    AudioCues.Add({ERiftCue::Set});
    Log(Active == 0 ? TEXT("Magic set.") : TEXT("Rival set a magic card."));
    return true;
}

bool FRiftDuel::ActivateMagic(int32 Zone, int32 Target)
{
    FRiftSeat& Seat = Seats[Active];
    if (Winner != INDEX_NONE || bBattle || Zone < 0 || Zone >= 3 || Seat.Magic[Zone] == INDEX_NONE) return false;
    const int32 Id = Seat.Magic[Zone];
    const FRiftCard& Card = Cards[Id];
    const int32 TargetSide = Card.TargetsEnemy() ? 1 - Active : Active;
    if (Card.TargetsUnit() && (Target < 0 || Target >= 3 || Seats[TargetSide].Units[Target].Card == INDEX_NONE)) return false;
    Seat.Magic[Zone] = INDEX_NONE;
    Seat.Grave.Add(Id);
    Apply(Card, Active, TargetSide, Card.TargetsUnit() ? Target : INDEX_NONE);
    const int32 Speaker = Card.TargetsUnit() && TargetSide == Active ? Target : Strongest(Active);
    AudioCues.Add({ERiftCue::Use, Speaker == INDEX_NONE ? INDEX_NONE : Seat.Units[Speaker].Card});
    Log(Card.Name + TEXT(" activated."));
    TriggerSkill(Id, INDEX_NONE);
    return true;
}

bool FRiftDuel::PlayField(int32 Hand)
{
    FRiftSeat& Seat = Seats[Active];
    if (Winner != INDEX_NONE || bBattle || !Seat.Hand.IsValidIndex(Hand) || Cards[Seat.Hand[Hand]].Kind != ERiftKind::Field) return false;
    if (Field != INDEX_NONE) Seats[FieldOwner].Grave.Add(Field);
    Field = Seat.Hand[Hand];
    FieldOwner = Active;
    Seat.Hand.RemoveAt(Hand);
    AudioCues.Add({ERiftCue::Theater});
    Log(Cards[Field].Name + TEXT(" theater opened."));

    for (int32 Side = 0; Side < 2; ++Side)
        for (int32 Slot = 0; Slot < 3; ++Slot)
            if (Seats[Side].Units[Slot].Card != INDEX_NONE && Seats[Side].Units[Slot].Card != Boss && Def(Side, Slot) == 0)
            {
                Log(Cards[Seats[Side].Units[Slot].Card].Name + TEXT(" lost its remaining DEF."));
                Destroy(Side, Slot);
            }
    TriggerSkill(Field, INDEX_NONE);
    return true;
}

bool FRiftDuel::CanSacrificeAlly(int32 Source, int32 Ally) const
{
    if (Source < 0 || Source >= 3 || Winner != INDEX_NONE || bBattle) return false;
    const FRiftSeat& Seat = Seats[Active];
    const FRiftUnit& Unit = Seat.Units[Source];
    if (Unit.Card == INDEX_NONE || Unit.bSacrificeUsed || !Cards[Unit.Card].bSacrificeAlly) return false;
    for (int32 Slot = 0; Slot < 3; ++Slot)
        if ((Ally == INDEX_NONE || Ally == Slot) && Slot != Source &&
            Seat.Units[Slot].Card != INDEX_NONE && Seat.Units[Slot].Card != Boss) return true;
    return false;
}

bool FRiftDuel::SacrificeAlly(int32 Source, int32 Ally)
{
    if (Ally < 0 || !CanSacrificeAlly(Source, Ally)) return false;
    FRiftSeat& Seat = Seats[Active];
    FRiftUnit& Unit = Seat.Units[Source];
    const FString AllyName = Cards[Seat.Units[Ally].Card].Name;
    const int32 GainAtk = Atk(Active, Ally), GainDef = Def(Active, Ally);
    AudioCues.Add({ERiftCue::Sacrifice, Unit.Card});
    Destroy(Active, Ally, false);
    Unit.AtkBonus += GainAtk;
    Unit.DefBonus += GainDef;
    Unit.bSacrificeUsed = true;
    Log(FString::Printf(TEXT("%s sacrificed %s and gained %d ATK and %d DEF."),
        *Cards[Unit.Card].Name, *AllyName, GainAtk, GainDef));
    return true;
}

bool FRiftDuel::CanAttack(int32 Slot) const
{
    if (Seats[Active].bSkipBattle || Slot < 0 || Slot >= 3 || !bBattle || Winner != INDEX_NONE) return false;
    const FRiftUnit& Unit = Seats[Active].Units[Slot];
    return Unit.Card != INDEX_NONE && !Unit.bSpent && Unit.Stun == 0 && Atk(Active, Slot) > 0;
}

int32 FRiftDuel::DirectAttackers() const
{
    if (Seats[1 - Active].CountUnits() != 0) return 0;
    int32 Count = 0;
    for (int32 Slot = 0; Slot < 3; ++Slot)
        if (CanAttack(Slot)) ++Count;
    return Count;
}

int32 FRiftDuel::TeamDirectAttack()
{
    if (!DirectAttackers()) return 0;
    ++ResolutionSerial;
    const int32 Enemy = 1 - Active;
    int64 Total = 0;
    for (int32 Slot = 0; Slot < 3; ++Slot)
    {
        if (!CanAttack(Slot)) continue;
        Total += Atk(Active, Slot);
        Seats[Active].Units[Slot].bSpent = true;
    }
    const int32 Loss = int32(FMath::Min<int64>(Total, Seats[Enemy].LP));
    Damage(Enemy, Loss);
    Log(FString::Printf(TEXT("%s attacked together for %d LP."), Active ? TEXT("Rival characters") : TEXT("Your characters"), Loss));
    return Loss;
}

bool FRiftDuel::CanSpreadAttack(int32 Slot) const
{
    return CanAttack(Slot) && Cards[Cards[Seats[Active].Units[Slot].Card].Base].Id == TEXT("crew-08") &&
        !Seats[Active].Units[Slot].bEffectsNegated && Seats[1 - Active].CountUnits() > 0;
}

int32 FRiftDuel::CrewRecoveryCard(int32 Slot, int32 Choice) const
{
    if (Winner != INDEX_NONE || bBattle || Slot < 0 || Slot >= 3 || Choice < 0 || Choice >= 6) return INDEX_NONE;
    const FRiftSeat& Seat = Seats[Active];
    const FRiftUnit& Unit = Seat.Units[Slot];
    if (Unit.Card == INDEX_NONE || Cards[Cards[Unit.Card].Base].Id != TEXT("crew-lp") ||
        Unit.bRecoveredThisTurn || Unit.bEffectsNegated || Seat.Hand.Num() >= 9) return INDEX_NONE;
    const TCHAR* Ids[] = {TEXT("crew-09"), TEXT("crew-08"), TEXT("crew-scooby")};
    const TArray<int32>& Pile = Choice < 3 ? Seat.Deck : Seat.Grave;
    const int32* Found = Pile.FindByPredicate([&](int32 Id) { return Cards[Cards[Id].Base].Id == Ids[Choice % 3]; });
    return Found ? *Found : INDEX_NONE;
}

bool FRiftDuel::RecoverCrewCard(int32 Slot, int32 Choice)
{
    const int32 Id = CrewRecoveryCard(Slot, Choice);
    if (Id == INDEX_NONE) return false;
    FRiftSeat& Seat = Seats[Active];
    (Choice < 3 ? Seat.Deck : Seat.Grave).RemoveSingle(Id);
    Seat.Hand.Add(Id);
    Seat.Units[Slot].bRecoveredThisTurn = true;
    Log(TEXT("LP recovered ") + Cards[Id].Name + TEXT(" to hand."));
    return true;
}

FString FRiftDuel::Forecast(int32 Source, int32 Target, bool bSpread) const
{
    if (!bBattle || Winner != INDEX_NONE || Seats[Active].bSkipBattle) return {};
    const int32 Enemy = 1 - Active;
    const FRiftSeat& Rival = Seats[Enemy];
    if (Source != INDEX_NONE && !CanAttack(Source)) return {};

    if (Target == INDEX_NONE && !bSpread)
    {
        if (Source == INDEX_NONE || !HasSkill(Active, Source, 19))
            for (const FRiftUnit& Unit : Rival.Units)
                if (Cards.IsValidIndex(Unit.Card))
                    return FString::Printf(TEXT("Direct needs an empty field / Blocked by %s"), *Cards[Unit.Card].Name);

        int32 Total = 0;
        for (int32 Lane = 0; Lane < 3; ++Lane)
            if ((Source == INDEX_NONE || Lane == Source) && CanAttack(Lane))
                Total += Atk(Active, Lane);
        if (!Total) return {};
        const int32 Loss = FMath::Min(Total, Rival.LP);
        if (Source != INDEX_NONE && Rival.CountUnits() && HasSkill(Active, Source, 19))
            return FString::Printf(TEXT("Skill 19 / Bypass blockers / Direct -%d LP / %d LP left"), Loss, Rival.LP - Loss);
        return FString::Printf(TEXT("Empty field / Direct -%d LP / %d LP left"), Loss, Rival.LP - Loss);
    }

    if (Source == INDEX_NONE || (Target != SpreadTarget &&
        (Target < 0 || Target >= 3 || Rival.Units[Target].Card == INDEX_NONE))) return {};
    const auto Describe = [](const FRiftBattle::FLane& Hit)
    {
        if (Hit.bEvaded) return FString(TEXT("Evade"));
        FString Hint = FString::Printf(TEXT("%d DEF"), Hit.After);
        if (Hit.bPierced) Hint += TEXT(" / Ward pierced");
        if (Hit.bWard) Hint += TEXT(" / Ward spent");
        else if (Hit.bRestored) Hint += TEXT(" | Restored");
        else if (Hit.bImmune) Hint += TEXT(" | Immune");
        else if (Hit.bFallen) Hint += TEXT(" / Falls");
        return Hint;
    };

    if (bSpread || Target == SpreadTarget)
    {
        if (!CanSpreadAttack(Source)) return {};
        // Earlier losses can affect later series bonuses, cover and revivals.
        // Only this branch needs a sequential replay. Attack never rolls or draws.
        FRiftDuel Trial = *this;
        const FRiftBattle Result = Trial.Attack(Source, SpreadTarget);
        if (Target != SpreadTarget) return Describe(Result.Lanes[Target]);
        const int32 Full = Atk(Active, Source);
        FString Summary = FString::Printf(TEXT("Full %d ATK / Spread"), Full);
        for (int32 Lane = 0; Lane < 3; ++Lane)
        {
            if (!(Result.HitLanes & (1 << Lane))) continue;
            const auto& Hit = Result.Lanes[Lane];
            Summary += FString::Printf(TEXT(" / L%d "), Lane + 1);
            if (Hit.bEvaded) { Summary += TEXT("Evade"); continue; }
            // Quote power separately from the remaining DEF after protection.
            Summary += FString::Printf(TEXT("%d ATK "), Full / 2);
            if (Hit.bWard) Summary += TEXT("1 DEF Ward spent");
            else if (Hit.bRestored) Summary += FString::Printf(TEXT("%d DEF restored"), Hit.After);
            else if (Hit.bImmune) Summary += TEXT("Immune");
            else if (Hit.bFallen) Summary += Hit.bPierced ? TEXT("0 DEF Pierce falls") : TEXT("0 DEF Falls");
            else Summary += FString::Printf(TEXT("%d DEF"), Hit.After);
        }
        return Summary;
    }

    // A single hit depends only on the exposed board. Avoid copying the card library per frame.
    const FRiftUnit& Guard = Rival.Units[Target];
    if (Cards[Cards[Guard.Card].Base].Id == TEXT("crew-09") && !Guard.bEffectsNegated && !Guard.bEvadedThisTurn)
        return TEXT("First hit evaded  /  No DEF loss");
    int32 Ceiling = MaxDef(Enemy, Target);
    if (Guard.bGateArmed && !Guard.bZeroAttack && Guard.Card != Boss && !Guard.bOneDefense)
        Ceiling = FMath::Min(100000000, Ceiling + Atk(Enemy, Target));
    const int32 Power = Atk(Active, Source);
    FRiftBattle::FLane Hit;
    Hit.Before = FMath::Max(0, Ceiling - Guard.DefDamage);
    Hit.After = FMath::Max(0, Hit.Before - Power);
    if (Hit.After > 0) return Describe(Hit);
    if (Guard.Card == Boss) Hit.bImmune = true;
    else
    {
        Hit.bPierced = Guard.bWard && Cards[Seats[Active].Units[Source].Card].Effect == ERiftEffect::Pierce;
        if (Guard.bWard && !Hit.bPierced)
        {
            Hit.bWard = true;
            Hit.After = 1;
        }
        else if (HasSkill(Enemy, Target, 8) && !Guard.bPrideUsed)
        {
            Hit.bRestored = true;
            Hit.After = Ceiling;
        }
        else
        {
            if (Cards[Guard.Card].Effect == ERiftEffect::Fisherman)
            {
                Hit.bImmune = Rival.CountUnits() > 1 || (Field != INDEX_NONE && FieldOwner == Enemy);
                for (int32 Magic : Rival.Magic) Hit.bImmune |= Magic != INDEX_NONE;
            }
            Hit.bFallen = !Hit.bImmune;
        }
    }
    return Describe(Hit);
}

FRiftBattle FRiftDuel::Attack(int32 Slot, int32 Target)
{
    FRiftBattle Result;
    if (!CanAttack(Slot)) return Result;
    const int32 Enemy = 1 - Active;
    const bool bSpread = Target == SpreadTarget;
    if (bSpread ? !CanSpreadAttack(Slot) : Target == INDEX_NONE ? Seats[Enemy].CountUnits() != 0 && !HasSkill(Active, Slot, 19) :
        Target < 0 || Target >= 3 || Seats[Enemy].Units[Target].Card == INDEX_NONE) return Result;

    FRiftUnit& Source = Seats[Active].Units[Slot];
    Source.bSpent = true;
    Result.ResolutionId = ++ResolutionSerial;
    Result.bValid = true;
    Result.bSpread = bSpread;
    Result.Side = Active;
    Result.Source = Slot;
    Result.Target = bSpread ? Strongest(Enemy) : Target;
    Result.Card = Source.Card;
    const int32 Power = Atk(Active, Slot) / (bSpread ? 2 : 1);
    if (Target == INDEX_NONE)
    {
        Result.LifeBefore = Seats[Enemy].LP;
        Result.LifeLoss = FMath::Min(Power, Result.LifeBefore);
        Damage(Enemy, Result.LifeLoss);
        Result.Text = FString::Printf(TEXT("-%d LP"), Result.LifeLoss);
    }
    else
    {
        for (int32 Lane = 0; Lane < 3; ++Lane)
        {
            if ((!bSpread && Lane != Target) || Seats[Enemy].Units[Lane].Card == INDEX_NONE) continue;
            Result.HitLanes |= 1 << Lane;
            FRiftBattle Hit;
            FRiftUnit& Guard = Seats[Enemy].Units[Lane];
            FRiftBattle::FLane& Outcome = Result.Lanes[Lane];
            Outcome.Card = Guard.Card;
            Outcome.ResolutionId = Result.ResolutionId;
            Outcome.PowerAtImpact = Power;
            Outcome.MaxBefore = MaxDef(Enemy, Lane);
            if (Cards[Cards[Guard.Card].Base].Id == TEXT("crew-09") && !Guard.bEffectsNegated && !Guard.bEvadedThisTurn)
            {
                Guard.bEvadedThisTurn = true;
                Result.EvadedLanes |= 1 << Lane;
                Outcome.bEvaded = true;
                Outcome.Before = Outcome.After = Def(Enemy, Lane);
                Result.Text += FString::Printf(TEXT(" Lane %d: TELEPORT / EVADED."), Lane + 1);
                continue;
            }
            if (Guard.bGateArmed && !Guard.bZeroAttack)
            {
                Guard.FlatDefense += Atk(Enemy, Lane);
                Guard.bZeroAttack = true;
            }
            Outcome.MaxBefore = MaxDef(Enemy, Lane);
            Hit.DefBefore = Def(Enemy, Lane);
            const bool bPierce = Cards[Result.Card].Effect == ERiftEffect::Pierce;
            const bool bLethal = Power >= Hit.DefBefore;
            Hit.bImmune = bLethal && Guard.Card == Boss;
            Hit.bWardSaved = bLethal && !Hit.bImmune && Guard.bWard && !bPierce;
            Outcome.Before = Hit.DefBefore;
            Outcome.bWard = Hit.bWardSaved;
            Outcome.bPierced = bLethal && !Hit.bImmune && Guard.bWard && bPierce;
            Outcome.bImmune = Hit.bImmune;
            if (Hit.bWardSaved) { Guard.bWard = Guard.bSecondWard; Guard.bSecondWard = false; }
            Hit.DefLoss = FMath::Min(Power, Hit.DefBefore - (Hit.bWardSaved ? 1 : 0));
            Guard.DefDamage += Hit.DefLoss;
            Outcome.After = Def(Enemy, Lane);
            if (Def(Enemy, Lane) == 0 && !Hit.bImmune)
            {
                if (HasSkill(Enemy, Lane, 8) && !Guard.bPrideUsed)
                {
                    Guard.bPrideUsed = true; Guard.DefDamage = 0;
                    Outcome.bRestored = true;
                    Outcome.After = Def(Enemy, Lane);
                    Result.Text += TEXT(" / Pride restored DEF");
                    continue;
                }
                const bool bBlast = HasSkill(Enemy, Lane, 20) && int64(Power) >= int64(Hit.DefBefore) * 2;
                Hit.Fallen = Guard.Card;
                Destroy(Enemy, Lane, false);
                // A covered Fisherman can remain at zero DEF. A revival can refill the slot.
                Outcome.bFallen = Guard.Card != Outcome.Card;
                if (!Outcome.bFallen)
                {
                    Outcome.After = Def(Enemy, Lane);
                    Outcome.bRestored = Outcome.After > 0;
                    Outcome.bImmune = !Outcome.bRestored;
                }
                if (bBlast && Guard.Card != Hit.Fallen)
                    for (int32 Ally = 0; Ally < 3; ++Ally)
                    {
                        auto& Unit = Seats[Active].Units[Ally];
                        if (Unit.Card == INDEX_NONE || Unit.Card == Boss) continue;
                        Unit.DefDamage += Power / 2;
                        if (Def(Active, Ally) == 0) Destroy(Active, Ally);
                    }
            }
            Hit.Text = FString::Printf(TEXT("-%d DEF"), Hit.DefLoss);
            if (Outcome.bFallen) Hit.Text += Outcome.bPierced ? TEXT(" / WARD PIERCED / DESTROYED") : TEXT(" / DESTROYED");
            else if (Outcome.bRestored) Hit.Text += TEXT(" / RESTORED");
            else if (Outcome.bImmune) Hit.Text += TEXT(" / IMMUNE");
            else if (Hit.bWardSaved) Hit.Text += TEXT(" / WARD SAVED");
            else if (Hit.bImmune) Hit.Text += TEXT(" / IMMUNE");
            if (Lane == Result.Target)
            {
                Result.DefBefore = Hit.DefBefore;
                Result.DefLoss = Hit.DefLoss;
                Result.bWardSaved = Hit.bWardSaved;
                Result.bImmune = Hit.bImmune;
                Result.Fallen = Outcome.bFallen ? Hit.Fallen : INDEX_NONE;
            }
            if (bSpread) Result.Text += FString::Printf(TEXT(" Lane %d: %s."), Lane + 1, *Hit.Text);
            else Result.Text = Hit.Text;
        }
    }
    Log(Cards[Result.Card].Name + TEXT(" used ") + Cards[Result.Card].Attack + TEXT(". ") + Result.Text);
    return Result;
}

bool FRiftDuel::MillDraw()
{
    FRiftSeat& Seat = Seats[Active];
    if (Winner != INDEX_NONE || bBattle || Seat.bMilledThisTurn || Seat.Deck.Num() < 6) return false;
    Seat.bMilledThisTurn = true;
    for (int32 I = 0; I < 5; ++I) DiscardToGrave(Active, Seat.Deck.Pop());
    Draw(Active);
    Log(TEXT("Discarded five from the deck to draw one."));
    return true;
}

bool FRiftDuel::AiMain(double Time)
{
    const int32 Enemy = 1 - Active;
    FRiftSeat& Seat = Seats[Active];
    if (Active == 1 && SummonBoss(Time)) return true;
    for (int32 Slot = 0; Slot < 3; ++Slot)
        for (int32 Choice = 0; Choice < 6; ++Choice)
        {
            const int32 Candidate = CrewRecoveryCard(Slot, Choice);
            if (MyWayPriority(Candidate) == 1)
            {
                for (int32 Own = 0; Own < 6; ++Own)
                    if (MyWayPriority(CrewRecoveryCard(Slot, Own)) == 2 && RecoverCrewCard(Slot, Own)) return true;
            }
            if (Candidate != INDEX_NONE && RecoverCrewCard(Slot, Choice)) return true;
        }
    const int32 EasyTyki = RivalAce == Crew[2] ? Find(TEXT("crew-03-character")) : INDEX_NONE;
    const int32 TwinAce = RivalAce == Crew[4] ? TwinEmbraceCard : INDEX_NONE;
    const auto IsAce = [this, EasyTyki, TwinAce](int32 Id)
    {
        return Id != INDEX_NONE && (Cards[Id].Base == RivalAce || Cards[Id].Base == EasyTyki || Cards[Id].Base == TwinAce);
    };
    if (Seat.CanSummon())
    {
        int32 Choice = INDEX_NONE, Value = -1;
        const int32 Count = Seat.CountUnits();
        const bool bReserveBoss = RivalAce == Boss && Active == 1 &&
            (Seat.Deck.Contains(Boss) || Seat.Hand.Contains(Boss) || Seat.Grave.Contains(Boss));
        const int32 Open = Seat.OpenUnit();
        TArray<int32> Occupied;
        for (int32 Slot = 0; Slot < 3; ++Slot)
        {
            const int32 Id = Seat.Units[Slot].Card;
            if (Id != INDEX_NONE && Id != Boss && !IsAce(Id)) Occupied.Add(Slot);
        }
        Occupied.Sort([this](int32 A, int32 B)
        {
            const int32 PA = MyWayPriority(Seats[Active].Units[A].Card);
            const int32 PB = MyWayPriority(Seats[Active].Units[B].Card);
            if (PA != PB) return PA < PB;
            return Atk(Active, A) + Def(Active, A) < Atk(Active, B) + Def(Active, B);
        });
        for (int32 Hand = 0; Hand < Seat.Hand.Num(); ++Hand)
        {
            const FRiftCard& Card = Cards[Seat.Hand[Hand]];
            if (Seat.CountUnits() - Card.Tributes() >= SlotLimit(Active)) continue;
            if (Card.Kind != ERiftKind::Character || Seat.Hand[Hand] == Boss || Card.Tributes() > Occupied.Num() || ((Open == INDEX_NONE || (bReserveBoss && Count >= 2)) && Card.Tributes() == 0)) continue;
            if (Card.bFusion)
            {
                bool bShim = false, bBel = false;
                for (const FRiftUnit& Unit : Seat.Units) { bShim |= Unit.Card == Crew[21]; bBel |= Unit.Card == Crew[22]; }
                if (!bShim || !bBel || IsAce(Crew[21]) || IsAce(Crew[22])) continue;
            }
            const int32 Priority = MyWayPriority(Seat.Hand[Hand]);
            if (Card.Tributes() > 0 && MyWayPriority(Seat.Units[Occupied[Card.Tributes() - 1]].Card) > Priority) continue;
            const bool bAce = IsAce(Seat.Hand[Hand]);
            const int32 Signature = Seat.Hand[Hand] == TwinAce ? 20000 : bAce ? 10000 : 0;
            const int32 Rating = FMath::Max(Card.Atk, Card.Def) - 350 * Card.Tributes() + Signature;
            const int32 CurrentPriority = Choice == INDEX_NONE ? -1 : MyWayPriority(Seat.Hand[Choice]);
            if (Priority > CurrentPriority || (Priority == CurrentPriority && Rating > Value)) { Choice = Hand; Value = Rating; }
        }
        if (Choice != INDEX_NONE)
        {
            const FRiftCard& Card = Cards[Seat.Hand[Choice]];
            uint8 Paid = 0;
            int32 Zone = Open == INDEX_NONE ? Occupied[0] : Open;
            if (Card.bFusion)
            {
                int32 Shim = INDEX_NONE, Bel = INDEX_NONE;
                for (int32 Slot = 0; Slot < 3; ++Slot)
                {
                    if (Seat.Units[Slot].Card == Crew[21]) Shim = Slot;
                    if (Seat.Units[Slot].Card == Crew[22]) Bel = Slot;
                }
                Paid = uint8((1 << Shim) | (1 << Bel));
                Zone = Shim;
            }
            else for (int32 Index = 0; Index < Card.Tributes(); ++Index) Paid |= (1 << Occupied[Index]);
            if (Summon(Choice, Zone, Paid, Time)) return true;
        }
    }
    for (int32 Slot = 0; Slot < 3; ++Slot)
    {
        if (Seat.Magic[Slot] == INDEX_NONE) continue;
        const FRiftCard& Card = Cards[Seat.Magic[Slot]];
        if (ActivateMagic(Slot, Strongest(Card.TargetsEnemy() ? Enemy : Active))) return true;
    }
    for (int32 Hand = 0; Hand < Seat.Hand.Num(); ++Hand)
    {
        const FRiftCard& Card = Cards[Seat.Hand[Hand]];
        if (Card.Kind == ERiftKind::Magic && Seat.OpenMagic() != INDEX_NONE &&
            (!Card.TargetsUnit() || Seats[Card.TargetsEnemy() ? Enemy : Active].CountUnits() > 0) &&
            (Card.Effect != ERiftEffect::Heal || Seat.LP < FRiftSeat::StartingLP - Card.Value / 2))
            return SetMagic(Hand, Seat.OpenMagic());
        if (Card.Kind == ERiftKind::Field && (Field == INDEX_NONE || Cards[Field].Series != Card.Series) &&
            Seat.CountUnits() > 0) return PlayField(Hand);
    }
    for (int32 Source = 0; Source < 3; ++Source)
    {
        if (!CanSacrificeAlly(Source)) continue;
        for (int32 Ally = 0; Ally < 3; ++Ally)
            if (!IsAce(Seat.Units[Ally].Card) && CanSacrificeAlly(Source, Ally) && Def(Active, Ally) * 2 <= MaxDef(Active, Ally) &&
                SacrificeAlly(Source, Ally)) return true;
    }
    const auto& Rival = Seats[Enemy];
    const int32 Threat = Strongest(Enemy);
    for (int32 Lane = 0; Lane < 3; ++Lane)
    {
        if (Seat.Units[Lane].Card == TwinEmbraceCard && TwinEmbraceCard != INDEX_NONE)
        {
            if (Threat != INDEX_NONE && UseTwinReturn(Lane, Threat)) return true;
            for (int32 Target = 0; Target < 6; ++Target)
                if (UseTwinReturn(Lane, Target)) return true;
        }
        if (!CanUseFieldSkill(Lane)) continue;
        const int32 Id = Seat.Units[Lane].Card;
        const int32 Skill = Cards[Id].Skill;
        const bool ConvertDefense = Skill == 10 && !Seat.bSkipBattle &&
            (Threat == INDEX_NONE ? Atk(Active,Lane) + Def(Active,Lane) >= Rival.LP :
            Atk(Active,Lane) < Def(Enemy,Threat) && Atk(Active,Lane) + Def(Active,Lane) >= Def(Enemy,Threat));
        const bool Trade = !IsAce(Id) && ((Skill == 25 && Seat.LP > 4000 && Rival.LP <= 4000) ||
            (Skill == 23 && Seat.LP <= 4000 && Seat.CountUnits() > 1) ||
            (Skill == 5 && Seat.Hand.Num() <= 1 && Seat.Deck.Num() >= 4 && Seat.CountUnits() == 1 &&
             Seat.Magic[0] == INDEX_NONE && Seat.Magic[1] == INDEX_NONE && Seat.Magic[2] == INDEX_NONE && FieldOwner != Active));
        if (Skill == 9 || ConvertDefense || Trade)
        {
            TriggerSkill(Id, Lane);
            return true;
        }
    }
    const bool Behind = Seat.CountUnits() < Rival.CountUnits() || Seat.LP < Rival.LP;
    if (Seat.Hand.Num() < 9 && (Seat.Hand.Num() <= 1 || (Behind && Seat.CanSummon())) &&
        (Seat.Deck.Num() >= 12 || (Behind && Seat.CountUnits() == 0)) && MillDraw()) return true;
    if (Active == 1 && !Seat.bSkipBattle && Seat.CountUnits() == 1 && Seats[Enemy].CountUnits() > 0)
        for (int32 Lane = 0; Lane < 3; ++Lane)
            if (HasSkill(Active, Lane, 6) && Atk(Active, Lane) < Def(Enemy, Strongest(Enemy)))
            { TriggerSkill(Seat.Units[Lane].Card, Lane); return Seat.bSkipBattle; }
    return false;
}

FRiftBattle FRiftDuel::AiBattle()
{
    const int32 Enemy = 1 - Active;
    for (int32 Slot = 0; Slot < 3; ++Slot)
    {
        if (!Seats[Active].Units[Slot].bTwinMustAttack || !CanAttack(Slot)) continue;
        if (Seats[Enemy].CountUnits() == 0) return Attack(Slot, INDEX_NONE);
        int32 Target = INDEX_NONE, Rating = MAX_int32;
        for (int32 Candidate = 0; Candidate < 3; ++Candidate)
        {
            if (Seats[Enemy].Units[Candidate].Card == INDEX_NONE) continue;
            const int32 Defense = Def(Enemy, Candidate);
            if (Defense < Rating) { Rating = Defense; Target = Candidate; }
        }
        if (Target != INDEX_NONE) return Attack(Slot, Target);
    }
    TArray<int32, TInlineAllocator<3>> AttackOrder{0, 1, 2};
    AttackOrder.StableSort([this](int32 A, int32 B)
    {
        return MyWayPriority(Seats[Active].Units[A].Card) > MyWayPriority(Seats[Active].Units[B].Card);
    });
    for (const int32 Slot : AttackOrder)
    {
        if (!CanAttack(Slot)) continue;
        if (HasSkill(Active, Slot, 19) || Seats[Enemy].CountUnits() == 0) return Attack(Slot, INDEX_NONE);
        int32 Choice = INDEX_NONE, Rating = MIN_int32;
        const int32 Power = Atk(Active, Slot);
        const bool bPierce = Cards[Seats[Active].Units[Slot].Card].Effect == ERiftEffect::Pierce;
        for (int32 Target = 0; Target < 3; ++Target)
        {
            const FRiftUnit& Unit = Seats[Enemy].Units[Target];
            if (Unit.Card == INDEX_NONE) continue;
            const int32 Remaining = Def(Enemy, Target);
            if (Remaining == 0) continue;
            const bool bKills = Unit.Card != Boss && Remaining <= Power && (!Unit.bWard || bPierce);
            const int32 Value = (bKills ? 20000 : 0) + Atk(Enemy, Target) - Remaining - (Unit.Card == Boss ? 25000 : 0);
            if (Value > Rating) { Choice = Target; Rating = Value; }
        }
        if (CanSpreadAttack(Slot) && Seats[Enemy].CountUnits() == 3) return Attack(Slot, SpreadTarget);
        if (Choice != INDEX_NONE) return Attack(Slot, Choice);
    }
    return {};
}

void FRiftDuel::Log(const FString& Message)
{
    History.Add(Message);
    if (History.Num() > 70) History.RemoveAt(0);
}





bool FRiftDuel::IsMyWayCharacter(int32 Id) const
{
    if (!Cards.IsValidIndex(Id) || !Crew.IsValidIndex(24)) return false;
    const int32 Base = Cards[Id].Base;
    return Base == Crew[7] || Base == Crew[8] || Base == Crew[23] || Base == Crew[24];
}

int32 FRiftDuel::MyWayPriority(int32 Id) const
{
    if (Active != 1 || !IsMyWayCharacter(RivalAce) || !IsMyWayCharacter(Id)) return 0;
    return Cards[Id].Base == RivalAce ? 2 : 1;
}

TArray<int32> FRiftDuel::EncounterDeck(int32 Opponent) const
{
    if (!Cards.IsValidIndex(Opponent)) return {};
    const int32 Series = Cards[Opponent].Series;
    TArray<int32> Deck, MagicPool;
    for (int32 Id = 0; Id < Cards.Num(); ++Id)
    {
        const FRiftCard& Card = Cards[Id];
        if (Card.Base != Id) continue;
        if (Card.Series == Series) Deck.Add(Id);
        else if (Card.Kind == ERiftKind::Magic) MagicPool.Add(Id);
    }
    if (Series == Cards[Boss].Series)
    {
        while (Deck.Num() < 40 && !MagicPool.IsEmpty())
        {
            const int32 Pick = FMath::RandHelper(MagicPool.Num());
            Deck.Add(MagicPool[Pick]);
            MagicPool.RemoveAtSwap(Pick);
        }
    }
    return Deck;
}

TArray<int32> FRiftDuel::StarterBank() const
{
    // Keep starter ownership stable when the printed stats are rebalanced.
    static constexpr int32 Starters[10][3] = {
        {0, 1, 2}, {0, 1, 2}, {4, 5, 6}, {22, 23, 24}, {1, 2, 5},
        {21, 22, 0}, {1, 2, 3}, {5, 6, 7}, {1, 2, 3}, {0, 7, 9}
    };
    TArray<int32> Bank;
    for (int32 Series = 0; Series < Worlds.Num(); ++Series)
    {
        for (const int32 Slot : Starters[Series]) Bank.Add(Series * 25 + Slot);
        Bank.Add(250 + Series * 15);
        Bank.Add(250 + Series * 15 + 12);
    }
    return Bank;
}

TArray<int32> FRiftDuel::RandomStarter(int32 Seed) const
{
    TArray<int32> Deck = StarterBank();
    FRandomStream RNG(Seed);
    for (int32 Last = Deck.Num() - 1; Last > 0; --Last) Deck.Swap(Last, RNG.RandRange(0, Last));
    Deck.SetNum(30);
    return Deck;
}

bool FRiftDuel::CanSummonBoss() const
{
    if (Boss == INDEX_NONE || bBattle || Winner != INDEX_NONE) return false;
    const FRiftSeat& Seat = Seats[Active];
    if (Seat.CountUnits() >= SlotLimit(Active) || !Seat.CanSummon() || Seat.DrawPhases < 4 || Seat.OpenUnit() == INDEX_NONE) return false;
    for (const auto& Unit : Seat.Units) if (Unit.Card == Boss) return false;
    return Seat.Deck.Contains(Boss) || Seat.Hand.Contains(Boss) || Seat.Grave.Contains(Boss);
}

bool FRiftDuel::SummonBoss(double Time)
{
    if (!CanSummonBoss()) return false;
    FRiftSeat& Seat = Seats[Active];
    const int32 Slot = Seat.OpenUnit();
    Seat.Deck.RemoveSingle(Boss);
    Seat.Hand.RemoveSingle(Boss);
    Seat.Grave.RemoveSingle(Boss);
    ++Seat.Summons;
    Seat.Units[Slot].Card = Boss;
    Seat.Units[Slot].Entered = Time;
    AudioCues.Add({ERiftCue::Summon, Boss});
    const auto& Opponent = Seats[1 - Active];
    int32 FieldCount = Opponent.CountUnits() + (Field != INDEX_NONE && FieldOwner == 1 - Active ? 1 : 0);
    for (const int32 Card : Opponent.Magic) FieldCount += Card != INDEX_NONE;
    const int32 Burn = 1000 * FMath::Max(FieldCount, Opponent.Hand.Num());
    Damage(1 - Active, Burn);
    Log(FString::Printf(TEXT("RVS Dub Master entered the Rift. %d LP lost."), Burn));
    return true;
}

void FRiftDuel::BeginBattle(int32 PlayerPay)
{
    if (bBattle || Winner != INDEX_NONE) return;
    bBattle = true;
    for (int32 Side = 0; Side < 2; ++Side)
    {
        for (FRiftUnit& Unit : Seats[Side].Units)
        {
            if (Unit.Card != Boss) continue;
            const int32 Enemy = 1 - Side;
            const bool bAttacking = Active == Side;
            const int32 Threat = Strongest(Enemy, bAttacking);
            const int32 Target = Threat == INDEX_NONE ? Seats[Enemy].LP :
                bAttacking ? Def(Enemy, Threat) : Atk(Enemy, Threat) + 800;
            const int32 Desired = Side == 0 ? PlayerPay : FMath::DivideAndRoundUp(FMath::Max(9000, Target), 12);
            const int32 Pay = FMath::Clamp(Desired, 0, FMath::Min(1000, Seats[Side].LP - 1));
            Unit.BossPower = Pay * 12;
            Unit.DefDamage = 0;
            Damage(Side, Pay);
            Log(FString::Printf(TEXT("RVS paid %d LP. ATK and DEF are now %d."), Pay, Unit.BossPower));
        }
    }
}

