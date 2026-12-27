#include "RiftHUD.h"
#include "UnrealClient.h"
#include "GameFramework/PlayerInput.h"
#include "GameFramework/PlayerController.h"
#include "KeyState.h"
#include "RiftRvsVisual.h"

#include "Engine/GameViewportClient.h"
#include "CanvasItem.h"
#include "Engine/Canvas.h"
#include "Engine/Texture2D.h"
#include "Dom/JsonObject.h"
#include "Misc/FileHelper.h"
#include "ImageUtils.h"
#include "IImageWrapperModule.h"
#include "ImageCore.h"
#include "Async/Async.h"
#include "Misc/Paths.h"
#include "GlobalRenderResources.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonReader.h"

namespace
{
    // Horizontal face centre and preferred visible height of the transparent bust.
    struct FCardCrop { const TCHAR* Id; float Focus, Height, HandHeight, HandTop; };
    constexpr FCardCrop CardCrops[] = {
        {TEXT("05-c08"), .59f, .71f, .53f, .075f}, {TEXT("06-c00"), .58f, .73f, .53f, .065f},
        {TEXT("07-c00"), .59f, .36f, .27f, .035f}, {TEXT("08-c00"), .57f, .73f, .55f, .08f},
        {TEXT("09-c01"), .64f, .78f, .54f, .12f}, {TEXT("09-c08"), .50f, .69f, .50f, .035f}
    };

    const FLinearColor Ivory = FColor(247, 237, 213);
    const FLinearColor Gold = FColor(232, 176, 103);
    const FLinearColor Ash = FColor(169, 174, 175);
    const FLinearColor Cyan = FColor(124, 228, 221);
    const FLinearColor Coral = FColor(255, 132, 111);
    const FLinearColor Ink = FColor(16, 21, 25);
    const FLinearColor Panel = FColor(22, 29, 33);
    const FLinearColor White = FLinearColor::White;

    FLinearColor Alpha(FLinearColor Color, float Opacity)
    {
        Color.A = FMath::Clamp(Opacity, 0.0f, 1.0f);
        return Color;
    }

    int32 FontFace(float Size) { return Size >= 24 ? 1 : 0; }

    FString CrewAnimationKey(const FRiftCard& Card, double Time, bool bAnimate)
    {
        if (Card.AnimationFrames > 0 && Card.Sprite.StartsWith(TEXT("crew/")))
        {
            const int32 Frame = bAnimate ? FMath::Clamp(int32(Time * 1000.0 / FMath::Max(1, Card.AnimationMs)), 0, Card.AnimationFrames - 1) : 0;
            return FString::Printf(TEXT("%s_%02d"), *Card.Sprite, Frame);
        }
        return Card.Sprite + TEXT("_sprite");
    }

    const TCHAR* KindName(ERiftKind Kind)
    {
        return Kind == ERiftKind::Character ? TEXT("CHARACTER") : Kind == ERiftKind::Magic ? TEXT("MAGIC") : TEXT("THEATER");
    }
}

bool ARiftHUD::LoadGlyphs()
{
    FString Source;
    TSharedPtr<FJsonObject> Type;
    if (!FFileHelper::LoadFileToString(Source, *(FPaths::ProjectContentDir() / TEXT("Duel/Type.json"))) ||
        !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Source), Type) || !Type.IsValid()) return false;
    GlyphAtlas = Type->GetNumberField(TEXT("size"));
    GlyphEm = Type->GetNumberField(TEXT("em"));
    const TSharedPtr<FJsonObject> Faces = Type->GetObjectField(TEXT("faces"));
    for (int32 I = 0; I < 2; ++I)
    {
        const TSharedPtr<FJsonObject> Face = Faces->GetObjectField(I ? TEXT("type_title") : TEXT("type_body"));
        for (const auto& Entry : Face->Values)
        {
            const auto& M = Entry.Value->AsArray();
            if (M.Num() != 7) return false;
            Glyphs[I].Add(static_cast<TCHAR>(FCString::Atoi(*Entry.Key)), {
                float(M[0]->AsNumber()), float(M[1]->AsNumber()), float(M[2]->AsNumber()), float(M[3]->AsNumber()),
                float(M[4]->AsNumber()), float(M[5]->AsNumber()), float(M[6]->AsNumber()) });
        }
    }
    return GlyphAtlas > 0 && GlyphEm > 0;
}

// Decode on workers. UObjects and resource uploads stay on the game thread.
void ARiftHUD::QueueArt(const FString& Key, int32 ClipSlot, const FString& Clip)
{
    if (Key.IsEmpty() || (ClipSlot!=2 && Textures.Contains(Key)) || (ClipSlot==0 && ArenaQueue.Contains(Key)) || (ClipSlot==2 && PreviewQueue.Contains(Key)) || PendingArt.Contains(Key) || PendingArt.Num()>=56) return;
    PendingArt.Add(Key);
    auto* Decoder=&FModuleManager::LoadModuleChecked<IImageWrapperModule>(TEXT("ImageWrapper"));
    const FString Path=FPaths::ProjectContentDir()/TEXT("Duel/Art")/Key;
    const TWeakObjectPtr<ARiftHUD> WeakHUD(this);
    Async(EAsyncExecution::ThreadPool,[Path,Key,Clip,ClipSlot,WeakHUD,Decoder]()
    {
        TArray<uint8> Data;
        auto Image=MakeShared<FImage,ESPMode::ThreadSafe>();
        const FString File=Path+(FPaths::FileExists(Path+TEXT(".png")) ? TEXT(".png") : TEXT(".jpg"));
        const bool Valid=FPaths::FileExists(File) && FFileHelper::LoadFileToArray(Data,*File) &&
            Decoder->DecompressImage(Data.GetData(),Data.Num(),*Image);
        if (Valid) Image->ChangeFormat(ERawImageFormat::BGRA8,EGammaSpace::sRGB);
        AsyncTask(ENamedThreads::GameThread,[WeakHUD,Key,Clip,ClipSlot,Valid,Image]()
        {
            auto* HUD=WeakHUD.Get();
            if(!HUD) return;
            HUD->PendingArt.Remove(Key);
            if((ClipSlot!=2 && HUD->Textures.Contains(Key)) || (ClipSlot>=0 && HUD->ActiveVideoKeys[ClipSlot]!=Clip)) return;
            if(ClipSlot==0 || ClipSlot==2)
            {
                auto& Queue=ClipSlot==2 ? HUD->PreviewQueue : HUD->ArenaQueue;
                if(Valid && Queue.Num()<6)
                {
                    auto Data=MakeShared<FDecodedArena,ESPMode::ThreadSafe>();
                    Data->W=Image->SizeX; Data->H=Image->SizeY;
                    Data->Pixels=MoveTemp(Image->RawData);
                    Queue.Add(Key,Data);
                }
                return;
            }
            UTexture2D* Tex=Valid ? UTexture2D::CreateTransient(Image->SizeX,Image->SizeY,PF_B8G8R8A8,NAME_None,Image->RawData) : nullptr;
            if(Tex)
            {
                Tex->Filter=Key.StartsWith(TEXT("overworld/")) ? TF_Nearest : TF_Bilinear;
                Tex->AddressX=Tex->AddressY=TA_Clamp;
                Tex->UpdateResource();
            }
            HUD->Textures.Add(Key,Tex);
        });
    });
}

FString ARiftHUD::LifePortrait(bool bRival, FString& Model) const
{
    Model = bRival && Duel.Cards.IsValidIndex(Encounter) ? Duel.Cards[Encounter].Id :
        bRival && !Showcase[1].IsEmpty() ? Duel.Cards[Duel.Cards[Showcase[1][0]].Base].Id : Campaign.Market.EquippedCharacterModel;
    return  bRival && ResidentOpponent!=INDEX_NONE ? FString::Printf(TEXT("overworld/people/lore%03d"),ResidentOpponent) :
        !bRival && Model.StartsWith(TEXT("resident-")) ? TEXT("overworld/people/lore")+Model.Right(3) : TEXT("battle-hud/heads/") + (Model == TEXT("rvs-8509") ? FString(TEXT("rvs")) : Model);
}

void ARiftHUD::WarmBoard()
{
    // Showcase determines the rival portrait. Resolve it only after both rosters are ready.
    for(int32 Side=0; Side<2; ++Side)
    {
        FString Model;
        const FString Head=LifePortrait(Side==1,Model);
        if(!Model.IsEmpty()) QueueArt(Head);
    }
    const auto& Look=Campaign.Market.bCustomLook ? Campaign.Market : FRiftMarket::Preset(Campaign.Avatar);
    const int32 Gender=Look.Value(ERiftLook::Gender), Tone=Look.Value(ERiftLook::SkinTone);
    const int32 Outfit=Look.Value(ERiftLook::Outfit), Hair=Look.Value(ERiftLook::Hair);
    const int32 Accessory=Look.Value(ERiftLook::Accessory);
    // Some presets ship only the base model. Warm the same fallback used by DrawDuelist.
    const TCHAR* BaseLook=Outfit ? (Hair ? TEXT("bald") : TEXT("model")) :
        (Hair ? TEXT("fitted-bald") : TEXT("fitted"));
    QueueArt(FString::Printf(TEXT("avatar-suite/%s%d_%d"),BaseLook,Gender,Tone));
    if(Hair) QueueArt(FString::Printf(TEXT("avatar-suite/registered/%d/hair%d"),Gender,Hair));
    QueueArt(FString::Printf(TEXT("avatar-suite/posed/%d/outfit%d_%d"),Gender,Outfit,Tone));
    QueueArt(FString::Printf(TEXT("avatar-suite/posed/%d/head%d_%d"),Gender,Hair,Tone));
    if(Outfit) QueueArt(FString::Printf(TEXT("avatar-suite/registered/%d/outfit%d"),Gender,Outfit));
    if(Accessory)
    {
        QueueArt(FString::Printf(TEXT("avatar-suite/posed/%d/accessory%d_%d"),Gender,Accessory,Tone));
        QueueArt(FString::Printf(TEXT("avatar-suite/registered/%d/accessory%d"),Gender,Accessory));
    }
    // Reserve the standard 960x540 video surface before the first arena frame.
    // It stays hidden until the decoder supplies a real frame. Different sizes
    // continue through the existing resize path when a Theater changes.
    static const FString Surface(TEXT("__rift_arena_stream"));
    if (!Textures.FindRef(Surface))
    {
        if (auto* Tex=UTexture2D::CreateTransient(960,540,PF_B8G8R8A8))
        {
            Tex->Filter=TF_Bilinear;
            Tex->AddressX=Tex->AddressY=TA_Clamp;
            Tex->UpdateResource();
            Textures.Add(Surface,Tex);
        }
    }
    QueueArt(TheaterKey());
    for(const TCHAR* Key : {TEXT("battle-hud/deck"),TEXT("battle-hud/player"),TEXT("battle-hud/rival"),
        TEXT("fade"),TEXT("glow"),TEXT("arena")}) QueueArt(Key);
    const auto WarmCard=[this](int32 Id)
    {
        if(!Duel.Cards.IsValidIndex(Id)) return;
        const auto& Card=Duel.Cards[Id];
        const FString PortraitKey = CardArt(Id);
        QueueArt(PortraitKey);
        if (Card.Kind == ERiftKind::Character)
        {
            const FString HandKey = TEXT("bust/") + Duel.Cards[Card.Base].Id;
            if (ArtExists(HandKey + TEXT(".png"))) QueueArt(HandKey);
        }
        if (PortraitKey.StartsWith(TEXT("dialogue/")))
            QueueArt(FString::Printf(TEXT("world%d_0"), Card.Series));
        if(Card.Art.IsEmpty() && !Card.Sprite.IsEmpty()) QueueArt(Card.Sprite+TEXT("_sprite"));
    };
    for(int32 Id:Duel.Seats[0].Hand) WarmCard(Id);
    if(!Duel.Seats[0].Deck.IsEmpty()) WarmCard(Duel.Seats[0].Deck.Last());
    for(const auto& Seat:Duel.Seats)
        for(const auto& Unit:Seat.Units)
            if(Duel.Cards.IsValidIndex(Unit.Card))
            {
                const auto& Card=Duel.Cards[Unit.Card];
                QueueArt(TEXT("idle/")+Duel.Cards[Card.Base].Id);
                QueueArt(CrewAnimationKey(Card,0,true));
            }
    for(int32 I=0;I<9;++I) QueueArt(FString::Printf(TEXT("battle-hud/draw%d"),I));
}

void ARiftHUD::WarmFolio()
{
    for(const TCHAR* Name:{TEXT("Courier"),TEXT("Courier-Draw"),TEXT("Courier-Cast"),TEXT("Whiteout"),
        TEXT("Whiteout-Guard"),TEXT("Folio-Theater")}) QueueArt(FString(TEXT("folio/"))+Name);
}

UTexture2D* ARiftHUD::Texture(const FString& Key)
{
    if (const TObjectPtr<UTexture2D>* Found = Textures.Find(Key)) return Found->Get();
    if(!MotionDir.IsEmpty() && !bFolio)
        UE_LOG(LogTemp,Display,TEXT("RIFT_COLD %s"),*Key);
    const FString Base = FPaths::ProjectContentDir() / TEXT("Duel/Art") / Key;
    FString Filename = Base + TEXT(".png");
    if (!FPaths::FileExists(Filename)) Filename = Base + TEXT(".jpg");
    UTexture2D* Result = FPaths::FileExists(Filename) ? FImageUtils::ImportFileAsTexture2D(Filename) : nullptr;
    if (Result)
    {
        Result->Filter = Key.StartsWith(TEXT("overworld/")) || Key.StartsWith(TEXT("gamecast/")) || Key.StartsWith(TEXT("gamecast2/")) ? TF_Nearest : TF_Bilinear;
        Result->AddressX = Result->AddressY = TA_Clamp;
        Result->UpdateResource();
    }
    Textures.Add(Key, Result);
    return Result;
}

bool ARiftHUD::ArtExists(const FString& Relative) const
{
    if (const bool* Cached=ArtAvailability.Find(Relative)) return *Cached;
    return ArtAvailability.Add(Relative,FPaths::FileExists(FPaths::ProjectContentDir()/TEXT("Duel/Art")/Relative));
}

FString ARiftHUD::CardArt(int32 Id) const
{
    const FRiftCard& Card = Duel.Cards[Duel.Cards[Id].Base];
    if (!Card.Art.IsEmpty()) return Card.Art;
    if (Card.Kind == ERiftKind::Character)
    {
        const FString Portrait = TEXT("character_") + Card.Id;
        if (ArtExists(Portrait + TEXT(".jpg")) || ArtExists(Portrait + TEXT(".png")))
            return Portrait;
        for (const auto& Crop : CardCrops)
            if (Card.Id == Crop.Id && ArtExists(TEXT("dialogue/") + Card.Id + TEXT(".png")))
                return TEXT("dialogue/") + Card.Id;
    }
    if (Card.Kind == ERiftKind::Magic)
    {
        const int32 Offset = FCString::Atoi(*Card.Id.Right(2));
        if (Card.Series == 0 && Offset < 8) return FString::Printf(TEXT("item%d"), Offset);
        if (Card.Id == TEXT("01-m00")) return TEXT("item8");
        if (Card.Id == TEXT("03-m00")) return TEXT("item11");
        if (Card.Id == TEXT("05-m06")) return TEXT("item13");
        if (Card.Id == TEXT("08-m00")) return TEXT("item14");
        if (Card.Id == TEXT("09-m00")) return TEXT("item9");
        if (Card.Id == TEXT("09-m04")) return TEXT("item15");
    }
    return FString::Printf(TEXT("world%d_%d"), Card.Series, Card.Kind == ERiftKind::Field ? Card.Variant : 0);
}

bool ARiftHUD::DrawVideoFrames(const FString& Key, FFrame Bounds, double Elapsed, bool bLoop, bool bFlip)
{
    const auto GetFrameKey = [](const FString& Clip, int32 Index)
    {
        return FString::Printf(TEXT("video/%s/%03d"), *Clip, Index);
    };
    const bool bCardPreview = bLoop &&
        (Key.StartsWith(TEXT("card-previews/")) || Key.StartsWith(TEXT("attacks/")));
    const int32 Slot = bCardPreview ? 2 : bLoop ? 0 : 1;
    FString& ActiveVideoKey = ActiveVideoKeys[Slot];
    int32& ActiveVideoFrameCount = ActiveVideoFrameCounts[Slot];
    // The animated card and scenery can be visible together. Keep separate decode queues.
    auto& Decoded=bCardPreview ? PreviewQueue : ArenaQueue;
    FString& Displayed=bCardPreview ? PreviewDisplayed : ArenaDisplayed;
    if (ActiveVideoKey != Key)
    {
        if(!bLoop) for (int32 Index = 0; Index < ActiveVideoFrameCount; ++Index)
            Textures.Remove(GetFrameKey(ActiveVideoKey, Index));
        if(bLoop)
        {
            Decoded.Reset();
            Displayed.Reset();
        }
        ActiveVideoKey = Key;
        if (bCardPreview) CardPreviewStartedAt = Now;
        FString Count;
        ActiveVideoFrameCount = FFileHelper::LoadFileToString(Count,
            *(FPaths::ProjectContentDir() / TEXT("Duel/Art/video") / Key / TEXT("frames.txt")))
            ? FMath::Clamp(FCString::Atoi(*Count), 0, 240) : 0;
    }
    if (ActiveVideoFrameCount == 0) return false;
    const int32 Frame = FMath::FloorToInt(FMath::Max(0.0, bCardPreview ? Now - CardPreviewStartedAt : Elapsed) * 12);
    const FString FrameKey = GetFrameKey(Key, bLoop ? Frame % ActiveVideoFrameCount : FMath::Min(Frame, ActiveVideoFrameCount - 1));
    if(bLoop)
    {
        // Reuse persistent GPU surfaces for looping scenery. A late decode
        // holds the previous image instead of forcing the render thread to wait.
        // The title can have a different resolution. Keep the board reservation
        // intact while it plays. Clip changes still invalidate the decode queue.
        static const FString ArenaSurface(TEXT("__rift_arena_stream"));
        static const FString TitleSurface(TEXT("__rift_title_stream"));
        static const FString PreviewSurface(TEXT("__rift_preview_stream"));
        const FString& Surface = bCardPreview ? PreviewSurface : Key == TEXT("title") && !bReviewSharedTitle ? TitleSurface : ArenaSurface;
        if(Displayed!=FrameKey)
        {
            TSharedPtr<FDecodedArena,ESPMode::ThreadSafe> Ready;
            if(Decoded.RemoveAndCopyValue(FrameKey,Ready))
            {
                UTexture2D* Tex=Textures.FindRef(Surface);
                if(!Tex || Tex->GetSizeX()!=Ready->W || Tex->GetSizeY()!=Ready->H)
                {
                    if(bReviewTitle && !bCardPreview && Key!=TEXT("title")) ++ReviewBoardAllocs;
                    Tex=UTexture2D::CreateTransient(Ready->W,Ready->H,PF_B8G8R8A8,NAME_None,Ready->Pixels);
                    if(!Tex) return false;
                    Tex->Filter=TF_Bilinear;
                    Tex->AddressX=Tex->AddressY=TA_Clamp;
                    Tex->UpdateResource();
                    Textures.Add(Surface,Tex);
                    Displayed=FrameKey;
                }
                else if(Tex->GetResource())
                {
                    auto Region=MakeShared<FUpdateTextureRegion2D,ESPMode::ThreadSafe>(0,0,0,0,Ready->W,Ready->H);
                    Tex->UpdateTextureRegions(0,1,&Region.Get(),Ready->W*4,4,Ready->Pixels.GetData(),
                        [Region,Ready](uint8*,const FUpdateTextureRegion2D*){});
                    Displayed=FrameKey;
                }
                if(bReviewTitle && Displayed==FrameKey)
                {
                    if(bCardPreview) ++ReviewPreviewUploads;
                    else if(Key==TEXT("title")) ++ReviewTitleUploads;
                    else ++ReviewArenaUploads;
                }
            }
        }
        TSet<FString> Needed;
        for(int32 Ahead=0;Ahead<=3;++Ahead)
        {
            const FString Name=GetFrameKey(Key,(Frame+Ahead)%ActiveVideoFrameCount);
            if(Name!=Displayed && !Needed.Contains(Name))
            {
                Needed.Add(Name);
                QueueArt(Name,Slot,Key);
            }
        }
        for(auto It=Decoded.CreateIterator();It;++It) if(!Needed.Contains(It.Key())) It.RemoveCurrent();
        if(Displayed.IsEmpty()) return false;
        Picture(Surface,Bounds,White,bFlip,true);
        return true;
    }
    // Stay three frames ahead at 12 fps. Recheck the active clip before uploading.
    for(int32 Ahead=1; Ahead<=3; ++Ahead)
    {
        if(!bLoop && Frame+Ahead>=ActiveVideoFrameCount) break;
        QueueArt(GetFrameKey(Key,(Frame+Ahead)%ActiveVideoFrameCount),Slot,Key);
    }
    if (!Texture(FrameKey)) return false;
    if (!bLoop && (Key.StartsWith(TEXT("attacks/")) || Key.StartsWith(TEXT("card-previews/"))))
    {
        Box(Bounds, FLinearColor::Black);
        const auto* FrameTexture = Texture(FrameKey);
        const float FitScale = FMath::Min(Bounds.W / FrameTexture->GetSizeX(), Bounds.H / FrameTexture->GetSizeY());
        const float W = FitScale * FrameTexture->GetSizeX(), H = FitScale * FrameTexture->GetSizeY();
        Picture(FrameKey, {Bounds.X+(Bounds.W-W)/2,Bounds.Y+(Bounds.H-H)/2,W,H},White,bFlip,false);
    }
    else Picture(FrameKey, Bounds, White, bFlip, true);
    return true;
}

FLinearColor ARiftHUD::Series(int32 Index) const
{
    const FColor Colors[] = {FColor(243,171,98), FColor(114,197,247), FColor(255,150,82), FColor(239,183,108),
        FColor(189,167,253), FColor(249,133,118), FColor(127,215,171), FColor(187,157,246), FColor(250,158,215), FColor(230,203,126)};
    return Colors[FMath::Clamp(Index, 0, 9)];
}

FLinearColor ARiftHUD::CardColor(int32 Id) const
{
    const FRiftCard& Card = Duel.Cards[Id];
    if (Id == Duel.Boss) return FLinearColor(FColor(212,146,255));
    return Card.Kind == ERiftKind::Magic ? Cyan : Card.Kind == ERiftKind::Field ? FLinearColor(FColor(193,166,246)) : Series(Card.Series);
}

float ARiftHUD::TextWidth(const FString& Value, float Size) const
{
    float Width = 0;
    for (const TCHAR Character : Value)
    {
        const FGlyph* Glyph = Glyphs[FontFace(Size)].Find(Character);
        if (!Glyph) Glyph = Glyphs[FontFace(Size)].Find(TEXT('?'));
        if (Glyph) Width += Glyph->Advance;
    }
    return Width * Size / GlyphEm;
}

void ARiftHUD::Box(FFrame R, FLinearColor Color)
{
    FCanvasTileItem Tile(Origin + FVector2D(R.X, R.Y) * Scale, FVector2D(R.W, R.H) * Scale, Color);
    Tile.BlendMode = SE_BLEND_Translucent;
    Canvas->DrawItem(Tile);
}

float ARiftHUD::WaistFraction(const FString& Key)
{
    if (Key.StartsWith(TEXT("dialogue/")))
    {
        const auto* Bust = Texture(Key);
        const auto* Full = Texture(TEXT("idle/") + Key.Mid(9));
        if (Bust && Full)
            return FMath::Clamp(.44f * Full->GetSizeY() * (float(Bust->GetSizeX()) / Full->GetSizeX()) / Bust->GetSizeY(), .30f, 1.f);
        return .78f;
    }
    return .44f;
}

void ARiftHUD::Picture(const FString& Key, FFrame R, FLinearColor Tint, bool bFlip, bool bCrop, float VisibleHeight)
{
    UTexture2D* Tex = Texture(Key);
    if (!Tex || !Tex->GetResource()) return;
    FVector2D UV0(0, 0), UV1(1, 1);
    if (bCrop)
    {
        const float Ratio = float(Tex->GetSizeX()) / FMath::Max(1, Tex->GetSizeY());
        const float Target = R.W / R.H;
        if (Ratio > Target) { UV0.X = (1.0f - Target / Ratio) * 0.5f; UV1.X = 1.0f - UV0.X; }
        else { UV0.Y = (1.0f - Ratio / Target) * 0.5f; UV1.Y = 1.0f - UV0.Y; }
    }
    UV1.Y = FMath::Lerp(UV0.Y, UV1.Y, double(VisibleHeight));
    R.H *= VisibleHeight;
    if (bFlip) Swap(UV0.X, UV1.X);
    FCanvasTileItem Tile(Origin + FVector2D(R.X, R.Y) * Scale, Tex->GetResource(),
        FVector2D(R.W, R.H) * Scale, UV0, UV1, Tint);
    Tile.BlendMode = SE_BLEND_Translucent;
    Canvas->DrawItem(Tile);
}

void ARiftHUD::Line(FVector2D A, FVector2D B, FLinearColor Color, float Width)
{
    FCanvasLineItem StrokeItem(Origin + A * Scale, Origin + B * Scale);
    StrokeItem.SetColor(Color);
    StrokeItem.LineThickness = FMath::Max(0.55f, Scale * Width);
    Canvas->DrawItem(StrokeItem);
}

