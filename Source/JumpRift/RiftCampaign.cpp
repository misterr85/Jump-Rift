#include "RiftCampaign.h"
#include "RiftRules.h"

#include "Dom/JsonObject.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#if PLATFORM_WINDOWS
#include "Windows/WindowsHWrapper.h"
#endif

namespace
{
    const TCHAR* Places[] = {
        TEXT("July City"), TEXT("Side 7"), TEXT("World Tournament Grounds"), TEXT("Hidden Leaf Village"),
        TEXT("Seireitei"), TEXT("Wano Country"), TEXT("Sacred Tree Shrine"), TEXT("Dark Tournament Island"),
        TEXT("Moon Kingdom"), TEXT("Duelist Kingdom"), TEXT("Rift Core")
    };
}

void FRiftCampaign::Load(FRiftDuel& Duel)
{
    FString Source;
    TSharedPtr<FJsonObject> Root;
    if (!FFileHelper::LoadFileToString(Source, *(FPaths::ProjectSavedDir() / TEXT("RiftCampaign.json"))) ||
        !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Source), Root) || !Root.IsValid()) return;
    FString SavedName;
    if (!Root->TryGetStringField(TEXT("name"), SavedName) || SavedName.IsEmpty()) return;
    Name = SavedName.Left(18);
    bStarted = true;
    Root->TryGetBoolField(TEXT("started"), bStarted);
    Avatar = FMath::Clamp(Root->GetIntegerField(TEXT("avatar")), 0, 5);
    Accent = FMath::Clamp(Root->GetIntegerField(TEXT("accent")), 0, 5);
    Origin = FMath::Clamp(Root->GetIntegerField(TEXT("origin")), 0, Chapters - 1);
    Chapter = FMath::Clamp(Root->GetIntegerField(TEXT("chapter")), 0, Chapters);
    Root->TryGetNumberField(TEXT("castle_floor"), CastleFloor);
    CastleFloor = FMath::Clamp(CastleFloor, 0, 11);
    Root->TryGetBoolField(TEXT("saw_credits"), bSawCredits);
    int32 MapVersion = 0;
    if (Root->TryGetNumberField(TEXT("map_version"), MapVersion) && MapVersion == 3)
    {
        Position = FVector2D(Root->GetNumberField(TEXT("x")), Root->GetNumberField(TEXT("y")));
        Root->TryGetNumberField(TEXT("room"), WorldRoom);
        WorldRoom = FMath::Max(0, WorldRoom);
        Root->TryGetBoolField(TEXT("boat"), bSailing);
    }
    const TArray<TSharedPtr<FJsonValue>>* Heard;
    if (Root->TryGetArrayField(TEXT("heard"), Heard))
        for (const auto& Entry : *Heard) HeardScenes.Add(Entry->AsString());
    const TSharedPtr<FJsonObject>* Lore;
    if (Root->TryGetObjectField(TEXT("lore_visits"), Lore))
        for (const auto& Entry : (*Lore)->Values)
            if (Entry.Key.IsNumeric())
                LoreVisits.Add(FCString::Atoi(*Entry.Key), FMath::Clamp(int32(Entry.Value->AsNumber()), 0, 10));
    const TArray<TSharedPtr<FJsonValue>>* SavedArcadeWins;
    if (Root->TryGetArrayField(TEXT("arcade_wins"), SavedArcadeWins))
        for (const auto& Entry : *SavedArcadeWins)
            if (Duel.Find(*Entry->AsString()) != INDEX_NONE) ArcadeVictories.Add(Entry->AsString());
    const TArray<TSharedPtr<FJsonValue>>* SavedWins;
    if (Root->TryGetArrayField(TEXT("wins"), SavedWins))
    {
        for (const auto& Entry : *SavedWins)
        {
            const FString Id = Entry->AsString();
            if (Duel.Cards.ContainsByPredicate([&Id](const FRiftCard& Card)
                { return (Card.Kind == ERiftKind::Character || Card.Id == TEXT("crew-03")) && Card.Id == Id; })) Victories.Add(Id);
        }
    }
    for (int32 World = 0; World < Chapter; ++World)
        for (int32 I = 0; I < Encounters; ++I)
            if (!Victories.Contains(Duel.Cards[World * Encounters + I].Id))
            {
                Chapter = World;
                Position = {};
                WorldRoom = 0;
                bSailing = false;
                break;
            }
    const TArray<TSharedPtr<FJsonValue>>* SavedChests;
    if (Root->TryGetArrayField(TEXT("chests"), SavedChests))
        for (const auto& Entry : *SavedChests)
        {
            const int32 Chest = int32(Entry->AsNumber());
            if (Chest >= 0 && Chest < Chapters * ChestsPerWorld) OpenedChests.Add(Chest);
        }
    // Empty decks are valid before starting Story. Reject malformed deck data
    // as a unit without blocking the rest of the campaign or instantiating cards.
    const TArray<TSharedPtr<FJsonValue>>* SavedDeck;
    if (Root->TryGetArrayField(TEXT("deck"), SavedDeck))
    {
        const int32 Count = SavedDeck->Num();
        bool bValid = Count == 0 || (Count >= 30 && Count <= 40);
        TArray<FString> Candidate;
        if (bValid)
        {
            for (const auto& Entry : *SavedDeck)
            {
                if (!Entry.IsValid() || Entry->Type != EJson::String || Entry->AsString().IsEmpty())
                {
                    bValid = false;
                    break;
                }
                Candidate.Add(Entry->AsString());
            }
        }
        // Market.Load below restores ranked IDs before StoryDeck validates ownership.
        if (bValid) DeckIds = MoveTemp(Candidate);
        else UE_LOG(LogTemp, Warning, TEXT("Invalid Story deck (%d entries). Campaign progress retained."), Count);
    }
    const TArray<TSharedPtr<FJsonValue>>* SavedDiscovery;
    if (Root->TryGetArrayField(TEXT("seen"), SavedDiscovery))
        for (const auto& Entry : *SavedDiscovery)
        {
            const int32 Id = int32(Entry->AsNumber());
            if (Id >= 0 && Id <= 250) Discovered.Add(Id);
        }
    bFinished = Victories.Contains(Duel.Cards[Duel.Crew[20]].Id);
    if (!bSawCredits) CastleFloor = 0;
    if (CastleFloor > 0 && Chapter == Chapters) WorldRoom = 0;
    Market.Load(Root, Duel);
    if (!Root->HasField(TEXT("credits"))) Market.AddCredits(Victories.Num() * FRiftMarket::DuelPay);
}

