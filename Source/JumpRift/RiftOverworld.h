#pragma once

#include "CoreMinimal.h"

enum class ERiftWorldNode : uint8 { Spawn, Rival, Chest, Door, Exit, Dock, Gate, Signal, Console, Lift, Lore, Shop };

struct FRiftWorldNode
{
    ERiftWorldNode Kind = ERiftWorldNode::Spawn;
    int32 Id = 0, Target = 0, Side = 0;
    FVector2D At;
    FString Label;
    FVector2D PatrolEnd = {};
};

struct FRiftWorldLabel { FVector2D At; FString Text; };

struct FRiftWorldArea
{
    FString Name, Image;
    TArray<FVector4> Foreground;
    TArray<FString> Grid;
    TArray<FRiftWorldNode> Nodes;
    TArray<FRiftWorldLabel> Labels;
    TArray<FVector2D> Lights;
    int32 Width() const { return Grid.IsEmpty() ? 0 : Grid[0].Len(); }
    int32 Height() const { return Grid.Num(); }
    bool Passes(FVector2D At, bool bSailing) const;
    bool Fits(FVector2D At, bool bSailing) const;
    FVector2D Spawn() const;
    TArray<FVector2D> Path(FVector2D Start, FVector2D Goal, bool bSailing) const;
};

struct FRiftStoryLine
{
    FString Speaker, Text, Voice;
    int32 Card = INDEX_NONE;
    bool bPlayer = false;
    int32 LoreNpc = INDEX_NONE;
};

struct FRiftLoreNpc
{
    FString Name;
    TArray<FString> Lines;
};

struct FRiftOverworld
{
    TArray<TArray<FRiftWorldArea>> Chapters;
    TMap<FString, FRiftStoryLine> Dialogue;
    TArray<FRiftLoreNpc> Lore;
    bool Load();
    const FRiftWorldArea& Area(int32 Chapter, int32 Room) const { return Chapters[Chapter][Chapters[Chapter].IsValidIndex(Room) ? Room : 0]; }
    const FRiftStoryLine* Line(const FString& Key) const { return Dialogue.Find(Key); }
    static FString LoreKey(int32 Npc, int32 Line) { return FString::Printf(TEXT("lore/npc%03d_%02d"), Npc, Line); }
};