void ARiftHUD::Ribbon(FVector2D From, FVector2D To, float Tail, float Head, FLinearColor Color)
{
    const FVector2D Direction = (To - From).GetSafeNormal();
    if (Direction.IsNearlyZero()) return;
    const FVector2D Normal(-Direction.Y, Direction.X);
    const FVector2D A = Origin + (From + Normal * Tail) * Scale;
    const FVector2D B = Origin + (From - Normal * Tail) * Scale;
    const FVector2D C = Origin + (To + Normal * Head) * Scale;
    const FVector2D D = Origin + (To - Normal * Head) * Scale;
    FCanvasUVTri First{}, Second{};
    First.V0_Pos = A; First.V1_Pos = B; First.V2_Pos = C;
    Second.V0_Pos = B; Second.V1_Pos = D; Second.V2_Pos = C;
    First.V0_Color = First.V1_Color = Alpha(Color, Color.A * 0.08f);
    First.V2_Color = Color;
    Second.V0_Color = First.V1_Color;
    Second.V1_Color = Second.V2_Color = Color;
    FCanvasTriangleItem Item(TArray<FCanvasUVTri>{First, Second}, GWhiteTexture);
    Item.BlendMode = SE_BLEND_Translucent;
    Canvas->DrawItem(Item);
}

void ARiftHUD::Stroke(FFrame R, FLinearColor Color, float Width)
{
    Box({R.X, R.Y, R.W, Width}, Color);
    Box({R.X, R.Y + R.H - Width, R.W, Width}, Color);
    Box({R.X, R.Y, Width, R.H}, Color);
    Box({R.X + R.W - Width, R.Y, Width, R.H}, Color);
}

void ARiftHUD::Ring(FVector2D Center, float Rx, float Ry, FLinearColor Color, float Width, float Arc, float Offset)
{
    constexpr int32 Steps = 40;
    FVector2D Previous = Center + FVector2D(FMath::Cos(Offset) * Rx, FMath::Sin(Offset) * Ry);
    for (int32 Step = 1; Step <= Steps; ++Step)
    {
        const float A = Offset + Step * 2.0f * PI * Arc / Steps;
        const FVector2D Next = Center + FVector2D(FMath::Cos(A) * Rx, FMath::Sin(A) * Ry);
        Line(Previous, Next, Color, Width);
        Previous = Next;
    }
}

void ARiftHUD::Label(const FString& Value, float X, float Y, float Size, FLinearColor Color, int32 Align, bool bShadow)
{
    const int32 Face = FontFace(Size);
    UTexture2D* Atlas = Texture(Face ? TEXT("type_title") : TEXT("type_body"));
    if (!Atlas || !Atlas->GetResource()) return;
    const float Factor = Size / GlyphEm;
    const float Shift = Align == 0 ? 0.0f : TextWidth(Value, Size) / (Align == 1 ? 2.0f : 1.0f);
    float Pen = X - Shift;
    for (const TCHAR Character : Value)
    {
        const FGlyph* G = Glyphs[Face].Find(Character);
        if (!G) G = Glyphs[Face].Find(TEXT('?'));
        if (!G) continue;
        if (G->W > 0 && G->H > 0)
        {
            const FVector2D At = Origin + FVector2D(Pen + G->BearingX * Factor, Y + (G->BearingY - 7) * Factor) * Scale;
            const FVector2D Dim = FVector2D(G->W, G->H) * Factor * Scale;
            const FVector2D Uv0(G->X / GlyphAtlas, G->Y / GlyphAtlas);
            const FVector2D Uv1((G->X + G->W) / GlyphAtlas, (G->Y + G->H) / GlyphAtlas);
            if (bShadow)
            {
                FCanvasTileItem Shadow(At + FVector2D(1, 1) * Scale, Atlas->GetResource(), Dim, Uv0, Uv1, Alpha(FLinearColor::Black, Color.A * 0.85f));
                Shadow.BlendMode = SE_BLEND_Translucent;
                Canvas->DrawItem(Shadow);
            }
            FCanvasTileItem Glyph(At, Atlas->GetResource(), Dim, Uv0, Uv1, Color);
            Glyph.BlendMode = SE_BLEND_Translucent;
            Canvas->DrawItem(Glyph);
        }
        Pen += G->Advance * Factor;
    }
}

void ARiftHUD::Fit(const FString& Value, FFrame R, float Size, FLinearColor Color, int32 Align)
{
    float Adjusted = Size;
    while (Adjusted > 9 && TextWidth(Value, Adjusted) > R.W) Adjusted -= 1;
    FString Display = Value;
    while (Display.Len() > 1 && TextWidth(Display, Adjusted) > R.W)
        Display = Display.Left(Display.EndsWith(TEXT("…")) ? Display.Len() - 2 : Display.Len() - 1) + TEXT("…");
    Label(Display, R.X + (Align == 1 ? R.W / 2 : Align == 2 ? R.W : 0), R.Y, Adjusted, Color, Align);
}

void ARiftHUD::Paragraph(FString Value, FFrame R, float Size, FLinearColor Color)
{
    TArray<FString> Words;
    Value.ParseIntoArray(Words, TEXT(" "), true);
    FString Row;
    float Y = R.Y;
    for (const auto& Word : Words)
    {
        const FString Test = Row.IsEmpty() ? Word : Row + TEXT(" ") + Word;
        if (!Row.IsEmpty() && TextWidth(Test, Size) > R.W)
        {
            Label(Row, R.X, Y, Size, Color);
            Y += Size * 1.36f;
            if (Y > R.Y + R.H - Size) return;
            Row = Word;
        }
        else Row = Test;
    }
    if (!Row.IsEmpty()) Label(Row, R.X, Y, Size, Color);
}

void ARiftHUD::Register(FFrame R, EAction Action, int32 A, int32 B, bool bMenuButton)
{
    Hits.Add({FBox2D(FVector2D(R.X, R.Y), FVector2D(R.X + R.W, R.Y + R.H)), Action, A, B, bMenuButton});
}

void ARiftHUD::Button(FFrame R, const FString& Value, EAction Action, int32 A, bool bEnabled, bool bPrimary)
{
    if (R.W >= 106.0f && View != EView::Duel && View != EView::Grave && View != EView::Rules)
    {
        DrawMenuButton(R, Value, Action, A, bEnabled, bPrimary);
        return;
    }

    const bool bHover = bEnabled && R.Has(Mouse);
    const FLinearColor Edge = bPrimary ? Gold : Ash;
    Box(R, bEnabled ? (bPrimary ? (bHover ? Ivory : Gold) : Alpha(bHover ? FLinearColor(FColor(49,61,65)) : Panel, 0.98f)) : Alpha(Ink, 0.8f));
    Stroke(R, Alpha(Edge, bEnabled ? (bHover ? 0.88f : 0.44f) : 0.16f));
    Label(Value, R.X + R.W * 0.5f, R.Y + R.H * 0.5f - 10, 16, bEnabled ? (bPrimary ? Ink : Ivory) : Alpha(Ash, 0.52f), 1);
    if (bEnabled) Register(R, Action, A);
}

void ARiftHUD::Chip(FFrame R, const FString& Value, FLinearColor Color)
{
    Box(R, Alpha(Ink, 0.91f));
    Stroke(R, Alpha(Color, 0.55f));
    Label(Value, R.X + R.W * 0.5f, R.Y + 3, 11, Color, 1);
}

void ARiftHUD::DrawCardArt(int32 Id, FFrame R, bool bAnimated, bool bHandPortrait)
{
    const FRiftCard& Card = Duel.Cards[Id];
    // Collection inspection always uses the canonical still, even on selection.
    const bool bCollection = Card.Kind == ERiftKind::Character && (View == EView::Deck || View == EView::Shop);
    if (bCollection) bAnimated = false;
    // An artist-supplied hand still can replace a distant or profile-only source.
    if (bHandPortrait && !bAnimated && Card.Kind == ERiftKind::Character && R.W > 0 && R.H > 0)
    {
        const FString HandKey = TEXT("bust/") + Duel.Cards[Card.Base].Id;
        if (ArtExists(HandKey + TEXT(".png")))
        {
            UTexture2D* HandArt = Texture(HandKey);
            if (HandArt && HandArt->GetResource())
            {
                Picture(HandKey, R, White, false, true);
                return;
            }
        }
    }
    if (bAnimated)
    {
        const FString& BaseId = Duel.Cards[Card.Base].Id;
        const FString Attack = TEXT("attacks/") + BaseId;
        const bool bHasAttack = Card.Kind != ERiftKind::Magic && ArtExists(FString(TEXT("video")) / Attack / TEXT("frames.txt"));
        if (DrawVideoFrames(bHasAttack ? Attack : TEXT("card-previews/") + BaseId, R, 0, true))
            return;
    }
    const FLinearColor Accent = CardColor(Id);
    const FString Key = CardArt(Id);
    const FString Arena = FString::Printf(TEXT("world%d_0"), Card.Series);
    if (R.W > 0 && R.H > 0 && Key.StartsWith(TEXT("dialogue/")))
    {
        UTexture2D* Bust = Texture(Key);
        if (Bust && Bust->GetResource())
        {
            for (const auto& Crop : CardCrops)
            {
                if (Duel.Cards[Card.Base].Id != Crop.Id) continue;
                // Frame the upper body without stretching or reflecting asymmetric gear.
                const float Ratio = (R.W / R.H) * float(Bust->GetSizeY()) / Bust->GetSizeX();
                const bool bSmall = bHandPortrait && !bCollection;
                const float V = FMath::Min(bSmall ? Crop.HandHeight : Crop.Height, 1.f / Ratio);
                const float Top = bSmall ? Crop.HandTop : 0.f;
                const float U = FMath::Min(1.f, V * Ratio);
                const float Left = FMath::Clamp(Crop.Focus - U * .5f, 0.f, 1.f - U);
                Picture(Arena, R, White, false, true);
                Box(R, Alpha(Ink, .57f));
                Picture(TEXT("glow"), R, Alpha(Accent, .52f));
                FCanvasTileItem PortraitTile(Origin + FVector2D(R.X, R.Y) * Scale, Bust->GetResource(),
                    FVector2D(R.W, R.H) * Scale, FVector2D(Left, Top), FVector2D(Left + U, Top + V), White);
                PortraitTile.BlendMode = SE_BLEND_Translucent;
                Canvas->DrawItem(PortraitTile);
                return;
            }
        }
    }
    if (bCollection && Key != Arena && R.W > 0 && R.H > 0)
    {
        // Fit the whole still so edge details survive both slot aspect ratios.
        UTexture2D* Still = Texture(Key);
        if (Still && Still->GetResource())
        {
            const float FitScale = FMath::Min(R.W / Still->GetSizeX(), R.H / Still->GetSizeY());
            const float W = FitScale * Still->GetSizeX(), H = FitScale * Still->GetSizeY();
            Box(R, Ink);
            Picture(Key, {R.X + (R.W-W)*.5f, R.Y + (R.H-H)*.5f, W, H}, White, false, false);
            return;
        }
    }
    const bool bAtlas = Key != Arena || Card.Kind == ERiftKind::Field;
    const FString ArtKey = Texture(Key) ? Key : Arena;
    const FLinearColor Tint = Alpha(White, bAtlas ? 1.0f : 0.37f);
    UTexture2D* Art = bAnimated ? Texture(ArtKey) : nullptr;
    const float Phase = float(FMath::Fmod(Now, 4.0) * UE_TWO_PI / 4.0);
    if (Art && Art->GetResource() && R.W > 0 && R.H > 0)
    {
        const float Ratio = float(Art->GetSizeX()) / Art->GetSizeY();
        const float Target = R.W / R.H;
        const float Zoom = 1.07f + 0.025f * FMath::Cos(Phase);
        const FVector2D Extent(FMath::Min(1.0f, Target / Ratio) / (2 * Zoom),
            FMath::Min(1.0f, Ratio / Target) / (2 * Zoom));
        const FVector2D Center(0.5f + 0.014f * FMath::Sin(Phase), 0.5f + 0.012f * FMath::Cos(Phase));
        FCanvasTileItem Tile(Origin + FVector2D(R.X, R.Y) * Scale, Art->GetResource(),
            FVector2D(R.W, R.H) * Scale, Center - Extent, Center + Extent, Tint);
        Tile.BlendMode = SE_BLEND_Translucent;
        Canvas->DrawItem(Tile);
    }
    else Picture(ArtKey, R, Tint, false, true);
    if (ArtKey == Arena && Card.Art.IsEmpty() && !Card.Sprite.IsEmpty())
    {
        const FString Sprite = Card.Sprite + TEXT("_sprite");
        if (const UTexture2D* Tex = Texture(Sprite))
        {
            const float H = FMath::Min(R.H, R.W * float(Tex->GetSizeY()) / Tex->GetSizeX());
            const float W = H * float(Tex->GetSizeX()) / Tex->GetSizeY();
            const float Bob = bAnimated ? (1.0f + FMath::Sin(Phase)) * FMath::Min(3.0f, (R.H - H) / 2) : 0.0f;
            Picture(Sprite, {R.X + (R.W - W) * 0.5f, R.Y + R.H - H - Bob, W, H});
            return;
        }
    }
    if (bAtlas || FMath::Min(R.W, R.H) < 40) return;
    const uint32 Hash = FCrc::StrCrc32(*Card.Id);
    const float D = FMath::Min(R.W, R.H) * 0.33f;
    const FVector2D C(R.X + R.W * 0.5f, R.Y + R.H * 0.5f);
    Picture(TEXT("glow"), {float(C.X) - D * 1.45f, float(C.Y) - D * 1.45f, D * 2.9f, D * 2.9f}, Alpha(Accent, 0.8f));
    Ring(C, D, D, Alpha(Accent, 0.55f), 1, 0.86f, float(Hash % 26) * 0.24f);
    const int32 Points = 3 + Hash % 4;
    const float Tilt = float(Hash % 38) * 0.12f;
    for (int32 I = 0; I < Points; ++I)
    {
        const float A = (I * 2 * PI / Points) + Tilt;
        const float B = ((I + 1) * 2 * PI / Points) + Tilt;
        Line(C + FVector2D(FMath::Cos(A), FMath::Sin(A)) * (D * 0.77f),
            C + FVector2D(FMath::Cos(B), FMath::Sin(B)) * (D * 0.77f), Alpha(Accent, 0.75f));
    }
    Label(Card.Name.Left(1), C.X, C.Y - D * 0.40f, D * 0.90f, Ivory, 1, true);
}

void ARiftHUD::CardFace(int32 Id, FFrame R, bool bSelected, bool bMinimal, bool bAnimated, bool bHandPortrait)
{
    const FRiftCard& Card = Duel.Cards[Id];
    const FLinearColor Accent = CardColor(Id);
    const float S = R.W / 122.0f;
    const float Header = 26.0f * S;
    const float Footer = (bMinimal ? 24.f : 44.f) * S;
    Box({R.X + 3, R.Y + 5, R.W, R.H}, Alpha(FLinearColor::Black, 0.68f));
    Box(R, Ink);
    Stroke(R, Alpha(Accent, bSelected ? 0.98f : 0.62f), bSelected ? 2.0f : 1.0f);
    const FFrame Art{R.X + 4, R.Y + Header, R.W - 8, R.H - Header - Footer};
    Box(Art, Alpha(Accent, 0.2f));
    DrawCardArt(Id, Art, bAnimated, bHandPortrait);
    Picture(TEXT("fade"), {Art.X, Art.Y + Art.H * 0.66f, Art.W, Art.H * 0.34f}, Alpha(White, 0.6f));
    Box({R.X + 3, R.Y + 3, R.W - 6, 1}, Alpha(Accent, 0.62f));
    Fit(Card.Name, {R.X + 6, R.Y + 5 * S, R.W - 12, Header}, FMath::Max(9.f, 19 * S), Ivory, 1);
    const float Y = R.Y + R.H - Footer;
    Box({R.X + 4, Y, R.W - 8, 1}, Alpha(Accent, 0.48f));
    Box({R.X + 4, Y + 1, R.W - 8, Footer - 4}, Panel);
    if (Id == Duel.Boss || Card.Kind == ERiftKind::Character)
    {
        const float Half = (R.W - 12) * 0.5f;
        const float Top = Y + (bMinimal ? 3.f : 20.f) * S;
        Box({R.X + R.W * 0.5f, Y + 4 * S, 1, Footer - 10 * S}, Alpha(Ash, .4f));
        if (!bMinimal)
        {
            Fit(TEXT("ATK"), {R.X + 5, Y + 3 * S, Half, 17 * S}, 17 * S, Ivory, 1);
            Fit(TEXT("DEF"), {R.X + 7 + Half, Y + 3 * S, Half, 17 * S}, 17 * S, Cyan, 1);
        }
        Fit(Id == Duel.Boss ? FString(TEXT("?")) : FString::FromInt(Card.Atk),
            {R.X + 5, Top, Half, 21 * S}, 20 * S, Ivory, 1);
        Fit(Id == Duel.Boss ? FString(TEXT("?")) : FString::FromInt(Card.Def),
            {R.X + 7 + Half, Top, Half, 21 * S}, 20 * S, Cyan, 1);
        if (!bMinimal && Id != Duel.Boss && Card.Tributes())
        {
            const FFrame Cost{Art.X + 2, Art.Y + 2, 25 * S, 23 * S};
            Box(Cost, Ink);
            Stroke(Cost, Gold);
            Fit(FString::FromInt(Card.Tributes()), {Cost.X, Cost.Y + 2 * S, Cost.W, Cost.H}, 17 * S, Gold, 1);
        }
    }
    else
    {
        Fit(KindName(Card.Kind), {R.X + 5, Y + 4 * S, R.W - 10, 18 * S}, 19 * S, Accent, 1);
        if (!bMinimal) Fit(SeriesName(Card.Series), {R.X + 6, Y + 23 * S, R.W - 12, 16 * S}, 16 * S, Ivory, 1);
    }
    if (Id != Duel.Boss && !bMinimal)
    {
        if (Card.Kind == ERiftKind::Character)
        {
            const FFrame SeriesBand{Art.X, Art.Y + Art.H - 19 * S, Art.W - 41 * S, 19 * S};
            Box(SeriesBand, Alpha(Ink, .94f));
            Fit(SeriesName(Card.Series), {SeriesBand.X + 2, SeriesBand.Y + 2 * S, SeriesBand.W - 4, SeriesBand.H}, 13 * S, Accent, 1);
        }
        const FFrame RankBadge{R.X + R.W - 37 * S - 6, Y - 19 * S, 37 * S, 16 * S};
        Box(RankBadge, Alpha(Ink, 0.93f));
        Stroke(RankBadge, Alpha(Gold, 0.62f));
        const FVector2D Center(RankBadge.X + 9 * S, RankBadge.Y + 8 * S);
        const auto Tip = [Center, S](int32 Point)
        {
            const float Angle = -PI / 2 + Point * PI / 5;
            return Center + FVector2D(FMath::Cos(Angle), FMath::Sin(Angle)) * ((Point % 2 ? 2.1f : 5.0f) * S);
        };
        for (int32 Edge = 0; Edge < 10; ++Edge)
            Line(Tip(Edge), Tip(Edge + 1), Gold, 1.0f);
        Label(FString::FromInt(Card.Rank), RankBadge.X + RankBadge.W - 4 * S, RankBadge.Y + 1 * S, 13 * S, Ivory, 2);
    }
}

void ARiftHUD::DrawMenuCardPreview()
{
    constexpr double TurnSeconds = 12.0;
    const double Turns = FMath::Max(0.0, Now - MenuOpenedAt) / TurnSeconds;
    const int32 Reveal = FMath::FloorToInt(Turns + 0.25);
    if (Reveal != MenuPreviewReveal || !Duel.Cards.IsValidIndex(MenuPreviewCard))
    {
        // Ranked copies are appended after the catalog. Give each distinct card one entry.
        int32 CatalogSize = Duel.Cards.Num();
        while (CatalogSize > 0 && Duel.Cards[CatalogSize - 1].Rank > 1) --CatalogSize;
        if (CatalogSize == 0) return;
        if (CatalogSize > 1 && MenuPreviewCard >= 0 && MenuPreviewCard < CatalogSize)
        {
            const int32 Pick = FMath::RandRange(0, CatalogSize - 2);
            MenuPreviewCard = Pick + int32(Pick >= MenuPreviewCard);
        }
        else MenuPreviewCard = FMath::RandRange(0, CatalogSize - 1);
        MenuPreviewReveal = Reveal;
    }

    const double Angle = Turns * 2.0 * UE_PI;
    const double Facing = FMath::Cos(Angle);
    const double Lean = FMath::DegreesToRadians(-9.0 + 7.0 * FMath::Sin(Angle));
    const FVector Pivot(Origin.X + 1445 * Scale, Origin.Y + 786 * Scale, 0);
    const FFrame Card{1201, 444, 244, 342};
    const FMatrix Transform = FTranslationMatrix(-Pivot)
        * FScaleMatrix(FVector(FMath::Max(0.009, FMath::Abs(Facing)), 1, 1))
        * FRotationMatrix(FRotator(0, FMath::RadiansToDegrees(Lean), 0))
        * FTranslationMatrix(Pivot);
    Canvas->Canvas->PushRelativeTransform(Transform);
    if (FMath::Abs(Facing) < 0.08)
    {
        Box(Card, FColor(48, 24, 21));
        Stroke(Card, Gold, 3);
    }
    else if (Facing >= 0) CardFace(MenuPreviewCard, Card, true, false, true);
    else
    {
        const FLinearColor Foil = FColor(255, 192, 89);
        const FLinearColor FineGold = FColor(178, 105, 45);
        const FVector2D Center(Card.X + Card.W / 2, Card.Y + Card.H / 2);
        Box(Card, FColor(25, 12, 16));
        Picture(TEXT("glow"), Card, Alpha(FColor(189, 75, 25), 0.42f));
        Stroke(Card, Foil, 3);
        Stroke({Card.X + 8, Card.Y + 8, Card.W - 16, Card.H - 16}, FineGold);
        Stroke({Card.X + 13, Card.Y + 13, Card.W - 26, Card.H - 26}, Foil);

        Ring(Center, 52, 52, Foil, 2);
        Ring(Center, 42, 42, FineGold);
        Ring(Center, 28, 28, Foil);
        for (int32 Ray = 0; Ray < 16; ++Ray)
        {
            const double Heading = Ray * UE_PI / 8.0;
            const FVector2D Direction(FMath::Sin(Heading), FMath::Cos(Heading));
            const FVector2D Across(-Direction.Y, Direction.X);
            const double Length = Ray % 8 == 0 ? 92 : (Ray % 2 == 0 ? 66 : 48);
            const FVector2D Tip = Center + Direction * Length;
            const FVector2D Root = Center + Direction * 11;
            const FVector2D Shoulder = Center + Direction * 21;
            const FLinearColor RayColor = Ray % 2 == 0 ? Foil : FineGold;
            Line(Root, Shoulder + Across * 5, RayColor);
            Line(Shoulder + Across * 5, Tip, RayColor);
            Line(Tip, Shoulder - Across * 5, RayColor);
            Line(Shoulder - Across * 5, Root, RayColor);
        }
        Ring(Center, 9, 9, Foil, 2);

        for (int32 X : {-1, 1})
        {
            for (int32 Y : {-1, 1})
            {
                const FVector2D Corner = Center + FVector2D(X * 102, Y * 151);
                Line(Corner, Corner - FVector2D(X * 34, 0), Foil);
                Line(Corner, Corner - FVector2D(0, Y * 34), Foil);
                Line(Corner - FVector2D(X * 30, 0), Corner - FVector2D(0, Y * 30), FineGold);
                Ring(Corner - FVector2D(X * 10, Y * 10), 7, 7, Foil);
                Ring(Corner - FVector2D(X * 20, Y * 4), 4, 4, FineGold);
                Ring(Corner - FVector2D(X * 4, Y * 20), 4, 4, FineGold);
            }
        }
    }
    Canvas->Canvas->PopTransform();
}

void ARiftHUD::CardBack(FFrame R, FLinearColor Color)
{
    Box(R, FLinearColor(FColor(23,31,37)));
    Stroke(R, Alpha(Color, 0.66f));
    const FVector2D C(R.X + R.W / 2, R.Y + R.H / 2);
    const float Rad = FMath::Min(R.W, R.H) * 0.31f;
    Ring(C, Rad, Rad, Alpha(Color, 0.35f));
    Ring(C, Rad * 0.62f, Rad * 0.62f, Alpha(Color, 0.35f), 1, 0.78f, float(Now) * 0.2f);
    Line(C - FVector2D(Rad, 0), C - FVector2D(0, Rad), Alpha(Color, 0.65f));
    Line(C - FVector2D(0, Rad), C + FVector2D(Rad, 0), Alpha(Color, 0.65f));
    Line(C + FVector2D(Rad, 0), C + FVector2D(0, Rad), Alpha(Color, 0.65f));
    Line(C + FVector2D(0, Rad), C - FVector2D(Rad, 0), Alpha(Color, 0.65f));
}

FVector2D ARiftHUD::Zone(int32 Side, int32 Slot) const
{
    return Side == 0 ? FVector2D(219 + Slot * 180, 534 - Slot * 8) : FVector2D(1381 - Slot * 180, 534 - Slot * 8);
}

