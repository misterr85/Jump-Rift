#pragma once

#include "CoreMinimal.h"

enum class ERiftKind { Character, Magic, Field };
enum class ERiftEffect { None, Boost, Guard, Burn, Heal, Draw, Ward, Weaken, Stun, Pierce, Field, Boss, TwinEmbrace, Fisherman };
enum class ERiftCue { Draw, Set, Summon, Use, Theater, Defeat, Sacrifice };
struct FRiftCue { ERiftCue Type; int32 Character = INDEX_NONE; };

struct FRiftCard
{
    FString Id, Name, Attack, Ability, Art, Sprite, Voice, Attribute, RuleText;
    int32 Series = 0, Atk = 0, Def = 0, Value = 0, Variant = 0, PostFrames = 0, PostMs = 83, AnimationFrames = 0, AnimationMs = 120;
    int32 Skill = 0;
    FString SkillText() const;
    FString PrintedDescription() const;
    int32 Base = INDEX_NONE, Rank = 1;
    int32 RankLimit() const { return Effect == ERiftEffect::Boss ? 1 : Kind == ERiftKind::Magic ? 30 : 20; }
    ERiftKind Kind = ERiftKind::Character;
    ERiftEffect Effect = ERiftEffect::None;
    bool bSacrificeAlly = false, bFusion = false;

    int32 Tributes(int32 AtRank = 0) const
    {
        if (Kind != ERiftKind::Character || Effect == ERiftEffect::Boss) return 0;
        if (bFusion) return 2;
        const int32 Power = FMath::Max(Atk, Def) + (AtRank > 0 ? (AtRank - Rank) * 200 : 0);
        return Power <= 2000 ? 0 : Power <= 3500 ? 1 : 2;
    }
    bool TargetsUnit() const;
    bool TargetsEnemy() const;
    FString Description() const;
};

struct FRiftUnit
{
    int32 Card = INDEX_NONE, AtkBonus = 0, DefBonus = 0, DefDamage = 0, Weakness = 0, Stun = 0;
    bool bSecondWard = false, bWard = false, bSpent = false, bSacrificeUsed = false, bTwinMustAttack = false, bWaterOverride = false;
    bool bEffectsNegated = false, bTwinEffectUsed = false, bEvadedThisTurn = false, bRecoveredThisTurn = false;
    int32 FlatAttack = 0, FlatDefense = 0;
    bool bPrideUsed = false, bGateArmed = false, bZeroAttack = false, bOneDefense = false;
    int32 GrantedSkill = 0, BorrowedFrom = INDEX_NONE;
    TArray<int32> FallenAllies;
    double Entered = 0.0;
    int32 BossPower = 0;
    int32 WaterBonus = 0; // Snapshot before Fisherman copies enter. Excludes unrelated buffs.
};

struct FRiftSeat
{
    static constexpr int32 StartingLP = 20000;
    int32 LP = StartingLP, DrawPhases = 0;
    TArray<int32> Deck, Hand, Grave;
    FRiftUnit Units[3];
    int32 Magic[3] = {INDEX_NONE, INDEX_NONE, INDEX_NONE};
    static constexpr int32 SummonLimit = 3;
    int32 Summons = 0;
    bool bSkipTurn = false, bSkipDraw = false, bSkipBattle = false;
    TSet<int32> Revived;
    bool bMilledThisTurn = false;
    bool CanSummon() const { return Summons < SummonLimit; }

    int32 CountUnits() const;
    int32 OpenUnit() const;
    int32 OpenMagic() const;
};

struct FRiftBattle
{
    // A snapshot of the original defender at impact, even if another unit takes its slot.
    struct FLane
    {
        int32 Before = 0, After = 0, Card = INDEX_NONE;
        int32 MaxBefore = 0, PowerAtImpact = 0;
        uint64 ResolutionId = 0;
        bool bWard = false, bPierced = false, bFallen = false, bImmune = false;
        bool bEvaded = false, bRestored = false;
    };
    FLane Lanes[3];
    uint64 ResolutionId = 0;
    bool bValid = false, bWardSaved = false, bImmune = false, bSpread = false;
    uint8 HitLanes = 0, EvadedLanes = 0;
    int32 Side = 0, Source = 0, Target = INDEX_NONE, Card = INDEX_NONE, Fallen = INDEX_NONE;
    int32 LifeLoss = 0, LifeBefore = 0, DefBefore = 0, DefLoss = 0;
    FString Text;
};