bool FRiftCampaign::Save() const
{
    const auto Root = MakeShared<FJsonObject>();
    Root->SetStringField(TEXT("name"), Name.IsEmpty() ? TEXT("Traveler") : Name);
    Root->SetBoolField(TEXT("started"), bStarted);
    Market.Save(Root);
    Root->SetNumberField(TEXT("avatar"), Avatar);
    Root->SetNumberField(TEXT("accent"), Accent);
    Root->SetNumberField(TEXT("origin"), Origin);
    Root->SetNumberField(TEXT("chapter"), Chapter);
    Root->SetNumberField(TEXT("x"), Position.X);
    Root->SetNumberField(TEXT("y"), Position.Y);
    Root->SetNumberField(TEXT("map_version"), 3);
    Root->SetNumberField(TEXT("room"), WorldRoom);
    Root->SetNumberField(TEXT("castle_floor"), CastleFloor);
    Root->SetBoolField(TEXT("saw_credits"), bSawCredits);
    Root->SetBoolField(TEXT("boat"), bSailing);
    TArray<TSharedPtr<FJsonValue>> Heard;
    for (const FString& Scene : HeardScenes) Heard.Add(MakeShared<FJsonValueString>(Scene));
    Root->SetArrayField(TEXT("heard"), Heard);
    const auto Lore = MakeShared<FJsonObject>();
    for (const auto& Entry : LoreVisits) Lore->SetNumberField(FString::FromInt(Entry.Key), Entry.Value);
    Root->SetObjectField(TEXT("lore_visits"), Lore);
    TArray<FString> Ordered = Victories.Array();
    Ordered.Sort();
    TArray<TSharedPtr<FJsonValue>> SavedWins;
    for (const auto& Id : Ordered) SavedWins.Add(MakeShared<FJsonValueString>(Id));
    Root->SetArrayField(TEXT("wins"), SavedWins);
    TArray<TSharedPtr<FJsonValue>> SavedArcadeWins;
    for (const FString& Id : ArcadeVictories) SavedArcadeWins.Add(MakeShared<FJsonValueString>(Id));
    Root->SetArrayField(TEXT("arcade_wins"), SavedArcadeWins);
    TArray<TSharedPtr<FJsonValue>> SavedDeck;
    for (const auto& Id : DeckIds) SavedDeck.Add(MakeShared<FJsonValueString>(Id));
    Root->SetArrayField(TEXT("deck"), SavedDeck);
    TArray<TSharedPtr<FJsonValue>> Chests;
    for (const int32 Chest : OpenedChests) Chests.Add(MakeShared<FJsonValueNumber>(Chest));
    Root->SetArrayField(TEXT("chests"), Chests);
    TArray<TSharedPtr<FJsonValue>> Seen;
    for (const int32 Id : Discovered) Seen.Add(MakeShared<FJsonValueNumber>(Id));
    Root->SetArrayField(TEXT("seen"), Seen);
    FString JSON;
    const auto Writer = TJsonWriterFactory<>::Create(&JSON);
    if (!FJsonSerializer::Serialize(Root, Writer)) return false;
    const FString Destination = FPaths::ProjectSavedDir() / TEXT("RiftCampaign.json");
    const FString Temporary = Destination + TEXT(".") + FGuid::NewGuid().ToString() + TEXT(".tmp");
    IFileManager& Files = IFileManager::Get();
    FString Verified;
    bool bReady = FFileHelper::SaveStringToFile(JSON, *Temporary, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM)
        && FFileHelper::LoadFileToString(Verified, *Temporary)
        && JSON.Equals(Verified, ESearchCase::CaseSensitive);
    if (bReady)
    {
#if PLATFORM_WINDOWS
        // Replace in the same directory. A delete-then-move can lose the last valid campaign.
        const FString From = Files.ConvertToAbsolutePathForExternalAppForWrite(*Temporary);
        const FString To = Files.ConvertToAbsolutePathForExternalAppForWrite(*Destination);
        bReady = ::MoveFileExW(*From, *To, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
#else
        bReady = Files.Move(*Destination, *Temporary, true);
#endif
    }
    if (!bReady) Files.Delete(*Temporary, false, true, true);
    return bReady;
}

void FRiftCampaign::New()
{
    Name.TrimStartAndEndInline();
    if (Name.IsEmpty()) Name = TEXT("Traveler");
    bStarted = true;
    bFinished = false;
    Chapter = 0;
    Position = {};
    WorldRoom = 0;
    CastleFloor = 0;
    bSawCredits = false;
    bSailing = false;
    HeardScenes.Reset();
    LoreVisits.Reset();
    Victories.Reset();
    DeckIds.Reset();
    OpenedChests.Reset();
    Discovered.Reset();
}

bool FRiftCampaign::Advance(const FRiftDuel& Duel)
{
    if (Chapter >= Chapters || Progress(Duel) != Encounters) return false;
    ++Chapter;
    if (Chapter == Chapters && !bSawCredits) CastleFloor = 0;
    Position = {};
    WorldRoom = 0;
    bSailing = false;
    return true;
}

int32 FRiftCampaign::Progress(const FRiftDuel& Duel) const
{
    int32 Count = 0;
    if (Chapter == Chapters)
    {
        for (int32 I = 0; I < 21; ++I) Count += Victories.Contains(Duel.Cards[Duel.Crew[I]].Id);
        return Count;
    }
    const int32 Limit = Encounters;
    for (int32 I = 0; I < Limit; ++I) Count += Victories.Contains(Duel.Cards[RivalAt(I, Duel)].Id);
    return Count;
}

int32 FRiftCampaign::RivalAt(int32 Index, const FRiftDuel& Duel) const
{
    if (Chapter < Chapters) return Chapter * Encounters + Index;
    if (CastleFloor > 0) return CastleRival(Duel);
    if (Index == 11 || Index == 12) return Duel.Crew[23 + Index - 11];
    return Index < 10 ? Duel.Crew[Index] : Duel.Boss;
}

int32 FRiftCampaign::CastleRival(const FRiftDuel& Duel) const
{
    return CastleFloor > 0 ? Duel.Crew[CastleFloor + 9] : Duel.Boss;
}

bool FRiftCampaign::CanFight(int32 Card, const FRiftDuel& Duel) const
{
    if (Chapter < Chapters) return Card >= Chapter * Encounters && Card < (Chapter + 1) * Encounters;
    if (CastleFloor > 0) return bSawCredits && Card == CastleRival(Duel);
    const int32 I = Duel.Crew.Find(Card);
    if (I == 23 || I == 24)
        return Victories.Contains(Duel.Cards[Duel.Crew[8]].Id);
    if (Card == Duel.Boss || (I >= 0 && I < 10))
    {
        if (Card == Duel.Boss && !bSawCredits)
            for (int32 Guard : {23, 24})
                if (!Victories.Contains(Duel.Cards[Duel.Crew[Guard]].Id)) return false;
        for (int32 Prior = 9; Prior > (Card == Duel.Boss ? -1 : I); --Prior)
            if (!Victories.Contains(Duel.Cards[Duel.Crew[Prior]].Id)) return false;
        return true;
    }
    return false;
}

bool FRiftCampaign::FloorCleared(const FRiftDuel& Duel) const
{
    return CastleFloor == 0 ? bSawCredits : Victories.Contains(Duel.Cards[CastleRival(Duel)].Id);
}

const TCHAR* FRiftCampaign::Place() const { return Places[Chapter]; }