void ARiftHUD::DrawBackdrop()
{
    // Board borders, targeting cues and the active Theater are drawn separately.
    if (bPlainBoard)
    {
        Box({0, 0, 1600, 900}, Panel);
        return;
    }
    const FString Key = TheaterKey();
    const bool bGridiron = Key == TEXT("overworld/gridiron");
    const bool bLockedFrame = bGridiron || bFixedBackdrop || bReducedMotion;
    const float Zoom = bLockedFrame ? 1.f : (bReviewZoom ? 1.18f : ArtZoom);
    const FFrame Bg{800 - 800 * Zoom, 450 - 450 * Zoom, 1600 * Zoom, 900 * Zoom};
    const bool bVideo = !bReducedMotion && DrawVideoFrames(Key, Bg, Now - TheaterAt, true);
    FString Source(TEXT("__rift_arena_stream"));
    if (!bVideo)
    {
        Source = bGridiron ? FString(TEXT("overworld/rvs-arcade-preview")) : Key;
        if (!Texture(Source)) Source = TEXT("arena");
        Picture(Source, Bg, White, false, true);
    }
    if (bGridiron)
    {
        DrawLowerBlur(Source, Bg);
        Picture(TEXT("fade"), {0, 395, 1600, 505}, Alpha(White, 0.18f));
        return;
    }
    if (Now - TheaterAt < 0.9)
    {
        const float T = float((Now - TheaterAt) / 0.9);
        Picture(PreviousTheater, Bg, Alpha(White, 1 - T), false, true);
        const float Pulse = FMath::Sin(T * PI);
        if (bReduceFlashes || bReducedMotion)
        {
            const FLinearColor Edge = Alpha(Ink, .72f * Pulse);
            Box({0, 0, 18, 696}, Edge);
            Box({1582, 0, 18, 696}, Edge);
        }
        else Box({0, 0, 1600, 900}, Alpha(Ivory, Pulse * .22f));
    }
    // Pull bright skyline detail behind the larger fighter silhouettes.
    // Apply after the Theater crossfade so both sources share the same exposure.
    const bool bClose = Zoom > 1.f;
    Box({0, 0, 1600, 900}, Alpha(Ink, bClose ? .32f : .10f));
    DrawLowerBlur(Source, Bg);
    Picture(TEXT("fade"), {0, 461, 1600, 439}, Alpha(White, 0.20f));
    if (bReducedMotion || bLowEffects) return;
    for (int32 N = 0; N < 42; ++N)
    {
        const float X = FMath::Fmod(N * 89.177f + float(Now) * (8 + N % 9), 1600.0f);
        const float Y = 114 + FMath::Fmod(N * 37.31f + FMath::Sin(float(Now) * 0.45f + N) * 17, 530.0f);
        const float Radius = 3.0f + N % 5;
        const float Visibility = bClose ? .38f : 1.f;
        Picture(TEXT("glow"), {X - Radius, Y - Radius, Radius * 2, Radius * 2},
            Alpha(Gold, Visibility * (.35f + (N % 3) * .14f)));
    }
}

void ARiftHUD::DrawTop()
{
    Box({0, 0, 1600, 76}, Alpha(Ink, 0.94f));
    Box({0, 75, 1600, 1}, Alpha(Gold, 0.45f));
    const FVector2D Icon(51, 37);
    Ring(Icon, 17, 17, Alpha(Gold, 0.64f), 1.1f);
    Line(Icon + FVector2D(-12, 7), Icon + FVector2D(12, -7), Gold, 2);
    Line(Icon + FVector2D(-4, 15), Icon + FVector2D(4, -15), Gold, 2);
    Fit(TEXT("JUMP RIFT"), {82, 17, 185, 42}, 34, Ivory);
    Fit(bPractice ? TEXT("PRACTICE DUEL") : Encounter != INDEX_NONE && !bArcadeEncounter ? TEXT("STORY DUEL") : TEXT("ARCADE DUEL"),
        {282, 27, 224, 24}, 18, Ash);
    const FLinearColor TurnColor = Duel.Active == 0 ? Cyan : Coral;
    const bool Ready = !Duel.Active && Duel.Winner == INDEX_NONE && !Locked() && !Duel.PendingSkill;
    const bool SkipBattle = Duel.Seats[0].bSkipBattle;
    bool MustAttack = false;
    if (Ready && Duel.bBattle && !SkipBattle)
        for (int32 Lane=0; Lane<3; ++Lane)
            MustAttack |= Duel.MustAttack(0,Lane);
    const float PhaseWidth = Ready ? 278.f : 526.f;
    Box({537, 14, 526, 48}, Panel);
    Stroke({537, 14, 526, 48}, Alpha(TurnColor, .5f));
    Box({537, 14, 5, 48}, TurnColor);
    Fit(FString::Printf(TEXT("TURN %02d  /  %s  /  %s"), Duel.Turn, Duel.Active ? TEXT("RIVAL") : TEXT("YOU"),
        Duel.bBattle ? TEXT("BATTLE") : TEXT("MAIN")), {545, 25, PhaseWidth - 16, 28}, 22, TurnColor, 1);
    if (Ready)
    {
        const TCHAR* Next;
        if (MustAttack) Next = TEXT("Marked attack required");
        else if (Duel.bBattle || SkipBattle) Next = bUsingGamepad ? TEXT("Select End Turn") : TEXT("End Turn  /  Enter");
        else Next = !bUsingGamepad ? TEXT("Battle  /  Space") :
            Pad.bPlayStation ? TEXT("Battle  /  Square") : TEXT("Battle  /  X");
        Box({815, 23, 2, 30}, Alpha(Ash, .52f));
        Fit(Next, {825, 26, 228, 27}, 20, Gold, 1);
    }

    Button({1196, 19, 113, 38}, bArcadeEncounter ? TEXT("Arcade") : Encounter != INDEX_NONE ? TEXT("World Map") : TEXT("Main Menu"),
        bArcadeEncounter ? EAction::Arcade : Encounter != INDEX_NONE ? EAction::Story : EAction::Home);
    if (Encounter == INDEX_NONE) Button({1320, 19, 111, 38}, TEXT("Decks"), EAction::Deck);
    Button({1442, 19, 117, 38}, TEXT("Rules"), EAction::Help);
    DrawLife(0);
    DrawLife(1);
    const FString Arena = Duel.Field != INDEX_NONE ? Duel.Cards[Duel.Field].Name : bArcadeEncounter ?
        (bCrewArcade ? FString(TEXT("The RVS Crew")) : SeriesName(Rival)) : Encounter != INDEX_NONE ? Campaign.Place() :
        bPractice ? TEXT("Rift Observatory") : Duel.Cards[250 + Rival * 15 + 12].Name;
    const bool bFinalDuel = Encounter == Duel.Boss && Duel.Field == INDEX_NONE;
    Box({575, 179, 450, 43}, Alpha(Ink, .90f));
    Fit(Arena, {582, 184, 436, 32}, 26, Ivory, 1);
    if (bFinalDuel || Duel.Field != INDEX_NONE)
    {
        Box({575, 222, 450, 28}, Alpha(Ink, .94f));
        Fit(bFinalDuel ? TEXT("RVS DUB MASTER  /  FINAL DUEL") : TEXT("THEATER  /  MATCHING ATK & DEF +20%"),
            {582, 224, 436, 24}, 17, Gold, 1);
    }
}

void ARiftHUD::DrawLife(int32 Side)
{
    const bool bRival = Side == 1;
    const FLinearColor Color = bRival ? Coral : Cyan;
    const FRiftSeat& Seat = Duel.Seats[Side];
    const float X = bRival ? 910.f : 100.f;
    const FString Bar = bRival ? TEXT("battle-hud/rival") : TEXT("battle-hud/player");
    FString Model;
    const FString Head=LifePortrait(bRival,Model);
    const FFrame HeadBox{bRival ? 1506.f : 0.f,79,94,100};
    if (!Model.IsEmpty() && Texture(Head)) Picture(Head,HeadBox,White,bRival);
    else if (!bRival) DrawDuelist(HeadBox, Campaign.Market.bCustomLook ? Campaign.Market : FRiftMarket::Preset(Campaign.Avatar),true);
    const int32 ModelCard = Model.IsEmpty() ? INDEX_NONE : Duel.Find(*Model);
    const FString Name = bRival ? RivalName() : Duel.Cards.IsValidIndex(ModelCard) ? Duel.Cards[ModelCard].Name : Campaign.Name;
    const float NameX = bRival ? X + 26 : X;
    Box({NameX, 139, 564, 36}, Alpha(Ink, .95f));
    Fit(Name, {NameX + (bRival ? 198 : 10), 144, 356, 27}, 21, Ivory, bRival ? 2 : 0);
    Fit(FString::Printf(TEXT("HAND %d   /   DECK %d"), Seat.Hand.Num(), Seat.Deck.Num()),
        {NameX + (bRival ? 10 : 378), 146, 176, 23}, 18, Seat.Deck.Num() <= 1 ? Gold : Color, bRival ? 0 : 2);
    int32 ShownLP = Seat.LP;
    const float Flight = float(Now - FxAt) - AttackCutSeconds();
    if (!bMagicFx && LastBattle.bValid && LastBattle.LifeLoss > 0 && LastBattle.Side != Side && Flight < RiftCombat25::Settled)
        ShownLP = FMath::RoundToInt(FMath::Lerp(float(LastBattle.LifeBefore), float(Seat.LP),
            RiftCombat25::Drain(Flight, bReducedMotion)));
    const FFrame Track{X,80,590,59};
    Picture(Bar,Track,FLinearColor(.15f,.15f,.18f,.8f),!bRival);
    const float Fill = FMath::Clamp(float(ShownLP)/FRiftSeat::StartingLP,0.f,1.f);
    if (auto* Tex = Texture(Bar); Fill > 0 && Tex && Tex->GetResource())
    {
        const float Offset = bRival ? 1-Fill : 0;
        FCanvasTileItem Slice(Origin+FVector2D(X+590*Offset,80)*Scale,Tex->GetResource(),
            FVector2D(590*Fill,59)*Scale,FVector2D(bRival ? Offset : 1,0),FVector2D(bRival ? 1 : 1-Fill,1),White);
        Slice.BlendMode = SE_BLEND_Translucent;
        Canvas->DrawItem(Slice);
    }
    const FString Digits = FString::FromInt(FMath::Max(0,ShownLP));
    // A fixed-width counter prevents the label from moving when LP loses a digit.
    const float Inset = bRival ? X + 390 : X;
    const float Counter = Inset + (bRival ? 50.f : 6.f);
    Box({Inset, 82, 200, 54}, Ink);
    Box({Inset + (bRival ? 196.f : 0.f), 82, 4, 54}, Color);
    Label(TEXT("LP"), Inset + (bRival ? 25.f : 175.f), 96, 22, Color, 1);
    const float Cell = 144.f / FMath::Max(5, Digits.Len());
    const float Size = FMath::Min(48.f, Cell * 1.72f);
    const float Left = Counter + (144.f - Cell * Digits.Len()) * (bRival ? 1.f : 0.f);
    for (int32 I = 0; I < Digits.Len(); ++I)
        Label(Digits.Mid(I, 1), Left + (I + .5f) * Cell, 109.f - Size * .5f, Size, Ivory, 1);

}

void ARiftHUD::DrawBoard()
{
    const float Flight = float(Now - FxAt) - AttackCutSeconds();
    const float Drain = RiftCombat25::Drain(Flight, bReducedMotion);
    for (int32 Side = 0; Side < 2; ++Side)
    {
        const FLinearColor Color = Side == 0 ? Cyan : Coral;
        for (int32 Slot = 0; Slot < 3; ++Slot)
        {
            const FVector2D C = Zone(Side, Slot);
            const FRiftUnit& Unit = Duel.Seats[Side].Units[Slot];
            const auto& LaneResult = LastBattle.Lanes[Slot];
            const bool bHit = !bMagicFx && LastBattle.bValid && LastBattle.Side != Side &&
                LaneResult.Card != INDEX_NONE && Flight < RiftCombat25::Settled;
            const bool bFalling = bHit && LaneResult.bFallen;
            const bool bOccupied = Unit.Card != INDEX_NONE || bFalling;
            const FFrame Tile{float(C.X) - 84, float(C.Y) - 4, 168, 65};
            const FFrame Hit{Tile.X, float(C.Y) - (bOccupied ? 238 : 4), Tile.W, bOccupied ? 299.f : 65.f};
            const bool bHover = Hit.Has(Mouse);
            const bool bMarked = Side == 0 && ((Tributes & (1 << Slot)) || SelectedUnit == Slot);
            const bool bPlayerCanAct = Duel.Active == 0 && Duel.Winner == INDEX_NONE && !Locked();
            const bool bAiming = Duel.bBattle && SelectedUnit != INDEX_NONE && Side == 1 && bOccupied;
            const int32 Selected = SelectedCard();
            const FRiftCard* Selection = Duel.Cards.IsValidIndex(Selected) ? &Duel.Cards[Selected] : nullptr;
            const int32 Paid = ((Tributes & 1) != 0) + ((Tributes & 2) != 0) + ((Tributes & 4) != 0);
            const bool bSummonTarget = !Duel.bBattle && SelectedHand != INDEX_NONE && Side == 0 &&
                Duel.Seats[0].CanSummon() && Selection && Selection->Kind == ERiftKind::Character &&
                (Paid < Selection->Tributes() ? CanMarkTribute(*Selection,Slot) : !bOccupied || (Tributes & (1 << Slot)));
            const bool bMagicTarget = SelectedMagic != INDEX_NONE && Selection && bOccupied &&
                Side == (Selection->TargetsEnemy() ? 1 : 0);
            const bool bSacrificeTarget = bChoosingSacrifice && Side == 0 && Duel.CanSacrificeAlly(SelectedUnit, Slot);
            const bool bTarget = bPlayerCanAct && (bAiming || bSummonTarget || bMagicTarget || bSacrificeTarget);
            const FLinearColor Mark = bMarked || bTarget ? Gold : Color;
            if (bTarget)
                Picture(TEXT("glow"), {Tile.X - 45, Tile.Y - 45, Tile.W + 90, Tile.H + 80}, Alpha(Mark, 0.50f));
            Box(Tile, Alpha(Ink, bOccupied ? .98f : .84f));
            Stroke(Tile, Alpha(Mark, bHover || bMarked || bTarget ? 0.91f : 0.39f), bHover || bMarked || bTarget ? 2 : 1);
            Line({Tile.X + 12, Tile.Y}, {Tile.X + 42, Tile.Y}, Mark, 1.5f);
            Line({Tile.X + Tile.W - 42, Tile.Y + Tile.H}, {Tile.X + Tile.W - 12, Tile.Y + Tile.H}, Mark, 1.5f);
            if (!bOccupied)
            {
                const FVector2D Center(C.X, C.Y + 16);
                Ring(Center, 21, 13, Alpha(Color, 0.43f));
                Line(Center - FVector2D(7, 0), Center + FVector2D(7, 0), Alpha(Color, 0.71f));
                Line(Center - FVector2D(0, 6), Center + FVector2D(0, 6), Alpha(Color, 0.71f));
                Fit(FString::Printf(TEXT("CHARACTER %d"), Slot + 1), {Tile.X + 4, Tile.Y + 39, 160, 21}, 16, Color, 1);
            }
            else
            {
                const FRiftCard& Card = Duel.Cards[bFalling ? LaneResult.Card : Unit.Card];
                const float Y = float(C.Y);
                const float X = Tile.X + 5;
                FString UnitName = Card.Name;
                if (Scale < .85f)
                {
                    if (UnitName.StartsWith(TEXT("Nicholas D."))) UnitName = TEXT("Wolfwood");
                    else if (UnitName.StartsWith(TEXT("Vash the Stampede"))) UnitName = TEXT("Vash");
                    else if (UnitName.Equals(TEXT("Son Goku (Kakarot)"), ESearchCase::IgnoreCase)) UnitName = TEXT("Son Goku");
                }
                Fit(UnitName, {X, Y, 158, 19}, 19, Ivory, 1);
                const int32 FinalDef = bHit ? LaneResult.After : Duel.Def(Side, Slot);
                const int32 ShownDef = bHit && Flight < RiftCombat25::Contact ? LaneResult.Before : FinalDef;
                const float BarDef = bHit && !bReducedMotion
                    ? FMath::Lerp(float(LaneResult.Before), float(FinalDef), Drain) : float(ShownDef);
                const int32 MaxDef = bHit && LaneResult.MaxBefore > 0 ? LaneResult.MaxBefore :
                    bFalling ? LaneResult.Before : Duel.MaxDef(Side, Slot);
                const float Fraction = FMath::Clamp(BarDef / FMath::Max(1, MaxDef), 0.f, 1.f);
                const FLinearColor DefColor = Fraction <= .25f ? Coral : Cyan;
                Fit(TEXT("ATK"), {X, Y + 19, 36, 17}, 17, Ivory);
                Fit(bFalling ? FString(TEXT("-")) : FString::FromInt(Duel.Atk(Side, Slot)),
                    {X + 39, Y + 17, 119, 19}, 20, Ivory, 2);
                Box({X, Y + 36, 158, 20}, Ink);
                Fit(TEXT("DEF"), {X, Y + 36, 36, 20}, 19, Cyan);
                // A fallen lane reports its pre-hit DEF, not its maximum. Never invent a cap.
                const FString Defense = bFalling ? FString::FromInt(ShownDef) :
                    FString::Printf(TEXT("%d/%d"), ShownDef, MaxDef);
                if (Scale < .85f)
                {
                    const FString Current = FString::FromInt(ShownDef);
                    const float Step25 = 115.f / FMath::Max(6, Current.Len());
                    for (int32 D = 0; D < Current.Len(); ++D)
                        Label(Current.Mid(D, 1), X + 156 - (Current.Len() - D - .5f)*Step25,
                            Y + 35, FMath::Min(22.f, Step25*1.45f), DefColor, 1);
                }
                else Fit(Defense, {X + 39, Y + 35, 119, 20}, 20, DefColor, 2);
                Box({X, Y + 56, 158, 4}, Alpha(Ash, .25f));
                if (Fraction > 0) Box({X, Y + 56, 158 * Fraction, 4}, DefColor);
            }
            Register(Hit, EAction::Unit, Side, Slot);
            const FFrame MagicPad{Tile.X, float(C.Y) + 65, 168, 35};
            const int32 Magic = Duel.Seats[Side].Magic[Slot];
            Box(MagicPad, Alpha(Ink, 0.88f));
            Stroke(MagicPad, Alpha(SelectedMagic == Slot && Side == 0 ? Gold : Color, MagicPad.Has(Mouse) ? 0.87f : 0.39f));
            if (Magic != INDEX_NONE && Side == 0)
                Fit(Duel.Cards[Magic].Name, {MagicPad.X + 5, MagicPad.Y + 7, 158, 21}, 17, Cyan, 1);
            else if (Magic != INDEX_NONE) Label(TEXT("SET MAGIC"), C.X, MagicPad.Y + 7, 17, Coral, 1);
            else Label(FString::Printf(TEXT("MAGIC %d"), Slot + 1), C.X, MagicPad.Y + 7, 17, Ash, 1);
            Register(MagicPad, EAction::Magic, Side, Slot);
        }
    }
    const FFrame FieldPad{724, 503, 152, 105};
    Box(FieldPad, Alpha(Ink, 0.91f));
    const bool bHighlight = FieldPad.Has(Mouse) || (SelectedHand != INDEX_NONE && Duel.Cards[SelectedCard()].Kind == ERiftKind::Field);
    Stroke(FieldPad, Alpha(Gold, bHighlight ? 0.93f : 0.45f), bHighlight ? 2 : 1);
    if (Duel.Field != INDEX_NONE)
    {
        Picture(TheaterKey(), {729, 508, 142, 66}, White, false, true);
        Fit(Duel.Cards[Duel.Field].Name, {731, 580, 138, 22}, 17, Ivory, 1);
    }
    else
    {
        Ring({800, 542}, 22, 22, Alpha(Gold, 0.72f), 1.25f, 0.85f, -float(Now) * 0.3f);
        Ring({800, 542}, 13, 13, Alpha(Gold, 0.53f), 1, 0.8f, float(Now) * 0.5f);
        Line({784, 551}, {816, 533}, Gold, 1.4f);
        Label(TEXT("THEATER"), 800, 577, 18, Ivory, 1);
    }
    const int32 Ready = Duel.DirectAttackers();
    if (Ready && !Locked())
        Button({FieldPad.X, FieldPad.Y + 8, FieldPad.W, 52},
            FString::Printf(TEXT("%s x%d"), Duel.Active ? TEXT("Rival attack") : TEXT("Attack all"), Ready), EAction::TeamAttack, 0, true, true);
    else Register(FieldPad, EAction::Field);
}

#include "RiftLaunch.inl"

// Reuse the caster transform for charge and launch. The raised barrel must
// reach its planted pose before the sustained beam starts, even on slow frames.
static FVector2D RiftCasterOffset(float Beat, double Facing, bool bRaisedBarrel)
{
    const float Load = FMath::Sin(PI * FMath::Clamp(Beat / .16f, 0.f, 1.f));
    const float Drive = FMath::SmoothStep(bRaisedBarrel ? .08f : .12f, bRaisedBarrel ? .16f : .23f, Beat)
        * (1 - FMath::SmoothStep(.44f,.78f,Beat));
    return FVector2D(Facing * (38 * Drive - 14 * Load), 6 * Load - 6 * Drive);
}

