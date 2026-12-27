#include "RiftHUD.h"
#include "Algo/Count.h"
#include "HAL/FileManager.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

namespace
{
    const FLinearColor Ink = FColor(14, 16, 25), Panel = FColor(25, 28, 43);
    const FLinearColor Paper = FColor(245, 235, 218), Mist = FColor(171, 179, 201), Gold = FColor(255, 204, 112);
    const TCHAR* PartNames[] = {TEXT("Gender"), TEXT("Body"), TEXT("Outfits"), TEXT("Hair"), TEXT("Age Lines"),
        TEXT("Eyes"), TEXT("Eyebrows"), TEXT("Nose"), TEXT("Ears"), TEXT("Mouth"), TEXT("Accessories"), TEXT("Skin Tone")};
    static_assert(UE_ARRAY_COUNT(PartNames) == int32(ERiftLook::Count));
    constexpr int32 WardrobePageSize = 6;
    constexpr int32 SinglePageSize = 8;
    int32 SinglePrice(const FRiftCard& Card)
    {
        const int32 Prices[] = {550, 1100, 1600};
        return Prices[Card.Tributes()];
    }

    TArray<int32> ShopCards(const FRiftDuel& Duel, int32 Series)
    {
        TArray<int32> Cards;
        for (int32 Id = 0; Id < Duel.Cards.Num(); ++Id)
            if (Id != Duel.Boss && Duel.Cards[Id].Base == Id && Duel.Cards[Id].Series == Series) Cards.Add(Id);
        return Cards;
    }

    TArray<int32> ShopCharacterCards(const FRiftDuel& Duel, int32 Series)
    {
        TArray<int32> Cards;
        for (int32 Id = 0; Id < Duel.Cards.Num(); ++Id)
            if (Duel.Cards[Id].Series == Series && Duel.Cards[Id].Kind == ERiftKind::Character && Duel.Cards[Id].Rank == 1)
                Cards.Add(Id);
        return Cards;
    }

}

bool ARiftHUD::CommitMarket(FRiftMarket Previous)
{
    if (bStoryReview || bPadReview || bMarketReview || Campaign.Save()) return true;
    Campaign.Market = MoveTemp(Previous);
    Message(TEXT("Could not save the purchase or change. Try again."));
    return false;
}

int32 ARiftHUD::ReservedCopies(int32 Id) const
{
    const FString& CardId = Duel.Cards[Id].Id;
    const int32 InStory = int32(Algo::CountIf(Campaign.DeckIds, [&CardId](const FString& Entry) { return Entry == CardId; }));
    const int32 InArcade = int32(Algo::CountIf(UserDeck, [Id](int32 Entry) { return Entry == Id; }));
    return FMath::Max3(InStory, InArcade, CountCopies(Id));
}

bool ARiftHUD::CanFuse(int32 Id) const
{
    if (!Duel.Cards.IsValidIndex(Id) || Id >= Duel.Boss) return false;
    const FRiftCard& Card = Duel.Cards[Id];
    const int32 Spare = CardStock(Card.Base) - ReservedCopies(Card.Base);
    return Card.Rank < Card.RankLimit() && CardStock(Id) > ReservedCopies(Id) &&
        Spare >= FRiftMarket::FusionCost + (Card.Rank == 1 ? 1 : 0);
}

