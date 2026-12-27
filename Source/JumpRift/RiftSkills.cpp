#include "RiftRules.h"

namespace
{
const TCHAR* const Skills[] = {
    TEXT(""), TEXT("Ambush: skip the rival's next turn. This character cannot attack this turn."),
    TEXT("Revive: return a character or magic from your graveyard to hand once per card."),
    TEXT("Ward Link: gain Ward and give one ally Ward."), TEXT("Call Home: take the first same-show card from your deck and shuffle."),
    TEXT("Clean Slate: sacrifice your entire field to draw four."), TEXT("Charge: skip your battle phase to double this character's ATK permanently."),
    TEXT("Resonance: magic and Theater bonuses on this character are doubled."), TEXT("Pride: restore full DEF the first time DEF runs out."),
    TEXT("Second Gate: arm this character to convert ATK to DEF when attacked. ATK stays zero."),
    TEXT("Overflowing Power: convert remaining DEF to ATK and leave 1 DEF."),
    TEXT("Blockade: the rival loses one character slot while this card is in play. Two slots maximum."),
    TEXT("Magic Search: select a magic card from your deck, then shuffle."),
    TEXT("Breakout: summon this character when discarded from hand or deck if a slot is open."),
    TEXT("Disrupt: discard a random card from the rival's hand."),
    TEXT("Repel: return the strongest rival to hand and forfeit this character's attack this turn."),
    TEXT("Borrow: control a rival character until the end of this turn."),
    TEXT("Seal Draw: the rival skips their next draw."), TEXT("Scout: draw one. You may summon a drawn character at half stats, tribute-free."),
    TEXT("Infiltrate: attack life points directly through defenders."),
    TEXT("Backlash: when destroyed by an attack of at least twice remaining DEF, deal half that attack to each attacker-side character."),
    TEXT("Foresee: arrange the next five cards in draw order."), TEXT("Rally: survive two allies' destruction to return them at half stats."),
    TEXT("Lifeline: sacrifice this character to gain its current ATK plus DEF as LP."),
    TEXT("Equalizer: halve the current ATK and DEF of every other character."),
    TEXT("Last Word: sacrifice this card to deal 4,000 LP damage to both players.")
};

bool NativeOnly(int32 Skill)
{
    switch (Skill)
    {
        case 1: case 3: case 4: case 6: case 8: case 9: case 10: case 11: case 13: case 15:
        case 19: case 20: case 22: case 23: return true;
        default: return false;
    }
}

void Shuffle(TArray<int32>& Pile, FRandomStream& Random)
{
    for (int32 I = Pile.Num() - 1; I > 0; --I) Pile.Swap(I, Random.RandRange(0, I));
}
}

FString FRiftCard::SkillText() const
{
    return Skill ? FString(Skills[Skill]) : FString();
}

FString FRiftCard::Description() const
{
    FString Text = PrintedDescription();
    if (Skill > 0) Text += FString(TEXT("  + ")) + Skills[Skill];
    return Text;
}

void FRiftDuel::AssignSkills()
{
    for (int32 Show = 0; Show < Worlds.Num(); ++Show)
    {
        TArray<int32> Pool, Characters, Spells;
        for (int32 I = 0; I < 40; ++I) Pool.Add(1 + (I + Show * 5) % 25);
        for (int32 I = 0; I < Cards.Num(); ++I)
            if (Cards[I].Series == Show)
                (Cards[I].Kind == ERiftKind::Character ? Characters : Spells).Add(I);
        FRandomStream Random(53081 + Show);
        Shuffle(Pool, Random); Shuffle(Spells, Random); Shuffle(Characters, Random);
        for (int32 Id : Spells)
        {
            const int32 Pick = Pool.IndexOfByPredicate([](int32 S){ return !NativeOnly(S); });
            check(Pick != INDEX_NONE);
            Cards[Id].Skill = Pool[Pick]; Pool.RemoveAt(Pick);
        }
        for (int32 Id : Characters) Cards[Id].Skill = Pool.Pop();
    }
}

bool FRiftDuel::HasSkill(int32 Side, int32 Lane, int32 Skill) const
{
    if (Lane < 0 || Lane >= 3) return false;
    const auto& Unit = Seats[Side].Units[Lane];
    return Cards.IsValidIndex(Unit.Card) && !Unit.bEffectsNegated &&
        (Cards[Unit.Card].Skill == Skill || Unit.GrantedSkill == Skill);
}