void ARiftHUD::DrawUnit(int32 Side, int32 Slot, int32 Id, float Fade, float Fall)
{
    const FRiftCard& Card = Duel.Cards[Id];
    const FRiftUnit& Unit = Duel.Seats[Side].Units[Slot];
    FVector2D C = Zone(Side, Slot);
    const float Beat = float(Now - FxAt) - AttackCutSeconds();
    // Match the three field beats without displacing the sprite or the hit region.
    const bool bHeld = bReducedMotion && LastBattle.bValid && !bMagicFx && Beat >= 0 && Beat < 1.14f;
    const bool bCaster = bHeld && Side == LastBattle.Side && Slot == LastBattle.Source && Id == LastBattle.Card;
    const bool bDefender = bHeld && Side != LastBattle.Side && LastBattle.Lanes[Slot].Card == Id;
    const int32 Pose = Beat < .16f ? 0 : Beat < .72f ? 1 : 2;
    const auto PoseFrame = [Pose](int32 Count) { return Pose == 0 ? 0 : Pose == 1 ? Count / 2 : Count - 1; };
    if (LastBattle.bValid && !bMagicFx && !bReduceFlashes && !bReducedMotion && Beat >= 0 && Beat < 1.14f)
    {
        const float Direction = Side == 0 ? 1.f : -1.f;
        if (Side == LastBattle.Side && Slot == LastBattle.Source && LastBattle.Card == Id)
        {
            C += RiftCasterOffset(Beat, Direction, Duel.Cards[Card.Base].Id == TEXT("00-c00"));
        }
        else if (Side != LastBattle.Side && LastBattle.Lanes[Slot].Card == Id)
        {
            const auto& LaneHit = LastBattle.Lanes[Slot];
            const float Recoil = FMath::Sin(PI * FMath::Clamp((Beat - (LaneHit.bEvaded ? .19f : RiftCombat25::Contact)) / .35f,0.f,1.f));
            C.X -= Direction * Recoil * (LaneHit.bImmune ? 0 : LaneHit.bWard ? 8 : 26);
            C.Y -= Recoil * (LaneHit.bEvaded ? 58 : 5);
        }
    }
    const float Age = bReducedMotion ? 0.f : Unit.Entered > 0.0 ? float(Now - Unit.Entered) : float(Now + Slot * 2.75);
    const float Intro = !bReducedMotion && Unit.Entered > 0.0 ? FMath::Clamp(Age * 2.9f, 0.0f, 1.0f) : 1.0f;
    const float Breath = FMath::Sin(Age * 2.25f) * 3.2f;
    const float Taunt = FMath::Fmod(Age, 30.0f);
    const float Lift = Age > 29 && Taunt < 1.0f ? FMath::Sin(Taunt * PI) * 11 : 0;
    const float Y = C.Y - 4 + (1 - Intro) * 35 - Lift + Fall * 53;
    const bool bMaskedRvs = Side == 1 && Id == Duel.Boss;
    const int32 Form = Id == Duel.Boss ? RiftRvsVisual::PowerForm(Unit.BossPower) : 0;
    const bool bCrewAttack = Card.AnimationFrames > 0 && LastBattle.Card == Id && Now >= FxAt &&
        Now - FxAt < double(Card.AnimationFrames * Card.AnimationMs) / 1000.0;
    const double CrewLoopSeconds = double(Card.AnimationFrames * Card.AnimationMs) / 1000.0;
    const double CrewTime = bReducedMotion ? 0.0 : bCrewAttack ? Now - FxAt :
        CrewLoopSeconds > 0.0 ? FMath::Fmod(Age, CrewLoopSeconds) : 0.0;
    const bool bEasyTyki = Duel.Cards[Card.Base].Id == TEXT("crew-03-character");
    FString Key = bMaskedRvs ? FString::Printf(TEXT("rvs_mask_form%d"), Form) :
        Id == Duel.Boss ? FString::Printf(TEXT("rvs%d_sprite"), Form) :
        bEasyTyki ? FString::Printf(TEXT("crew/easytyki-idle-%02d"), FMath::FloorToInt(Age * 6) % 8) :
        CrewAnimationKey(Card, CrewTime, true);
    const FString& BaseId = Duel.Cards[Card.Base].Id;
    const FString Idle = TEXT("idle/") + BaseId;
    if (Texture(Idle)) Key = Idle;
    const double PostTime = Now - FxAt - AttackCutSeconds();
    if (bCaster)
    {
        FString HeldKey;
        if (Card.PostFrames > 0)
            HeldKey = FString::Printf(TEXT("post/%s_%03d"), *BaseId, PoseFrame(Card.PostFrames));
        else if (Card.AnimationFrames > 0 && Card.Sprite.StartsWith(TEXT("crew/")))
            HeldKey = CrewAnimationKey(Card, (PoseFrame(Card.AnimationFrames) + .25) * FMath::Max(1,Card.AnimationMs) / 1000.0, true);
        if (!HeldKey.IsEmpty() && Texture(HeldKey)) Key = HeldKey;
    }
    else if (!bReducedMotion && !bMagicFx && LastBattle.bValid && LastBattle.Side == Side && LastBattle.Source == Slot &&
        LastBattle.Card == Id && PostTime >= 0 && PostTime < Card.PostFrames * Card.PostMs / 1000.0)
    {
        Key = FString::Printf(TEXT("post/%s_%03d"), *BaseId, int32(PostTime * 1000 / Card.PostMs));
    }
    const FLinearColor Accent = bMaskedRvs ? RiftRvsVisual::FormAccent(Form) : Side == 0 ? Cyan : Coral;
    // Held foot marks keep all three beats readable even for a one-frame fighter.
    if (bCaster)
    {
        const float Half = Pose == 0 ? 34.f : Pose == 1 ? 76.f : 52.f;
        const FVector2D Anchor(C.X,C.Y - 12);
        Ring(Anchor, Half, 8, Ink, 5);
        Ring(Anchor, Half, 8, Pose == 1 ? Gold : Accent, 2);
    }
    if (bDefender && Pose == 1)
    {
        const auto& Hit = LastBattle.Lanes[Slot];
        if (Hit.bEvaded && Beat >= .19f) Fade *= .55f;
        else if (!Hit.bEvaded && !Hit.bImmune && Beat >= RiftCombat25::Contact) Fade *= Hit.bFallen ? .38f : .82f;
    }
    Picture(TEXT("glow"), {float(C.X) - 104, float(C.Y) - 50, 208, 98}, Alpha(Accent, 0.5f * Fade));
    const bool TrackOrigin = !bMagicFx && LastBattle.bValid && LastBattle.Side == Side &&
        LastBattle.Source == Slot && LastBattle.Card == Id && Beat >= 0 && Beat < 1.14f &&
        (OriginStrike != StrikeNumber || !bOriginLocked);
    if (!bTestSigil && Texture(Key))
    {
        UTexture2D* Sprite = Texture(Key);
        const float H = ((Id == Duel.Boss ? 288 : 232) + Breath) * (bReviewZoom ? 1.14f : ArtZoom) * (0.82f + 0.18f * Intro) * (1 - 0.42f * Fall);
        const float W = FMath::Min(220.0f, H * float(Sprite->GetSizeX()) / Sprite->GetSizeY());
        Picture(TEXT("glow"), {float(C.X) - W * 0.78f, Y - H * 1.01f, W * 1.56f, H * 1.23f}, Alpha(Accent, 0.27f * Fade));
        // Keep the soft footprint on the paving as the stance lunges or lifts.
        // Bound both layers to this lane and stop above the nameplate.
        const FVector2D Ground = Zone(Side, Slot);
        const float GroundY = float(Ground.Y) - 5.f;
        const float GroundX = float(C.X);
        const float Clearance = FMath::Clamp((GroundY - Y) / 54.f, 0.f, 1.f);
        const float Span = FMath::Min(82.f - FMath::Abs(GroundX - float(Ground.X)), W * .48f);
        const float ContactAlpha = Fade * Intro * (1.f - Fall);
        if (Span > 0.f && ContactAlpha > 0.f)
        {
            const float Depth = FMath::Clamp(H * .078f, 12.f, 24.f);
            Picture(TEXT("glow"), {GroundX - Span, GroundY - Depth, Span * 2.f, Depth},
                Alpha(FLinearColor::Black, .52f * ContactAlpha * (1.f - .6f * Clearance)));
            Picture(TEXT("glow"), {GroundX - Span * .86f, GroundY - Depth * .53f, Span * 1.72f, Depth * .53f},
                Alpha(FLinearColor::Black, .83f * ContactAlpha * (1.f - Clearance)));
        }
        const bool bFlipSprite = Side == 1 && !bMaskedRvs;
        const FFrame SpriteRect{float(C.X) - W * .5f, Y - H, W, H};
        Picture(Key, SpriteRect, Alpha(White, Fade * Intro), bFlipSprite);
        // Sample the actual texture after pose selection, including held frames.
        // Once the shot leaves, later movement must not pull the path backwards.
        if (TrackOrigin)
        {
            if (const FIntPoint* Point = RiftLaunchPoints().Find(Key))
            {
                const float U = float(bFlipSprite ? 100 - Point->X : Point->X) * .01f;
                LaunchOrigin = FVector2D(SpriteRect.X + U * W, SpriteRect.Y + Point->Y * .01f * H);
                bFromSigil = false;
                OriginStrike = StrikeNumber;
                bOriginSet = true;
                bOriginLocked = Beat >= .16f;
            }
        }
    }
    else
    {
        const float H = (119 + Breath) * (1 - 0.4f * Fall);
        const FFrame Sigil{float(C.X) - 48, Y - H - 16, 96, H};
        if (TrackOrigin)
        {
            LaunchOrigin = FVector2D(C.X + (Side == 0 ? 48 : -48), Sigil.Y + H * .5f);
            OriginStrike = StrikeNumber;
            bFromSigil = bOriginSet = true;
            bOriginLocked = Beat >= .16f;
        }
        Picture(TEXT("glow"), {Sigil.X - 42, Sigil.Y - 45, 180, H + 90}, Alpha(Accent, 0.58f * Fade));
        Box(Sigil, Alpha(Ink, Fade * Intro * 0.8f));
        DrawCardArt(Id, {Sigil.X + 4, Sigil.Y + 4, 88, H - 8});
        if (Fade * Intro < 1.0f) Box({Sigil.X + 4, Sigil.Y + 4, 88, H - 8}, Alpha(Ink, 1 - Fade * Intro));
        Stroke(Sigil, Alpha(Accent, Fade * Intro * 0.9f));
        Ring({C.X, Sigil.Y + H / 2}, 57, H * 0.62f, Alpha(Accent, Fade * Intro * 0.46f), 1, 0.77f, Age * 0.46f);
    }
    if (Age > 29 && Taunt < 1.0f && Fade > 0.5f)
        Ring({C.X, C.Y - 19 - Lift}, 55 + Lift * 3, 12 + Lift, Alpha(Accent, (1 - Taunt) * 0.8f), 1.7f);
}

void ARiftHUD::DrawUnits()
{
    for (int32 Slot = 0; Slot < 3; ++Slot)
    {
        for (int32 Side = 0; Side < 2; ++Side)
        {
            const int32 Id = Duel.Seats[Side].Units[Slot].Card;
            if (Id == INDEX_NONE || (!bMagicFx && LastBattle.bValid && LastBattle.Side != Side && LastBattle.Lanes[Slot].bFallen && Now - FxAt < AttackCutSeconds() + RiftCombat25::Settled)) continue;
            DrawUnit(Side, Slot, Id);
        }
    }
    const float T = float(Now - FxAt);
    const float Cut = AttackCutSeconds();
    if (!bMagicFx && LastBattle.bValid && (bReducedMotion ? Now - FxAt < Cut + RiftCombat25::Settled : T < Cut + .80f))
    {
        const float Fall = bReducedMotion ? 0.f : FMath::Clamp((T - Cut - RiftCombat25::Contact) / .38f, 0.f, 1.f);
        for (int32 Lane=0; Lane<3; ++Lane)
        {
            const auto& HitLane = LastBattle.Lanes[Lane];
            if (HitLane.bFallen && HitLane.Card != INDEX_NONE)
                DrawUnit(1 - LastBattle.Side, Lane, HitLane.Card, 1 - Fall, Fall);
        }
    }
}

void ARiftHUD::DrawHand()
{
    // Draw status ribbons after the standees so wide sprites cannot obscure them.
    for (int32 Side = 0; Side < 2; ++Side)
    {
        for (int32 Slot = 0; Slot < 3; ++Slot)
        {
            const FRiftUnit& Unit = Duel.Seats[Side].Units[Slot];
            if (Unit.Card == INDEX_NONE) continue;
            const FVector2D C = Zone(Side, Slot);
            const bool bForced=Duel.MustAttack(Side,Slot);
            if(TheaterPreviewCard!=INDEX_NONE && SelectedHand!=INDEX_NONE && SelectedCard()==TheaterPreviewCard &&
                !TheaterChanges[Side][Slot].IsEmpty())
            {
                const FFrame Banner{float(C.X)-84,float(C.Y)-(bForced ? 101.f : 72.f),168,27};
                Box(Banner,Ink);
                Stroke(Banner,Gold);
                Fit(TheaterChanges[Side][Slot],{Banner.X+3,Banner.Y+2,162,24},17,Ivory,1);
            }
            if (bForced)
            {
                const FFrame Mark{float(C.X)-64,float(C.Y)-69,128,22};
                Box(Mark,Ink);
                Stroke(Mark,Gold);
                Fit(TEXT("Must Attack"),Mark,17,Gold,1);
            }
            if (Side == 0 && (Tributes & (1 << Slot)))
            {
                // Summon consumes marked lanes left to right, regardless of click order.
                int32 Order=1;
                for(int32 Lane=0; Lane<Slot; ++Lane) if(Tributes & (1 << Lane)) ++Order;
                const float Y=float(C.Y)-(bForced ? 96.f : 74.f);
                const FFrame Tag{float(C.X)-78,Y,156,23};
                Box(Tag,Alpha(Ink,.97f));
                Stroke(Tag,Gold);
                Fit(FString::Printf(TEXT("Tribute %d / Lane %d"),Order,Slot+1),Tag,17,Gold,1);
            }
            const bool bBeforeSave = !bMagicFx && LastBattle.bValid && LastBattle.Lanes[Slot].bWard &&
                Side != LastBattle.Side && Now - FxAt < AttackCutSeconds() + RiftCombat25::Contact;
            if (Unit.bWard || bBeforeSave)
            {
                Box({float(C.X) - 84, float(C.Y) - 31, 82, 25}, Cyan);
                Fit(Unit.bSecondWard || (bBeforeSave && Unit.bWard) ? TEXT("WARD x2") : TEXT("WARD"),
                    {float(C.X) - 82, float(C.Y) - 28, 78, 20}, 16, Ink, 1);
            }
            if (Unit.Stun)
            {
                Box({float(C.X) + 2, float(C.Y) - 31, 82, 25}, Coral);
                Label(TEXT("STUN"), C.X + 43, C.Y - 28, 16, Ink, 1);
            }
        }
    }
    const TArray<int32>& Hand = Duel.Seats[0].Hand;
    const float Step = FMath::Min(135.f, 820.f / FMath::Max(1, Hand.Num() - 1));
    const float CardWidth = FMath::Min(122.f, Step - 6);
    const float X = 755 - (CardWidth + (Hand.Num() - 1) * Step) * 0.5f;
    Box({0, 696, 1600, 204}, Alpha(Ink, .90f));
    Box({0, 696, 1600, 2}, Alpha(Gold, .68f));
    int32 Hovered = INDEX_NONE;
    for (int32 H = Hand.Num() - 1; H >= 0; --H)
    {
        const FFrame Lane{X + Step * H, 708, CardWidth, 182};
        if (Lane.Has(Mouse)) { Hovered = H; break; }
    }
    for (int32 H = 0; H < Hand.Num(); ++H)
    {
        if (Hovered == H) continue;
        const float Enter = HandEntered.IsValidIndex(H) ? FMath::Clamp(float(Now - HandEntered[H]) / 0.195f, 0.0f, 1.0f) : 1.0f;
        const FFrame R{X + Step * H, 734.f + (1 - Enter) * 115 - (SelectedHand == H ? 18 : 0), CardWidth, 156};
        CardFace(Hand[H], R, SelectedHand == H, false, SelectedHand == H && Hovered != H, true);
        Register(R, EAction::Hand, H);
    }
    if (Hovered != INDEX_NONE)
    {
        const FFrame R{X + Step * Hovered, 708, CardWidth, 168};
        CardFace(Hand[Hovered], R, true, false, SelectedHand == Hovered, true);
        Register({R.X, R.Y, R.W, 182}, EAction::Hand, Hovered);
    }
    int32 HoverCard = Hovered != INDEX_NONE ? Hand[Hovered] : INDEX_NONE;
    if (HoverCard == INDEX_NONE)
    {
        for (int32 Side = 0; Side < 2 && HoverCard == INDEX_NONE; ++Side)
        {
            for (int32 Slot = 0; Slot < 3; ++Slot)
            {
                const FVector2D C = Zone(Side, Slot);
                const FFrame R{float(C.X) - 84, float(C.Y) - 4, 168, 65};
                if (R.Has(Mouse)) HoverCard = Duel.Seats[Side].Units[Slot].Card;
            }
        }
    }
    if (HoverCard != INDEX_NONE && !Locked())
    {
        DrawPreview(HoverCard, {536, 178, 528, 316});
    }
}

void ARiftHUD::DrawActions()
{
    const auto& Player = Duel.Seats[0];
    const auto& Opponent = Duel.Seats[1];
    const double DrawAge = Now - DeckDrawAt;
    const int32 Frame = FMath::FloorToInt(DrawAge * 10.0);
    const FString DeckKey = Frame >= 0 && Frame < 9 ? FString::Printf(TEXT("battle-hud/draw%d"),Frame) : FString(TEXT("battle-hud/deck"));
    // All controls stay outside the 9-card hand, including its enlarged focus state.
    const auto ActionButton = [this](FFrame R, const FString& Text, EAction Action, int32 A = 0,
        bool bEnabled = true, bool bPrimary = false)
    {
        const bool bFocus = bEnabled && R.Has(Mouse);
        const FLinearColor Edge = bPrimary ? Gold : Ash;
        Box(R, bEnabled && bPrimary ? (bFocus ? Ivory : Gold) : bFocus ? FLinearColor(FColor(49,61,65)) : Panel);
        Stroke(R, Alpha(bFocus ? Ivory : Edge, bEnabled ? .74f : .22f), bFocus ? 2 : 1);
        Fit(Text, {R.X + 6, R.Y + R.H * .5f - 11, R.W - 12, 23}, 19,
            bEnabled ? (bPrimary ? Ink : Ivory) : Ash, 1);
        if (bEnabled) Register(R, Action, A);
    };
    const auto Readout = [this](FFrame R, const FString& Text, FLinearColor Color)
    {
        Box(R, Ink);
        Stroke(R, Alpha(Color, .54f));
        Fit(Text, {R.X + 5, R.Y + R.H * .5f - 10, R.W - 10, 22}, 18, Color, 1);
    };
    Picture(DeckKey,{1456,710,138,152},White);
    const int32 Yours = Player.Deck.Num(), Theirs = Opponent.Deck.Num();
    Readout({1458,854,134,36}, FString::Printf(TEXT("DECK  %d"), Yours), Yours <= 1 ? Gold : Ivory);
    // EndTurn skips a single empty deck. It compares LP only if both are empty.
    if (Duel.Winner == INDEX_NONE && (Yours <= 1 || Theirs <= 1))
    {
        const bool BothEmpty = !Yours && !Theirs;
        const TCHAR* Stock = BothEmpty ? TEXT("Both decks empty") :
            !Yours ? TEXT("Your deck is empty") : !Theirs ? TEXT("Rival deck empty") :
            Yours == 1 && Theirs == 1 ? TEXT("One card each") :
            Yours == 1 ? TEXT("Your deck  /  1 left") : TEXT("Rival deck  /  1 left");
        const TCHAR* Rule = BothEmpty ? TEXT("LP decides at turn end") :
            !Yours ? TEXT("You skip turns") : !Theirs ? TEXT("Rival skips turns") :
            TEXT("Empty deck skips turns");
        Box({14,641,246,47}, Ink);
        Stroke({14,641,246,47}, Alpha(Gold,.68f));
        Fit(Stock,{20,643,234,21},18,Gold,1);
        Fit(Rule,{20,664,234,21},18,Ivory,1);
    }
    ActionButton({14, 711, 246, 44}, FString::Printf(TEXT("Your Graveyard  %d"), Player.Grave.Num()), EAction::Grave, 0);
    ActionButton({14, 762, 246, 44}, FString::Printf(TEXT("Rival Graveyard  %d"), Opponent.Grave.Num()), EAction::Grave, 1);
    const bool bStrike = !bMagicFx && LastBattle.bValid && Locked();
    // The rules already resolved the attack. Do not reveal its outcome during wind-up.
    if (Duel.History.Num() && (!bStrike || Now - FxAt >= AttackCutSeconds() + RiftCombat25::Contact))
    {
        Label(TEXT("LAST ACTION"), 14, 813, 19, Gold);
        Paragraph(Duel.History.Last(), {14, 837, 246, 61}, 18, Ivory);
    }
    const bool bYourTurn = Duel.Active == 0 && Duel.Winner == INDEX_NONE && !Locked();
    const FFrame HintBox{281, 641, 948, 47};
    Box(HintBox, Alpha(Ink, .98f));
    Stroke(HintBox, Alpha(Gold, .60f));
    int32 Visible = 0;
    if (bYourTurn && !Duel.PendingSkill)
    {
        // Keep the original choice keys when filtering so a graveyard choice
        // can never become a deck action as empty positions collapse.
        int32 Options[6], Counts[2] = {};
        for (int32 Choice = 0; Choice < 6; ++Choice)
        {
            Options[Choice] = Duel.CrewRecoveryCard(SelectedUnit, Choice);
            if (Options[Choice] != INDEX_NONE) { ++Counts[Choice / 3]; ++Visible; }
        }
        if (Visible)
        {
            const bool bBoth = Counts[0] && Counts[1];
            const float Width = (940.f - (bBoth ? 12.f : 0.f) - (bBoth ? 216.f : 108.f)) / Visible;
            float X = 285.f;
            for (int32 Pile = 0; Pile < 2; ++Pile)
            {
                if (!Counts[Pile]) continue;
                if (Pile && bBoth) X += 12.f;
                const FLinearColor Tint = Pile ? Gold : Cyan;
                Box({X,645,3,39}, Tint);
                Fit(Pile ? TEXT("Graveyard") : TEXT("Deck"), {X+6,654,96,24}, 18, Tint, 1);
                X += 108.f;
                for (int32 Choice = Pile * 3; Choice < Pile * 3 + 3; ++Choice)
                {
                    const int32 Id = Options[Choice];
                    if (Id == INDEX_NONE) continue;
                    ActionButton({X,645,Width-4,39}, Duel.Cards[Id].Name, EAction::CrewRecovery, Choice, true, true);
                    X += Width;
                }
            }
        }
    }
    const FFrame EndBox{1243, 804, 203, 42};
    const FFrame DirectBox{1243, 754, 203, 43};
    const FFrame SpreadBox{1243, 853, 203, 39};
    const bool bAiming = bYourTurn && !Duel.PendingSkill && Duel.CanAttack(SelectedUnit);
    const bool bDirect = bAiming && (Opponent.CountUnits() == 0 || Duel.HasSkill(0, SelectedUnit, 19));
    const bool bSpread = bAiming && Duel.CanSpreadAttack(SelectedUnit);
    if (Visible == 0)
    {
        FString Preview;
        if (bYourTurn && Duel.bBattle && !Duel.PendingSkill)
        {
            // PollGamepad places Mouse at the focused hit's center. Reuse the actual
            // board hit regions so a standee and its stat tile give the same result.
            if (bSpread && SpreadBox.Has(Mouse))
                Preview = Duel.Forecast(SelectedUnit, FRiftDuel::SpreadTarget, true);
            else
            {
                bool bFocused = false;
                for (const FHit& Hit : Hits)
                {
                    if (!Hit.Bounds.IsInside(Mouse)) continue;
                    if (Hit.Action == EAction::TeamAttack)
                        Preview = Duel.Forecast(INDEX_NONE, INDEX_NONE);
                    else if (bAiming && Hit.Action == EAction::Unit && Hit.A == 1 &&
                        Opponent.Units[Hit.B].Card != INDEX_NONE)
                    {
                        Preview = Duel.Forecast(SelectedUnit, Hit.B);
                        if (!Preview.IsEmpty())
                            Preview = FString::Printf(TEXT("Forecast   /   %s   /   %s"),
                                *Duel.Cards[Opponent.Units[Hit.B].Card].Name, *Preview);
                    }
                    else continue;
                    bFocused = true;
                    break;
                }
                // A disabled button has no controller focus. Show its blocker as
                // soon as an attacker is selected, until a target takes focus.
                if (!bFocused && bAiming)
                    Preview = Duel.Forecast(SelectedUnit, INDEX_NONE);
            }
        }
        // Mirror Apply's immunity checks and integer rounding without consuming the set card.
        if (bYourTurn && !Duel.bBattle && !Duel.PendingSkill && (SelectedMagic!=INDEX_NONE || bChoosingTwinReturn))
        {
            const int32 SpellId=SelectedMagic>=0 && SelectedMagic<3 ? Player.Magic[SelectedMagic] : INDEX_NONE;
            const FRiftCard* Spell=Duel.Cards.IsValidIndex(SpellId) ? &Duel.Cards[SpellId] : nullptr;
            const int32 TargetSide=bChoosingTwinReturn || (Spell && Spell->TargetsEnemy()) ? 1 : 0;
            for (const FHit& Hit : Hits)
            {
                if (Hit.Action!=EAction::Unit || Hit.A!=TargetSide || !Hit.Bounds.IsInside(Mouse)) continue;
                const auto& Unit=Duel.Seats[TargetSide].Units[Hit.B];
                if (!Duel.Cards.IsValidIndex(Unit.Card)) continue;
                const auto& Target=Duel.Cards[Unit.Card];
                if (TargetSide==1 && Duel.Cards.IsValidIndex(Target.Base) && Duel.Cards[Target.Base].Id==TEXT("crew-scooby"))
                {
                    Preview=bChoosingTwinReturn ? TEXT("Scooby resists Twin Return   /   Battle damage still applies") :
                        TEXT("Scooby blocks hostile Magic   /   Casting still spends the card");
                    break;
                }
                if (bChoosingTwinReturn || !Spell || !Spell->TargetsUnit()) break;
                int32 WaterCount=0;
                if (Target.Effect==ERiftEffect::Fisherman)
                    for (const auto& WaterSeat : Duel.Seats)
                        for (const auto& Other : WaterSeat.Units)
                            if (Duel.Cards.IsValidIndex(Other.Card) && (Other.bWaterOverride ||
                                Duel.Cards[Other.Card].Attribute.Equals(TEXT("water"),ESearchCase::IgnoreCase))) ++WaterCount;
                if (Unit.bEffectsNegated || WaterCount>=2)
                {
                    Preview=TEXT("No effect on this target   /   Casting still spends the card");
                    break;
                }
                const bool bDouble=Duel.HasSkill(TargetSide,Hit.B,7);
                if (Spell->Effect==ERiftEffect::Ward)
                    Preview=bDouble ? TEXT("Grants Ward and a second Ward") : TEXT("Grants Ward");
                else if (Spell->Effect==ERiftEffect::Stun)
                    Preview=bDouble ? TEXT("Stun for 2 turns") : TEXT("Stun for 1 turn");
                else
                {
                    const bool bMatch=Spell->Series==Target.Series;
                    const int32 Power=Spell->Value*(bDouble ? 2 : 1);
                    const int32 Amount=bMatch ? (Power*105+50)/100 : Power;
                    const TCHAR* Stat=Spell->Effect==ERiftEffect::Guard ? TEXT("DEF") :
                        Spell->Effect==ERiftEffect::Boost ? TEXT("ATK") : TEXT("Weakness");
                    Preview=FString::Printf(TEXT("Base %d%s%s   /   +%d %s"),Spell->Value,
                        bDouble ? TEXT("   x2") : TEXT(""),bMatch ? TEXT("   /   Series +5%") : TEXT(""),Amount,Stat);
                }
                break;
            }
        }
        if(bYourTurn && bChoosingSacrifice && !Duel.PendingSkill)
        {
            for(const FHit& Hit : Hits)
            {
                if(Hit.Action!=EAction::Unit || Hit.A!=0 || !Hit.Bounds.IsInside(Mouse) ||
                    !Duel.CanSacrificeAlly(SelectedUnit,Hit.B)) continue;
                Preview=FString::Printf(TEXT("Sacrifice %s   /   Vash gains +%d ATK and +%d DEF"),
                    *Duel.Cards[Player.Units[Hit.B].Card].Name,Duel.Atk(0,Hit.B),Duel.Def(0,Hit.B));
                break;
            }
        }
        // End Turn and the idle summary use the same list of eligible attackers.
        const bool bIdle=SelectedUnit==INDEX_NONE && SelectedHand==INDEX_NONE && SelectedMagic==INDEX_NONE;
        if (bYourTurn && !Duel.PendingSkill && (EndBox.Has(Mouse) || (bIdle && Preview.IsEmpty())))
        {
            const FString Required=ForcedAttackHint();
            if (!Required.IsEmpty()) Preview=Required;
        }
        // Spent units cannot be selected in Battle. Mouse and pad focus both use the same lane hit.
        if (bYourTurn && bIdle && !Duel.PendingSkill && Preview.IsEmpty())
        {
            for (const FHit& Hit : Hits)
            {
                if (Hit.Action!=EAction::Unit || !Hit.Bounds.IsInside(Mouse)) continue;
                const auto& Unit=Duel.Seats[Hit.A].Units[Hit.B];
                if (Unit.bEvadedThisTurn) Preview=TEXT("First evade spent   /   Resets at turn end.");
                else if (Hit.A==0 && Unit.bSpent) Preview=TEXT("Attack spent   /   Resets on your next turn.");
                break;
            }
        }
        const FFrame LineBox{291, 652, 928, 28};
        if (bStrike && Duel.Cards.IsValidIndex(LastBattle.Card))
            Fit(Duel.Cards[LastBattle.Card].Attack, LineBox, 21, Gold, 1);
        else if (!Preview.IsEmpty())
            Fit(Preview, LineBox, 21, Cyan, 1);
        else if (!bStrike)
            Fit(Guidance(), LineBox, 21, Ivory, 1);
    }
    if (!Duel.bBattle || bDirect)
        ActionButton(DirectBox, bDirect ? TEXT("Direct Attack") : TEXT("Enter Battle"),
            bDirect ? EAction::Direct : EAction::Battle, 0, bYourTurn, true);
    else if (bAiming) Readout(DirectBox, TEXT("Direct blocked"), Ash);
    else Readout(DirectBox, TEXT("BATTLE PHASE"), bYourTurn ? Gold : Ash);
    if (bYourTurn && !Duel.bBattle && !Duel.PendingSkill)
    {
        const FFrame MillBox{1243, 705, 203, 42};
        if (!Player.bMilledThisTurn && Yours >= 6)
            ActionButton(MillBox, TEXT("Discard 5 / Draw 1"), EAction::MillDraw);
        else
        {
            Box(MillBox, Ink);
            Stroke(MillBox, Alpha(Ash,.48f));
            Fit(TEXT("Discard 5 / Draw 1"), {1249,706,191,19}, 17, Ash, 1);
            Fit(Player.bMilledThisTurn ? TEXT("Spent / Next turn") : TEXT("Needs 6 in deck"),
                {1249,725,191,21}, 18, Ivory, 1);
        }
    }
    ActionButton(EndBox, TEXT("End Turn"), EAction::End, 0, bYourTurn);
    const bool bControlsBoss = Player.Units[0].Card == Duel.Boss || Player.Units[1].Card == Duel.Boss || Player.Units[2].Card == Duel.Boss;
    if (bYourTurn && Duel.CanUseFieldSkill(SelectedUnit))
        ActionButton({1243, 641, 203, 47}, TEXT("Use card skill"), EAction::UseCardSkill);
    if (bYourTurn && !Duel.bBattle && Tributes && Player.Hand.IsValidIndex(SelectedHand))
        ActionButton(SpreadBox, TEXT("Clear Tributes"), EAction::ClearTributes, 0, true, true);
    else if (bSpread)
        ActionButton(SpreadBox, TEXT("Hit All / Half ATK"), EAction::SpreadAttack, 0, true, true);
    else if (bYourTurn && Duel.CanSacrificeAlly(SelectedUnit))
        ActionButton({1243, 853, 203, 39}, bChoosingSacrifice ? TEXT("Cancel Sacrifice") : TEXT("Sacrifice Ally"), EAction::Sacrifice, 0, true, true);
    else if (bYourTurn && !Duel.bBattle && SelectedUnit != INDEX_NONE &&
        Player.Units[SelectedUnit].Card == Duel.TwinEmbraceCard && !Player.Units[SelectedUnit].bTwinEffectUsed)
        ActionButton({1243, 853, 203, 39}, bChoosingTwinReturn ? TEXT("Cancel Twin Return") : TEXT("Twin Return / Draw 1"), EAction::TwinReturn, 0, true, true);
    else if (bYourTurn && Duel.CanSummonBoss())
        ActionButton({1243, 853, 203, 39}, TEXT("Special Summon RVS"), EAction::BossSummon, 0, true, true);
    else if (bYourTurn && !Duel.bBattle && bControlsBoss && SelectedCard() == INDEX_NONE)
    {
        ActionButton({1243, 853, 36, 39}, TEXT("-"), EAction::BossPay, -50, BossPayment > 0);
        Readout({1283, 853, 123, 39}, FString::Printf(TEXT("RVS PAY %d LP"), BossPayment), CardColor(Duel.Boss));
        ActionButton({1410, 853, 36, 39}, TEXT("+"), EAction::BossPay, 50, BossPayment < 1000);
    }
    else if (bYourTurn && !Duel.bBattle)
        Readout({1243, 853, 203, 39}, FString::Printf(TEXT("SUMMONS  %d / %d"), Player.Summons, FRiftSeat::SummonLimit), Gold);
}