bool ARiftHUD::HandleMarket(const FHit& Hit)
{
    FRiftMarket& Market = Campaign.Market;
    switch (Hit.Action)
    {
        case EAction::Close:
            if (View == EView::Shop)
            {
                if (ShopCelebration) ShopCelebration = 0;
                else View = ShopReturn;
                return true;
            }
            if (View != EView::Wardrobe) return false;
            View = WardrobeReturn;
            return true;
        case EAction::ShopResident:
            if (View==EView::Shop && bResidentShop) EquipResident(Hit.A);
            return true;
        case EAction::ShopCelebrate:
            ShopCelebration = 0;
            return true;
        case EAction::Shop:
            ShopReturn = View == EView::Story ? EView::Story : EView::Options;
            View = EView::Shop;
            HintUntil = 0;
            bResidentShop = false;
            bShopModels = false;
            return true;
        case EAction::PackSeries:
            PackSeries = Hit.A;
            LastPack.Reset();
            ShopPage = 0;
            if (bShopModels)
            {
                const auto Cards = ShopCharacterCards(Duel, PackSeries);
                if (!Cards.IsEmpty()) ShopCard = Cards[0];
            }
            else if (bShopSingles)
            {
                const auto Cards = ShopCards(Duel, PackSeries);
                if (!Cards.IsEmpty()) ShopCard = Cards[0];
            }
            else ShopCard = PackSeries * 25;
            return true;
        case EAction::ShopTab:
            bResidentShop = Hit.A == 3;
            bShopModels = Hit.A == 2;
            bShopSingles = Hit.A == 1;
            if (!bResidentShop && !bShopModels && !bShopSingles && PackSeries >= Duel.Worlds.Num()) PackSeries = 0;
            ShopPage = 0;
            if (bShopModels)
            {
                const auto Cards = ShopCharacterCards(Duel, PackSeries);
                if (!Cards.IsEmpty()) ShopCard = Cards[0];
            }
            HintUntil = 0;
            return true;
        case EAction::ShopCard:
            ShopCard = Hit.A;
            return true;
        case EAction::ShopPage:
        {
            const auto Cards = bShopModels ? ShopCharacterCards(Duel, PackSeries) : ShopCards(Duel, PackSeries);
            if (Cards.IsEmpty()) return true;
            const int32 PageSize = bShopModels ? 6 : SinglePageSize;
            ShopPage = FMath::Clamp(ShopPage + Hit.A, 0, (Cards.Num() - 1) / PageSize);
            ShopCard = Cards[ShopPage * PageSize];
            return true;
        }
        case EAction::BuyCard:
        {
            if (View != EView::Shop || !bShopSingles || ShopCard < 0 || ShopCard >= Duel.Boss) return true;
            const FRiftCard& Card = Duel.Cards[ShopCard];
            const int32 Price = SinglePrice(Card);
            if (Market.Credits < Price) return true;
            FRiftMarket Previous = Market;
            Market.Credits -= Price;
            ++Market.Copies.FindOrAdd(Card.Id);
            if (CommitMarket(MoveTemp(Previous)))
            {
                Message(TEXT("Added to your Card Bank: ") + Card.Name);
                PlayFx(TEXT("chest"));
                ShopCelebration = 1;
                ShopCelebrateAt = Now;
                ShopCelebrateItem = Card.Name;
                ShopCelebrateCard = ShopCard;
                LastPack.Reset();
            }
            return true;
        }
        case EAction::BuyCharacterModel:
        {
            if (View != EView::Shop || !bShopModels || !Duel.Cards.IsValidIndex(ShopCard) ||
                Duel.Cards[ShopCard].Kind != ERiftKind::Character) return true;
            const FString& Id = Duel.Cards[ShopCard].Id;
            const bool bBungusly = Duel.Crew.IsValidIndex(20) && ShopCard == Duel.Crew[20];
            const int32 Wins = Market.CharacterWins.FindRef(Id);
            const bool bUseToken = Market.ModelTokens > 0 && !(bBungusly && Wins >= FRiftMarket::ModelUnlockWins);
            if (!Market.CharacterModels.Contains(Id) && !bUseToken && Wins < FRiftMarket::ModelUnlockWins) return true;
            const bool bOwned = Market.CharacterModels.Contains(Id);
            const int32 Price = bBungusly ? 0 : FRiftMarket::CharacterModelPrice;
            if (!bOwned && !bUseToken && Market.Credits < Price) return true;
            if (Market.EquippedCharacterModel == Id) return true;
            FRiftMarket Previous = Market;
            if (!bOwned)
            {
                Market.CharacterModels.Add(Id);
                if (bUseToken) --Market.ModelTokens;
                else Market.Credits -= Price;
            }
            Market.EquippedCharacterModel = Id;
            if (CommitMarket(MoveTemp(Previous)))
            {
                PlayFx(bOwned ? TEXT("confirm") : TEXT("chest"));
                ShopCelebration = 3;
                ShopCelebrateAt = Now;
                ShopCelebrateItem = Duel.Cards[ShopCard].Name;
                ShopCelebrateCard = ShopCard;
            }
            return true;
        }
        case EAction::BuyPack:
        {
            if (View != EView::Shop || Market.Credits < FRiftMarket::PackPrice) return true;
            FRiftMarket Previous = Market;
            auto Pack = Market.OpenPack(Duel, PackSeries, FRandomStream(FMath::Rand()));
            if (Pack.Num() == 4 && CommitMarket(MoveTemp(Previous)))
            {
                LastPack = MoveTemp(Pack);
                ShopCelebrateCard = INDEX_NONE;
                PlayFx(TEXT("chest"));
                ShopCelebration = 1;
                ShopCelebrateAt = Now;
                ShopCelebrateItem = TEXT("Four new cards added to your Card Bank");
            }
            return true;
        }
        case EAction::Wardrobe:
            WardrobeReturn = View;
            View = EView::Wardrobe;
            LookPart = ERiftLook::Outfit;
            LookOption = Market.bCustomLook ? Market.Value(LookPart) : 0;
            LookPage = 0;
            HintUntil = 0;
            return true;
        case EAction::LookPart:
            LookPart = ERiftLook(Hit.A);
            LookOption = Market.bCustomLook ? Market.Value(LookPart) : FRiftMarket::Preset(Campaign.Avatar).Value(LookPart);
            LookPage = LookOption / WardrobePageSize;
            return true;
        case EAction::LookOption:
            LookOption = Hit.A;
            return true;
        case EAction::LookPage:
            LookPage = FMath::Clamp(LookPage + Hit.A, 0, (FRiftMarket::Options(LookPart) - 1) / WardrobePageSize);
            LookOption = LookPage * WardrobePageSize;
            return true;
        case EAction::EquipLook:
        {
            if (View != EView::Wardrobe || LookOption < 0 || LookOption >= FRiftMarket::Options(LookPart)) return true;
            FRiftMarket Previous = Market;
            if (!Market.bCustomLook) Market.Look = FRiftMarket::Preset(Campaign.Avatar).Look;
            const bool bBuy = !Market.Owns(LookPart, LookOption);
            if (bBuy && Market.Credits < FRiftMarket::CosmeticPrice)
            {
                Market = MoveTemp(Previous);
                return true;
            }
            if (bBuy)
            {
                Market.Credits -= FRiftMarket::CosmeticPrice;
                Market.Wardrobe.Add(Market.WardrobeKey(LookPart, LookOption));
            }
            if (Market.Equip(LookPart, LookOption) && CommitMarket(MoveTemp(Previous)))
            {
                PlayFx(bBuy ? TEXT("chest") : TEXT("confirm"));
                if (bBuy)
                {
                    ShopCelebration = 2;
                    ShopCelebrateAt = Now;
                    ShopCelebrateItem = LookName(LookPart, LookOption);
                }
            }
            return true;
        }
        case EAction::Favorite:
        {
            if (View != EView::Deck || !Duel.Cards.IsValidIndex(Inspect) || CardStock(Inspect) <= 0) return true;
            FRiftMarket Previous = Market;
            const FString& Id = Duel.Cards[Duel.Cards[Inspect].Base].Id;
            if (!Market.Favorites.Remove(Id)) Market.Favorites.Add(Id);
            CommitMarket(MoveTemp(Previous));
            return true;
        }
        case EAction::Fusion:
        {
            if (View != EView::Deck || !CanFuse(Inspect)) return true;
            const FRiftCard Card = Duel.Cards[Inspect];
            const int32 Upgraded = Duel.RankedCard(Card.Base, Card.Rank + 1);
            FRiftMarket Previous = Market;
            Market.Copies.FindOrAdd(Card.Id)--;
            Market.Copies.FindOrAdd(Duel.Cards[Card.Base].Id) -= FRiftMarket::FusionCost;
            ++Market.Copies.FindOrAdd(Duel.Cards[Upgraded].Id);
            if (CommitMarket(MoveTemp(Previous)))
            {
                bDeckOnly = false;
                bBankOnly = true;
                Inspect = Upgraded;
                RefreshCollection();
                Page = Collection.Find(Inspect) / 10;
                Message(FString::Printf(TEXT("%s reached rank %d."), *Card.Name, Card.Rank + 1));
                PlayFx(TEXT("chest"));
            }
            return true;
        }
        default: return false;
    }
}

