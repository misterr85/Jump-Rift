#include "RiftOverworld.h"

#include "Dom/JsonObject.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace
{
    TSharedPtr<FJsonObject> ReadStoryFile(const TCHAR* Filename)
    {
        TSharedPtr<FJsonObject> Root;
        FString Json;
        if (FFileHelper::LoadFileToString(Json, *(FPaths::ProjectContentDir() / TEXT("Duel") / Filename)))
            FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Json), Root);
        return Root;
    }

    FIntPoint Cell(FVector2D At) { return FIntPoint(int32(FMath::FloorToInt(At.X)), int32(FMath::FloorToInt(At.Y))); }
}

bool FRiftWorldArea::Passes(FVector2D At, bool bSailing) const
{
    const FIntPoint Tile = Cell(At);
    return Grid.IsValidIndex(Tile.Y) && Tile.X >= 0 && Tile.X < Width() && Grid[Tile.Y][Tile.X] == (bSailing ? TEXT('~') : TEXT('.'));
}

bool FRiftWorldArea::Fits(FVector2D At, bool bSailing) const
{
    if (!bSailing) return Passes(At, false);
    constexpr double R = 0.19;
    return Passes(At + FVector2D(-R, -R), bSailing) && Passes(At + FVector2D(R, -R), bSailing) &&
        Passes(At + FVector2D(-R, R), bSailing) && Passes(At + FVector2D(R, R), bSailing);
}

FVector2D FRiftWorldArea::Spawn() const
{
    for (const FRiftWorldNode& Node : Nodes) if (Node.Kind == ERiftWorldNode::Spawn) return Node.At;
    return {3.5, 5.5};
}

TArray<FVector2D> FRiftWorldArea::Path(FVector2D Start, FVector2D Goal, bool bSailing) const
{
    if (!Passes(Start, bSailing) || !Passes(Goal, bSailing)) return {};
    const int32 W = Width();
    const FIntPoint Begin = Cell(Start), End = Cell(Goal);
    const int32 From = Begin.Y * W + Begin.X, To = End.Y * W + End.X;
    TArray<int32> Pending{From}, Prior;
    Prior.Init(INDEX_NONE, W * Height());
    Prior[From] = From;
    const FIntPoint Directions[] = {{1,0}, {-1,0}, {0,1}, {0,-1}};
    for (int32 I = 0; I < Pending.Num() && Prior[To] == INDEX_NONE; ++I)
    {
        const int32 Current = Pending[I];
        const FIntPoint P(Current % W, Current / W);
        for (FIntPoint Dir : Directions)
        {
            const FIntPoint Next = P + Dir;
            if (!Passes(FVector2D(Next), bSailing)) continue;
            const int32 Id = Next.Y * W + Next.X;
            if (Prior[Id] != INDEX_NONE) continue;
            Prior[Id] = Current;
            Pending.Add(Id);
        }
    }
    if (Prior[To] == INDEX_NONE) return {};
    TArray<FVector2D> Reverse{Goal};
    for (int32 Id = To; Id != From; Id = Prior[Id])
        Reverse.Add(FVector2D(Id % W + 0.5, Id / W + 0.5));
    Reverse.Add(FVector2D(Begin.X + 0.5, Begin.Y + 0.5));
    return Reverse;
}