void ARiftHUD::DrawPreview(int32 Id, FFrame R)
{
    const FRiftCard& Card = Duel.Cards[Id];
    const FLinearColor Accent = CardColor(Id);
    Box({R.X + 4, R.Y + 6, R.W, R.H}, Alpha(FLinearColor::Black, 0.68f));
    Box(R, Alpha(Ink, 0.99f));
    Stroke(R, Alpha(Accent, 0.84f));
    Box({R.X, R.Y, R.W, 2}, Accent);
    if (View == EView::Duel)
    {
        const FFrame Portrait{R.X + 14, R.Y + 13, 128, 128};
        DrawCardArt(Id, Portrait, false);
        Stroke(Portrait, Alpha(Accent, .76f));
        const float X = R.X + 158, W = R.W - 172;
        Fit(FString::Printf(TEXT("%s  /  %s  /  RANK %d"), KindName(Card.Kind), *SeriesName(Card.Series), Card.Rank),
            {X, R.Y + 14, W, 18}, 16, Accent);
        Fit(Card.Name, {X, R.Y + 38, W, 30}, 26, Ivory);
        if (Card.Kind == ERiftKind::Character || Id == Duel.Boss)
        {
            const FString Stats = Id == Duel.Boss ? FString(TEXT("ATK ?     DEF ?")) :
                FString::Printf(TEXT("ATK %d   DEF %d   /   %d TRIBUTE%s"), Card.Atk, Card.Def,
                    Card.Tributes(), Card.Tributes() == 1 ? TEXT("") : TEXT("S"));
            Fit(Stats, {X, R.Y + 74, W, 20}, 18, Gold);
            Fit(Card.Attack, {X, R.Y + 99, W, 20}, 18, Accent);
            Fit(Card.Ability, {X, R.Y + 122, W, 19}, 17, Ivory);
        }
        else if (Card.Kind == ERiftKind::Magic && Card.TargetsUnit() && Card.Value > 0)
            Paragraph(TEXT("Same-series target increases this effect by 5%."), {X, R.Y + 78, W, 62}, 18, Gold);
        Box({R.X + 14, R.Y + 152, R.W - 28, 1}, Alpha(Accent, .65f));

        // Fit full rules, including appended skills, using the live lettering metrics.
        TArray<FString> Words, Lines;
        Card.Description().ParseIntoArrayWS(Words);
        const float BodyWidth = R.W - 30;
        float Size = 20.f;
        for (;; Size -= .5f)
        {
            Lines.Reset();
            FString Row;
            for (const FString& Word : Words)
            {
                const FString Test = Row.IsEmpty() ? Word : Row + TEXT(" ") + Word;
                if (!Row.IsEmpty() && TextWidth(Test, Size) > BodyWidth)
                {
                    Lines.Add(Row);
                    Row = Word;
                }
                else Row = Test;
            }
            if (!Row.IsEmpty()) Lines.Add(Row);
            if (Lines.Num() * Size * 1.24f <= R.H - 169 || Size <= 12) break;
        }
        const float Step = FMath::Min(Size * 1.24f, (R.H - 169) / FMath::Max(1, Lines.Num()));
        for (int32 N = 0; N < Lines.Num(); ++N)
            Fit(Lines[N], {R.X + 15, R.Y + 162 + N * Step, BodyWidth, Step}, Size, Ivory);
        return;
    }
    Label(FString::Printf(TEXT("%s  /  %s  /  RANK %d"), KindName(Card.Kind), *SeriesName(Card.Series), Card.Rank),
        R.X + 14, R.Y + 13, 12, Accent);
    Fit(Card.Name, {R.X + 14, R.Y + 34, R.W - 28, 29}, 24, Ivory);
    const bool bWide = R.W >= 400;
    const FFrame Image{R.X + 14, R.Y + 68, bWide ? 218.0f : R.W - 28, bWide ? 218.0f : 135.0f};
    const float InfoX = bWide ? R.X + 251 : R.X + 14;
    const float InfoY = bWide ? R.Y + 70 : R.Y + 212;
    const float InfoW = R.X + R.W - 14 - InfoX;
    DrawCardArt(Id, Image, View != EView::Duel);
    Stroke(Image, Alpha(Accent, 0.6f));
    if (Id == Duel.Boss)
    {
        Label(TEXT("ATK ?     DEF ?"), InfoX, InfoY, 17, Ivory);
        Paragraph(Card.Description(), {InfoX, InfoY + 30, InfoW, bWide ? 207.0f : 119.0f}, 14, Ash);
    }
    else if (Card.Kind == ERiftKind::Character)
    {
        Label(FString::Printf(TEXT("ATK  %d     DEF  %d"), Card.Atk, Card.Def), InfoX, InfoY, 16, Ivory);
        Label(FString::Printf(TEXT("%d TRIBUTE%s"), Card.Tributes(), Card.Tributes() == 1 ? TEXT("") : TEXT("S")),
            InfoX, InfoY + 25, 11, Gold);
        Fit(Card.Attack, {InfoX, InfoY + (bWide ? 56 : 45), InfoW, 20}, 16, Accent);
        Fit(Card.Ability, {InfoX, InfoY + (bWide ? 84 : 64), InfoW, 18}, 13, Ivory);
        Paragraph(Card.Description(), {InfoX, InfoY + (bWide ? 108 : 84), InfoW, bWide ? 164.0f : 57.0f}, Card.bSacrificeAlly ? 13 : 15, Ash);
    }
    else
    {
        Paragraph(Card.Description(), {InfoX, InfoY + 7, InfoW, 64}, 16, Ivory);
        if (Card.Kind == ERiftKind::Magic && Card.TargetsUnit() && Card.Value > 0)
            Paragraph(TEXT("Same-series target increases this effect by 5%."), {InfoX, InfoY + 70, InfoW, 60}, 14, Ash);
    }
}

void ARiftHUD::DrawDeckImport()
{
    Hits.Reset();
    const bool bError=!ImportError.IsEmpty();
    Label(bError ? TEXT("CHECK YOUR DECK LIST") : TEXT("IMPORT PREVIEW"), 60, 122, 35, Ivory);
    Button({1301,117,239,49},TEXT("Cancel"),EAction::DeckCancel);
    if(bError)
    {
        Box({60,216,1480,360},Panel);
        Stroke({60,216,1480,360},Coral);
        Fit(ImportError,{98,260,1404,50},29,Coral);
        Fit(TEXT("Copy a list starting with JUMP RIFT DECK 1, then one card ID per line."),
            {98,352,1404,40},24,Ivory);
        Fit(TEXT("Use 30 to 40 distinct cards. Your current draft is unchanged."),
            {98,406,1404,40},24,Ash);
        Button({1060,620,480,54},TEXT("Paste Again"),EAction::DeckPaste,0,true,true);
        return;
    }
    const bool bAllowed=CanUseDeck(ImportCards);
    Fit(FString::Printf(TEXT("%s    /    %d cards    /    %d in draft"),OverlayReturn==EView::Story ?
        TEXT("Story") : TEXT("Arcade"),ImportCards.Num(),Draft.Num()),{460,124,800,40},23,Ash);
    const auto Column=[this](float X,const TCHAR* Heading,const TArray<int32>& Items,FLinearColor Tint)
    {
        Box({X,200,472,481},Panel);
        Box({X,200,472,3},Tint);
        Fit(FString::Printf(TEXT("%s    %d"),Heading,Items.Num()),{X+20,218,432,40},26,Tint);
        if(!Items.Num()) Fit(TEXT("None"),{X+20,279,432,34},21,Ash);
        for(int32 Row=0; Row<10; ++Row)
        {
            const int32 I=ImportPage*10+Row;
            if(!Items.IsValidIndex(I)) break;
            const auto& Card=Duel.Cards[Items[I]];
            const float Y=270.f+Row*40;
            if(!(Row%2)) Box({X+10,Y,452,38},Alpha(Ink,.48f));
            Fit(Card.Name,{X+20,Y+3,334,32},21,Ivory);
            Fit(FString::Printf(TEXT("Rank %d"),Card.Rank),{X+360,Y+3,92,32},17,Ash,2);
        }
    };
    Column(60,TEXT("Added"),ImportAdded,Cyan);
    Column(564,TEXT("Removed"),ImportRemoved,Gold);
    Column(1068,TEXT("Missing from bank"),ImportMissing,Coral);
    Fit(bAllowed ? TEXT("Apply changes the draft. Save separately to keep it.") :
        TEXT("You need every listed rank before applying this deck."),{60,704,1480,40},22,bAllowed ? Ivory : Coral);
    if(ImportPages()>1)
    {
        Button({60,773,190,51},TEXT("Previous"),EAction::DeckStep,-1,ImportPage>0);
        Fit(FString::Printf(TEXT("%d / %d"),ImportPage+1,ImportPages()),{256,776,132,40},22,Ivory,1);
        Button({394,773,190,51},TEXT("Next"),EAction::DeckStep,1,ImportPage+1<ImportPages());
    }
    Button({1070,773,470,51},TEXT("Apply to Draft"),EAction::DeckAccept,0,bAllowed,true);
}

void ARiftHUD::DrawDeck()
{
    Box({0, 0, 1600, 900}, Alpha(Ink, 0.93f));
    Box({0, 0, 1600, 87}, Panel);
    Box({0, 87, 1600, 1}, Alpha(Gold, 0.55f));
    const bool bStoryMode = OverlayReturn == EView::Story;
    const int32 DeckSize = Draft.Num();
    Label(TEXT("DECK WORKSHOP"), 43, 19, 35, Ivory);
    if(OverlayReturn==EView::Duel)
    {
        Fit(FString::Printf(TEXT("You   %d LP"),Duel.Seats[0].LP),{633,26,305,36},24,Cyan,1);
        Fit(FString::Printf(TEXT("Rival   %d LP"),Duel.Seats[1].LP),{967,26,305,36},24,Coral,1);
    }
    Label(TEXT("400 CARDS  /  10 SERIES"), 337, 37, 13, Ash);
    if(bImportOpen) { DrawDeckImport(); return; }
    Button({1371, 22, 185, 42}, TEXT("Back"), EAction::Close);

    const float Left = 43, Top = 127;
    Label(TEXT("SERIES"), Left, Top, 12, Ash);
    for (int32 W = 0; W < Duel.Worlds.Num(); ++W)
    {
        const FFrame R{Left, Top + 25 + W * 46, 211, 39};
        Button(R, Duel.Worlds[W], EAction::World, W, true, !bDeckOnly && !bBankOnly && Shelf == W);
        Box({R.X + 1, R.Y + 1, 3, R.H - 2}, Series(W));
    }
    Button({Left, 632, 211, 39}, TEXT("Random Starter (30)"), EAction::Preset);
    Button({Left, 680, 211, 39}, TEXT("Card Bank"), EAction::BankView, 0, true, bBankOnly);
    Button({Left, 728, 211, 39}, TEXT("Paste Deck"), EAction::DeckPaste);
    Button({Left, 776, 211, 39}, TEXT("Copy Deck"), EAction::DeckCopy, 0, CanUseDeck(Draft));

    Label(bDeckOnly ? TEXT("Cards in Your Deck") : bBankOnly ? TEXT("Your Card Bank") : SeriesName(Shelf), 292, 114, 28, Ivory);
    Label(bDeckOnly || bBankOnly ? FString::Printf(TEXT("%d UNIQUE CARDS"), Collection.Num()) :
        TEXT("25 CHARACTERS  /  12 MAGIC  /  3 THEATERS"), 292, 153, 12, Ash);
    Button({850, 124, 167, 37}, bDeckOnly ? TEXT("Show Series") : TEXT("In Deck"), EAction::InDeck, 0, true, bDeckOnly);
    for (int32 N = 0; N < 10; ++N)
    {
        const int32 I = Page * 10 + N;
        if (!Collection.IsValidIndex(I)) break;
        const int32 Card = Collection[I];
        const FFrame R{292.0f + (N % 5) * 147, 184.0f + (N / 5) * 207, 136, 192};
        CardFace(Card, R, Inspect == Card || R.Has(Mouse), false, Inspect == Card);
        Register(R, EAction::Catalog, Card);
        const int32 Included=CountCopies(Card);
        const bool bUnavailable=!OwnCopies(Card);
        if(bUnavailable || Included)
        {
            const float Width=bUnavailable ? 68.f : 36.f;
            const FFrame Badge{R.X+R.W-8-Width,R.Y+33,Width,22};
            const auto Tint=bUnavailable ? Ash : Gold;
            Box(Badge,Ink);
            Stroke(Badge,Tint);
            Fit(bUnavailable ? FString(TEXT("Locked")) : FString::Printf(TEXT("x%d"),Included),Badge,15,Tint,1);
        }
    }
    Button({292, 604, 90, 34}, TEXT("Prev"), EAction::Page, -1, Page > 0);
    Label(FString::Printf(TEXT("%02d  /  %02d"), Page + 1, FMath::Max(1, (Collection.Num() + 9) / 10)), 492, 612, 15, Ash, 1);
    Button({601, 604, 90, 34}, TEXT("Next"), EAction::Page, 1, (Page + 1) * 10 < Collection.Num());

    if (Duel.Cards.IsValidIndex(Inspect))
    {
        DrawPreview(Inspect, {1070, 121, 486, 364});
        const int32 Copies = CountCopies(Inspect);
        Fit(FString::Printf(TEXT("OWNED  %d    /    IN DECK  %d"), OwnCopies(Inspect), Copies),
            {1084, 415, 218, 23}, 16, OwnCopies(Inspect) ? Gold : Ash);
        // A random two-card hand misses the inspected rank only if both draws miss.
        FString Opening = TEXT("OPENING TWO    --");
        if (DeckSize >= 2)
        {
            const int32 Other = DeckSize - Copies;
            const double Miss = double(Other) * (Other - 1) / (double(DeckSize) * (DeckSize - 1));
            Opening = FString::Printf(TEXT("OPENING TWO    %.2f%%"), 100.0 * (1.0 - Miss));
        }
        Fit(Opening, {1084, 446, 218, 25}, 17, Copies ? Cyan : Ash);
        Button({1070, 500, 232, 41}, TEXT("Add to Deck"), EAction::Add, 0,
            Copies < OwnCopies(Inspect) && Draft.Num() < 40 && CountBaseCopies(Inspect) == 0, true);
        Button({1314, 500, 242, 41}, TEXT("Remove Copy"), EAction::Remove, 0, Copies > 0);
    }
    int32 Counts[3] = {}, Costs[3] = {};
    for (const int32 Id : Draft)
    {
        const FRiftCard& Card = Duel.Cards[Id];
        ++Counts[static_cast<int32>(Card.Kind)];
        // The boss is a special summon, never a free regular summon.
        if (Card.Kind == ERiftKind::Character && Id != Duel.Boss) ++Costs[Card.Tributes()];
    }
    const bool bValidSize = DeckSize >= 30 && DeckSize <= 40;
    const bool bUsable = CanUseDeck(Draft);
    Box({1070, 563, 486, 191}, Alpha(Panel, 0.97f));
    Stroke({1070, 563, 486, 191}, Alpha(Ash, 0.3f));
    Label(bStoryMode ? TEXT("STORY DECK") : TEXT("ARCADE DECK"), 1090, 579, 22, Ivory);
    Fit(FString::Printf(TEXT("%d CARDS  /  30-40"), DeckSize), {1260, 578, 276, 32}, 23, bValidSize ? Gold : Coral, 2);
    Fit(FString::Printf(TEXT("%d Characters    %d Magic    %d Theaters"), Counts[0], Counts[1], Counts[2]),
        {1090, 617, 446, 26}, 19, Ivory);
    FString Rule = TEXT("One copy per card across all ranks");
    if (DeckSize < 30) Rule = FString::Printf(TEXT("Add %d to reach the minimum"), 30 - DeckSize);
    else if (DeckSize > 40) Rule = FString::Printf(TEXT("Remove %d to reach the limit"), DeckSize - 40);
    else if (!bUsable) Rule = TEXT("Check ownership and duplicate ranks");
    Fit(Rule, {1090, 652, 446, 26}, 17, bUsable ? Ash : Coral);
    Button({1090, 695, 446, 40}, TEXT("Rival  /  ") + Duel.Worlds[Rival], EAction::Rival);
    Button({1070, 770, 486, 47}, bStoryMode ? TEXT("Save Story Deck") : TEXT("Save Arcade Deck"), EAction::Launch, 0, bUsable, true);

    const FFrame DeckStrip{292, 663, 723, 154};
    Box(DeckStrip, Alpha(Panel, 0.96f));
    Stroke(DeckStrip, Alpha(Ash, 0.26f));
    Label(TEXT("DECK COMPOSITION"), 308, 675, 16, Ash);
    const FLinearColor Colors[] = {Gold, Cyan, FLinearColor(FColor(193,166,246))};
    float X = 309;
    const int32 Sum = FMath::Max(1, DeckSize);
    for (int32 I = 0; I < 3; ++I)
    {
        const float Width = 300.0f * Counts[I] / Sum;
        if (Width > 2) Box({X, 704, Width - 2, 7}, Colors[I]);
        X += Width;
    }
    Label(TEXT("TRIBUTES"), 634, 675, 16, Ash);
    const int32 Peak = FMath::Max(1, FMath::Max(Costs[0], FMath::Max(Costs[1], Costs[2])));
    for (int32 I = 0; I < 3; ++I)
    {
        const float LeftEdge = 725.f + I * 93.f;
        Label(FString::FromInt(I), LeftEdge, 675, 16, Ash);
        Label(FString::FromInt(Costs[I]), LeftEdge + 77, 672, 20, Ivory, 2);
        Box({LeftEdge, 704, 77, 7}, Alpha(Ash, 0.22f));
        if (Costs[I]) Box({LeftEdge, 704, 77.f * Costs[I] / Peak, 7}, Gold);
    }
    if (Duel.Cards.IsValidIndex(Inspect) && CardStock(Inspect) > 0)
    {
        const bool Favorite = Campaign.Market.Favorites.Contains(Duel.Cards[Duel.Cards[Inspect].Base].Id);
        Button({308, 724, 300, 39}, Favorite ? TEXT("Remove favorite") : TEXT("Favorite card"), EAction::Favorite, 0, true, Favorite);
    }
    const bool bShowHint = Now < HintUntil && !Hint.IsEmpty();
    if (bShowHint) Fit(Hint, {308, 769, 413, 29}, 17, Ivory);
    if (Duel.Cards.IsValidIndex(Inspect) && Inspect != Duel.Boss)
    {
        const FRiftCard& Card = Duel.Cards[Inspect];
        const int32 Free = FMath::Max(0, CardStock(Card.Base) - ReservedCopies(Card.Base) - (Card.Rank == 1 ? 1 : 0));
        if (!bShowHint) Fit(FString::Printf(TEXT("Spare rank-1 duplicates  %d / %d"), Free, FRiftMarket::FusionCost),
            {308, 769, 413, 29}, 16, Ash);
        Button({733, 755, 259, 40}, Card.Rank >= Card.RankLimit() ? TEXT("Max Rank") : TEXT("Merge & Rank Up"),
            EAction::Fusion, 0, CanFuse(Inspect));
    }
}

void ARiftHUD::DrawRules()
{
    Box({0, 0, 1600, 900}, Alpha(Ink, 0.85f));
    Box({276, 100, 1048, 686}, Alpha(Panel, 0.98f));
    Stroke({276, 100, 1048, 686}, Alpha(Gold, 0.6f));
    Box({276, 100, 1048, 2}, Gold);
    Label(TEXT("DUEL RULES"), 318, 130, 37, Ivory);
    Button({1162, 133, 120, 39}, TEXT("Close"), EAction::Close);
    const struct { const TCHAR* Head; const TCHAR* Text; } Sections[] = {
        {TEXT("01   SUMMON"), TEXT("Summon up to three characters per turn. Allies summoned this turn can pay tributes. The larger printed stat sets the cost. Up to 2,000 is free. 2,001 to 3,500 costs one. Above 3,500 costs two.")},
        {TEXT("02   MAGIC & THEATERS"), TEXT("Set magic in one of three slots. Select the set card to activate it and choose a target when prompted. Same-series targeted values gain 5%. A Theater replaces the arena and gives every matching character 20% more base ATK and DEF.")},
        {TEXT("03   BATTLE"), TEXT("An attack subtracts its ATK from the target's remaining DEF. Damage persists across turns. A card falls at 0 DEF unless an effect saves it. Attack life points directly when the rival field is empty.")},
        {TEXT("04   WIN"), TEXT("Start with 20,000 LP. Reduce rival LP to zero to win. Draw one at turn start. An empty deck skips turns. If both decks are empty at turn end, higher LP wins. Equal LP means a draw. Build a 30–40 card deck in Decks.")},
    };
    for (int32 I = 0; I < 4; ++I)
    {
        const float Y = 205.0f + I * 128;
        Line({318, Y}, {1282, Y}, Alpha(Ash, 0.26f));
        Label(Sections[I].Head, 318, Y + 19, 18, Gold);
        Paragraph(Sections[I].Text, {567, Y + 17, 703, 97}, 17, Ivory);
    }
    Label(TEXT("SPACE  Battle     ENTER  End turn     F2  Decks     F3  Short cinematics     F4  Arena zoom"), 318, 746, 14, Ash);
}