void ARiftHUD::DrawShop()
{
    Picture(TEXT("shop_background"), {0, 0, 1600, 900}, FLinearColor::White, false, true);
    Box({0, 0, 1600, 900}, FLinearColor(0.024, 0.021, 0.041, 0.61));
    FrontHeader(TEXT("Rift Shop"), FString::Printf(TEXT("%s CREDITS"), *FText::AsNumber(Campaign.Market.Credits).ToString()));
    Button({1241, 23, 152, 44}, ShopReturn == EView::Story ? TEXT("Back to Map") : TEXT("Options"), EAction::Close);
    Box({43, 132, 344, 683}, Panel);
    Stroke({43, 132, 344, 683}, Series(PackSeries));
    const int32 AttendantFrames = 8;
    const int32 AttendantFrame = int32(Now * 1000.0 / 170.0) % AttendantFrames;
    Picture(FString::Printf(TEXT("shop/shop_attendant_%02d"), AttendantFrame), {64, 151, 302, 194}, FLinearColor::White, false, true);
    Stroke({64, 151, 302, 194}, FColor(235, 180, 105), 2);
    Label(TEXT("Browse a Series"), 65, 361, 21, Paper);
    for (int32 I = 0; I < Duel.Worlds.Num() + (bResidentShop || bShopModels || bShopSingles ? 1 : 0); ++I)
    {
        const float Y = 393.0f + 34 * I;
        Button({64, Y, 302, 30}, I == 10 ? TEXT("The RVS Crew") : SeriesName(I), EAction::PackSeries, I, true, PackSeries == I);
        Box({66, Y + 2, 3, 26}, Series(I));
    }
    Button({64, 753, 302, 42}, TEXT("Wardrobe & Appearance"), EAction::Wardrobe);

    const FLinearColor Accent = Series(PackSeries);
    Box({418, 132, 1138, 683}, Ink);
    Picture(FString::Printf(TEXT("world%d_0"), PackSeries), {419, 133, 1136, 681}, FLinearColor(0.56, 0.56, 0.66, 0.37), false, true);
    Stroke({418, 132, 1138, 683}, Accent, 2);
    Button({861,155,145,40},TEXT("NPC Avatars"),EAction::ShopTab,3,true,bResidentShop);
    Button({1015, 155, 148, 40}, TEXT("Packs"), EAction::ShopTab, 0, true, !bResidentShop && !bShopSingles && !bShopModels);
    Button({1172, 155, 148, 40}, TEXT("Singles"), EAction::ShopTab, 1, true, bShopSingles);
    Button({1329, 155, 188, 40}, TEXT("Models"), EAction::ShopTab, 2, true, bShopModels);
    if (bResidentShop)
    {
        Label(TEXT("Resident avatars"),456,158,31,Paper);
        for (int32 N=0;N<10;++N)
        {
            const int32 Id=PackSeries*10+N;
            if (!Overworld.Lore.IsValidIndex(Id)) continue;
            const FString Key=FString::Printf(TEXT("resident-%03d"),Id);
            const bool Owned=Campaign.Market.CharacterModels.Contains(Key);
            const float X=450+214*(N%5),Y=228+276*(N/5);
            Picture(FString::Printf(TEXT("overworld/people/lore%03d"),Id),{X+22,Y,152,170},Paper);
            Fit(Overworld.Lore[Id].Name,{X,Y+176,200,34},17,Paper,1);
            Button({X,Y+215,200,37},Campaign.Market.EquippedCharacterModel==Key ? TEXT("Equipped") : Owned ? TEXT("Equip") : TEXT("1,000 credits"),
                EAction::ShopResident,Id,Campaign.Market.EquippedCharacterModel!=Key && (Owned || Campaign.Market.Credits>=FRiftMarket::ResidentAvatarPrice));
        }
        return;
    }
    if (bShopModels)
    {
        const auto Cards = ShopCharacterCards(Duel, PackSeries);
        Label((PackSeries == 10 ? FString(TEXT("The RVS Crew")) : SeriesName(PackSeries)) + TEXT(" Character Models"), 456, 158, 31, Paper);
        Label(TEXT("Win 10 matches against a character to unlock their model."), 459, 214, 16, Gold);
        for (int32 I = 0; I < 6; ++I)
        {
            const int32 Offset = ShopPage * 6 + I;
            if (!Cards.IsValidIndex(Offset)) break;
            const int32 Id = Cards[Offset];
            const FFrame Slot{459.0f + 151.0f * (I % 3), 250.0f + 194.0f * (I / 3), 139, 180};
            CardFace(Id, Slot, ShopCard == Id, false, ShopCard == Id);
            Register(Slot, EAction::ShopCard, Id);
            const int32 Wins = Campaign.Market.CharacterWins.FindRef(Duel.Cards[Id].Id);
            Label(FString::Printf(TEXT("%d / %d WINS"), FMath::Min(Wins, FRiftMarket::ModelUnlockWins), FRiftMarket::ModelUnlockWins),
                Slot.X + Slot.W / 2, Slot.Y + Slot.H + 7, 12, Wins >= FRiftMarket::ModelUnlockWins ? Gold : Mist, 1);
        }
        const int32 Pages = FMath::Max(1, (Cards.Num() + 5) / 6);
        Button({459, 664, 130, 39}, TEXT("Previous"), EAction::ShopPage, -1, ShopPage > 0);
        Label(FString::Printf(TEXT("%d / %d"), ShopPage + 1, Pages), 636, 675, 16, Paper, 1);
        Button({684, 664, 130, 39}, TEXT("Next"), EAction::ShopPage, 1, (ShopPage + 1) * 6 < Cards.Num());
        if (Duel.Cards.IsValidIndex(ShopCard) && Duel.Cards[ShopCard].Kind == ERiftKind::Character)
        {
            const FRiftCard& Card = Duel.Cards[ShopCard];
            const int32 Wins = Campaign.Market.CharacterWins.FindRef(Card.Id);
            const bool bBungusly = Duel.Crew.IsValidIndex(20) && ShopCard == Duel.Crew[20];
            const bool bOwned = Campaign.Market.CharacterModels.Contains(Card.Id);
            const bool bEquipped = Campaign.Market.EquippedCharacterModel == Card.Id;
            const bool bModelReady = Wins >= FRiftMarket::ModelUnlockWins;
            CardFace(ShopCard, {1015, 250, 204, 270}, true, false, true);
            Fit(Card.Name, {1235, 260, 272, 38}, 25, Paper);
            Label(FString::Printf(TEXT("MATCH WINS  %d / %d"), FMath::Min(Wins, FRiftMarket::ModelUnlockWins),
                FRiftMarket::ModelUnlockWins), 1235, 322, 17, bModelReady ? Gold : Mist);
            if (bBungusly)
                Paragraph(TEXT("Bungusly's model is a special reward. Win 10 matches against him to claim it for free."),
                    {1235, 354, 278, 91}, 16, Paper);
            else
                Paragraph(TEXT("Win 10 matches against this character, then spend 100 match rewards to unlock and equip their model."),
                    {1235, 354, 278, 91}, 16, Paper);
            Label(bEquipped ? TEXT("CURRENTLY EQUIPPED") : bOwned ? TEXT("OWNED  /  READY TO EQUIP") :
                Campaign.Market.ModelTokens > 0 && !(bModelReady && bBungusly) ? TEXT("UNLOCK COST  1 MODEL TOKEN") : bModelReady ? (bBungusly ? TEXT("SPECIAL MODEL  /  FREE") : TEXT("UNLOCK COST  10,000 CREDITS")) : TEXT("LOCKED  /  WIN 10 MATCHES"),
                1235, 469, 15, bEquipped || bOwned || bModelReady ? Gold : Mist);
            Button({1015, 728, 502, 51}, bEquipped ? TEXT("Equipped") : bOwned ? TEXT("Equip Model") :
                Campaign.Market.ModelTokens > 0 && !(bModelReady && bBungusly) ? TEXT("Unlock & Equip / 1 token") : bBungusly ? TEXT("Claim & Equip / Free") : TEXT("Unlock & Equip / 10,000"),
                EAction::BuyCharacterModel, 0, !bEquipped && (bOwned || Campaign.Market.ModelTokens > 0 || (bModelReady && (bBungusly || Campaign.Market.Credits >= FRiftMarket::CharacterModelPrice))), true);
        }
        Label(Now < HintUntil ? Hint : TEXT("Models replace your avatar in the creator, story scenes and overworld."),
            459, 779, 15, Mist);
        DrawShopCelebration();
        return;
    }
    if (bShopSingles)
    {
        DrawShopSingles({455, 152, 1063, 630});
        DrawShopCelebration();
        return;
    }
    Label(SeriesName(PackSeries) + TEXT(" Card Pack"), 456, 158, 34, Paper);
    Label(TEXT("1 character that costs 1–2 tributes  /  3 no-tribute cards"), 459, 214, 19, Gold);
    Label(TEXT("Each card rolls its own rank. The remaining 63% starts at rank 1."), 459, 247, 17, Mist);
    if (LastPack.Num() == 4)
    {
        for (int32 I = 0; I < LastPack.Num(); ++I)
        {
            const FFrame Slot{467.0f + I * 266, 309, 216, 295};
            CardFace(LastPack[I], Slot, I == 0);
            Label(FString::Printf(TEXT("RANK %d  /  %d TRIBUTES"), Duel.Cards[LastPack[I]].Rank, Duel.Cards[LastPack[I]].Tributes()),
                Slot.X + Slot.W / 2, 625, 15, I == 0 ? Gold : Mist, 1);
        }
    }
    else
    {
        for (int32 I = 0; I < 4; ++I)
        {
            const FFrame Slot{497.0f + I * 250, 323, 169, 252};
            CardBack(Slot, I == 0 ? Gold : Accent);
            Label(I == 0 ? TEXT("TRIBUTE") : TEXT("NO TRIBUTE"), Slot.X + Slot.W / 2, 595, 14, I == 0 ? Gold : Mist, 1);
        }
    }
    Label(TEXT("Rank odds per card"), 460, 685, 14, Gold);
    Label(TEXT("1–4   20%     /     5–9   10%     /     10–15   5%     /     16–19   1.5%     /     20   0.5%"), 460, 711, 15, Paper);
    Label(Now < HintUntil ? Hint : TEXT("Earn 100 credits for each Story or Arcade victory."), 460, 769, 16, Mist);
    Button({1210, 748, 302, 45}, TEXT("Open Pack  /  2,200"), EAction::BuyPack, 0, Campaign.Market.Credits >= FRiftMarket::PackPrice, true);
    DrawShopCelebration();
}