int32 FRiftDuel::SlotLimit(int32 Side) const
{
    int32 Locks = 0;
    for (int32 I = 0; I < 3; ++I) Locks += HasSkill(1 - Side, I, 11);
    return 3 - FMath::Min(2, Locks);
}

void FRiftDuel::DiscardToGrave(int32 Side, int32 Id)
{
    auto& Seat = Seats[Side];
    const int32 Open = Seat.OpenUnit();
    if (Cards[Id].Skill == 13 && Open != INDEX_NONE && Seat.CountUnits() < SlotLimit(Side))
    {
        Seat.Units[Open].Card = Id;
        AudioCues.Add({ERiftCue::Summon, Id});
        Apply(Cards[Id], Side, Cards[Id].TargetsEnemy() ? 1 - Side : Side, Cards[Id].TargetsEnemy() ? Strongest(1 - Side) : Open);
    }
    else Seat.Grave.Add(Id);
}

void FRiftDuel::ReturnBorrowed()
{
    for (auto& Unit : Seats[Active].Units)
    {
        if (Unit.BorrowedFrom == INDEX_NONE) continue;
        auto& Owner = Seats[Unit.BorrowedFrom];
        const int32 Open = Owner.OpenUnit();
        if (Open != INDEX_NONE) { Owner.Units[Open] = Unit; Owner.Units[Open].BorrowedFrom = INDEX_NONE; }
        else if (Owner.Hand.Num() < 9) Owner.Hand.Add(Unit.Card);
        else Owner.Grave.Add(Unit.Card);
        Unit = {};
    }
}

bool FRiftDuel::CanUseFieldSkill(int32 Lane) const
{
    if (Winner != INDEX_NONE || bBattle || PendingSkill || Lane < 0 || Lane >= 3) return false;
    const auto& U = Seats[Active].Units[Lane];
    if (!Cards.IsValidIndex(U.Card) || U.bEffectsNegated) return false;
    switch (Cards[U.Card].Skill)
    {
        case 5: case 23: case 25: return true;
        case 6: return !Seats[Active].bSkipBattle;
        case 9: return !U.bGateArmed;
        case 10: return !U.bOneDefense;
        default: return false;
    }
}

