#include "RiftMarket.h"
#include "RiftRules.h"
#include "Dom/JsonObject.h"

FRiftMarket::FRiftMarket()
{
    Look.Init(0, int32(ERiftLook::Count));
    Look[int32(ERiftLook::Body)] = 1;
    Look[int32(ERiftLook::SkinTone)] = 2;
}

FRiftMarket FRiftMarket::Preset(int32 Index)
{
    FRiftMarket Result;
    Result.Look[int32(ERiftLook::Gender)] = Index % 2;
    Result.Look[int32(ERiftLook::SkinTone)] = FMath::Clamp(Index, 0, 5);
    return Result;
}

FColor FRiftMarket::SkinColor(int32 Index)
{
    const FColor Tones[] = {FColor(255, 218, 192), FColor(246, 197, 164), FColor(228, 166, 118),
        FColor(191, 126, 85), FColor(143, 86, 61), FColor(102, 59, 48)};
    return Tones[FMath::Clamp(Index, 0, 5)];
}

int32 FRiftMarket::Options(ERiftLook Part)
{
    switch (Part)
    {
        case ERiftLook::Gender: return 2;
        case ERiftLook::Body: return 3;
        case ERiftLook::Outfit:
        case ERiftLook::Hair: return 21;
        case ERiftLook::Accessory: return 11;
        case ERiftLook::SkinTone: return 6;
        default: return 4;
    }
}

int32 FRiftMarket::WardrobeKey(ERiftLook Part, int32 Index) const
{
    const bool bGendered = Part == ERiftLook::Hair || Part == ERiftLook::Outfit;
    return int32(Part) * 100 + (bGendered ? Value(ERiftLook::Gender) * 25 : 0) + Index;
}

bool FRiftMarket::Owns(ERiftLook Part, int32 Index) const
{
    return Index >= 0 && Index < Options(Part) && (Index == 0 || Part == ERiftLook::Gender ||
        Part == ERiftLook::Body || Part == ERiftLook::SkinTone || Wardrobe.Contains(WardrobeKey(Part, Index)));
}

bool FRiftMarket::Equip(ERiftLook Part, int32 Index)
{
    if (!Owns(Part, Index)) return false;
    Look[int32(Part)] = Index;
    if (Part == ERiftLook::Gender)
        for (ERiftLook Item : {ERiftLook::Outfit, ERiftLook::Hair})
            if (!Owns(Item, Value(Item))) Look[int32(Item)] = 0;
    bCustomLook = true;
    return true;
}

void FRiftMarket::Load(const TSharedPtr<FJsonObject>& Root, FRiftDuel& Duel)
{
    ModelTokens = 0;
    Root->TryGetNumberField(TEXT("modelTokens"), ModelTokens);
    ModelTokens = FMath::Max(0, ModelTokens);
    Root->TryGetNumberField(TEXT("credits"), Credits);
    Credits = FMath::Max(0, Credits);
    Root->TryGetBoolField(TEXT("custom_look"), bCustomLook);
    const TArray<TSharedPtr<FJsonValue>>* Saved;
    if (Root->TryGetArrayField(TEXT("wardrobe"), Saved))
        for (const auto& Value : *Saved) Wardrobe.Add(int32(Value->AsNumber()));
    if (Root->TryGetArrayField(TEXT("look"), Saved))
        for (int32 I = 0; I < FMath::Min(Look.Num(), Saved->Num()); ++I)
        {
            const int32 Index = int32((*Saved)[I]->AsNumber());
            if (Owns(ERiftLook(I), Index)) Look[I] = Index;
        }
    const TSharedPtr<FJsonObject>* SavedCopies;
    if (Root->TryGetObjectField(TEXT("extra_cards"), SavedCopies))
        for (const auto& Entry : (*SavedCopies)->Values)
        {
            const int32 Card = Duel.RestoreCard(Entry.Key);
            if (Card == INDEX_NONE) continue;
            const int32 Count = FMath::Clamp(int32(Entry.Value->AsNumber()), Duel.Cards[Card].Rank == 1 ? -2 : 0, 1000000);
            if (Count) Copies.Add(Entry.Key, Count);
        }
    const TSharedPtr<FJsonObject>* SavedCharacterWins;
    if (Root->TryGetObjectField(TEXT("character_wins"), SavedCharacterWins))
        for (const auto& Entry : (*SavedCharacterWins)->Values)
        {
            const int32 Card = Duel.Find(*Entry.Key);
            if (Card != INDEX_NONE && Duel.Cards[Card].Kind == ERiftKind::Character)
                CharacterWins.Add(Entry.Key, FMath::Clamp(int32(Entry.Value->AsNumber()), 0, MAX_int32));
        }
    const TSharedPtr<FJsonObject>* SavedRanks;
    if (Root->TryGetObjectField(TEXT("encounter_ranks"), SavedRanks))
        for (const auto& Entry : (*SavedRanks)->Values)
            if (Entry.Value->Type == EJson::Number)
                EncounterRanks.Add(Entry.Key, FMath::Clamp(int32(Entry.Value->AsNumber()), 1, 20));
    const TArray<TSharedPtr<FJsonValue>>* SavedModels;
    Favorites.Reset();
    if (Root->TryGetArrayField(TEXT("favorites"), SavedModels))
        for (const auto& Entry : *SavedModels)
            if (Entry->Type == EJson::String) Favorites.Add(Entry->AsString());
    if (Root->TryGetArrayField(TEXT("character_models"), SavedModels))
        for (const auto& Entry : *SavedModels)
        {
            const FString Id = Entry->AsString();
            const int32 Card = Duel.Find(*Id);
            if (Id.StartsWith(TEXT("resident-")) || (Card != INDEX_NONE && Duel.Cards[Card].Kind == ERiftKind::Character)) CharacterModels.Add(Id);
        }
    Root->TryGetStringField(TEXT("equipped_character_model"), EquippedCharacterModel);
    if (!CharacterModels.Contains(EquippedCharacterModel) &&
        !(EquippedCharacterModel == TEXT("crew-21") && CharacterWins.FindRef(EquippedCharacterModel) >= ModelUnlockWins))
        EquippedCharacterModel.Reset();
}