void ARiftHUD::DrawShopCelebration()
{
    if (ShopCelebration == 0 || Now - ShopCelebrateAt >= 3.2) { ShopCelebration = 0; return; }
    const bool bCard = ShopCelebration == 1;
    const bool bModel = ShopCelebration == 3;
    const TCHAR* Prefix = bCard ? TEXT("shop/shop_card_purchase_") : TEXT("shop/shop_merch_purchase_");
    const int32 Frame = FMath::Clamp(int32((Now - ShopCelebrateAt) * 1000.0 / 140.0), 0, 11);
    const FString Key = FString::Printf(TEXT("%s%02d"), Prefix, Frame);
    Box({0, 0, 1600, 900}, FLinearColor(0.025, 0.03, 0.05, 0.78));
    const FFrame PanelRect{350, 104, 900, 692};
    Box({PanelRect.X + 9, PanelRect.Y + 10, PanelRect.W, PanelRect.H}, FLinearColor(0, 0, 0, 0.84));
    Box(PanelRect, FColor(14, 18, 30));
    Stroke(PanelRect, bCard ? FColor(255, 195, 95) : FColor(238, 112, 167), 3);
    Box({PanelRect.X + 14, PanelRect.Y + 14, PanelRect.W - 28, PanelRect.H - 28}, FColor(25, 31, 47));
    Picture(Key, {PanelRect.X + 27, PanelRect.Y + 27, 846, 336}, FLinearColor::White, false, true);
    Box({PanelRect.X + 28, PanelRect.Y + 294, 844, 50}, FColor(11, 15, 25));
    Label(bCard ? TEXT("CARD PURCHASE COMPLETE") : bModel ? TEXT("DUELIST MODEL EQUIPPED") : TEXT("NEW LOOK UNLOCKED"), 800, 417, 23,
        bCard ? FColor(255, 213, 136) : bModel ? FColor(174, 218, 255) : FColor(255, 164, 200), 1);
    Fit(ShopCelebrateItem, {PanelRect.X + 38, PanelRect.Y + 466, PanelRect.W - 76, 27}, 17, FColor(245,235,218), 1);
    if (bCard && LastPack.Num() == 4)
    {
        for (int32 I = 0; I < LastPack.Num(); ++I)
        {
            const FFrame Reward{PanelRect.X + 130.0f + I * 162.0f, PanelRect.Y + 504, 144, 145};
            CardFace(LastPack[I], Reward, I == 0);
        }
    }
    else if (bCard && Duel.Cards.IsValidIndex(ShopCelebrateCard))
        CardFace(ShopCelebrateCard, {PanelRect.X + 388, PanelRect.Y + 504, 124, 145}, true);
    else if (bModel && Duel.Cards.IsValidIndex(ShopCelebrateCard))
        CardFace(ShopCelebrateCard, {PanelRect.X + 380, PanelRect.Y + 470, 140, 176}, true);
    Button({PanelRect.X + 338, PanelRect.Y + 654, 224, 34}, TEXT("Continue Shopping"), EAction::ShopCelebrate, 0, true, true);
    Register({0, 0, 1600, 900}, EAction::ShopCelebrate);
}