bool FRiftOverworld::Load()
{
    const auto Worlds = ReadStoryFile(TEXT("StoryBuildings.json"));
    const auto Lines = ReadStoryFile(TEXT("StoryDialogue.json"));
    const auto Population = ReadStoryFile(TEXT("StoryPopulation.json"));
    if (!Worlds || !Lines || !Population) return false;
    const TMap<FString, ERiftWorldNode> Kinds{
        {TEXT("spawn"), ERiftWorldNode::Spawn}, {TEXT("rival"), ERiftWorldNode::Rival},
        {TEXT("chest"), ERiftWorldNode::Chest}, {TEXT("door"), ERiftWorldNode::Door},
        {TEXT("exit"), ERiftWorldNode::Exit}, {TEXT("dock"), ERiftWorldNode::Dock},
        {TEXT("gate"), ERiftWorldNode::Gate}, {TEXT("signal"), ERiftWorldNode::Signal}, {TEXT("console"), ERiftWorldNode::Console},
        {TEXT("lift"), ERiftWorldNode::Lift}
    };
    for (const auto& World : Worlds->GetArrayField(TEXT("worlds")))
    {
        TArray<FRiftWorldArea>& Areas = Chapters.AddDefaulted_GetRef();
        for (const auto& Item : World->AsObject()->GetArrayField(TEXT("areas")))
        {
            const auto Map = Item->AsObject();
            auto& Area = Areas.AddDefaulted_GetRef();
            Area.Name = Map->GetStringField(TEXT("name"));
            Area.Image = Map->GetStringField(TEXT("image"));
            const TArray<TSharedPtr<FJsonValue>>* Props;
            if (Map->TryGetArrayField(TEXT("foreground"),Props))
                for (const auto& Value : *Props)
                {
                    const auto& Rect = Value->AsArray();
                    if (Rect.Num()!=4) return false;
                    Area.Foreground.Emplace(Rect[0]->AsNumber(),Rect[1]->AsNumber(),Rect[2]->AsNumber(),Rect[3]->AsNumber());
                }
            for (const auto& Row : Map->GetArrayField(TEXT("grid"))) Area.Grid.Add(Row->AsString());
            if (Area.Width() < 1 || Area.Height() < 1) return false;
            for (const FString& Row : Area.Grid) if (Row.Len() != Area.Width()) return false;
            for (const auto& Element : Map->GetArrayField(TEXT("nodes")))
            {
                const auto Node = Element->AsObject();
                const ERiftWorldNode* Kind = Kinds.Find(Node->GetStringField(TEXT("kind")));
                if (!Kind) return false;
                auto& Point = Area.Nodes.AddDefaulted_GetRef();
                Point.Kind = *Kind;
                Point.Id = Node->GetIntegerField(TEXT("id"));
                Point.At = FVector2D(Node->GetNumberField(TEXT("x")), Node->GetNumberField(TEXT("y")));
                Node->TryGetNumberField(TEXT("target"), Point.Target);
                Node->TryGetNumberField(TEXT("side"), Point.Side);
                Node->TryGetStringField(TEXT("label"), Point.Label);
                if (!Area.Passes(Point.At, false)) return false;
            }
            for (const auto& Value : Map->GetArrayField(TEXT("labels")))
            {
                const auto& Entry = Value->AsArray();
                if (Entry.Num() != 3) return false;
                Area.Labels.Add({{Entry[0]->AsNumber(), Entry[1]->AsNumber()}, Entry[2]->AsString()});
            }
            for (const auto& Value : Map->GetArrayField(TEXT("fx")))
            {
                const auto& Entry = Value->AsArray();
                if (Entry.Num() < 2) return false;
                Area.Lights.Add(FVector2D(Entry[0]->AsNumber(), Entry[1]->AsNumber()) / 16);
            }
        }
        if (Areas.Num() < (Chapters.Num() == 11 ? 16 : 8)) return false;
        for (const FRiftWorldArea& Area : Areas)
            for (const FRiftWorldNode& Node : Area.Nodes)
                if (Node.Kind == ERiftWorldNode::Door && !Areas.IsValidIndex(Node.Target)) return false;
    }
    const TArray<TSharedPtr<FJsonValue>>* Residents;
    const TArray<TSharedPtr<FJsonValue>>* Shops;
    const TArray<TSharedPtr<FJsonValue>>* Patrols;
    if (!Population->TryGetArrayField(TEXT("npcs"), Residents) || Residents->Num() != 110 ||
        !Population->TryGetArrayField(TEXT("shops"), Shops) || Shops->Num() != Chapters.Num() ||
        !Population->TryGetArrayField(TEXT("patrols"), Patrols)) return false;
    const auto FindArea = [this](const TSharedPtr<FJsonObject>& Item) -> FRiftWorldArea*
    {
        const int32 World = Item->GetIntegerField(TEXT("world"));
        const int32 Room = Item->GetIntegerField(TEXT("room"));
        return Chapters.IsValidIndex(World) && Chapters[World].IsValidIndex(Room) ? &Chapters[World][Room] : nullptr;
    };
    const auto ReadPoint = [](const TSharedPtr<FJsonObject>& Item)
    {
        return FVector2D(Item->GetNumberField(TEXT("x")), Item->GetNumberField(TEXT("y")));
    };
    for (const auto& Value : *Residents)
    {
        const auto Item = Value->AsObject();
        FRiftWorldArea* Area = FindArea(Item);
        const FVector2D At = ReadPoint(Item);
        const auto& Script = Item->GetArrayField(TEXT("lines"));
        if (!Area || !Area->Fits(At, false) || Script.Num() != 10) return false;
        const int32 Id = Lore.Num();
        auto& Npc = Lore.AddDefaulted_GetRef();
        Npc.Name = Item->GetStringField(TEXT("name"));
        for (const auto& Line : Script) Npc.Lines.Add(Line->AsString());
        auto& Walker = Area->Nodes.Add_GetRef({ERiftWorldNode::Lore, Id, 0, 0, At, Npc.Name});
        for (FVector2D Dir : {FVector2D(1,0), FVector2D(-1,0), FVector2D(0,1), FVector2D(0,-1)})
        {
            for (int32 Step = 1; Step <= 4 && Area->Fits(At + Dir*Step,false); ++Step)
                Walker.PatrolEnd = At + Dir*Step;
            if (!Walker.PatrolEnd.IsNearlyZero()) break;
        }
    }
    for (const auto& Value : *Shops)
    {
        const auto Item = Value->AsObject();
        FRiftWorldArea* Area = FindArea(Item);
        const FVector2D At = ReadPoint(Item);
        if (!Area || !Area->Fits(At, false)) return false;
        Area->Nodes.Add({ERiftWorldNode::Shop, 0, 0, 0, At, TEXT("Rift Shop")});
    }
    for (const auto& Value : *Patrols)
    {
        const auto Item = Value->AsObject();
        FRiftWorldArea* Area = FindArea(Item);
        const int32 Id = Item->GetIntegerField(TEXT("rival"));
        const FVector2D End = ReadPoint(Item);
        if (!Area) return false;
        FRiftWorldNode* Node = Area->Nodes.FindByPredicate([Id](const FRiftWorldNode& Point)
        {
            return Point.Kind == ERiftWorldNode::Rival && Point.Id == Id;
        });
        if (!Node || !Area->Fits(End, false)) return false;
        // Featured opponents stand at their encounter locations.
    }
    for (const auto& Entry : Lines->GetObjectField(TEXT("rivals"))->Values)
    {
        const auto Rival = Entry.Value->AsObject();
        for (const TCHAR* Moment : {TEXT("before"), TEXT("won")})
        {
            const FString Key = Entry.Key + TEXT("_") + Moment;
            Dialogue.Add(Key, {Rival->GetStringField(TEXT("name")), Rival->GetStringField(Moment), Key});
        }
    }
    for (const auto& Entry : Lines->GetObjectField(TEXT("scenes"))->Values)
    {
        const auto Scene = Entry.Value->AsObject();
        Dialogue.Add(Entry.Key, {Scene->GetStringField(TEXT("speaker")), Scene->GetStringField(TEXT("text")), Entry.Key});
    }
    const auto Finale = ReadStoryFile(TEXT("Finale.json"));
    if (!Finale || Chapters.Num() != 11 || Dialogue.Num() != 528) return false;
    for (const auto& Entry : Finale->GetArrayField(TEXT("crew")))
    {
        const auto Item = Entry->AsObject();
        for (const TCHAR* Moment : {TEXT("before"), TEXT("won")})
        {
            FString Text;
            if (!Item->TryGetStringField(Moment, Text)) continue;
            const FString Key = Item->GetStringField(TEXT("id")) + TEXT("_") + Moment;
            Dialogue.Add(Key, {Item->GetStringField(TEXT("name")), Text, Key});
        }
    }
    return true;
}