void FRiftMarket::Save(const TSharedPtr<FJsonObject>& Root) const
{
    Root->SetNumberField(TEXT("modelTokens"), ModelTokens);
    Root->SetNumberField(TEXT("credits"), Credits);
    Root->SetBoolField(TEXT("custom_look"), bCustomLook);
    TArray<TSharedPtr<FJsonValue>> OptionsSaved, Items;
    for (int32 Index : Look) OptionsSaved.Add(MakeShared<FJsonValueNumber>(Index));
    for (int32 Key : Wardrobe) Items.Add(MakeShared<FJsonValueNumber>(Key));
    Root->SetArrayField(TEXT("look"), OptionsSaved);
    Root->SetArrayField(TEXT("wardrobe"), Items);
    const auto Extra = MakeShared<FJsonObject>();
    for (const auto& Entry : Copies) if (Entry.Value) Extra->SetNumberField(Entry.Key, Entry.Value);
    Root->SetObjectField(TEXT("extra_cards"), Extra);
    const auto Ranks = MakeShared<FJsonObject>();
    for (const auto& Entry : EncounterRanks) Ranks->SetNumberField(Entry.Key, Entry.Value);
    Root->SetObjectField(TEXT("encounter_ranks"), Ranks);
    const auto Wins = MakeShared<FJsonObject>();
    for (const auto& Entry : CharacterWins) if (Entry.Value > 0) Wins->SetNumberField(Entry.Key, Entry.Value);
    Root->SetObjectField(TEXT("character_wins"), Wins);
    TArray<TSharedPtr<FJsonValue>> Models;
    for (const FString& Id : CharacterModels) Models.Add(MakeShared<FJsonValueString>(Id));
    TArray<TSharedPtr<FJsonValue>> SavedFavorites;
    for (const FString& Id : Favorites) SavedFavorites.Add(MakeShared<FJsonValueString>(Id));
    Root->SetArrayField(TEXT("favorites"), SavedFavorites);
    Root->SetArrayField(TEXT("character_models"), Models);
    Root->SetStringField(TEXT("equipped_character_model"), EquippedCharacterModel);
}

int32 FRiftMarket::RollRank(const FRandomStream& RNG)
{
    const int32 Roll = RNG.RandRange(0, 9999);
    if (Roll < 50) return 20;
    if (Roll < 200) return RNG.RandRange(16, 19);
    if (Roll < 700) return RNG.RandRange(10, 15);
    if (Roll < 1700) return RNG.RandRange(5, 9);
    if (Roll < 3700) return RNG.RandRange(1, 4);
    return 1;
}

TArray<int32> FRiftMarket::OpenPack(FRiftDuel& Duel, int32 Series, const FRandomStream& RNG)
{
    if (Credits < PackPrice || !Duel.Worlds.IsValidIndex(Series)) return {};
    TArray<int32> Pack, Selected;
    for (int32 Slot = 0; Slot < 4; ++Slot)
    {
        const int32 Rank = RollRank(RNG);
        TArray<int32> Pool;
        for (int32 Id = 0; Id < Duel.Boss; ++Id)
        {
            const FRiftCard& Card = Duel.Cards[Id];
            if (Card.Series == Series && (Card.Tributes(Rank) > 0) == (Slot == 0) && !Selected.Contains(Id))
                Pool.Add(Id);
        }
        if (Pool.IsEmpty()) return {};
        const int32 Base = Pool[RNG.RandRange(0, Pool.Num() - 1)];
        Selected.Add(Base);
        Pack.Add(Duel.RankedCard(Base, Rank));
    }
    Credits -= PackPrice;
    for (int32 Card : Pack) ++Copies.FindOrAdd(Duel.Cards[Card].Id);
    return Pack;
}