void ARiftHUD::DrawShopSingles(FFrame Area)
{
    Label(SeriesName(PackSeries) + TEXT(" Singles"), Area.X, Area.Y + 6, 34, Paper);
    Label(TEXT("Choose any rank-1 card from this series."), Area.X + 2, Area.Y + 64, 17, Mist);
    const auto Cards = ShopCards(Duel, PackSeries);
    for (int32 I = 0; I < SinglePageSize; ++I)
    {
        const int32 Offset = ShopPage * SinglePageSize + I;
        if (!Cards.IsValidIndex(Offset)) break;
        const int32 Id = Cards[Offset];
        const FFrame Slot{Area.X + 4 + 149.0f * (I % 4), Area.Y + 102 + 199.0f * (I / 4), 137, 184};
        CardFace(Id, Slot, Id == ShopCard, false, Id == ShopCard);
        Register(Slot, EAction::ShopCard, Id);
    }
    Button({Area.X + 4, 664, 130, 39}, TEXT("Previous"), EAction::ShopPage, -1, ShopPage > 0);
    Label(FString::Printf(TEXT("%d / %d"), ShopPage + 1, (Cards.Num() + SinglePageSize - 1) / SinglePageSize), Area.X + 178, 675, 16, Paper, 1);
    Button({Area.X + 218, 664, 130, 39}, TEXT("Next"), EAction::ShopPage, 1, (ShopPage + 1) * SinglePageSize < Cards.Num());
    Fit(Now < HintUntil ? Hint : TEXT("New cards go straight to your Card Bank."), {Area.X + 4, 752, 590, 26}, 17, Mist);
    const int32 Price = SinglePrice(Duel.Cards[ShopCard]);
    DrawPreview(ShopCard, {Area.X + 621, 252, 444, 391});
    Label(FString::Printf(TEXT("%d owned"), CardStock(ShopCard)), Area.X + 638, 666, 16, Gold);
    Button({Area.X + 621, 728, 444, 51}, TEXT("Buy Card  /  ") + FText::AsNumber(Price).ToString(),
        EAction::BuyCard, 0, Campaign.Market.Credits >= Price, true);
    DrawShopCelebration();
}