struct FRiftDuel
{
    uint64 ResolutionSerial = 0;
    TArray<FString> Worlds;
    TArray<FRiftCard> Cards;
    FRiftSeat Seats[2];
    int32 Active = 0, Turn = 1, Winner = INDEX_NONE, Field = INDEX_NONE, FieldOwner = 0;
    bool bBattle = false;
    int32 RivalAce = INDEX_NONE, Boss = INDEX_NONE;
    int32 TwinEmbraceCard = INDEX_NONE, FishermanCard = INDEX_NONE;
    TArray<int32> Crew;
    TArray<FString> History;
    TArray<FRiftCue> AudioCues;

    int32 PendingSkill = 0, SkillSource = INDEX_NONE, SkillLane = INDEX_NONE;
    TArray<int32> SkillChoices, OrderedCards;
    FRandomStream SkillRng;
    void AssignSkills();
    bool HasSkill(int32 Side, int32 Lane, int32 Skill) const;
    int32 SlotLimit(int32 Side) const;
    bool CanUseFieldSkill(int32 Lane) const;
    void TriggerSkill(int32 Id, int32 Lane);
    void ResolveSkill(int32 Choice);
    FString SkillChoiceLabel(int32 Choice) const;
    void DiscardToGrave(int32 Side, int32 Id);
    void ReturnBorrowed();
    bool Load();
    int32 Find(const TCHAR* Id) const;
    int32 RankedCard(int32 Base, int32 Rank);
    int32 RestoreCard(const FString& Id);
    TArray<int32> Starter(int32 Series) const;
    TArray<int32> StarterBank() const;
    TArray<int32> RandomStarter(int32 Seed) const;
    bool LegalDeck(const TArray<int32>& Deck) const;
    bool IsMyWayCharacter(int32 Card) const;
    int32 MyWayPriority(int32 Card) const;
    TArray<int32> EncounterDeck(int32 Opponent) const;
    bool CanSummonBoss() const;
    bool SummonBoss(double Time);
    void BeginBattle(int32 PlayerPay = 0);
    void Start(TArray<int32> PlayerDeck, TArray<int32> RivalDeck, bool bShowcase, int32 Seed, int32 Featured = INDEX_NONE, bool bScriptedHand = false);
    void Draw(int32 Side, int32 Count = 1, bool bRequired = false);
    void FirstDraw(int32 Side);
    void EndTurn();
    void Destroy(int32 Side, int32 Slot, bool bCue = true);
    int32 Atk(int32 Side, int32 Slot) const;
    int32 Def(int32 Side, int32 Slot) const;
    int32 MaxDef(int32 Side, int32 Slot) const;
    int32 SeriesBonusPercent(int32 Side, int32 Series) const;
    bool Summon(int32 Hand, int32 Zone, uint8 Tributes, double Time);
    bool SetMagic(int32 Hand, int32 Zone);
    bool ActivateMagic(int32 Zone, int32 Target);
    bool PlayField(int32 Hand);
    bool CanSacrificeAlly(int32 Source, int32 Ally = INDEX_NONE) const;
    bool SacrificeAlly(int32 Source, int32 Ally);
    int32 DirectAttackers() const;
    int32 TeamDirectAttack();
    bool MustAttack(int32 Side, int32 Slot) const;
    bool CanAttack(int32 Slot) const;
    bool UseTwinReturn(int32 SourceSlot, int32 TargetCode);
    static constexpr int32 SpreadTarget = -2;
    bool CanSpreadAttack(int32 Slot) const;
    int32 CrewRecoveryCard(int32 Slot, int32 Choice) const;
    bool RecoverCrewCard(int32 Slot, int32 Choice);
    // INDEX_NONE target previews LP damage. INDEX_NONE source means the whole team.
    FString Forecast(int32 Source, int32 Target, bool bSpread = false) const;
    FRiftBattle Attack(int32 Slot, int32 Target);
    bool MillDraw();
    bool AiMain(double Time);
    FRiftBattle AiBattle();
    void Log(const FString& Message);

private:
    void Apply(const FRiftCard& Card, int32 Side, int32 TargetSide, int32 TargetSlot);
    void Damage(int32 Side, int32 Value);
    int32 Strongest(int32 Side, bool bUseDefense = false) const;
};



