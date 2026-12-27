#pragma once

#include "CoreMinimal.h"
#include "RiftMarket.h"

struct FRiftDuel;

struct FRiftCampaign
{
    FString Name = TEXT("Traveler");
    int32 Chapter = 0, Avatar = 0, Accent = 0, Origin = 0;
    bool bStarted = false, bFinished = false;
    FVector2D Position = {};
    int32 WorldRoom = 0;
    int32 CastleFloor = 0;
    bool bSawCredits = false;
    bool bSailing = false;
    TSet<FString> HeardScenes;
    TSet<FString> Victories;
    TSet<FString> ArcadeVictories;
    TArray<FString> DeckIds;
    TSet<int32> OpenedChests, Discovered;
    TMap<int32, int32> LoreVisits;
    FRiftMarket Market;
    static constexpr int32 ChestsPerWorld = 6;

    static constexpr int32 Chapters = 10;
    static constexpr int32 Encounters = 25;
    static constexpr int32 BuildingCount = 4;
    static constexpr int32 CastleRooms = 12;
    void Load(FRiftDuel& Duel);
    bool Save() const;
    void New();
    bool Advance(const FRiftDuel& Duel);
    int32 Progress(const FRiftDuel& Duel) const;
    int32 RivalAt(int32 Index, const FRiftDuel& Duel) const;
    int32 CastleRival(const FRiftDuel& Duel) const;
    bool CanFight(int32 Card, const FRiftDuel& Duel) const;
    bool FloorCleared(const FRiftDuel& Duel) const;
    const TCHAR* Place() const;
};