FString ARiftHUD::LookName(ERiftLook Part, int32 Index) const
{
    if (Part == ERiftLook::Gender) return Index == 0 ? TEXT("Male") : TEXT("Female");
    if (Part == ERiftLook::SkinTone)
    {
        const TCHAR* Names[] = {TEXT("Porcelain"), TEXT("Peach"), TEXT("Honey"), TEXT("Bronze"),
            TEXT("Umber"), TEXT("Deep Cocoa")};
        return Names[Index];
    }
    if (Part == ERiftLook::Body)
    {
        if (Index == 0) return TEXT("Kid");
        if (Index == 1) return TEXT("Average Young Adult");
        return Campaign.Market.Value(ERiftLook::Gender) == 0 ? TEXT("Tall & Buff") : TEXT("Tall & Curvy");
    }
    if (Part == ERiftLook::Outfit || Part == ERiftLook::Hair)
    {
        if (Index == 0) return Part == ERiftLook::Outfit ? TEXT("Traveler Uniform") : TEXT("Traveler Cut");
        const int32 World = (Index - 1) / 2;
        if (Part == ERiftLook::Hair) return SeriesName(World) + (Index % 2 ? TEXT(" Short") : TEXT(" Long"));
        const TCHAR* Styles[][2] = {
            {TEXT("July Gunslinger Coat"), TEXT("Sand Warden Coat")},
            {TEXT("Federation Flight Suit"), TEXT("Zeon Officer Suit")},
            {TEXT("Turtle School Gi"), TEXT("Battle Training Gi")},
            {TEXT("Leaf Field Uniform"), TEXT("Shadow Field Uniform")},
            {TEXT("Soul Reaper Robes"), TEXT("Seireitei Captain Robes")},
            {TEXT("Grand Line Captain"), TEXT("Wano Captain")},
            {TEXT("Sacred Tree Robes"), TEXT("Silver Moon Robes")},
            {TEXT("Spirit Detective Uniform"), TEXT("Dark Tournament Uniform")},
            {TEXT("Moon Guardian Uniform"), TEXT("Twilight Guardian Uniform")},
            {TEXT("Duel Academy Coat"), TEXT("Shadow Duelist Coat")}
        };
        return Styles[World][(Index - 1) % 2];
    }
    if (Part == ERiftLook::Accessory)
    {
        const TCHAR* Names[] = {TEXT("None"), TEXT("Desert Shades"), TEXT("Pilot Visor"), TEXT("Scouter"), TEXT("Leaf Headband"),
            TEXT("Spirit Earrings"), TEXT("Captain Bandana"), TEXT("Sacred Beads"), TEXT("Spirit Charm"), TEXT("Lunar Tiara"), TEXT("Duelist Pendant")};
        return Names[Index];
    }
    const TCHAR* Faces[][4] = {
        {TEXT("Smooth"), TEXT("Smile Lines"), TEXT("Brow Lines"), TEXT("Mature")},
        {TEXT("Almond"), TEXT("Round"), TEXT("Narrow"), TEXT("Winged")},
        {TEXT("Straight"), TEXT("Arch"), TEXT("Bold"), TEXT("Angled")},
        {TEXT("Soft"), TEXT("Button"), TEXT("Bridge"), TEXT("Angular")},
        {TEXT("Regular"), TEXT("Small"), TEXT("Pointed"), TEXT("Rounded")},
        {TEXT("Neutral"), TEXT("Smile"), TEXT("Full"), TEXT("Smirk")}
    };
    return Faces[int32(Part) - int32(ERiftLook::Wrinkles)][Index];
}

void ARiftHUD::DrawWardrobe()
{
    const auto& Market = Campaign.Market;
    Picture(TEXT("avatar-suite/stage"), {0, 0, 1600, 900}, FLinearColor::White, false, true);
    Box({0, 90, 1600, 810}, FLinearColor(0.016, 0.021, 0.043, 0.32));
    FrontHeader(TEXT("Avatar Customization"), FString::Printf(TEXT("%s CREDITS"), *FText::AsNumber(Market.Credits).ToString()));
    Button({1241, 23, 152, 44}, TEXT("Back"), EAction::Close);
    FRiftMarket Current = Market;
    if (!Market.bCustomLook) Current.Look = FRiftMarket::Preset(Campaign.Avatar).Look;
    FRiftMarket Preview = Current;
    const auto PreviewOption = [&](int32 Index)
    {
        Preview.Look = Current.Look;
        if (LookPart == ERiftLook::Gender) Preview.Equip(LookPart, Index);
        else Preview.Look[int32(LookPart)] = Index;
    };
    PreviewOption(LookOption);
    DrawDuelist({724, 113, 839, 676}, Preview, false, false, true);
    const FFrame Nameplate{765, 730, 757, 69};
    Box(Nameplate, FLinearColor(0.018, 0.024, 0.046, 0.94));
    Box({765, 730, 4, 69}, Gold);
    Fit(LookName(LookPart, LookOption), {786, 746, 530, 29}, 28, Paper);
    Label(Current.Value(LookPart) == LookOption ? TEXT("EQUIPPED") : TEXT("PREVIEW"), 1497, 751, 15, Gold, 2);

    const FFrame Browser{41, 119, 676, 688};
    Box(Browser, FLinearColor(0.022, 0.028, 0.050, 0.96));
    Stroke(Browser, FLinearColor(0.34, 0.39, 0.48, 0.85));
    Box({42, 120, 674, 3}, Gold);
    for (int32 I = 0; I < int32(ERiftLook::Count); ++I)
        Button({61.0f + (I % 4) * 160, 140.0f + (I / 4) * 43, 153, 35},
            PartNames[I], EAction::LookPart, I, true, I == int32(LookPart));
    Line({62, 274}, {696, 274}, FLinearColor(0.30, 0.33, 0.44, 0.74));
    Label(PartNames[int32(LookPart)], 62, 285, 24, Paper);
    for (int32 I = 0; I < WardrobePageSize; ++I)
    {
        const int32 Id = LookPage * WardrobePageSize + I;
        if (Id >= FRiftMarket::Options(LookPart)) break;
        const FFrame Tile{62.0f + (I % 3) * 214, 324.0f + (I / 3) * 154, 201, 141};
        const bool bSelected = Id == LookOption, bHover = Tile.Has(Mouse);
        Box(Tile, bSelected ? FColor(69, 49, 47) : bHover ? FColor(42, 50, 70) : FColor(31, 38, 56));
        Stroke(Tile, bSelected ? Gold : bHover ? Paper : FLinearColor(0.26, 0.30, 0.36, 1), bSelected ? 2 : 1);
        Picture(TEXT("glow"), {Tile.X + 14, Tile.Y + 8, Tile.W - 28, 93}, FLinearColor(0.55, 0.68, 1, 0.17));
        PreviewOption(Id);
        DrawWardrobeItem({Tile.X + 48, Tile.Y + 6, 105, 88}, Preview, LookPart);
        Box({Tile.X + 1, Tile.Y + 93, Tile.W - 2, 47}, FLinearColor(0.014, 0.019, 0.034, 0.94));
        Fit(LookName(LookPart, Id), {Tile.X + 9, Tile.Y + 99, 181, 20}, 17, Paper, 1);
        const bool bItemOwned = Current.Owns(LookPart, Id);
        const bool bItemEquipped = Current.Value(LookPart) == Id;
        Label(bItemEquipped ? TEXT("EQUIPPED") : bItemOwned ? TEXT("OWNED") : TEXT("1,000 CREDITS"),
            Tile.X + Tile.W / 2, Tile.Y + 119, 12.5f, bItemOwned ? Mist : Gold, 1);
        Register(Tile, EAction::LookOption, Id);
    }
    const int32 Pages = (FRiftMarket::Options(LookPart) + WardrobePageSize - 1) / WardrobePageSize;
    if (Pages > 1)
    {
        Button({62, 652, 132, 38}, TEXT("Previous"), EAction::LookPage, -1, LookPage > 0);
        Label(FString::Printf(TEXT("%d / %d"), LookPage + 1, Pages), 227, 660, 17, Mist, 1);
        Button({261, 652, 132, 38}, TEXT("Next"), EAction::LookPage, 1, LookPage + 1 < Pages);
    }
    const bool bOwned = Current.Owns(LookPart, LookOption);
    const bool bEquipped = Market.bCustomLook && Market.Value(LookPart) == LookOption;
    Label(Now < HintUntil ? Hint : bOwned ? TEXT("Available in your wardrobe.") : TEXT("Cosmetic items cost 1,000 credits."),
        62, 703, 16, Mist);
    Button({62, 738, 634, 47}, bEquipped ? TEXT("Equipped") : bOwned ? TEXT("Equip") : TEXT("Buy & Equip  /  1,000"),
        EAction::EquipLook, 0, !bEquipped && (bOwned || Market.Credits >= FRiftMarket::CosmeticPrice), true);
    DrawShopCelebration();
}

