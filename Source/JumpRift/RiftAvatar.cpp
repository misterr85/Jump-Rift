#include "RiftHUD.h"

#include "CanvasItem.h"
#include "Engine/Canvas.h"

namespace
{
    FString OutfitArt(int32 Gender, int32 Index)
    {
        return FString::Printf(TEXT("avatar-suite/outfit%d_%d_%d"), Gender, Index / 6, Index % 6);
    }

    FString AccessoryArt(int32 Index)
    {
        return FString::Printf(TEXT("avatar-suite/access%d_%d"), Index <= 6 ? 1 : 2, Index <= 6 ? Index - 1 : Index - 7);
    }

    FString HairArt(int32 Index)
    {
        const int32 Set = (Index - 1) / 2;
        return FString::Printf(TEXT("avatar-suite/hair%d_%d"), (Set < 6 ? 1 : 3) + (Index % 2 == 0), Set % 6);
    }
}

void ARiftHUD::DrawWardrobeItem(FFrame Frame, const FRiftMarket& Look, ERiftLook Part)
{
    const int32 Index = Look.Value(Part);
    FString Key;
    if (Part == ERiftLook::Outfit) Key = OutfitArt(Look.Value(ERiftLook::Gender), Index);
    else if (Part == ERiftLook::Hair && Index) Key = HairArt(Index);
    else if (Part == ERiftLook::Accessory && Index) Key = AccessoryArt(Index);
    if (UTexture2D* Item = Key.IsEmpty() ? nullptr : Texture(Key))
    {
        const float FitScale = FMath::Min(Frame.W / Item->GetSizeX(), Frame.H / Item->GetSizeY());
        const float W = FitScale * Item->GetSizeX(), H = FitScale * Item->GetSizeY();
        Picture(Key, {Frame.X + (Frame.W - W) / 2, Frame.Y + (Frame.H - H) / 2, W, H});
        return;
    }
    DrawDuelist(Frame, Look, true);
}