void FRiftDuel::TriggerSkill(int32 Id, int32 Lane)
{
    if (!Cards.IsValidIndex(Id) || Winner != INDEX_NONE || PendingSkill) return;
    auto& Seat = Seats[Active];
    auto& Rival = Seats[1 - Active];
    const int32 S = Cards[Id].Skill;
    SkillSource = Id; SkillLane = Lane;
    SkillChoices.Reset();
    switch (S)
    {
        case 1: Rival.bSkipTurn = true; Seat.Units[Lane].bSpent = true; return;
        case 2:
            if (Seat.Hand.Num() < 9)
                for (int32 I = 0; I < Seat.Grave.Num(); ++I)
                    if (Cards[Seat.Grave[I]].Kind != ERiftKind::Field && !Seat.Revived.Contains(Seat.Grave[I])) SkillChoices.Add(I);
            break;
        case 3:
            Seat.Units[Lane].bWard = true;
            for (int32 I = 0; I < 3; ++I) if (I != Lane && Seat.Units[I].Card != INDEX_NONE) SkillChoices.Add(I);
            break;
        case 4:
            if (Seat.Hand.Num() < 9)
                for (int32 I = Seat.Deck.Num()-1; I >= 0; --I)
                    if (Cards[Seat.Deck[I]].Series == Cards[Id].Series)
                    { Seat.Hand.Add(Seat.Deck[I]); Seat.Deck.RemoveAt(I); break; }
            Shuffle(Seat.Deck, SkillRng); return;
        case 7:
            if (Lane == INDEX_NONE)
                for (int32 I = 0; I < 3; ++I) if (Seat.Units[I].Card != INDEX_NONE) SkillChoices.Add(I);
            break;
        case 12:
            if (Seat.Hand.Num() < 9)
                for (int32 I = 0; I < Seat.Deck.Num(); ++I)
                    if (Cards[Seat.Deck[I]].Kind == ERiftKind::Magic) SkillChoices.Add(I);
            break;
        case 14:
            if (Rival.Hand.Num())
            {
                const int32 I = SkillRng.RandRange(0, Rival.Hand.Num()-1), Discard = Rival.Hand[I];
                Rival.Hand.RemoveAt(I); DiscardToGrave(1 - Active, Discard);
            }
            return;
        case 15:
            if (Strongest(1 - Active) != INDEX_NONE && Rival.Hand.Num() < 9) SkillChoices.Add(0);
            break;
        case 16:
            if (Seat.CountUnits() < SlotLimit(Active))
                for (int32 I = 0; I < 3; ++I)
                    if (Rival.Units[I].Card != INDEX_NONE && Rival.Units[I].Card != Boss &&
                        Cards[Cards[Rival.Units[I].Card].Base].Id != TEXT("crew-scooby")) SkillChoices.Add(I);
            break;
        case 17: Rival.bSkipDraw = true; return;
        case 18:
        {
            const int32 Before = Seat.Hand.Num();
            Draw(Active);
            if (Seat.Hand.Num() > Before && Cards[Seat.Hand.Last()].Kind == ERiftKind::Character &&
                Seat.Hand.Last() != Boss && Seat.CountUnits() < SlotLimit(Active) && Seat.CanSummon()) SkillChoices.Add(Seat.Hand.Num()-1);
            break;
        }
        case 21:
            OrderedCards.Reset();
            for (int32 I = Seat.Deck.Num()-1; I >= FMath::Max(0,Seat.Deck.Num()-5); --I) SkillChoices.Add(I);
            break;
        case 5: case 6: case 9: case 10: case 23: case 24: case 25: SkillChoices.Add(0); break;
        default: return;
    }
    if (!SkillChoices.Num()) return;
    PendingSkill = S;
    if (Active == 1)
    {
        const bool ProtectAce = Cards.IsValidIndex(Id) && (Cards[Id].Base == RivalAce ||
            (RivalAce == Crew[2] && Id == Find(TEXT("crew-03-character"))) || (RivalAce == Crew[4] && Id == TwinEmbraceCard));
        const bool Decline = (ProtectAce && (S == 5 || S == 23 || S == 25)) || (S == 5 && Seat.CountUnits() > 1) || (S == 25 && Seat.LP <= Rival.LP) ||
            (S == 23 && Seat.LP > 4000) || (S == 6 && Seat.CountUnits() > 1);
        auto ScoreChoice = [&](int32 Choice)
        {
            if (S == 16) return Atk(1-Active,Choice) + Def(1-Active,Choice);
            if (S == 3 || S == 7) return Atk(Active,Choice) + Def(Active,Choice);
            if (S != 2 && S != 12 && S != 21) return 0;
            const int32 Candidate = S == 2 ? Seat.Grave[Choice] : Seat.Deck[Choice];
            const FRiftCard& Card = Cards[Candidate];
            if (Card.Kind == ERiftKind::Character)
            {
                const bool Ready = Card.Tributes() <= Seat.CountUnits();
                return Card.Atk + Card.Def + (Ready ? 3000 : -3000) + (Card.Base == RivalAce ? 5000 : 0);
            }
            if (Card.Effect == ERiftEffect::Heal && Seat.LP >= FRiftSeat::StartingLP) return 0;
            if (Card.TargetsUnit() && !(Card.TargetsEnemy() ? Rival : Seat).CountUnits()) return 0;
            return 3000 + Card.Value;
        };
        SkillChoices.StableSort([&](int32 A, int32 B) { return ScoreChoice(A) > ScoreChoice(B); });
        do { ResolveSkill(Decline ? INDEX_NONE : SkillChoices[0]); } while (PendingSkill == 21);
    }
}

FString FRiftDuel::SkillChoiceLabel(int32 C) const
{
    const auto& Seat = Seats[Active];
    switch (PendingSkill)
    {
        case 2: return Cards[Seat.Grave[C]].Name;
        case 3: case 7: return Cards[Seat.Units[C].Card].Name;
        case 12: case 21: return Cards[Seat.Deck[C]].Name;
        case 16: return Cards[Seats[1 - Active].Units[C].Card].Name;
        case 18: return Cards[Seat.Hand[C]].Name;
        default: return TEXT("Activate");
    }
}