void ARiftHUD::UpdateMarketReview()
{
    if (Now < ReviewAt) return;
    ReviewAt = Now + 0.30;
    const FString Dir = FPaths::ConvertRelativePathToFull(LastScreenRequest);
    IFileManager::Get().MakeDirectory(*Dir, true);
    const auto Shot = [this,&Dir](const TCHAR* Name, EView Expected, bool bState=true)
    {
        CaptureReview(Dir / Name, Expected, bState);
    };
    const auto Act = [this](EAction Action, int32 Index = 0) { Click({{}, Action, Index, 0}); };
    auto& Market = Campaign.Market;
    bool bPass = true;
    if (ReviewStep == 0 && FParse::Param(FCommandLine::Get(), TEXT("RiftTokenReview")))
    {
        Campaign = FRiftCampaign{};
        ReviewStep = 9;
    }
    switch (ReviewStep++)
    {
        case 0:
            Campaign = FRiftCampaign{};
            UserDeck.Reset();
            Draft = StarterForPlayer(17);
            Start(false);
            Duel.Winner = 0;
            break;
        case 1:
            bPass = Market.Credits == FRiftMarket::DuelPay;
            Market.AddCredits(4100);
            Act(EAction::Shop);
            Act(EAction::PackSeries, 3);
            Act(EAction::BuyPack);
            break;
        case 2:
            bPass = LastPack.Num() == 4 && Market.Credits == 2000 && Campaign.Victories.IsEmpty();
            Shot(TEXT("01-series-pack.png"), EView::Shop, bPass && !bShopSingles && !bShopModels);
            break;
        case 3:
            Act(EAction::Wardrobe);
            Act(EAction::LookPart, int32(ERiftLook::Gender));
            Act(EAction::LookOption, 1);
            Act(EAction::EquipLook);
            Act(EAction::LookPart, int32(ERiftLook::Body));
            Act(EAction::LookOption, 2);
            Act(EAction::EquipLook);
            Act(EAction::LookPart, int32(ERiftLook::Outfit));
            Act(EAction::LookOption, 9);
            Act(EAction::EquipLook);
            Act(EAction::LookPart, int32(ERiftLook::Hair));
            Act(EAction::LookOption, 10);
            Act(EAction::EquipLook);
            LookPage = LookOption / WardrobePageSize;
            break;
        case 4:
            bPass = Market.Credits == 0 && Market.bCustomLook && Market.Value(ERiftLook::Gender) == 1 &&
                Market.Value(ERiftLook::Body) == 2 && Market.Owns(ERiftLook::Outfit, 9) && Market.Owns(ERiftLook::Hair, 10);
            Act(EAction::ShopCelebrate);
            Shot(TEXT("02-wardrobe.png"), EView::Wardrobe, bPass);
            break;
        case 5:
            Act(EAction::OptionsDeck);
            Inspect = Duel.Find(TEXT("00-c10"));
            Market.Copies.Add(Duel.Cards[Inspect].Id, 11);
            bPass = CanFuse(Inspect);
            Act(EAction::Fusion);
            break;
        case 6:
            bPass = Duel.Cards[Inspect].Rank == 2 && CardStock(Inspect) == 1 && CardStock(Duel.Cards[Inspect].Base) == 0 &&
                Duel.Cards[Inspect].Atk == Duel.Cards[Duel.Cards[Inspect].Base].Atk + 200 &&
                Duel.Cards[Inspect].Def == Duel.Cards[Duel.Cards[Inspect].Base].Def + 200;
            Shot(TEXT("03-rank-up.png"), EView::Deck, bPass && bBankOnly);
            break;
        case 7:
            Market.AddCredits(1600);
            Act(EAction::Shop);
            Act(EAction::ShopTab, 1);
            Act(EAction::PackSeries, 2);
            Act(EAction::BuyCard);
            break;
        case 8:
            bPass = Market.Credits == 0 && CardStock(50) == 1 && Campaign.Victories.IsEmpty();
            Shot(TEXT("04-singles.png"), EView::Shop, bPass && bShopSingles);
            break;
        case 9:
            HandleFront({{}, EAction::Cheats, 0, 0});
            for (int32 Use = 0; Use < 2; ++Use)
            {
                CheatCode = TEXT("DRIP");
                HandleFront({{}, EAction::SubmitCode, 0, 0});
            }
            bPass = Market.ModelTokens == 2;
            View = EView::Shop;
            bShopModels = true;
            ShopCard = Duel.Find(TEXT("00-c00"));
            Act(EAction::BuyCharacterModel);
            Act(EAction::BuyCharacterModel);
            bPass = bPass && Market.ModelTokens == 1 && Market.CharacterModels.Contains(TEXT("00-c00"));
            break;
        default:
            UE_LOG(LogTemp, Display, TEXT("RIFT_MARKET_REVIEW: PASS"));
            FPlatformMisc::RequestExitWithStatus(false, 0);
            return;
    }
    if (!bPass)
    {
        UE_LOG(LogTemp, Error, TEXT("RIFT_MARKET_REVIEW: failed at step %d"), ReviewStep - 1);
        FPlatformMisc::RequestExitWithStatus(false, 1);
    }
}