void ARiftHUD::DrawGrave()
{
    Box({0, 0, 1600, 900}, Alpha(Ink, 0.91f));
    Box({229, 113, 1142, 675}, Panel);
    Stroke({229, 113, 1142, 675}, Alpha(Ash, 0.46f));
    Label(GraveSide == 0 ? TEXT("YOUR GRAVEYARD") : TEXT("RIVAL GRAVEYARD"), 269, 141, 34, Ivory);
    Button({1188, 144, 142, 39}, TEXT("Return"), EAction::Close);
    const auto& Grave = Duel.Seats[GraveSide].Grave;
    if (Grave.IsEmpty()) Label(TEXT("No cards here yet."), 800, 415, 22, Ash, 1);
    for (int32 N = 0; N < 10; ++N)
    {
        const int32 Index = Grave.Num() - 1 - (Page * 10 + N);
        if (!Grave.IsValidIndex(Index)) break;
        const FFrame R{278.0f + 215 * (N % 5), 209.0f + 231 * (N / 5), 158, 214};
        CardFace(Grave[Index], R, R.Has(Mouse));
    }
    Button({269, 712, 122, 40}, TEXT("Prev"), EAction::Page, -1, Page > 0);
    Label(FString::Printf(TEXT("%d CARDS"), Grave.Num()), 800, 722, 16, Ash, 1);
    Button({1208, 712, 122, 40}, TEXT("Next"), EAction::Page, 1, (Page + 1) * 10 < Grave.Num());
}

void ARiftHUD::DrawEffects()
{
    if (!bReducedMotion && MotionCard != INDEX_NONE && Now - MotionAt < 0.42)
    {
        const float P = FMath::Clamp(float(Now - MotionAt) / 0.42f, 0.0f, 1.0f);
        const float Ease = 1 - FMath::Square(1 - P);
        const FVector2D C = FMath::Lerp(MotionFrom, MotionTo, Ease) - FVector2D(0, FMath::Sin(P * PI) * 92);
        const float W = FMath::Lerp(112.0f, 52.0f, Ease);
        Picture(TEXT("glow"), {float(C.X) - W, float(C.Y) - W, W * 2, W * 2}, Alpha(CardColor(MotionCard), 0.69f));
        CardFace(MotionCard, {float(C.X) - W * 0.5f, float(C.Y) - W * 0.65f, W, W * 1.3f}, true, true);
    }
    const float T = float(Now - FxAt);
    if (bMagicFx && FxCard == Duel.Boss && FxSide == 1 && FxTarget == INDEX_NONE)
    {
        const float Duration = bCompactCinematics ? RiftRvsVisual::ShortIntroSeconds : RiftRvsVisual::FullIntroSeconds;
        if (T >= Duration) return;

        const float Progress = FMath::Clamp(T / Duration, 0.0f, 1.0f);
        const float Visibility = FMath::Min(FMath::Clamp(T / 0.09f, 0.0f, 1.0f),
            FMath::Clamp((Duration - T) / 0.14f, 0.0f, 1.0f));
        const int32 Frame = FMath::Min(RiftRvsVisual::IntroFrameCount - 1,
            FMath::FloorToInt(Progress * RiftRvsVisual::IntroFrameCount));
        const FLinearColor Accent = RiftRvsVisual::FormAccent(0);
        const float Size = 702 + Progress * 31;
        Box({0, 0, 1600, 900}, Alpha(Ink, Visibility * 0.86f));
        Picture(TEXT("glow"), {665, 51, 855, 808}, Alpha(Accent, Visibility * 0.63f));
        Ring({1125, 389}, 305, 305, Alpha(Accent, Visibility * 0.55f), 2, 0.85f, Progress * 1.15f);
        Ring({1125, 389}, 321, 321, Alpha(Accent, Visibility * 0.26f), 1, 0.90f, -Progress * 0.8f);
        Picture(RiftRvsVisual::IntroKey(Frame), {1125 - Size * 0.5f, 737 - Size, Size, Size}, Alpha(White, Visibility));
        Picture(TEXT("fade"), {0, 475, 1600, 425}, Alpha(White, Visibility * 0.89f));
        Box({0, 0, 1600, 57}, Alpha(Ink, Visibility));
        Box({0, 843, 1600, 57}, Alpha(Ink, Visibility));
        Box({109, 614, 65, 3}, Alpha(Accent, Visibility));
        Label(TEXT("RIFT CORE"), 109, 633, 25, Alpha(Accent, Visibility), 0, true);
        Label(TEXT("RVS DUB MASTER"), 105, 672, 66, Alpha(Ivory, Visibility), 0, true);
        return;
    }
    if (bMagicFx && AttackClipSeconds > 0.0f && T < AttackClipSeconds && Duel.Cards.IsValidIndex(FxCard))
    {
        const FRiftCard& Magic = Duel.Cards[FxCard];
        const FFrame Stage{0, 0, 1600, 900};
        if (DrawVideoFrames(TEXT("card-previews/") + Duel.Cards[Magic.Base].Id, Stage, T, false))
        {
            Stroke(Stage, Gold, 2.0f);
            Box({Stage.X, Stage.Y + Stage.H - 54, Stage.W, 54}, Alpha(Ink, 0.88f));
            Label(Magic.Name, 800, Stage.Y + Stage.H - 47, 28, Ivory, 1, true);
            return;
        }
    }
    if (bMagicFx && T < 0.74f)
    {
        const auto& Card = Duel.Cards[FxCard];
        const float P = T / 0.74f;
        const FVector2D C = FxTarget != INDEX_NONE ? Zone(FxTargetSide, FxTarget) - FVector2D(0, 106) :
            FVector2D(FxSide == 0 ? 485 : 1115, 406);
        const FLinearColor Color = Card.Effect == ERiftEffect::Burn ? Coral :
            Card.Effect == ERiftEffect::Stun || Card.Effect == ERiftEffect::Weaken ? FLinearColor(FColor(197,151,255)) : Cyan;
        const float A = FMath::Sin(P * PI);
        Picture(TEXT("glow"), {float(C.X) - 210, float(C.Y) - 210, 420, 420}, Alpha(Color, A));
        const int32 Spokes = (bLowEffects || bReducedMotion) ? 0 : 6 + (FCrc::StrCrc32(*Card.Id) % 8);
        for (int32 I = 0; I < Spokes; ++I)
        {
            const float Angle = float(I) * (2 * PI / Spokes) + P;
            const FVector2D D(FMath::Cos(Angle), FMath::Sin(Angle));
            Line(C + D * (38 + P * 82), C + D * (64 + P * 106), Alpha(Color, A), 2);
        }
        Ring(C, 42 + P * 93, 42 + P * 93, Alpha(Color, A), 2, 0.88f, -P);
        Ring(C, 63 + P * 89, 63 + P * 89, Alpha(Color, A * 0.8f), 1.4f, 0.61f, P);
        Label(Card.bSacrificeAlly ? TEXT("ALLY SACRIFICED") : Card.Name, C.X, C.Y - 127, 27, Alpha(Ivory, A), 1, true);
        return;
    }
    if (bMagicFx || !LastBattle.bValid) return;
    const float Cut = AttackCutSeconds();
    const FRiftCard& Card = Duel.Cards[LastBattle.Card];
    const bool bVash = Duel.Cards[Card.Base].Id == TEXT("00-c00");
    const uint32 Hash = FCrc::StrCrc32(*Card.Id);
    const bool bMaskedRvs = LastBattle.Card == Duel.Boss && LastBattle.Side == 1;
    const int32 Form = bMaskedRvs ? RiftRvsVisual::PowerForm(Duel.Seats[1].Units[LastBattle.Source].BossPower) : 0;
    const FLinearColor Accent = bMaskedRvs ? RiftRvsVisual::FormAccent(Form) : Series(Card.Series);
    const FVector2D Start = Zone(LastBattle.Side, LastBattle.Source) - FVector2D(0, 122);
    const FVector2D End = LastBattle.Target == INDEX_NONE ? FVector2D(LastBattle.Side == 0 ? 1398 : 204, 273) :
        Zone(1 - LastBattle.Side, LastBattle.Target) - FVector2D(0, 117);
    if (T < Cut)
    {
        if (DrawVideoFrames(TEXT("attacks/") + Duel.Cards[Card.Base].Id, {0, 0, 1600, 900}, T, false, LastBattle.Side == 1))
        {
            Box({0, 785, 1600, 115}, Alpha(Ink, 0.88f));
            Fit(Card.Attack.ToUpper(), {96, 801, bAttackCaptions ? 910.f : 1408.f, 70}, 48, Ivory);
            if(bAttackCaptions) Fit(Card.Name+TEXT(" / Launch"),{1020,809,484,54},26,Gold,2);
            return;
        }
        const float P = T / Cut;
        FString Key = bMaskedRvs ? FString::Printf(TEXT("rvs_mask_portrait%d"), Form) :
            LastBattle.Card == Duel.Boss ? TEXT("rvs_orb") :
            bVash && Texture(TEXT("angel_arm")) ? TEXT("angel_arm") :
            Card.AnimationFrames > 0 ? CrewAnimationKey(Card, T, true) : CardArt(LastBattle.Card);
        Box({0, 0, 1600, 900}, FLinearColor::Black);
        const float Zoom = 1 + P * 0.14f;
        if (Key == TEXT("angel_arm"))
            Picture(Key, {800 - 800 * Zoom, 440 - 460 * Zoom, 1600 * Zoom, 920 * Zoom}, Alpha(White, 0.92f), LastBattle.Side == 1, true);
        else
        {
            Picture(Card.Series >= 10 ? TheaterKey() : FString::Printf(TEXT("world%d_0"), Card.Series), {0, 0, 1600, 900}, Alpha(White, 0.50f), false, true);
            if (!Card.Art.IsEmpty() || Key.StartsWith(TEXT("character_")))
                Picture(Key, {780 - P * 42, 32, 740 * Zoom, 740 * Zoom}, Alpha(White, 0.96f), LastBattle.Side == 1 && !bMaskedRvs, true);
        }
        Box({0, 0, 1600, 900}, Alpha(Ink, 0.31f));
        Picture(TEXT("fade"), {0, 350, 1600, 550}, Alpha(White, 0.96f));
        Picture(TEXT("glow"), {500, 190, 600, 540}, Alpha(Accent, 0.34f + P * 0.32f));
        for (int32 I = 0; !bLowEffects && I < 23; ++I)
        {
            const float Y = 81 + FMath::Fmod(float(I) * 117.4f + P * 102.0f, 532.0f);
            const float Extent = 69 + I * 13;
            const float D = LastBattle.Side == 0 ? 1 : -1;
            const float X = D > 0 ? 0 : 1600;
            Line({X + P * D * 317, Y}, {X + D * (Extent + P * 440), Y - D * (20 + Hash % 46)}, Alpha(Accent, 0.30f), 1.4f);
        }
        if (Card.Art.IsEmpty() && !Card.Sprite.IsEmpty())
        {
            const FString Sprite = Card.Sprite + TEXT("_sprite");
            if (const UTexture2D* Tex = Texture(Sprite))
            {
                const float H = 664 * Zoom;
                const float W = H * float(Tex->GetSizeX()) / Tex->GetSizeY();
                Picture(Sprite, {800 - W * 0.5f, 747 - H, W, H}, White, LastBattle.Side == 1);
            }
        }
        Box({0, 0, 1600, 58}, Ink);
        Box({0, 842, 1600, 58}, Ink);
        Box({108, 671, 76, 3}, Accent);
        Label(Card.Name, 108, 687, 24, Accent, 0, true);
        Fit(Card.Attack.ToUpper(), {103, 721, 1370, 84}, 67, Ivory);
        Box({0, 0, 1600, 900}, Alpha(White, bReduceFlashes ? 0.0f : FMath::Max(0.0f, 0.15f - T * 1.8f)));
    }
    else if (T >= Cut && T < Cut + 1.14f)
    {
        const double Direction = LastBattle.Side == 0 ? 1 : -1;
        const FVector2D Socket = bOriginSet && OriginStrike == StrikeNumber
            ? LaunchOrigin : Start + FVector2D(Direction * 88, 0);
        FieldStrike(T - Cut, Socket, End, Accent);
        if (bReducedMotion && T - Cut >= .16f && T - Cut < RiftCombat25::Contact)
        {
            // A held double chevron pairs the launch socket with the target reticle.
            for (int32 Mark = 0; Mark < 2; ++Mark)
            {
                const FVector2D Tip = Socket + FVector2D(Direction * (20 + Mark * 25), 0);
                for (int32 Layer = 0; Layer < 2; ++Layer)
                {
                    const auto Pen = Layer ? (Mark ? Ivory : Gold) : Ink;
                    const float Width = Layer ? 6.f : 12.f;
                    Line(Tip - FVector2D(Direction * 17, 20), Tip, Pen, Width);
                    Line(Tip + FVector2D(-Direction * 17, 20), Tip, Pen, Width);
                }
            }
        }
        if(bAttackCaptions)
        {
            const bool Ally=LastBattle.Side==0;
            const float Center=FMath::Clamp(float(Start.X),Ally ? 162.f : 1187.f,Ally ? 413.f : 1438.f);
            const bool Miss=LastBattle.HitLanes && LastBattle.HitLanes==LastBattle.EvadedLanes;
            const TCHAR* Cue=T-Cut<RiftCombat25::Contact ? TEXT("Launch") : Miss ? TEXT("Evaded") :
                LastBattle.bSpread ? TEXT("Lane results") :
                LastBattle.Target >= 0 && LastBattle.Target < 3 && LastBattle.Lanes[LastBattle.Target].bPierced ? TEXT("Ward pierced") :
                LastBattle.bWardSaved || LastBattle.bImmune ? TEXT("Blocked") :
                LastBattle.Fallen!=INDEX_NONE ? TEXT("Knockout") : TEXT("Impact");
            Box({Center-150,188,300,58},Ink);
            Box({Center-150,188,300,3},Ally ? Cyan : Coral);
            Fit(Card.Name,{Center-144,193,288,24},20,Ivory,1);
            Fit(Cue,{Center-144,217,288,24},19,Gold,1);
        }
    }
}

#include "RiftField.inl"
#include "RiftFolio.inl"

void ARiftHUD::DrawWin()
{
    Hits.Reset();
    Box({0, 0, 1600, 900}, Alpha(Ink, 0.73f));
    Box({543, 284, 514, 311}, Panel);
    const FLinearColor Accent = Duel.Winner == 0 ? Gold : Coral;
    Stroke({543, 284, 514, 311}, Alpha(Accent, 0.76f));
    Box({543, 284, 514, 3}, Accent);
    Label(Duel.Winner == 2 ? TEXT("DRAW") : Duel.Winner == 0 ? TEXT("VICTORY") : TEXT("DEFEAT"), 800, 319, 66, Accent, 1);
    if (Duel.Seats[0].Deck.IsEmpty() && Duel.Seats[1].Deck.IsEmpty() &&
        Duel.Seats[0].LP > 0 && Duel.Seats[1].LP > 0)
        Fit(Duel.Winner == 2 ? TEXT("Both decks empty   /   Equal LP") : TEXT("Both decks empty   /   Higher LP wins"),
            {564,390,472,23},18,Gold,1);
    Fit(FString::Printf(TEXT("YOU %d LP   /   RIVAL %d LP"), Duel.Seats[0].LP, Duel.Seats[1].LP),
        {564,415,472,28},20,Ivory,1);
    if (!bPractice && Encounter != INDEX_NONE)
        Label(Duel.Winner == 0 ? TEXT("+100 CREDITS") : TEXT("+25 CREDITS"), 800, 565, 16, Gold, 1);
    if (Encounter != INDEX_NONE)
    {
        if (Duel.Winner == 0 && ResidentOpponent == INDEX_NONE)
            Fit(TEXT("Card earned: ") + Duel.Cards[Encounter].Name, {595, 452, 410, 19}, 16, Gold, 1);
        Button({595, 481, 410, 43}, bArcadeEncounter ? TEXT("Return to Arcade") :
            Encounter == Duel.Boss && Duel.Winner == 0 && !Campaign.bSawCredits ? TEXT("Continue") : TEXT("Return to Map"),
            bArcadeEncounter ? EAction::Arcade : EAction::Story, 0, true, true);
        if (Duel.Winner != 0 || bArcadeEncounter)
            Button({595, 529, 410, 32}, Duel.Winner == 0 ? TEXT("Rematch") : TEXT("Retry Duel"), EAction::Restart);
    }
    else
    {
        Button({595, 475, 410, 43}, TEXT("Rematch"), EAction::Restart, 0, true, true);
        Button({595, 529, 410, 36}, TEXT("Arcade"), EAction::Arcade);
    }
}












void ARiftHUD::DrawSkillChoices()
{
    Hits.Reset();
    Box({0,0,1600,900}, Alpha(Ink,0.82f));
    Box({300,170,1000,550}, Panel);
    Stroke({300,170,1000,550},Gold);
    const auto& Card = Duel.Cards[Duel.SkillSource];
    Label(Card.Name,800,195,26,Gold,1,true);
    Fit(Card.SkillText(),{330,253,940,40},19,Ivory,1);
    if (Duel.PendingSkill == 21)
        Label(FString::Printf(TEXT("Choose draw %d"), Duel.OrderedCards.Num()+1),800,295,18,Cyan,1);
    const int32 Pages = FMath::DivideAndRoundUp(Duel.SkillChoices.Num(),8);
    SkillPage = FMath::Clamp(SkillPage,0,FMath::Max(0,Pages-1));
    for (int32 I=SkillPage*8; I<FMath::Min(Duel.SkillChoices.Num(),SkillPage*8+8); ++I)
    {
        const int32 Choice = Duel.SkillChoices[I], Cell = I % 8;
        Button({340.0f+(Cell%2)*465,340.0f+(Cell/2)*63,453,51}, Duel.SkillChoiceLabel(Choice), EAction::SkillChoice, Choice);
    }
    Button({340,638,180,44},TEXT("Previous"),EAction::SkillPage,SkillPage-1,SkillPage>0);
    Button({710,638,180,44},TEXT("Pass"),EAction::SkillChoice,INDEX_NONE);
    Button({1080,638,180,44},TEXT("Next"),EAction::SkillPage,SkillPage+1,SkillPage+1<Pages);
}

void ARiftHUD::DrawOpener(APlayerController* PC)
{
    DrawBackdrop();
    Box({0,0,1600,900}, Alpha(Ink, 0.78f));
    if (Opener.StartAt < 0) Opener.StartAt = Now + 3;
    const double Elapsed = Now - Opener.StartAt;
    const bool Live = Elapsed >= 0 && Elapsed < 3;
    if (Live && PC && PC->PlayerInput)
    {
        static TArray<FKey> Keys;
        if (Keys.IsEmpty()) EKeys::GetAllKeys(Keys);
        int32 Keyboard = 0, Controller = 0;
        for (const FKey& Key : Keys)
        {
            if (Key.IsAxis1D() || Key.IsAxis2D() || Key.IsAxis3D() || Key == EKeys::AnyKey || Key.IsTouch()) continue;
            const FKeyState* State = PC->PlayerInput->GetKeyState(Key);
            if (State) (Key.IsGamepadKey() ? Controller : Keyboard) += State->EventCounts[IE_Pressed].Num();
        }
        const int32 Native = FPlatformMath::CountBits(Pad.Buttons & ~PreviousPad.Buttons);
        Opener.Press(Elapsed, Keyboard + FMath::Max(Controller, Native));
    }
    const int32 Yours = Opener.Score(), RivalScore = Opener.RivalScore(Elapsed);
    if (Elapsed >= 3 && Opener.ResultAt < 0) Opener.ResultAt = Now;
    const bool Result = Opener.ResultAt >= 0;
    Box({300,175,1000,550}, Alpha(Panel,0.96f));
    Stroke({300,175,1000,550}, Gold,2);
    Label(Opener.bTiming ? TEXT("Timing Stop") : TEXT("Button Mash"),800,219,44,Ivory,1,true);
    Label(Opener.bTiming ? TEXT("Stop near 100 on three separate sweeps. Your three scores add up.") :
        TEXT("Press any keys or buttons as fast as you can for three seconds."),800,293,20,Ivory,1);
    FString Status;
    if (Result) Status = Yours == RivalScore ? TEXT("Tie! Play again") : Yours > RivalScore ? TEXT("You go first") : TEXT("Rival goes first");
    else if (Elapsed < 0) Status = FString::Printf(TEXT("Get ready   %d"), FMath::CeilToInt(-Elapsed));
    else Status = FString::Printf(TEXT("%.1f s"),3.0-Elapsed);
    Label(Status,800,360,34,Gold,1,true);
    const auto Bar = [this](float Y, float Fraction, FLinearColor Color)
    {
        Box({400,Y,800,26},Ink);
        Box({400,Y,800*FMath::Clamp(Fraction,0.f,1.f),26},Color);
        Stroke({400,Y,800,26},Ivory);
    };
    if (Opener.bTiming)
    {
        const int32 Meter = Live ? Opener.Meter(Elapsed) : 0;
        Bar(447,Meter/100.f,Cyan);
        Label(FString::Printf(TEXT("%d / 100"),Meter),800,483,19,Ivory,1);
        FString List;
        for (int32 Stop : Opener.Stops) { if (!List.IsEmpty()) List += TEXT("  +  "); List += FString::FromInt(Stop); }
        Label(FString::Printf(TEXT("Stops   %d / 3     %s"),Opener.Stops.Num(),*List),800,543,22,Gold,1);
    }
    else
    {
        const float ScaleMax = FMath::Max(69, Yours);
        Bar(448,Yours/ScaleMax,Cyan);
        Bar(518,RivalScore/ScaleMax,Coral);
        Label(TEXT("YOU"),400,419,15,Cyan);
        Label(TEXT("RIVAL"),400,489,15,Coral);
    }
    Label(FString::Printf(TEXT("You   %d                 Rival   %d"), Yours, RivalScore),800,627,26,Ivory,1,true);
    if (Result && Now - Opener.ResultAt >= 1.65)
    {
        if (Yours == RivalScore)
        {
            const bool Timing = Opener.bTiming;
            Opener.Reset(FMath::Rand()); Opener.bTiming = Timing;
            return;
        }
        const int32 Before = Duel.Seats[0].Hand.Num();
        Duel.FirstDraw(Yours > RivalScore ? 0 : 1);
        UpdateHand(Before);
        AiAt = Now + 1;
        Opener.bPending = false;
        if (Encounter == Duel.Boss) MagicImpact(Duel.Boss,1,1,INDEX_NONE);
    }
}

void ARiftHUD::StartVersus()
{
    VersusStarted = Now;
    for (int32 Side = 0; Side < 2; ++Side)
    {
        TArray<int32> Cards = Duel.Seats[Side].Deck;
        Cards.Append(Duel.Seats[Side].Hand);
        Cards.StableSort([this, Side](int32 A, int32 B)
        {
            const auto& Left = Duel.Cards[A];
            const auto& Right = Duel.Cards[B];
            const auto& Favorites = Campaign.Market.Favorites;
            const bool FavA = Side == 0 && Favorites.Contains(Duel.Cards[Left.Base].Id);
            const bool FavB = Side == 0 && Favorites.Contains(Duel.Cards[Right.Base].Id);
            if (FavA != FavB) return FavA;
            if (Left.Atk + Left.Def != Right.Atk + Right.Def) return Left.Atk + Left.Def > Right.Atk + Right.Def;
            return Left.Id < Right.Id;
        });
        Showcase[Side].Reset();
        TSet<int32> Seen;
        for (int32 Id : Cards)
        {
            const int32 Base = Duel.Cards[Id].Base;
            if (Seen.Contains(Base)) continue;
            Seen.Add(Base);
            Showcase[Side].Add(Id);
            if (Showcase[Side].Num() == 3) break;
        }
    }
    WarmBoard();
}

