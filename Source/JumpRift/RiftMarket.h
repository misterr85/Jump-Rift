#pragma once

#include "CoreMinimal.h"

class FJsonObject;
struct FRiftDuel;

enum class ERiftLook : int32 { Gender, Body, Outfit, Hair, Wrinkles, Eyes, Brows, Nose, Ears, Mouth, Accessory, SkinTone, Count };

struct FRiftMarket
{
    static constexpr int32 DuelPay = 100, LossPay = DuelPay / 4, CharacterModelPrice = DuelPay * 100;
    static constexpr int32 ResidentAvatarPrice = 1000;
    static constexpr int32 ModelUnlockWins = 10, CosmeticPrice = 1000, PackPrice = 2200, FusionCost = 10, MaxRank = 20;
    int32 Credits = 0;
    int32 ModelTokens = 0;
    bool bCustomLook = false;
    TArray<int32> Look;
    TSet<int32> Wardrobe;
    TMap<FString, int32> Copies;
    TMap<FString, int32> CharacterWins;
    TMap<FString, int32> EncounterRanks;
    TSet<FString> Favorites;
    TSet<FString> CharacterModels;
    FString EquippedCharacterModel;

    FRiftMarket();
    static FRiftMarket Preset(int32 Index);
    static FColor SkinColor(int32 Index);
    void Load(const TSharedPtr<FJsonObject>& Root, FRiftDuel& Duel);
    void Save(const TSharedPtr<FJsonObject>& Root) const;
    static int32 RollRank(const FRandomStream& RNG);
    TArray<int32> OpenPack(FRiftDuel& Duel, int32 Series, const FRandomStream& RNG);
    void AddCredits(int32 Amount) { Credits = int32(FMath::Clamp<int64>(int64(Credits) + Amount, 0, MAX_int32)); }
    int32 Value(ERiftLook Part) const { return Look[int32(Part)]; }
    static int32 Options(ERiftLook Part);
    int32 WardrobeKey(ERiftLook Part, int32 Index) const;
    bool Owns(ERiftLook Part, int32 Index) const;
    bool Equip(ERiftLook Part, int32 Index);
};