void ARiftHUD::DrawDuelist(FFrame Frame, const FRiftMarket& Look, bool bHeadshot, bool bSilhouette, bool bWaist)
{
    const int32 Gender = Look.Value(ERiftLook::Gender), Body = Look.Value(ERiftLook::Body);
    const int32 Outfit = Look.Value(ERiftLook::Outfit), Hair = Look.Value(ERiftLook::Hair);
    const int32 Tone = Look.Value(ERiftLook::SkinTone);
    const bool bFemale = Gender != 0;
    const float BodyScale = Body == 0 ? 0.88f : 1.0f, WidthScale = Body == 0 ? 0.94f : Body == 2 ? 1.08f : 1.0f;
    const float Zoom = bHeadshot ? Frame.H / 330.f :
        FMath::Min(Frame.W / 635.f, Frame.H / (bWaist ? 718.f : 838.f)) * BodyScale;
    const float ZoomX = Zoom * WidthScale;
    const float X = Frame.X + Frame.W / 2 - 305 * ZoomX;
    const float Y = bHeadshot ? Frame.Y + 5 * Zoom :
        Frame.Y + Frame.H * (1 - BodyScale) * 0.60f + Zoom * 24;
    const auto Piece = [&](const FString& Key, FFrame Local, float Opacity = 1.0f,
        float CropTop = -1000.0f, float CropBottom = 887.0f)
    {
        UTexture2D* Tex = Texture(Key);
        if (!Tex || !Tex->GetResource()) return;
        FFrame R{X + Local.X * ZoomX, Y + Local.Y * Zoom, Local.W * ZoomX, Local.H * Zoom};
        const float X0 = FMath::Max(R.X, Frame.X);
        const float Y0 = FMath::Max3(R.Y, Frame.Y, Y + CropTop * Zoom);
        const float X1 = FMath::Min(R.X + R.W, Frame.X + Frame.W);
        if (bWaist && !bHeadshot) CropBottom = FMath::Min(CropBottom, 395.f);
        const float Y1 = CropBottom < 887.0f ? FMath::Min3(R.Y + R.H, Frame.Y + Frame.H, Y + CropBottom * Zoom) :
            FMath::Min(R.Y + R.H, Frame.Y + Frame.H);
        if (X1 <= X0 || Y1 <= Y0) return;
        FCanvasTileItem Item(Origin + FVector2D(X0, Y0) * Scale, Tex->GetResource(),
            FVector2D(X1 - X0, Y1 - Y0) * Scale,
            FVector2D((X0 - R.X) / R.W, (Y0 - R.Y) / R.H),
            FVector2D((X1 - R.X) / R.W, (Y1 - R.Y) / R.H),
            bSilhouette ? FLinearColor(0, 0, 0, Opacity * 0.78f) : FLinearColor(1, 1, 1, Opacity));
        Item.BlendMode = SE_BLEND_Translucent;
        Canvas->DrawItem(Item);
    };

    // Registered overlays use the same uncropped canvas as the underlying model.
    const auto RegisteredKey = [Gender](const TCHAR* Part, int32 Index)
    {
        return FString::Printf(TEXT("avatar-suite/registered/%d/%s%d"), Gender, Part, Index);
    };
    const FFrame ModelCanvas{0, 0, 610, 887};
    const auto TonedKey = [Gender, Tone](const TCHAR* Part, int32 Index)
    {
        return FString::Printf(TEXT("avatar-suite/posed/%d/%s%d_%d"), Gender, Part, Index, Tone);
    };
    const FString DressedBody = TonedKey(TEXT("outfit"), Outfit);
    const FString RegisteredOutfit = RegisteredKey(TEXT("outfit"), Outfit);
    const bool bRegisteredOutfit = Outfit != 0 && Texture(RegisteredOutfit);
    const bool bFitted = Outfit == 0;
    const TCHAR* Base = bFitted ? (Hair ? TEXT("fitted-bald") : TEXT("fitted")) :
        (Hair ? TEXT("bald") : TEXT("model"));
    const FString BaseKey = FString::Printf(TEXT("avatar-suite/%s%d_%d"), Base, Gender, Tone);
    const FString Head = TonedKey(TEXT("head"), Hair);
    const bool bDressed = Texture(DressedBody) != nullptr;
    const bool bCompleteHead = bDressed && Texture(Head);
    if (bDressed)
    {
        const float NeckSeam = bFemale ? 274.0f : 253.0f;
        Piece(DressedBody, ModelCanvas, 1.0f, bCompleteHead ? NeckSeam : 0.0f);
        if (bCompleteHead) Piece(Head, ModelCanvas);
    }
    else
    {
        Piece(BaseKey, ModelCanvas);
        if (bRegisteredOutfit)
            Piece(RegisteredOutfit, ModelCanvas);
        else if (!bFitted)
        {
            const float GarmentTop = bFemale ? 272.f : 254.f;
            const float GarmentWidth = bFemale ? 341.f : 382.f;
            Piece(OutfitArt(Gender, Outfit), {309 - GarmentWidth / 2, GarmentTop, GarmentWidth, 483.f});
        }
    }

    const int32 Age = Look.Value(ERiftLook::Wrinkles);
    const int32 Eye = Look.Value(ERiftLook::Eyes);
    const int32 Brow = Look.Value(ERiftLook::Brows);
    const int32 Nose = Look.Value(ERiftLook::Nose);
    const int32 Ear = Look.Value(ERiftLook::Ears);
    const int32 Mouth = Look.Value(ERiftLook::Mouth);
    const FLinearColor Shade = FMath::Lerp(FLinearColor(FRiftMarket::SkinColor(Tone)), FLinearColor(FColor(49, 27, 42)), 0.57f);
    const FLinearColor Ink(FColor(37, 28, 42));
    const auto Detail = [&](float AX, float AY, float BX, float BY, FLinearColor Color, float Thick = 2)
    {
        if (bSilhouette) return;
        const float FaceOffset = bFemale ? 17.f : 0.f;
        const FVector2D A(X + AX * ZoomX, Y + (AY + FaceOffset) * Zoom);
        const FVector2D B(X + BX * ZoomX, Y + (BY + FaceOffset) * Zoom);
        if (Frame.Has(A) && Frame.Has(B)) Line(A, B, Color, Thick * Zoom);
    };
    if (Age == 1 || Age == 3)
    {
        Detail(307, 208, 301, 218, Shade);
        Detail(301, 218, 301, 223, Shade);
    }
    if (Age >= 2)
    {
        Detail(303, 122, 326, 120, Shade);
        Detail(326, 120, 345, 122, Shade);
    }
    if (Eye)
    {
        Detail(Eye == 1 ? 281.f : 278.f, Eye == 2 ? 157.f : 149.f, 294, 154, Ink, Eye == 3 ? 5 : 3);
        Detail(371, 152, Eye == 3 ? 385.f : 378.f, 149, Ink, Eye == 3 ? 5 : 3);
    }
    if (Brow)
    {
        Detail(282, 138, 308, Brow == 1 ? 136.f : 141.f, Ink, Brow == 2 ? 5 : 2.5f);
        Detail(354, 145, 374, Brow == 3 ? 134.f : 137.f, Ink, Brow == 2 ? 5 : 2.5f);
    }
    if (Nose) Detail(347, Nose == 2 ? 185.f : 193.f, Nose == 3 ? 341.f : 345.f, 201, Shade, 2.5f);
    if (Ear) Detail(239, Ear == 2 ? 161.f : 170.f, 249, Ear == 3 ? 180.f : 176.f, Shade, 3);
    if (Mouth)
    {
        Detail(313, Mouth == 1 ? 211.f : 216.f, 329, 220, Shade, Mouth == 2 ? 4.5f : 2.5f);
        Detail(329, 220, 347, Mouth == 3 ? 211.f : 216.f, Shade, 2.5f);
    }

    const int32 Accessory = Look.Value(ERiftLook::Accessory);
    const FString RegisteredAccessory = RegisteredKey(TEXT("accessory"), Accessory);
    const FString TonedAccessory = TonedKey(TEXT("accessory"), Accessory);
    const bool bTonedAccessory = Accessory && Texture(TonedAccessory);
    const bool bRegisteredAccessory = Accessory && Texture(RegisteredAccessory);
    const bool bUnderHair = !bCompleteHead && (bTonedAccessory || bRegisteredAccessory) && Accessory != 9;
    if (bUnderHair)
        Piece(bTonedAccessory ? TonedAccessory : RegisteredAccessory, ModelCanvas);

    const int32 RenderHair = bDressed && Hair == 0 ? 1 : Hair;
    const FString RegisteredHair = RegisteredKey(TEXT("hair"), RenderHair);
    if (!bCompleteHead && Hair && Texture(RegisteredHair))
        Piece(RegisteredHair, ModelCanvas);
    else if (!bCompleteHead && RenderHair)
    {
        // Align the opening and fringe to the base model's eyes, independently of hair length.
        const float Left[] = {175, 176, 176, 173, 179, 186, 176, 164, 184, 173,
            183, 176, 180, 168, 176, 153, 181, 171, 179, 176};
        const float Top[] = {-22, 24, -22, -8, 0, 14, -20, 2, -12, 5,
            0, 4, -20, 6, -20, 11, -17, 0, -6, 2};
        const float Width[] = {265, 274, 261, 275, 265, 290, 277, 293, 263, 285,
            248, 258, 268, 271, 275, 291, 260, 277, 260, 267};
        const float Height[] = {222, 275, 205, 306, 219, 265, 202, 334, 205, 334,
            207, 322, 212, 331, 210, 323, 205, 336, 211, 330};
        const int32 I = RenderHair - 1;
        Piece(HairArt(RenderHair), {Left[I] - (bFemale ? 5 : 0), Top[I] + (bFemale ? 13 : 0), Width[I], Height[I]});
    }
    if (!bUnderHair && (bTonedAccessory || bRegisteredAccessory))
        Piece(bTonedAccessory ? TonedAccessory : RegisteredAccessory, ModelCanvas);
    else if (Accessory && !bUnderHair)
    {
        const FFrame Placements[] = {
            {252, 141, 139, 48}, {247, 140, 146, 53}, {233, 144, 108, 43},
            {230, 100, 165, 45}, {224, 184, 167, 58}, {207, 91, 198, 98},
            {257, 280, 113, 104}, {263, 251, 94, 52}, {226, 82, 165, 57}, {256, 278, 113, 107}
        };
        FFrame Place = Placements[Accessory - 1];
        if (bFemale) Place.Y += 17;
        Piece(AccessoryArt(Accessory), Place, Accessory == 1 ? 0.62f : 1.0f);
    }
}