void ARiftHUD::DrawVersus(APlayerController* PC)
{
    const double Age = Now - VersusStarted;
    static TArray<FKey> Keys;
    if (Keys.IsEmpty()) EKeys::GetAllKeys(Keys);
    const bool Pressed = bTouchPressed || (Pad.Buttons & ~PreviousPad.Buttons) ||
        (PC && Keys.ContainsByPredicate([PC](const FKey& Key) {
            return !Key.IsAxis1D() && !Key.IsAxis2D() && !Key.IsAxis3D() && PC->WasInputKeyJustPressed(Key);
        }));
    PreviousPad = Pad;
    if (Age >= 5 || (Age > 0 && Pressed))
    {
        VersusStarted = -1;
        return;
    }
    DrawBackdrop();
    Box({0,0,1600,900}, Alpha(Ink, 0.50f));
    const float Slide = 710 * FMath::Square(1.f - FMath::Clamp(float(Age / .55), 0.f, 1.f));
    const int32 Opponent = Duel.Cards.IsValidIndex(Encounter) ? Encounter : Showcase[1].IsEmpty() ? INDEX_NONE : Showcase[1][0];
    for (int32 Side = 0; Side < 2; ++Side)
    {
        const float X = Side ? 908 + Slide : 12 - Slide;
        const FString Name = Side && ResidentOpponent!=INDEX_NONE ? RivalName() : Side ? (Duel.Cards.IsValidIndex(Opponent) ? Duel.Cards[Opponent].Name : RivalName()) :
            (Campaign.Name.IsEmpty() ? FString(TEXT("Duelist")) : Campaign.Name);
        const int32 Model = Side ? Opponent : Duel.Find(*Campaign.Market.EquippedCharacterModel);
        FString Portrait;
        if (Duel.Cards.IsValidIndex(Model)) Portrait = TEXT("dialogue/") + (Model == Duel.Boss ? FString(TEXT("rvs")) : Duel.Cards[Duel.Cards[Model].Base].Id);
        if (Side && ResidentOpponent!=INDEX_NONE) Portrait=FString::Printf(TEXT("overworld/people/lore%03d"),ResidentOpponent);
        if (!Portrait.IsEmpty() && Texture(Portrait))
        {
            const auto* Tex = Texture(Portrait);
            const float H = 980.f;
            const float W = H * Tex->GetSizeX() / Tex->GetSizeY();
            const FFrame Bust{X + (680 - W) / 2, 12, W, H};
            if (Tex->GetResource())
            {
                const float Visible = WaistFraction(Portrait);
                auto DrawLayer = [&](float Dx, float Dy, FLinearColor Color)
                {
                    const FVector2D UV0(Side ? 1 : 0, 0), UV1(Side ? 0 : 1, Visible);
                    FCanvasTileItem Tile(Origin + FVector2D(Bust.X+Dx, Bust.Y+Dy)*Scale,
                        Tex->GetResource(), FVector2D(W,H*Visible)*Scale, UV0, UV1, Color);
                    Tile.BlendMode = SE_BLEND_Translucent;
                    Tile.PivotPoint = FVector2D(.5,.5/Visible);
                    Tile.Rotation.Yaw = Side ? -3.f : 3.f;
                    Canvas->DrawItem(Tile);
                };
                DrawLayer(9,7,FLinearColor(0,0,0,.78f));
                static const TMap<FString,FColor> Colors = {
                    {TEXT("dialogue/00-c00"),FColor(168,38,42)},
                    {TEXT("dialogue/00-c01"),FColor(238,221,204)},
                    {TEXT("dialogue/00-c02"),FColor(170,85,34)},
                    {TEXT("dialogue/00-c03"),FColor(51,34,51)},
                    {TEXT("dialogue/00-c04"),FColor(221,204,204)},
                    {TEXT("dialogue/00-c05"),FColor(51,34,68)},
                    {TEXT("dialogue/00-c06"),FColor(0,0,0)},
                    {TEXT("dialogue/00-c07"),FColor(170,34,51)},
                    {TEXT("dialogue/00-c08"),FColor(153,34,34)},
                    {TEXT("dialogue/00-c09"),FColor(17,17,17)},
                    {TEXT("dialogue/00-c10"),FColor(0,0,0)},
                    {TEXT("dialogue/00-c11"),FColor(17,17,0)},
                    {TEXT("dialogue/00-c12"),FColor(17,0,0)},
                    {TEXT("dialogue/00-c13"),FColor(221,170,119)},
                    {TEXT("dialogue/00-c14"),FColor(17,17,17)},
                    {TEXT("dialogue/00-c15"),FColor(187,136,102)},
                    {TEXT("dialogue/00-c16"),FColor(153,34,34)},
                    {TEXT("dialogue/00-c17"),FColor(51,34,51)},
                    {TEXT("dialogue/00-c18"),FColor(17,17,17)},
                    {TEXT("dialogue/00-c19"),FColor(51,34,68)},
                    {TEXT("dialogue/00-c20"),FColor(34,34,34)},
                    {TEXT("dialogue/00-c21"),FColor(51,34,51)},
                    {TEXT("dialogue/00-c22"),FColor(17,17,17)},
                    {TEXT("dialogue/00-c23"),FColor(0,0,0)},
                    {TEXT("dialogue/00-c24"),FColor(34,17,17)},
                    {TEXT("dialogue/01-c00"),FColor(255,221,221)},
                    {TEXT("dialogue/01-c01"),FColor(221,187,221)},
                    {TEXT("dialogue/01-c02"),FColor(221,204,221)},
                    {TEXT("dialogue/01-c03"),FColor(204,85,102)},
                    {TEXT("dialogue/01-c04"),FColor(0,0,0)},
                    {TEXT("dialogue/01-c05"),FColor(17,17,34)},
                    {TEXT("dialogue/01-c06"),FColor(17,17,34)},
                    {TEXT("dialogue/01-c07"),FColor(0,0,0)},
                    {TEXT("dialogue/01-c08"),FColor(0,0,0)},
                    {TEXT("dialogue/01-c09"),FColor(17,17,34)},
                    {TEXT("dialogue/01-c10"),FColor(221,204,238)},
                    {TEXT("dialogue/01-c11"),FColor(51,17,34)},
                    {TEXT("dialogue/01-c12"),FColor(0,0,0)},
                    {TEXT("dialogue/01-c13"),FColor(0,0,17)},
                    {TEXT("dialogue/01-c14"),FColor(17,17,34)},
                    {TEXT("dialogue/01-c15"),FColor(204,153,187)},
                    {TEXT("dialogue/01-c16"),FColor(255,238,255)},
                    {TEXT("dialogue/01-c17"),FColor(51,17,34)},
                    {TEXT("dialogue/01-c18"),FColor(17,17,34)},
                    {TEXT("dialogue/01-c19"),FColor(17,17,17)},
                    {TEXT("dialogue/01-c20"),FColor(0,0,0)},
                    {TEXT("dialogue/01-c21"),FColor(0,0,0)},
                    {TEXT("dialogue/01-c22"),FColor(17,0,34)},
                    {TEXT("dialogue/01-c23"),FColor(17,17,17)},
                    {TEXT("dialogue/01-c24"),FColor(17,17,17)},
                    {TEXT("dialogue/02-c00"),FColor(17,17,17)},
                    {TEXT("dialogue/02-c01"),FColor(17,17,17)},
                    {TEXT("dialogue/02-c02"),FColor(238,221,255)},
                    {TEXT("dialogue/02-c03"),FColor(255,204,170)},
                    {TEXT("dialogue/02-c04"),FColor(255,204,170)},
                    {TEXT("dialogue/02-c05"),FColor(255,102,0)},
                    {TEXT("dialogue/02-c06"),FColor(255,170,119)},
                    {TEXT("dialogue/02-c07"),FColor(68,51,68)},
                    {TEXT("dialogue/02-c08"),FColor(221,221,221)},
                    {TEXT("dialogue/02-c09"),FColor(17,17,17)},
                    {TEXT("dialogue/02-c10"),FColor(255,153,170)},
                    {TEXT("dialogue/02-c11"),FColor(0,0,0)},
                    {TEXT("dialogue/02-c12"),FColor(255,255,255)},
                    {TEXT("dialogue/02-c13"),FColor(255,238,187)},
                    {TEXT("dialogue/02-c14"),FColor(0,0,0)},
                    {TEXT("dialogue/02-c15"),FColor(238,238,255)},
                    {TEXT("dialogue/02-c16"),FColor(0,0,0)},
                    {TEXT("dialogue/02-c17"),FColor(170,102,170)},
                    {TEXT("dialogue/02-c18"),FColor(34,34,34)},
                    {TEXT("dialogue/02-c19"),FColor(0,0,0)},
                    {TEXT("dialogue/02-c20"),FColor(0,0,0)},
                    {TEXT("dialogue/02-c21"),FColor(0,0,0)},
                    {TEXT("dialogue/02-c22"),FColor(0,0,0)},
                    {TEXT("dialogue/02-c23"),FColor(255,238,255)},
                    {TEXT("dialogue/02-c24"),FColor(238,221,238)},
                    {TEXT("dialogue/03-c00"),FColor(221,221,238)},
                    {TEXT("dialogue/03-c01"),FColor(221,204,204)},
                    {TEXT("dialogue/03-c02"),FColor(221,102,51)},
                    {TEXT("dialogue/03-c03"),FColor(170,153,170)},
                    {TEXT("dialogue/03-c04"),FColor(68,51,85)},
                    {TEXT("dialogue/03-c05"),FColor(34,34,51)},
                    {TEXT("dialogue/03-c06"),FColor(102,102,85)},
                    {TEXT("dialogue/03-c07"),FColor(102,51,51)},
                    {TEXT("dialogue/03-c08"),FColor(255,255,170)},
                    {TEXT("dialogue/03-c09"),FColor(17,17,17)},
                    {TEXT("dialogue/03-c10"),FColor(17,51,119)},
                    {TEXT("dialogue/03-c11"),FColor(51,34,51)},
                    {TEXT("dialogue/03-c12"),FColor(85,34,51)},
                    {TEXT("dialogue/03-c13"),FColor(153,85,68)},
                    {TEXT("dialogue/03-c14"),FColor(119,119,119)},
                    {TEXT("dialogue/03-c15"),FColor(204,204,204)},
                    {TEXT("dialogue/03-c16"),FColor(34,34,34)},
                    {TEXT("dialogue/03-c17"),FColor(204,204,204)},
                    {TEXT("dialogue/03-c18"),FColor(170,119,102)},
                    {TEXT("dialogue/03-c19"),FColor(221,221,238)},
                    {TEXT("dialogue/03-c20"),FColor(238,238,238)},
                    {TEXT("dialogue/03-c21"),FColor(34,34,34)},
                    {TEXT("dialogue/03-c22"),FColor(34,34,34)},
                    {TEXT("dialogue/03-c23"),FColor(34,34,34)},
                    {TEXT("dialogue/03-c24"),FColor(102,34,51)},
                    {TEXT("dialogue/04-c00"),FColor(17,17,17)},
                    {TEXT("dialogue/04-c01"),FColor(221,221,255)},
                    {TEXT("dialogue/04-c02"),FColor(204,170,187)},
                    {TEXT("dialogue/04-c03"),FColor(204,204,221)},
                    {TEXT("dialogue/04-c04"),FColor(0,0,0)},
                    {TEXT("dialogue/04-c05"),FColor(0,0,0)},
                    {TEXT("dialogue/04-c06"),FColor(0,0,0)},
                    {TEXT("dialogue/04-c07"),FColor(187,119,85)},
                    {TEXT("dialogue/04-c08"),FColor(238,221,255)},
                    {TEXT("dialogue/04-c09"),FColor(0,0,0)},
                    {TEXT("dialogue/04-c10"),FColor(238,238,255)},
                    {TEXT("dialogue/04-c11"),FColor(0,0,0)},
                    {TEXT("dialogue/04-c12"),FColor(238,238,238)},
                    {TEXT("dialogue/04-c13"),FColor(238,221,238)},
                    {TEXT("dialogue/04-c14"),FColor(238,221,221)},
                    {TEXT("dialogue/04-c15"),FColor(221,221,221)},
                    {TEXT("dialogue/04-c16"),FColor(0,0,0)},
                    {TEXT("dialogue/04-c17"),FColor(221,221,238)},
                    {TEXT("dialogue/04-c18"),FColor(238,187,170)},
                    {TEXT("dialogue/04-c19"),FColor(0,0,0)},
                    {TEXT("dialogue/04-c20"),FColor(0,0,0)},
                    {TEXT("dialogue/04-c21"),FColor(34,34,34)},
                    {TEXT("dialogue/04-c22"),FColor(17,17,34)},
                    {TEXT("dialogue/04-c23"),FColor(238,238,238)},
                    {TEXT("dialogue/04-c24"),FColor(221,221,221)},
                    {TEXT("dialogue/05-c00"),FColor(0,0,0)},
                    {TEXT("dialogue/05-c01"),FColor(136,17,34)},
                    {TEXT("dialogue/05-c02"),FColor(238,187,153)},
                    {TEXT("dialogue/05-c03"),FColor(0,0,0)},
                    {TEXT("dialogue/05-c04"),FColor(238,238,238)},
                    {TEXT("dialogue/05-c05"),FColor(0,0,0)},
                    {TEXT("dialogue/05-c06"),FColor(17,17,17)},
                    {TEXT("dialogue/05-c07"),FColor(17,17,17)},
                    {TEXT("dialogue/05-c08"),FColor(255,170,119)},
                    {TEXT("dialogue/05-c09"),FColor(255,136,170)},
                    {TEXT("dialogue/05-c10"),FColor(238,238,238)},
                    {TEXT("dialogue/05-c11"),FColor(0,0,0)},
                    {TEXT("dialogue/05-c12"),FColor(221,221,238)},
                    {TEXT("dialogue/05-c13"),FColor(85,17,17)},
                    {TEXT("dialogue/05-c14"),FColor(238,238,255)},
                    {TEXT("dialogue/05-c15"),FColor(221,221,221)},
                    {TEXT("dialogue/05-c16"),FColor(238,85,0)},
                    {TEXT("dialogue/05-c17"),FColor(255,204,68)},
                    {TEXT("dialogue/05-c18"),FColor(34,51,34)},
                    {TEXT("dialogue/05-c19"),FColor(238,238,238)},
                    {TEXT("dialogue/05-c20"),FColor(221,221,221)},
                    {TEXT("dialogue/05-c21"),FColor(34,34,68)},
                    {TEXT("dialogue/05-c22"),FColor(17,17,17)},
                    {TEXT("dialogue/05-c23"),FColor(51,68,51)},
                    {TEXT("dialogue/05-c24"),FColor(17,34,51)},
                    {TEXT("dialogue/06-c00"),FColor(187,34,34)},
                    {TEXT("dialogue/06-c01"),FColor(17,17,17)},
                    {TEXT("dialogue/06-c02"),FColor(17,17,34)},
                    {TEXT("dialogue/06-c03"),FColor(17,17,17)},
                    {TEXT("dialogue/06-c04"),FColor(255,204,153)},
                    {TEXT("dialogue/06-c05"),FColor(238,221,187)},
                    {TEXT("dialogue/06-c06"),FColor(221,221,238)},
                    {TEXT("dialogue/06-c07"),FColor(102,51,34)},
                    {TEXT("dialogue/06-c08"),FColor(17,17,17)},
                    {TEXT("dialogue/06-c09"),FColor(221,221,238)},
                    {TEXT("dialogue/06-c10"),FColor(17,17,17)},
                    {TEXT("dialogue/06-c11"),FColor(0,0,0)},
                    {TEXT("dialogue/06-c12"),FColor(238,238,255)},
                    {TEXT("dialogue/06-c13"),FColor(51,34,34)},
                    {TEXT("dialogue/06-c14"),FColor(0,0,0)},
                    {TEXT("dialogue/06-c15"),FColor(221,221,221)},
                    {TEXT("dialogue/06-c16"),FColor(119,68,51)},
                    {TEXT("dialogue/06-c17"),FColor(119,34,17)},
                    {TEXT("dialogue/06-c18"),FColor(0,0,0)},
                    {TEXT("dialogue/06-c19"),FColor(0,0,0)},
                    {TEXT("dialogue/06-c20"),FColor(0,0,0)},
                    {TEXT("dialogue/06-c21"),FColor(68,68,51)},
                    {TEXT("dialogue/06-c22"),FColor(34,34,51)},
                    {TEXT("dialogue/06-c23"),FColor(34,34,34)},
                    {TEXT("dialogue/06-c24"),FColor(204,204,221)},
                    {TEXT("dialogue/07-c00"),FColor(34,102,68)},
                    {TEXT("dialogue/07-c01"),FColor(34,51,153)},
                    {TEXT("dialogue/07-c02"),FColor(221,170,221)},
                    {TEXT("dialogue/07-c03"),FColor(0,0,0)},
                    {TEXT("dialogue/07-c04"),FColor(170,102,187)},
                    {TEXT("dialogue/07-c05"),FColor(34,17,102)},
                    {TEXT("dialogue/07-c06"),FColor(255,170,204)},
                    {TEXT("dialogue/07-c07"),FColor(68,68,119)},
                    {TEXT("dialogue/07-c08"),FColor(221,221,255)},
                    {TEXT("dialogue/07-c09"),FColor(51,17,0)},
                    {TEXT("dialogue/07-c10"),FColor(0,0,0)},
                    {TEXT("dialogue/07-c11"),FColor(0,0,0)},
                    {TEXT("dialogue/07-c12"),FColor(0,0,0)},
                    {TEXT("dialogue/07-c13"),FColor(17,17,17)},
                    {TEXT("dialogue/07-c14"),FColor(0,0,0)},
                    {TEXT("dialogue/07-c15"),FColor(0,0,0)},
                    {TEXT("dialogue/07-c16"),FColor(0,0,0)},
                    {TEXT("dialogue/07-c17"),FColor(0,0,0)},
                    {TEXT("dialogue/07-c18"),FColor(0,0,0)},
                    {TEXT("dialogue/07-c19"),FColor(0,0,0)},
                    {TEXT("dialogue/07-c20"),FColor(0,0,17)},
                    {TEXT("dialogue/07-c21"),FColor(204,204,221)},
                    {TEXT("dialogue/07-c22"),FColor(0,0,17)},
                    {TEXT("dialogue/07-c23"),FColor(0,0,17)},
                    {TEXT("dialogue/07-c24"),FColor(0,0,0)},
                    {TEXT("dialogue/08-c00"),FColor(255,204,170)},
                    {TEXT("dialogue/08-c01"),FColor(255,255,255)},
                    {TEXT("dialogue/08-c02"),FColor(0,0,0)},
                    {TEXT("dialogue/08-c03"),FColor(238,238,255)},
                    {TEXT("dialogue/08-c04"),FColor(255,221,187)},
                    {TEXT("dialogue/08-c05"),FColor(0,0,17)},
                    {TEXT("dialogue/08-c06"),FColor(255,153,204)},
                    {TEXT("dialogue/08-c07"),FColor(255,204,170)},
                    {TEXT("dialogue/08-c08"),FColor(0,85,102)},
                    {TEXT("dialogue/08-c09"),FColor(0,0,0)},
                    {TEXT("dialogue/08-c10"),FColor(255,255,255)},
                    {TEXT("dialogue/08-c11"),FColor(34,34,68)},
                    {TEXT("dialogue/08-c12"),FColor(255,238,255)},
                    {TEXT("dialogue/08-c13"),FColor(238,238,238)},
                    {TEXT("dialogue/08-c14"),FColor(255,204,187)},
                    {TEXT("dialogue/08-c15"),FColor(255,204,187)},
                    {TEXT("dialogue/08-c16"),FColor(238,238,255)},
                    {TEXT("dialogue/08-c17"),FColor(0,0,0)},
                    {TEXT("dialogue/08-c18"),FColor(102,102,153)},
                    {TEXT("dialogue/08-c19"),FColor(0,0,0)},
                    {TEXT("dialogue/08-c20"),FColor(0,85,17)},
                    {TEXT("dialogue/08-c21"),FColor(17,51,34)},
                    {TEXT("dialogue/08-c22"),FColor(17,17,51)},
                    {TEXT("dialogue/08-c23"),FColor(0,0,0)},
                    {TEXT("dialogue/08-c24"),FColor(0,0,17)},
                    {TEXT("dialogue/09-c00"),FColor(34,17,51)},
                    {TEXT("dialogue/09-c01"),FColor(34,17,51)},
                    {TEXT("dialogue/09-c02"),FColor(204,204,255)},
                    {TEXT("dialogue/09-c03"),FColor(17,17,17)},
                    {TEXT("dialogue/09-c04"),FColor(170,170,187)},
                    {TEXT("dialogue/09-c05"),FColor(17,17,68)},
                    {TEXT("dialogue/09-c06"),FColor(238,238,238)},
                    {TEXT("dialogue/09-c07"),FColor(238,238,238)},
                    {TEXT("dialogue/09-c08"),FColor(238,221,238)},
                    {TEXT("dialogue/09-c09"),FColor(17,17,51)},
                    {TEXT("dialogue/09-c10"),FColor(136,68,34)},
                    {TEXT("dialogue/09-c11"),FColor(204,204,238)},
                    {TEXT("dialogue/09-c12"),FColor(34,68,85)},
                    {TEXT("dialogue/09-c13"),FColor(17,34,34)},
                    {TEXT("dialogue/09-c14"),FColor(17,34,34)},
                    {TEXT("dialogue/09-c15"),FColor(17,17,17)},
                    {TEXT("dialogue/09-c16"),FColor(17,17,17)},
                    {TEXT("dialogue/09-c17"),FColor(119,102,51)},
                    {TEXT("dialogue/09-c18"),FColor(68,17,34)},
                    {TEXT("dialogue/09-c19"),FColor(255,255,255)},
                    {TEXT("dialogue/09-c20"),FColor(153,34,51)},
                    {TEXT("dialogue/09-c21"),FColor(102,51,0)},
                    {TEXT("dialogue/09-c22"),FColor(17,0,51)},
                    {TEXT("dialogue/09-c23"),FColor(17,17,17)},
                    {TEXT("dialogue/09-c24"),FColor(17,17,34)},
                    {TEXT("dialogue/bungusly-lurking-fisherman"),FColor(0,0,0)},
                    {TEXT("dialogue/crew-01"),FColor(0,0,0)},
                    {TEXT("dialogue/crew-02"),FColor(34,0,0)},
                    {TEXT("dialogue/crew-03-character"),FColor(17,68,204)},
                    {TEXT("dialogue/crew-03"),FColor(17,68,204)},
                    {TEXT("dialogue/crew-04"),FColor(51,34,51)},
                    {TEXT("dialogue/crew-05-bel"),FColor(51,34,34)},
                    {TEXT("dialogue/crew-05-shim"),FColor(0,0,0)},
                    {TEXT("dialogue/crew-05-twin-embrace"),FColor(0,0,0)},
                    {TEXT("dialogue/crew-05"),FColor(0,0,0)},
                    {TEXT("dialogue/crew-06"),FColor(17,0,0)},
                    {TEXT("dialogue/crew-07"),FColor(0,0,0)},
                    {TEXT("dialogue/crew-08"),FColor(221,119,51)},
                    {TEXT("dialogue/crew-09"),FColor(0,0,0)},
                    {TEXT("dialogue/crew-10"),FColor(0,0,0)},
                    {TEXT("dialogue/crew-11"),FColor(17,0,17)},
                    {TEXT("dialogue/crew-12"),FColor(255,187,136)},
                    {TEXT("dialogue/crew-13"),FColor(0,0,0)},
                    {TEXT("dialogue/crew-14"),FColor(34,17,17)},
                    {TEXT("dialogue/crew-15"),FColor(255,170,119)},
                    {TEXT("dialogue/crew-16"),FColor(0,0,0)},
                    {TEXT("dialogue/crew-17"),FColor(255,170,119)},
                    {TEXT("dialogue/crew-18"),FColor(255,153,68)},
                    {TEXT("dialogue/crew-19"),FColor(255,187,153)},
                    {TEXT("dialogue/crew-20"),FColor(0,0,0)},
                    {TEXT("dialogue/crew-21"),FColor(0,0,0)},
                    {TEXT("dialogue/crew-lp"),FColor(0,0,0)},
                    {TEXT("dialogue/crew-scooby"),FColor(51,34,34)},
                    {TEXT("dialogue/rvs"),FColor(238,119,51)},
                    {TEXT("overworld/people/cast00"),FColor(34,34,51)},
                    {TEXT("overworld/people/cast01"),FColor(17,17,34)},
                    {TEXT("overworld/people/cast02"),FColor(34,34,51)},
                    {TEXT("overworld/people/cast03"),FColor(34,34,51)},
                    {TEXT("overworld/people/cast04"),FColor(34,34,51)},
                    {TEXT("overworld/people/cast05"),FColor(34,34,51)},
                    {TEXT("overworld/people/cast06"),FColor(34,34,51)},
                    {TEXT("overworld/people/cast07"),FColor(34,34,51)},
                    {TEXT("overworld/people/cast08"),FColor(34,34,51)},
                    {TEXT("overworld/people/cast09"),FColor(17,17,34)},
                    {TEXT("overworld/people/cast10"),FColor(17,17,17)},
                    {TEXT("overworld/people/crew01"),FColor(34,34,51)},
                    {TEXT("overworld/people/crew02"),FColor(102,34,51)},
                    {TEXT("overworld/people/crew03"),FColor(51,85,136)},
                    {TEXT("overworld/people/crew04"),FColor(136,68,119)},
                    {TEXT("overworld/people/crew05"),FColor(17,17,34)},
                    {TEXT("overworld/people/crew06"),FColor(34,34,51)},
                    {TEXT("overworld/people/crew07"),FColor(51,85,136)},
                    {TEXT("overworld/people/crew08"),FColor(85,34,34)},
                    {TEXT("overworld/people/crew09"),FColor(51,34,51)},
                    {TEXT("overworld/people/crew10"),FColor(34,34,51)},
                    {TEXT("overworld/people/crew11"),FColor(119,51,51)},
                    {TEXT("overworld/people/crew12"),FColor(238,187,68)},
                    {TEXT("overworld/people/crew13"),FColor(17,17,34)},
                    {TEXT("overworld/people/crew14"),FColor(34,34,51)},
                    {TEXT("overworld/people/crew15"),FColor(17,17,34)},
                    {TEXT("overworld/people/crew16"),FColor(51,85,136)},
                    {TEXT("overworld/people/crew17"),FColor(51,68,51)},
                    {TEXT("overworld/people/crew18"),FColor(34,34,51)},
                    {TEXT("overworld/people/crew19"),FColor(17,17,34)},
                    {TEXT("overworld/people/crew20"),FColor(34,34,51)},
                    {TEXT("overworld/people/crew21"),FColor(34,17,51)},
                    {TEXT("overworld/people/crew24"),FColor(34,34,34)},
                    {TEXT("overworld/people/crew25"),FColor(34,34,51)},
                    {TEXT("overworld/people/lore00"),FColor(0,0,0)},
                    {TEXT("overworld/people/lore000"),FColor(0,0,0)},
                    {TEXT("overworld/people/lore001"),FColor(0,0,0)},
                    {TEXT("overworld/people/lore002"),FColor(0,0,0)},
                    {TEXT("overworld/people/lore003"),FColor(0,0,0)},
                    {TEXT("overworld/people/lore004"),FColor(255,238,221)},
                    {TEXT("overworld/people/lore005"),FColor(51,34,34)},
                    {TEXT("overworld/people/lore006"),FColor(102,85,102)},
                    {TEXT("overworld/people/lore007"),FColor(0,0,0)},
                    {TEXT("overworld/people/lore008"),FColor(0,0,0)},
                    {TEXT("overworld/people/lore009"),FColor(0,0,0)},
                    {TEXT("overworld/people/lore01"),FColor(0,0,0)},
                    {TEXT("overworld/people/lore010"),FColor(51,51,85)},
                    {TEXT("overworld/people/lore011"),FColor(238,221,221)},
                    {TEXT("overworld/people/lore012"),FColor(0,0,0)},
                    {TEXT("overworld/people/lore013"),FColor(68,51,51)},
                    {TEXT("overworld/people/lore014"),FColor(0,0,0)},
                    {TEXT("overworld/people/lore015"),FColor(221,204,204)},
                    {TEXT("overworld/people/lore016"),FColor(0,0,0)},
                    {TEXT("overworld/people/lore017"),FColor(238,221,221)},
                    {TEXT("overworld/people/lore018"),FColor(0,0,0)},
                    {TEXT("overworld/people/lore019"),FColor(255,238,238)},
                    {TEXT("overworld/people/lore02"),FColor(51,51,85)},
                    {TEXT("overworld/people/lore020"),FColor(51,51,51)},
                    {TEXT("overworld/people/lore021"),FColor(0,0,0)},
                    {TEXT("overworld/people/lore022"),FColor(238,170,34)},
                    {TEXT("overworld/people/lore023"),FColor(0,0,0)},
                    {TEXT("overworld/people/lore024"),FColor(0,0,0)},
                    {TEXT("overworld/people/lore025"),FColor(255,238,221)},
                    {TEXT("overworld/people/lore026"),FColor(51,51,51)},
                    {TEXT("overworld/people/lore027"),FColor(255,136,34)},
                    {TEXT("overworld/people/lore028"),FColor(51,51,51)},
                    {TEXT("overworld/people/lore029"),FColor(255,255,255)},
                    {TEXT("overworld/people/lore03"),FColor(238,221,221)},
                    {TEXT("overworld/people/lore030"),FColor(136,136,85)},
                    {TEXT("overworld/people/lore031"),FColor(153,68,51)},
                    {TEXT("overworld/people/lore032"),FColor(51,51,51)},
                    {TEXT("overworld/people/lore033"),FColor(255,238,238)},
                    {TEXT("overworld/people/lore034"),FColor(238,204,170)},
                    {TEXT("overworld/people/lore035"),FColor(51,51,68)},
                    {TEXT("overworld/people/lore036"),FColor(119,51,51)},
                    {TEXT("overworld/people/lore037"),FColor(0,0,0)},
                    {TEXT("overworld/people/lore038"),FColor(136,136,102)},
                    {TEXT("overworld/people/lore039"),FColor(153,85,68)},
                    {TEXT("overworld/people/lore04"),FColor(51,51,51)},
                    {TEXT("overworld/people/lore040"),FColor(51,34,51)},
                    {TEXT("overworld/people/lore041"),FColor(0,0,0)},
                    {TEXT("overworld/people/lore042"),FColor(51,34,51)},
                    {TEXT("overworld/people/lore043"),FColor(51,34,51)},
                    {TEXT("overworld/people/lore044"),FColor(51,51,51)},
                    {TEXT("overworld/people/lore045"),FColor(238,221,204)},
                    {TEXT("overworld/people/lore046"),FColor(238,221,221)},
                    {TEXT("overworld/people/lore047"),FColor(51,51,68)},
                    {TEXT("overworld/people/lore048"),FColor(17,17,17)},
                    {TEXT("overworld/people/lore049"),FColor(153,153,119)},
                    {TEXT("overworld/people/lore05"),FColor(0,0,0)},
                    {TEXT("overworld/people/lore050"),FColor(170,68,68)},
                    {TEXT("overworld/people/lore051"),FColor(0,0,0)},
                    {TEXT("overworld/people/lore052"),FColor(102,85,136)},
                    {TEXT("overworld/people/lore053"),FColor(153,204,204)},
                    {TEXT("overworld/people/lore054"),FColor(0,0,0)},
                    {TEXT("overworld/people/lore055"),FColor(255,204,170)},
                    {TEXT("overworld/people/lore056"),FColor(34,34,51)},
                    {TEXT("overworld/people/lore057"),FColor(68,85,68)},
                    {TEXT("overworld/people/lore058"),FColor(153,68,68)},
                    {TEXT("overworld/people/lore059"),FColor(0,0,0)},
                    {TEXT("overworld/people/lore06"),FColor(17,17,34)},
                    {TEXT("overworld/people/lore060"),FColor(255,238,238)},
                    {TEXT("overworld/people/lore061"),FColor(0,0,0)},
                    {TEXT("overworld/people/lore062"),FColor(85,68,68)},
                    {TEXT("overworld/people/lore063"),FColor(85,68,85)},
                    {TEXT("overworld/people/lore064"),FColor(204,136,136)},
                    {TEXT("overworld/people/lore065"),FColor(119,85,68)},
                    {TEXT("overworld/people/lore066"),FColor(68,51,51)},
                    {TEXT("overworld/people/lore067"),FColor(85,85,68)},
                    {TEXT("overworld/people/lore068"),FColor(255,255,255)},
                    {TEXT("overworld/people/lore069"),FColor(0,0,0)},
                    {TEXT("overworld/people/lore07"),FColor(153,68,51)},
                    {TEXT("overworld/people/lore070"),FColor(119,34,51)},
                    {TEXT("overworld/people/lore071"),FColor(85,102,153)},
                    {TEXT("overworld/people/lore072"),FColor(238,221,187)},
                    {TEXT("overworld/people/lore073"),FColor(68,51,51)},
                    {TEXT("overworld/people/lore074"),FColor(170,187,221)},
                    {TEXT("overworld/people/lore075"),FColor(68,51,68)},
                    {TEXT("overworld/people/lore076"),FColor(85,68,68)},
                    {TEXT("overworld/people/lore077"),FColor(85,85,102)},
                    {TEXT("overworld/people/lore078"),FColor(119,51,51)},
                    {TEXT("overworld/people/lore079"),FColor(255,238,204)},
                    {TEXT("overworld/people/lore08"),FColor(51,34,51)},
                    {TEXT("overworld/people/lore080"),FColor(255,221,187)},
                    {TEXT("overworld/people/lore081"),FColor(255,238,238)},
                    {TEXT("overworld/people/lore082"),FColor(204,204,204)},
                    {TEXT("overworld/people/lore083"),FColor(255,221,204)},
                    {TEXT("overworld/people/lore084"),FColor(238,238,238)},
                    {TEXT("overworld/people/lore085"),FColor(255,238,238)},
                    {TEXT("overworld/people/lore086"),FColor(204,187,204)},
                    {TEXT("overworld/people/lore087"),FColor(68,68,102)},
                    {TEXT("overworld/people/lore088"),FColor(255,238,204)},
                    {TEXT("overworld/people/lore089"),FColor(255,255,255)},
                    {TEXT("overworld/people/lore09"),FColor(0,0,0)},
                    {TEXT("overworld/people/lore090"),FColor(0,0,0)},
                    {TEXT("overworld/people/lore091"),FColor(85,51,34)},
                    {TEXT("overworld/people/lore092"),FColor(68,68,102)},
                    {TEXT("overworld/people/lore093"),FColor(238,238,238)},
                    {TEXT("overworld/people/lore094"),FColor(34,34,51)},
                    {TEXT("overworld/people/lore095"),FColor(102,85,102)},
                    {TEXT("overworld/people/lore096"),FColor(51,51,85)},
                    {TEXT("overworld/people/lore097"),FColor(68,102,85)},
                    {TEXT("overworld/people/lore098"),FColor(187,136,85)},
                    {TEXT("overworld/people/lore099"),FColor(51,34,51)},
                    {TEXT("overworld/people/lore10"),FColor(170,68,68)},
                    {TEXT("overworld/people/lore100"),FColor(68,51,51)},
                    {TEXT("overworld/people/lore101"),FColor(68,51,51)},
                    {TEXT("overworld/people/lore102"),FColor(0,0,0)},
                    {TEXT("overworld/people/lore103"),FColor(0,0,0)},
                    {TEXT("overworld/people/lore104"),FColor(0,0,0)},
                    {TEXT("overworld/people/lore105"),FColor(0,0,0)},
                    {TEXT("overworld/people/lore106"),FColor(68,68,68)},
                    {TEXT("overworld/people/lore107"),FColor(0,0,0)},
                    {TEXT("overworld/people/lore108"),FColor(68,51,51)},
                    {TEXT("overworld/people/lore109"),FColor(51,68,68)},
                    {TEXT("overworld/people/lore11"),FColor(0,0,0)},
                    {TEXT("overworld/people/lore12"),FColor(255,238,238)},
                    {TEXT("overworld/people/lore13"),FColor(0,0,0)},
                    {TEXT("overworld/people/lore14"),FColor(119,34,51)},
                    {TEXT("overworld/people/lore15"),FColor(85,102,153)},
                    {TEXT("overworld/people/lore16"),FColor(255,221,187)},
                    {TEXT("overworld/people/lore17"),FColor(255,238,238)},
                    {TEXT("overworld/people/lore18"),FColor(68,51,51)},
                    {TEXT("overworld/people/lore19"),FColor(85,51,34)},
                    {TEXT("overworld/people/lore20"),FColor(51,34,34)},
                    {TEXT("overworld/people/lore21"),FColor(68,51,51)},
                    {TEXT("overworld/people/player"),FColor(17,17,34)},
                    {TEXT("overworld/people/residents"),FColor(34,34,34)},
                    {TEXT("overworld/people/shop"),FColor(34,17,0)},
                };
                if (const FColor* Color = Colors.Find(Portrait))
                {
                    const FLinearColor Edge(*Color);
                    DrawLayer(-3,0,Edge); DrawLayer(3,0,Edge);
                    DrawLayer(0,-3,Edge); DrawLayer(0,3,Edge);
                }
                DrawLayer(0,0,White);
            }
        }
        else if (!Side) DrawPlayerModel({X-160,0,1000,1050},Campaign.Market.bCustomLook ? Campaign.Market : FRiftMarket::Preset(Campaign.Avatar));
        else if (Duel.Cards.IsValidIndex(Model)) DrawCardArt(Model,{X+130,94,420,560});
        Fit(Name,{X+34,18,612,64},42,Ivory);
        for (int32 I=0; I<Showcase[Side].Num(); ++I)
            CardFace(Showcase[Side][I],{X+108+I*158.f,668,143,199});
    }
    for (int32 Ray=0; Ray<10; ++Ray)
    {
        const float Angle = Ray * 2*PI/10;
        const FVector2D Axis(FMath::Cos(Angle), FMath::Sin(Angle)), Cross(-Axis.Y,Axis.X);
        FVector2D Last = FVector2D(800,416)+Axis*95;
        for (int32 Segment=1; Segment<=5; ++Segment)
        {
            const FVector2D Tip = FVector2D(800,416)+Axis*(95+Segment*35)+Cross*(20*FMath::Sin(Age*12+Ray*9+Segment*5));
            Line(Last,Tip,Alpha(Cyan,.45f),6); Line(Last,Tip,Ivory,2); Last=Tip;
        }
    }
    Picture(TEXT("versus-logo"),{646,221,308,390},White);
}