void ARiftHUD::UpdateAvatarReview()
{
    if (Now < ReviewAt) return;
    ReviewAt = Now + 0.65;
    const FString Dir = FPaths::ConvertRelativePathToFull(LastScreenRequest);
    IFileManager::Get().MakeDirectory(*Dir, true);
    auto& Market = Campaign.Market;
    const auto Shot = [this,&Dir](const TCHAR* Name, EView Expected, bool bState=true)
    {
        CaptureReview(Dir / Name, Expected, bState);
    };
    const auto Select = [this](ERiftLook Part, int32 Option)
    {
        LookPart = Part;
        LookOption = Option;
        LookPage = Option / WardrobePageSize;
    };
    switch (ReviewStep++)
    {
        case 0:
            Campaign = FRiftCampaign{};
            Campaign.Name = TEXT("Rin");
            Market.Credits = 2700;
            View = EView::Creator;
            Shot(TEXT("01-creator.png"), EView::Creator);
            break;
        case 1:
            View = EView::Wardrobe;
            Select(ERiftLook::Outfit, 1);
            Shot(TEXT("02-male-outfits.png"), EView::Wardrobe, LookPart==ERiftLook::Outfit && LookOption==1);
            break;
        case 2:
            Select(ERiftLook::SkinTone, 5);
            Click({{}, EAction::EquipLook, 0, 0});
            Shot(TEXT("03-male-dark.png"), EView::Wardrobe, LookPart==ERiftLook::SkinTone && LookOption==5);
            break;
        case 3:
            Market.Equip(ERiftLook::Gender, 1);
            Select(ERiftLook::Outfit, 1);
            Shot(TEXT("04-female-outfits.png"), EView::Wardrobe, LookPart==ERiftLook::Outfit && LookOption==1);
            break;
        case 4:
            Select(ERiftLook::Hair, 10);
            Shot(TEXT("05-female-hair.png"), EView::Wardrobe, LookPart==ERiftLook::Hair && LookOption==10);
            break;
        case 5:
            Select(ERiftLook::Accessory, 1);
            Shot(TEXT("06-glasses.png"), EView::Wardrobe, LookPart==ERiftLook::Accessory && LookOption==1);
            break;
        case 6:
            Select(ERiftLook::Accessory, 6);
            Shot(TEXT("07-bandana.png"), EView::Wardrobe, LookPart==ERiftLook::Accessory && LookOption==6);
            break;
        case 7:
            Select(ERiftLook::Accessory, 8);
            Shot(TEXT("08-choker.png"), EView::Wardrobe, LookPart==ERiftLook::Accessory && LookOption==8);
            break;
        case 8:
            Select(ERiftLook::SkinTone, 0);
            Shot(TEXT("09-female-light.png"), EView::Wardrobe, LookPart==ERiftLook::SkinTone && LookOption==0);
            break;
        case 9:
            Market.Wardrobe.Add(Market.WardrobeKey(ERiftLook::Outfit, 2));
            Market.Wardrobe.Add(Market.WardrobeKey(ERiftLook::Accessory, 1));
            Market.Equip(ERiftLook::Outfit, 2);
            Market.Equip(ERiftLook::Accessory, 1);
            Campaign.New();
            ReturnStory();
            BriefStory(true);
            Shot(TEXT("10-meryl-dialogue.png"), EView::Story, StoryLines.IsValidIndex(StoryLine));
            break;
        case 10:
            Click({{}, EAction::DialogueNext, 0, 0});
            Shot(TEXT("11-player-dialogue.png"), EView::Story, StoryLine==1 && StoryLines.IsValidIndex(StoryLine));
            break;
        case 11:
            BeginRival(0);
            Shot(TEXT("12-vash-dialogue.png"), EView::Story, DialogRival==0 && StoryLines.IsValidIndex(StoryLine));
            break;
        case 12:
            CloseStoryDialogue();
            AddStoryLine(TEXT("scene_10_boss_open"), Duel.Boss);
            PlayStoryLine();
            Shot(TEXT("13-rvs-dialogue.png"), EView::Story, StoryLines.IsValidIndex(StoryLine));
            break;
        case 13:
            CloseStoryDialogue();
            AddStoryLine(TEXT("crew-05_before"), Duel.Crew[4]);
            PlayStoryLine();
            Shot(TEXT("14-twins-dialogue.png"), EView::Story, StoryLines.IsValidIndex(StoryLine));
            break;
        default:
            UE_LOG(LogTemp, Display, TEXT("RIFT_AVATAR_REVIEW: PASS"));
            FPlatformMisc::RequestExitWithStatus(false, 0);
            break;
    }
}

void ARiftHUD::EquipResident(int32 Npc)
{
    if (!Overworld.Lore.IsValidIndex(Npc)) return;
    auto& Market = Campaign.Market;
    const FString Id = FString::Printf(TEXT("resident-%03d"),Npc);
    FRiftMarket Previous = Market;
    if (!Market.CharacterModels.Contains(Id))
    {
        if (Market.Credits < FRiftMarket::ResidentAvatarPrice) return;
        Market.Credits -= FRiftMarket::ResidentAvatarPrice;
        Market.CharacterModels.Add(Id);
    }
    Market.EquippedCharacterModel=Id;
    CommitMarket(MoveTemp(Previous));
}