void ARiftHUD::DrawPlayerModel(FFrame Frame, const FRiftMarket& Look, bool bSilhouette)
{
    const FString& ModelId = Campaign.Market.EquippedCharacterModel;
    if (ModelId.StartsWith(TEXT("resident-")))
    {
        Picture(TEXT("overworld/people/lore")+ModelId.Right(3),Frame,bSilhouette ? FLinearColor::Black : FLinearColor::White,false,false,.44f);
        return;
    }
    const int32 Card = ModelId.IsEmpty() ? INDEX_NONE : Duel.Find(*ModelId);
    if (Duel.Cards.IsValidIndex(Card) && Duel.Cards[Card].Kind == ERiftKind::Character)
    {
        const FString Portrait = TEXT("dialogue/") + Duel.Cards[Duel.Cards[Card].Base].Id;
        const bool bHasPortrait = Texture(Portrait) != nullptr;
        const FString Key = bHasPortrait ? Portrait : CardArt(Card);
        if (Texture(Key))
        {
            Picture(Key, Frame, bSilhouette ? FLinearColor(0.015f, 0.012f, 0.024f, 0.88f) : FLinearColor::White,
                false, !bHasPortrait, WaistFraction(Key));
            return;
        }
    }
    DrawDuelist(Frame, Look, false, bSilhouette, true);
}