void ARiftHUD::DrawLowerBlur(const FString& Key,FFrame Bounds)
{
    // Use this frame's actual source even when an old title or arena frame remains cached.
    auto* Tex = Texture(Key);
    if (!Tex || !Tex->GetResource()) return;
    const double Aspect = double(Tex->GetSizeX())/Tex->GetSizeY();
    const double U = FMath::Min(1.0,Bounds.W/Bounds.H/Aspect), V = FMath::Min(1.0,Aspect*Bounds.H/Bounds.W);
    const FVector2D Begin((1-U)/2-Bounds.X/Bounds.W*U,(1-V)/2+(696-Bounds.Y)/Bounds.H*V);
    const FVector2D End = Begin + FVector2D(1600/Bounds.W*U,204/Bounds.H*V);
    int32 Samples=0;
    for (int32 Y=-1; Y<=1; ++Y)
        for (int32 X=-1; X<=1; ++X)
        {
            const FVector2D Offset(X*7.0/Bounds.W*U,Y*7.0/Bounds.H*V);
            FCanvasTileItem Tap(Origin+FVector2D(0,696)*Scale,Tex->GetResource(),FVector2D(1600,204)*Scale,
                Begin+Offset,End+Offset,Alpha(White,1.f/++Samples));
            Tap.BlendMode=SE_BLEND_Translucent;
            Canvas->DrawItem(Tap);
        }
}

void ARiftHUD::DrawBattlePreview(APlayerController* PC)
{
    DrawBackdrop();
    Box({0,0,1600,900},Alpha(Ink,.66f));
    const auto& C = Duel.Cards[BattlePreview];
    CardFace(BattlePreview,{97,99,481,672},false,false,true);
    Box({630,96,873,675},Alpha(Panel,.95f));
    Box({630,96,5,675},CardColor(BattlePreview));
    Fit(C.Name,{675,130,775,68},46,Ivory);
    Label(FString::Printf(TEXT("%s    /    %s    /    Rank %d"), *SeriesName(C.Series),KindName(C.Kind),C.Rank),678,214,22,Gold);
    TArray<FString> Lines;
    auto Add = [&](const FString& ParagraphText)
    {
        if (ParagraphText.IsEmpty()) return;
        TArray<FString> Words;
        ParagraphText.ParseIntoArrayWS(Words);
        FString Row;
        for (const FString& Word : Words)
        {
            const FString Next = Row.IsEmpty() ? Word : Row + TEXT(" ") + Word;
            if (!Row.IsEmpty() && TextWidth(Next,23) > 740) { Lines.Add(Row); Row = Word; }
            else Row = Next;
        }
        if (!Row.IsEmpty()) Lines.Add(Row);
        Lines.Add(FString());
    };
    const bool bOnBoard = C.Kind == ERiftKind::Character && BattlePreview != Duel.Boss &&
        Duel.Cards.IsValidIndex(C.Base) && PreviewSide >= 0 && PreviewSide < 2 &&
        PreviewSlot >= 0 && PreviewSlot < 3 && Duel.Seats[PreviewSide].Units[PreviewSlot].Card == BattlePreview;
    if (bOnBoard)
    {
        const FRiftCard& Printed = Duel.Cards[C.Base];
        const FRiftUnit& Guard = Duel.Seats[PreviewSide].Units[PreviewSlot];
        const int32 LiveAtk = Duel.Atk(PreviewSide, PreviewSlot);
        const int32 LiveDef = Duel.Def(PreviewSide, PreviewSlot);
        const int32 Ceiling = Duel.MaxDef(PreviewSide, PreviewSlot);
        const bool bMatch = Duel.Cards.IsValidIndex(Duel.Field) && Duel.Cards[Duel.Field].Series == C.Series;
        const int32 Factor = bMatch ? (Duel.HasSkill(PreviewSide, PreviewSlot, 7) ? 2 : 1) : 0;
        // The resolver applies Theater before the series multiplier. Isolate that
        // term and use the resolved totals for all other effects, limits and overrides.
        const int32 StageAtk = Guard.bZeroAttack ? 0 : C.Atk * Factor / 5;
        const int32 StageDef = Guard.bOneDefense ? 0 : C.Def * Factor / 5;
        const auto Amount = [](int32 Number, bool bDelta) -> FString
        {
            if (bDelta && Number > 0) return FString::Printf(TEXT("+%d"), Number);
            return FString::FromInt(Number);
        };
        const auto StatRow = [&](int32 Index, const FString& Caption, int32 AttackValue, int32 DefenseValue)
        {
            const float Y = 299.f + Index * 33.f;
            const bool bTotal = Index == 5;
            const bool bDelta = Index > 0 && !bTotal;
            if (bTotal)
            {
                Box({665, Y - 5, 786, 35}, Ink);
                Box({665, Y - 5, 4, 35}, Cyan);
            }
            const FLinearColor Tone = bTotal ? Cyan : (bDelta && !AttackValue && !DefenseValue ? Ash : Ivory);
            Fit(Caption,{678,Y,405,30},22,Tone);
            Fit(Amount(AttackValue,bDelta),{1090,Y,164,30},23,AttackValue < 0 ? Coral : Tone,2);
            Fit(Amount(DefenseValue,bDelta),{1270,Y,164,30},23,DefenseValue < 0 ? Coral : Tone,2);
        };
        Box({665,259,786,230},Alpha(Ink,.53f));
        Fit(FString::Printf(TEXT("Stats    /    Tributes %d"), C.Tributes()),{678,264,405,28},21,Gold);
        Fit(TEXT("ATK"),{1090,264,164,28},21,Gold,2);
        Fit(TEXT("DEF"),{1270,264,164,28},21,Gold,2);
        Box({678,291,756,1},Alpha(Gold,.62f));
        StatRow(0,TEXT("Printed"),Printed.Atk,Printed.Def);
        StatRow(1,TEXT("Rank bonus"),C.Atk - Printed.Atk,C.Def - Printed.Def);
        StatRow(2,Factor ? FString::Printf(TEXT("Theater   /   %d%% of ranked stats"),20 * Factor) :
            FString(TEXT("Theater")),StageAtk,StageDef);
        StatRow(3,TEXT("Series and effects"),LiveAtk - C.Atk - StageAtk,Ceiling - C.Def - StageDef);
        StatRow(4,TEXT("Damage"),0,LiveDef - Ceiling);
        StatRow(5,TEXT("In play"),LiveAtk,LiveDef);
    }
    else
    {
        if (C.Kind == ERiftKind::Character)
            Add(BattlePreview == Duel.Boss ? FString(TEXT("ATK ?    DEF ?")) :
                FString::Printf(TEXT("ATK %d    DEF %d    Tributes %d"), C.Atk,C.Def,C.Tributes()));
        Add(PreviewStats);
    }
    if (!C.Attribute.IsEmpty()) Add(TEXT("Attribute    ") + C.Attribute);
    Add(C.Attack); Add(C.Ability); Add(C.Description());
    if (C.Skill && !C.Description().Contains(C.SkillText())) Add(C.SkillText());
    if(!Lines.IsEmpty() && Lines.Last().IsEmpty()) Lines.Pop();
    const int32 Visible = bOnBoard ? 7 : 14;
    const float DetailY = bOnBoard ? 507.f : 276.f;
    const int32 Limit = FMath::Max(0,Lines.Num()-Visible);
    if (PC->WasInputKeyJustPressed(EKeys::MouseScrollDown) || PC->WasInputKeyJustPressed(EKeys::Down)) PreviewLine += 2;
    if (PC->WasInputKeyJustPressed(EKeys::MouseScrollUp) || PC->WasInputKeyJustPressed(EKeys::Up)) PreviewLine -= 2;
    PreviewLine = FMath::Clamp(PreviewLine,0,Limit);
    for (int32 I=0; I<Visible && Lines.IsValidIndex(PreviewLine+I); ++I)
        Label(Lines[PreviewLine+I],678,DetailY+I*33,23,Ivory);
    if (Limit)
    {
        const float TrackHeight = 33.f * Visible;
        const float Thumb = TrackHeight*Visible/Lines.Num();
        Box({1472,DetailY,5,TrackHeight},Ink);
        Box({1472,DetailY+(TrackHeight-Thumb)*PreviewLine/Limit,5,Thumb},Gold);
    }
    const FFrame Close{1275,795,228,56};
    const bool Hot=Close.Has(Mouse);
    Box(Close,Hot ? Gold : Panel); Stroke(Close,Gold);
    Fit(TEXT("Close   [Esc]"),{Close.X,Close.Y+17.f,Close.W,24.f},23,Hot ? Ink : Ivory,1);
    if (PC->WasInputKeyJustPressed(EKeys::Escape) || PC->WasInputKeyJustPressed(EKeys::RightMouseButton) ||
        (Close.Has(Mouse) && PC->WasInputKeyJustPressed(EKeys::LeftMouseButton)))
    {
        BattlePreview = INDEX_NONE;
    }
}

void ARiftHUD::CheckPortraits()
{
    const FString Dir = FPaths::ConvertRelativePathToFull(LastScreenRequest);
    if (FParse::Param(FCommandLine::Get(), TEXT("RiftRoster24")))
    {
        static const TCHAR* const Roster[] = {
#include "RiftRoster24.inl"
        };
        constexpr int32 Count = UE_ARRAY_COUNT(Roster);
        static_assert(Count == 278);
        if (ReviewStep == 0)
        {
            IFileManager::Get().MakeDirectory(*Dir, true);
            ReviewStep = 1;
            ReviewAt = Now + 1.;
        }
        const int32 First = (ReviewStep - 1) * 3;
        if (First >= Count)
        {
            if (Now >= ReviewAt && !FScreenshotRequest::IsScreenshotRequested())
                FPlatformMisc::RequestExitWithStatus(false, 0);
            return;
        }
        Box({0,0,1600,900}, Ink);
        for (int32 N = First; N < First + 3 && N < Count; ++N)
        {
            const int32 Id = Duel.Find(Roster[N]);
            const FString Key = Id == INDEX_NONE ? FString() : CardArt(Id);
            UTexture2D* SourceArt = Key.IsEmpty() ? nullptr : Texture(Key);
            if (!SourceArt || !SourceArt->GetResource() || Key.StartsWith(TEXT("world")))
            {
                if (Now < ReviewAt) return;
                UE_LOG(LogTemp, Error, TEXT("RIFT_ROSTER missing %s"), Roster[N]);
                FPlatformMisc::RequestExitWithStatus(false, 4);
                return;
            }
            const FString BustKey = TEXT("bust/") + Duel.Cards[Duel.Cards[Id].Base].Id;
            const bool bHasBust = ArtExists(BustKey + TEXT(".png"));
            UTexture2D* HandStill = bHasBust ? Texture(BustKey) : nullptr;
            if (bHasBust && (!HandStill || !HandStill->GetResource()))
            {
                if (Now < ReviewAt) return;
                UE_LOG(LogTemp, Error, TEXT("RIFT_ROSTER unreadable %s"), *BustKey);
                FPlatformMisc::RequestExitWithStatus(false, 4);
                return;
            }
            const float Y = 10.f + 300.f * (N - First);
            if (bHasBust) Fit(BustKey, {10,Y+190,290,40}, 16, Cyan, 1);
            Fit(FString(Roster[N]), {10,Y+100,290,40}, 20, Ivory, 1);
            Fit(Key, {10,Y+150,290,40}, 16, Gold, 1);
            const float Factor = FMath::Min(300.f / SourceArt->GetSizeX(), 270.f / SourceArt->GetSizeY());
            Picture(Key, {310,Y,Factor*SourceArt->GetSizeX(),Factor*SourceArt->GetSizeY()});
            {
                CardFace(Id, {645,Y+55,122,156}, false, false, false, true);
                CardFace(Id, {790,Y+55,84,156}, false, false, false, true);
            }
            TGuardValue<EView> RestoreView(View, EView::Deck);
            CardFace(Id, {930,Y+39,136,192}, true, false, true);
            View = EView::Shop;
            CardFace(Id, {1110,Y+45,139,180}, true, false, true);
            CardFace(Id, {1300,Y,204,270}, true, false, true);
        }
        if (Now < ReviewAt || FScreenshotRequest::IsScreenshotRequested()) return;
        CaptureReview(Dir / FString::Printf(TEXT("roster-%03d.png"), ReviewStep), EView::Duel, true);
        ++ReviewStep;
        ReviewAt = Now + .9;
        return;
    }
    if (ReviewStep == 0)
    {
        IFileManager::Get().MakeDirectory(*Dir, true);
        for (const auto& Crop : CardCrops)
        {
            const int32 Id = Duel.Find(Crop.Id);
            if (Id == INDEX_NONE || CardArt(Id).StartsWith(TEXT("world")) || !Texture(CardArt(Id)))
            {
                UE_LOG(LogTemp, Error, TEXT("RIFT_PORTRAIT missing %s"), Crop.Id);
                FPlatformMisc::RequestExitWithStatus(false, 4);
                return;
            }
        }
        ++ReviewStep;
        ReviewAt = Now + .8;
    }
    if (ReviewStep == 1)
    {
        Box({0,0,1600,900}, Ink);
        for (int32 Index = 0; Index < 6; ++Index)
        {
            const int32 Id = Duel.Find(CardCrops[Index].Id);
            const float X = 38 + Index * 256;
            CardFace(Id, {X, 72, 236, 336});
            DrawCardArt(Id, {X, 449, 236, 236});
            CardFace(Id, {X + 58, 709, 120, 170}, false, false, false, true);
        }
    }
    else
    {
        ArtZoom = ReviewStep == 2 ? 1.f : 1.14f;
        bPlainBoard = bFixedBackdrop = bReducedMotion = false;
        for (int32 Index = 0; Index < 6; ++Index)
        {
            auto& Fighter = Duel.Seats[Index / 3].Units[Index % 3];
            Fighter.Card = Duel.Find(CardCrops[Index].Id);
            Fighter.Entered = Now - 1;
        }
        DrawBackdrop(); DrawTop(); DrawBoard(); DrawUnits(); DrawHand(); DrawActions();
    }
    if (Now < ReviewAt) return;
    if (ReviewStep > 3)
    {
        UE_LOG(LogTemp, Display, TEXT("RIFT_PORTRAIT PASS portraits=6"));
        FPlatformMisc::RequestExitWithStatus(false, 0);
        return;
    }
    CaptureReview(Dir / (ReviewStep == 1 ? TEXT("portraits.png") : ReviewStep == 2 ? TEXT("wide.png") : TEXT("close.png")), EView::Duel, true);
    ++ReviewStep;
    ReviewAt = Now + .9;
}