void FRiftDuel::ResolveSkill(int32 C)
{
    const int32 S = PendingSkill;
    if (!S || (C != INDEX_NONE && !SkillChoices.Contains(C))) return;
    auto& Seat = Seats[Active];
    auto& Rival = Seats[1-Active];
    const int32 Lane = SkillLane;
    auto Sacrifice = [&](int32 L)
    {
        auto& U = Seat.Units[L];
        if (U.Card == INDEX_NONE) return;
        Seats[U.BorrowedFrom == INDEX_NONE ? Active : U.BorrowedFrom].Grave.Add(U.Card);
        U = {};
    };
    if (C != INDEX_NONE) switch (S)
    {
        case 2: Seat.Revived.Add(Seat.Grave[C]); Seat.Hand.Add(Seat.Grave[C]); Seat.Grave.RemoveAt(C); break;
        case 3: Seat.Units[C].bWard = true; break;
        case 5:
            for (int32 I = 0; I < 3; ++I)
            {
                Sacrifice(I);
                if (Seat.Magic[I] != INDEX_NONE) { Seat.Grave.Add(Seat.Magic[I]); Seat.Magic[I] = INDEX_NONE; }
            }
            if (Field != INDEX_NONE && FieldOwner == Active) { Seat.Grave.Add(Field); Field = INDEX_NONE; }
            Draw(Active, 4); break;
        case 6:
            Seat.Units[Lane].FlatAttack = FMath::Min(100000000, Seat.Units[Lane].FlatAttack + Atk(Active,Lane));
            Seat.bSkipBattle = true; break;
        case 7: Seat.Units[C].GrantedSkill = 7; break;
        case 9: Seat.Units[Lane].bGateArmed = true; break;
        case 10:
            Seat.Units[Lane].FlatAttack += Def(Active,Lane);
            Seat.Units[Lane].bOneDefense = true; Seat.Units[Lane].DefDamage = 0; break;
        case 12: Seat.Hand.Add(Seat.Deck[C]); Seat.Deck.RemoveAt(C); Shuffle(Seat.Deck,SkillRng); break;
        case 15:
        {
            const int32 Target = Strongest(1-Active);
            auto& U = Rival.Units[Target];
            if (Cards[Cards[U.Card].Base].Id != TEXT("crew-scooby"))
            { Rival.Hand.Add(U.Card); U = {}; Seat.Units[Lane].bSpent = true; }
            break;
        }
        case 16:
        {
            const int32 Open = Seat.OpenUnit();
            Seat.Units[Open] = Rival.Units[C]; Seat.Units[Open].BorrowedFrom = 1-Active;
            Rival.Units[C] = {}; break;
        }
        case 18:
        {
            const int32 Id = Seat.Hand[C], Open = Seat.OpenUnit();
            Seat.Hand.RemoveAt(C); ++Seat.Summons;
            auto& U = Seat.Units[Open]; U.Card = Id; U.AtkBonus = -Cards[Id].Atk / 2; U.DefBonus = -Cards[Id].Def / 2;
            AudioCues.Add({ERiftCue::Summon,Id}); PendingSkill = 0; SkillChoices.Reset();
            Apply(Cards[Id],Active,Cards[Id].TargetsEnemy() ? 1-Active : Active,Cards[Id].TargetsEnemy() ? Strongest(1-Active) : Open);
            TriggerSkill(Id,Open); return;
        }
        case 21:
            OrderedCards.Add(C); SkillChoices.RemoveSingle(C);
            if (SkillChoices.Num()) return;
            {
                TArray<int32> Original = Seat.Deck;
                for (int32 I = 0; I < OrderedCards.Num(); ++I)
                    Seat.Deck[Seat.Deck.Num()-1-I] = Original[OrderedCards[I]];
            }
            break;
        case 23: Seat.LP += Atk(Active,Lane) + Def(Active,Lane); Sacrifice(Lane); break;
        case 24:
            for (int32 Side = 0; Side < 2; ++Side)
                for (int32 L = 0; L < 3; ++L)
                {
                    auto& U = Seats[Side].Units[L];
                    if (U.Card == INDEX_NONE || U.Card == Boss || (Side == Active && L == Lane) ||
                        (Side != Active && Cards[Cards[U.Card].Base].Id == TEXT("crew-scooby"))) continue;
                    U.FlatAttack -= (Atk(Side,L) + 1) / 2;
                    U.DefDamage += Def(Side,L) / 2;
                }
            break;
        case 25:
            if (Lane != INDEX_NONE) Sacrifice(Lane);
            else if (Field == SkillSource && FieldOwner == Active) { Seat.Grave.Add(Field); Field = INDEX_NONE; }
            Damage(Active,4000); Damage(1-Active,4000);
            if (!Seat.LP && !Rival.LP) Winner = 2;
            break;
    }
    PendingSkill = 0; SkillChoices.Reset(); OrderedCards.Reset();
}
