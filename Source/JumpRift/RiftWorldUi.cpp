#include "RiftHUD.h"
#include "RiftRvsVisual.h"

#include "CanvasItem.h"
#include "Engine/Canvas.h"
#include "HAL/FileManager.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

namespace
{
    const FLinearColor Ink = FColor(17, 18, 27);
    const FLinearColor Ivory = FColor(249, 231, 199);
    const FLinearColor Brass = FColor(241, 190, 112);
    const FLinearColor Mint = FColor(136, 225, 193);
    const FLinearColor Ice = FColor(171, 219, 231);
    FLinearColor Alpha(FLinearColor C, float A) { C.A = A; return C; }
}

void ARiftHUD::DrawWorldAtlas(const FString& Key, FFrame R, FVector2D UV0, FVector2D UV1)
{
    UTexture2D* Tex = Texture(Key);
    if (!Tex || !Tex->GetResource()) return;
    const FFrame Viewport = MapBounds();
    const float X0 = FMath::Max(R.X, Viewport.X), Y0 = FMath::Max(R.Y, Viewport.Y);
    const float X1 = FMath::Min(R.X + R.W, Viewport.X + Viewport.W), Y1 = FMath::Min(R.Y + R.H, Viewport.Y + Viewport.H);
    if (X1 <= X0 || Y1 <= Y0) return;
    const FVector2D Range = UV1 - UV0;
    FCanvasTileItem Item(Origin + FVector2D(X0, Y0) * Scale, Tex->GetResource(),
        FVector2D(X1 - X0, Y1 - Y0) * Scale, UV0 + Range * FVector2D((X0 - R.X) / R.W, (Y0 - R.Y) / R.H),
        UV0 + Range * FVector2D((X1 - R.X) / R.W, (Y1 - R.Y) / R.H), FLinearColor::White);
    Item.BlendMode = SE_BLEND_Translucent;
    Canvas->DrawItem(Item);
}

void ARiftHUD::DrawSkiff(FVector2D At, float Width, bool bLeft, bool bMoving)
{
    const double U = Width / 30.0;
    const auto Point = [&](double X, double Y) { return At + FVector2D((bLeft ? -X : X) * U, Y * U); };
    const auto Plank = [&](int32 X, int32 Y, int32 W, int32 H, FLinearColor C)
    {
        const FVector2D P = Point(bLeft ? X + W : X, Y);
        Box({float(P.X), float(P.Y), float(W * U), float(H * U)}, C);
    };
    const FLinearColor WaterLine = FColor(176, 223, 217), Oak = FColor(153, 96, 64);
    Picture(TEXT("glow"), {float(At.X - Width * 0.58), float(At.Y - 0.10 * Width), Width * 1.16f, Width * 0.31f},
        Alpha(FColor(16, 29, 51), 0.91f));
    Plank(-14, -3, 28, 8, FColor(60, 47, 56));
    Plank(-16, -5, 30, 7, FColor(88, 56, 49));
    Plank(-13, -8, 30, 7, Oak);
    Plank(-10, -10, 23, 6, FColor(110, 67, 55));
    Plank(-13, -7, 29, 1, FColor(221, 155, 86));
    Plank(-9, -3, 23, 1, FColor(194, 121, 72));
    Plank(-6, -9, 3, 7, FColor(217, 162, 102));
    Plank(5, -9, 2, 6, FColor(209, 146, 93));
    Plank(14, -7, 4, 3, FColor(228, 169, 101));
    Line(Point(-14, 4), Point(14, 4), Alpha(WaterLine, 0.55f), 1.6f);
    if (bMoving)
    {
        const float Swing = FMath::Sin(float(Now * 7.0)) * 3.0f;
        Line(Point(-2, -9), Point(-7 + Swing, 4), FColor(213, 157, 95), 2);
        Line(Point(-7 + Swing, 4), Point(-9 + Swing, 8), Brass, 3);
    }
}

void ARiftHUD::DrawWorldPlayer(FVector2D At, double Pixel, int32 Facing, int32 Step)
{
    const FRiftMarket& Look = Campaign.Market;
    const bool Exterior = !CurrentArea().Foreground.IsEmpty();
    if (Look.EquippedCharacterModel.StartsWith(TEXT("resident-")))
    {
        const int32 Npc=FCString::Atoi(*Look.EquippedCharacterModel.Right(3));
        const float H=Pixel*(Exterior ? 118 : 38), W=H*.72f;
        DrawWorldAtlas(TEXT("overworld/people/residents"),{float(At.X)-W/2,float(At.Y)-H,W,H},
            {(Npc%10)/10.0,(Npc/10)/11.0},{(Npc%10+1)/10.0,(Npc/10+1)/11.0});
        return;
    }
    if (!Look.EquippedCharacterModel.IsEmpty())
    {
        const int32 Card = Duel.Find(*Look.EquippedCharacterModel);
        if (Duel.Cards.IsValidIndex(Card) && Duel.Cards[Card].Kind == ERiftKind::Character)
        {
            const int32 Base = Duel.Cards[Card].Base;
            const FString& Id = Duel.Cards[Base].Id;
            FString Key = TEXT("overworld/duelists/") + Id;
            int32 Row = 0, Rows = 1;
            if (!Texture(Key) && Base >= 0 && Base < FRiftCampaign::Chapters * FRiftCampaign::Encounters)
            {
                Key = FString::Printf(TEXT("overworld/people/cast%02d"), Base / FRiftCampaign::Encounters);
                Rows = FRiftCampaign::Encounters;
                Row = Base % Rows;
            }
            if (Texture(Key))
            {
                const float H = float(Pixel * (Exterior ? 118 : 38)), W = H * .75f;
                const int32 Pose = Facing * 4 + Step;
                DrawWorldAtlas(Key, {float(At.X)-W/2, float(At.Y)-H+2, W,H},
                    {Pose/16.0, Row/double(Rows)}, {(Pose+1)/16.0, (Row+1)/double(Rows)});
                return;
            }
        }
    }
    const bool Custom = Look.bCustomLook, bBack = Facing == 3, bSide = Facing == 1 || Facing == 2;
    const int32 Body = Custom ? Look.Value(ERiftLook::Body) : 1;
    const int32 Outfit = Custom ? Look.Value(ERiftLook::Outfit) : 0;
    const int32 Cut = Custom ? Look.Value(ERiftLook::Hair) : 0;
    const int32 Accessory = Custom ? Look.Value(ERiftLook::Accessory) : 0;
    const bool bFemale = Custom ? Look.Value(ERiftLook::Gender) != 0 : Campaign.Avatar % 2 != 0;
    if (Exterior) Pixel *= (!Outfit && !Cut && !Accessory) ? 2.85 : 4.3;
    if (!Outfit && !Cut && !Accessory && Texture(TEXT("overworld/people/player")))
    {
        const int32 Tone = Custom ? Look.Value(ERiftLook::SkinTone) : Campaign.Avatar;
        const int32 Row = int32(bFemale) * 6 + Tone, Frame = Facing * 4 + Step;
        const float W = float(Pixel * (Body == 2 ? 37 : Body == 0 ? 28 : 33));
        const float H = W * 4 / 3;
        DrawWorldAtlas(TEXT("overworld/people/player"), {float(At.X) - W / 2, float(At.Y) - H + 2, W, H},
            {Frame / 16.0, Row / 12.0}, {(Frame + 1) / 16.0, (Row + 1) / 12.0});
        return;
    }
    const bool bLong = Cut ? Cut % 2 == 0 : bFemale;
    const FColor HairColors[] = {FColor(230, 174, 81), FColor(112, 69, 58), FColor(44, 41, 57), FColor(232, 188, 66),
        FColor(232, 115, 57), FColor(56, 51, 72), FColor(189, 196, 222), FColor(35, 60, 67), FColor(244, 199, 91), FColor(144, 72, 120)};
    const FColor ClothColors[] = {FColor(183, 46, 63), FColor(73, 120, 167), FColor(239, 109, 32), FColor(89, 120, 61),
        FColor(55, 54, 77), FColor(151, 49, 79), FColor(226, 72, 54), FColor(50, 143, 114), FColor(73, 82, 168), FColor(64, 94, 157)};
    const FLinearColor Skin(FRiftMarket::SkinColor(Custom ? Look.Value(ERiftLook::SkinTone) : Campaign.Avatar));
    const FLinearColor SkinShade = FMath::Lerp(Skin, FLinearColor(FColor(75, 38, 41)), 0.42f);
    const FLinearColor Hair = Cut ? FLinearColor(HairColors[(Cut - 1) / 2]) : FLinearColor(FColor(73, 51, 66));
    const FLinearColor HairShine = FMath::Lerp(Hair, Ivory, 0.36f);
    FLinearColor Cloth = Outfit ? FLinearColor(ClothColors[(Outfit - 1) / 2]) : AvatarColor();
    if (Outfit && Outfit % 2 == 0) Cloth = FMath::Lerp(Cloth, Ivory, 0.34f);
    const FLinearColor ClothShade = FMath::Lerp(Cloth, Ink, 0.61f);
    const bool bCoat = Outfit && ((Outfit - 1) / 2 == 0 || (Outfit - 1) / 2 == 4 || (Outfit - 1) / 2 == 9);
    const int32 Width = Body == 2 ? 2 : Body == 0 ? -1 : 0;
    const int32 Y = (Step % 2) - (Body == 0 ? 3 : 0) + (Body == 2 ? 2 : 0);
    const auto Dot = [&](int32 X, int32 Up, int32 W, int32 H, FLinearColor C)
    {
        if (Facing == 1) X = -X - W;
        const FFrame R{float(FMath::RoundToDouble(At.X + X * Pixel)), float(FMath::RoundToDouble(At.Y + (Up - Y) * Pixel)),
            float(W * Pixel), float(H * Pixel)};
        if (R.Y >= MapBounds().Y && R.X >= -32 && R.X < 1600) Box(R, C);
    };
    const int32 Stride = Step == 1 ? 2 : Step == 3 ? -2 : 0;
    Dot(-5, -7, 4, 7 - Stride, Ink);
    Dot(1, -7, 4, 7 + Stride, Ink);
    Dot(-5, -3 - Stride, 4, 1, ClothShade);
    Dot(1, -3 + Stride, 4, 1, ClothShade);
    Dot(-8 - Width, -14, 16 + 2 * Width, 9, Ink);
    Dot(-6 - Width, -15, 12 + 2 * Width, 8, Cloth);
    Dot(-7 - Width, -12, 2, 5, ClothShade);
    Dot(5 + Width, -12, 2, 5, ClothShade);
    Dot(-8 - Width, -8 + Stride, 2, 2, SkinShade);
    Dot(6 + Width, -8 - Stride, 2, 2, Skin);
    if (bCoat)
    {
        Dot(-6, -7, 4, 3, Cloth);
        Dot(2, -7, 4, 3, ClothShade);
    }
    Dot(-5, -8, 10, 1, ClothShade);
    if (!bBack)
    {
        Dot(-2, -13, 4, 2, Brass);
        Dot(0, -11, 1, 3, Ivory);
    }
    if (bLong)
    {
        Dot(-7, -23, 14, 9, Ink);
        Dot(-6, -24, 12, 11, Hair);
        Dot(-6, -21, 2, 10, HairShine);
        Dot(4, -22, 2, 10, Hair);
    }
    Dot(-6, -25, 12, 11, Ink);
    Dot(-4, -27, 8, 3, Hair);
    Dot(-6, -24, 12, 4, Hair);
    Dot(-4, -25, 7, 1, HairShine);
    Dot(-4, -24, 3, 1, HairShine);
    if (bBack)
    {
        Dot(-5, -20, 10, 5, Hair);
        Dot(-4, -21, 5, 1, HairShine);
    }
    else
    {
        Dot(-5, -20, 10, 5, Skin);
        Dot(-3, -15, 6, 1, SkinShade);
        Dot(bSide ? 0 : -3, -19, 2, 1, Ink);
        Dot(2, -19, 2, 1, Ink);
        if (Look.Value(ERiftLook::Mouth)) Dot(0, -17, 2, 1, SkinShade);
        if (Accessory == 1 || Accessory == 2 || Accessory == 3) Dot(-5, -20, 10, 2, Accessory == 2 ? Ice : ClothShade);
        if (Accessory == 4 || Accessory == 6 || Accessory == 9) Dot(-6, -23, 12, 2, Brass);
        if (Accessory == 5) { Dot(-6, -17, 1, 2, Brass); Dot(5, -17, 1, 2, Brass); }
    }
}

void ARiftHUD::DrawStory()
{
    const auto& Area = CurrentArea();
    const FFrame Map = MapBounds();
    const bool bModal = StoryModal();
    const double Sizes[] = {30.0, 39.0, 52.0};
    const bool Exterior = !Area.Foreground.IsEmpty();
    const double ExteriorZoom[] = {12,24,40};
    WorldScale = Exterior ? ExteriorZoom[WorldZoom] : Sizes[WorldZoom];
    const FVector2D Extent(Map.W / WorldScale, Map.H / WorldScale);
    const auto Anchor = [](double Aim, double View, double Full)
    {
        return View >= Full ? (Full - View) * 0.5 : FMath::Clamp(Aim - View * 0.5, 0.0, Full - View);
    };
    const FVector2D TopLeft(Anchor(WorldCamera.X, Extent.X, Area.Width()), Anchor(WorldCamera.Y, Extent.Y, Area.Height()));
    WorldMapStart = FVector2D(FMath::RoundToDouble(Map.X - TopLeft.X * WorldScale),
        FMath::RoundToDouble(Map.Y - TopLeft.Y * WorldScale));
    const auto Screen = [this](FVector2D At) { return WorldMapStart + At * WorldScale; };
    const FLinearColor Accent = Campaign.Chapter == FRiftCampaign::Chapters ? FColor(243, 135, 191) : Series(Campaign.Chapter);
    const auto OnScreen = [Map, this](FVector2D P)
    {
        return P.X >= -WorldScale * 1.5 && P.X <= Map.W + WorldScale * 1.5 &&
            P.Y >= Map.Y && P.Y <= Map.Y + Map.H + WorldScale * 3.8;
    };
    Box(Map, Ink);
    DrawWorldAtlas(Area.Image, {float(WorldMapStart.X), float(WorldMapStart.Y),
        float(Area.Width() * WorldScale), float(Area.Height() * WorldScale)}, {0,0}, {1,1});
    if (!bModal) Register(Map, EAction::WalkMap);

    if (WorldZoom > 0)
        for (int32 I = 0; I < Area.Lights.Num(); ++I)
        {
            const FVector2D P = Screen(Area.Lights[I]);
            if (!OnScreen(P) || P.Y < Map.Y + 41) continue;
            const float Radius = float(WorldScale * (0.90 + 0.08 * FMath::Sin(Now * 2.1 + I)));
            Picture(TEXT("glow"), {float(P.X) - Radius, float(P.Y) - Radius, 2 * Radius, 2 * Radius},
                Alpha(Campaign.Chapter == 1 ? Ice : Brass, 0.38f));
        }

    const int32 Near = NearbyWorldNode();
    const int32 Count = Campaign.Progress(Duel);
    TArray<int32> Depth;
    TArray<FVector2D, TInlineAllocator<64>> Positions;
    for (int32 I = 0; I < Area.Nodes.Num(); ++I)
    {
        const auto& Node = Area.Nodes[I];
        const FVector2D At = WorldNodePosition(Node);
        Positions.Add(At);
        if (WorldNodeVisible(Node) && OnScreen(Screen(At))) Depth.Add(I);
    }
    Depth.Add(INDEX_NONE);
    for (int32 I=0; I<Area.Foreground.Num(); ++I) Depth.Add(-2-I);
    const auto Feet = [&](int32 Id) {
        if (Id==INDEX_NONE) return Campaign.Position.Y;
        if (Id>=0) return Positions[Id].Y;
        const auto& R=Area.Foreground[-2-Id];
        return R.Y+R.W-.05;
    };
    Depth.StableSort([&Feet](int32 A, int32 B)
    {
        return Feet(A)<Feet(B);
    });
    FString NearbyLabel;
    for (const int32 Index : Depth)
    {
        if (Index < INDEX_NONE)
        {
            const auto& R = Area.Foreground[-2-Index];
            const FVector2D At=Screen({R.X,R.Y});
            DrawWorldAtlas(FPaths::GetPath(Area.Image)+TEXT("/front"),
                {float(At.X),float(At.Y),float(R.Z*WorldScale),float(R.W*WorldScale)},
                {R.X/Area.Width(),R.Y/Area.Height()},{(R.X+R.Z)/Area.Width(),(R.Y+R.W)/Area.Height()});
            continue;
        }
        const double Pixel = WorldScale / 16.0;
        if (Index == INDEX_NONE)
        {
            const FVector2D P = Screen(Campaign.Position);
            const int32 Direction = FMath::Abs(WorldFacing.X) > FMath::Abs(WorldFacing.Y) ?
                (WorldFacing.X > 0 ? 2 : 1) : WorldFacing.Y < 0 ? 3 : 0;
            const int32 Step = bMovingAvatar ? (FMath::FloorToInt(WalkClock * 2.9) % 4) : 0;
            if (Campaign.bSailing)
            {
                const double Bob = FMath::Sin(Now * 4) * 2;
                DrawSkiff(P + FVector2D(0, Bob), float(WorldScale * 1.65), Direction == 1, bMovingAvatar);
                for (int32 I = 1; I < 6; ++I)
                {
                    const FVector2D Wake = P - WorldFacing * (I * 5 + 10 + FMath::Fmod(Now * 19, 8));
                    Line(Wake - FVector2D(6 + I, 0), Wake + FVector2D(6 + I, 0), Alpha(Ice, 0.54f - I * 0.07f), 2);
                }
                DrawWorldPlayer(P + FVector2D(0, Bob - 9), Pixel * 0.69, Direction, 0);
            }
            else
            {
                Picture(TEXT("glow"), {float(P.X) - 26, float(P.Y) - 9, 52, 18}, Alpha(Ink, 0.82f));
                DrawWorldPlayer(P, Pixel, Direction, Step);
            }
            continue;
        }

        const FRiftWorldNode& Node = Area.Nodes[Index];
        const FVector2D P = Screen(Positions[Index]);
        const bool bNear = Near == Index;
        const bool bRival = Node.Kind == ERiftWorldNode::Rival;
        const bool bShop = Node.Kind == ERiftWorldNode::Shop;
        const bool bResident = Node.Kind == ERiftWorldNode::Lore;
        const float Height = float(WorldScale * (Exterior && (bRival || bShop || bResident) ? 7.35 : bRival ? 3.0 : bShop || bResident ? 2.36 : 1.8));
        const float Width = float(WorldScale * (Exterior && (bRival || bShop || bResident) ? 5.5 : bRival ? 2.25 : bShop || bResident ? 1.77 : 1.4));
        const FFrame Hit{float(P.X - Width / 2), float(P.Y - Height + 3), Width, Height + 4};
        FString Name = Node.Label;
        FLinearColor Mark = Brass;
        if (bRival)
        {
            const int32 Id = Campaign.RivalAt(Node.Id, Duel);
            Name = Duel.Cards[Id].Name;
            const bool bWon = Campaign.Victories.Contains(Duel.Cards[Id].Id);
            const bool bCastle = Campaign.Chapter == FRiftCampaign::Chapters;
            const int32 Rows = bCastle ? 1 : FRiftCampaign::Encounters;
            const int32 Row = bCastle ? 0 : Node.Id;
            const FString Art = bCastle && Id != Duel.Boss ? FString::Printf(TEXT("overworld/people/crew%02d"), Duel.Crew.Find(Id) + 1) :
                FString::Printf(TEXT("overworld/people/cast%02d"), Campaign.Chapter);
            FVector2D Facing;
            int32 Step;
            WorldNodePosition(Node, &Facing, &Step);
            const int32 Dir = (Facing.Size() > 3.1 && Node.PatrolEnd.IsNearlyZero()) ? 0 :
                FMath::Abs(Facing.X) > FMath::Abs(Facing.Y) ? (Facing.X > 0 ? 2 : 1) : Facing.Y < 0 ? 3 : 0;
            const int32 Pose = Dir * 4 + Step;
            Picture(TEXT("glow"), {float(P.X - 0.85 * WorldScale), float(P.Y - 0.21 * WorldScale),
                float(1.7 * WorldScale), float(0.45 * WorldScale)}, Alpha(Ink, 0.81f));
            const FString CharacterAtlas = TEXT("overworld/duelists/") + Duel.Cards[Id].Id;
            const bool bCharacterAtlas = Texture(CharacterAtlas) != nullptr;
            DrawWorldAtlas(bCharacterAtlas ? CharacterAtlas : Art,
                {float(P.X - Width / 2), float(P.Y - Height + 2), Width, Height},
                {Pose / 16.0, bCharacterAtlas ? 0.0 : Row / double(Rows)}, {(Pose + 1) / 16.0, bCharacterAtlas ? 1.0 : (Row + 1) / double(Rows)});
            Mark = bWon ? Mint : Ivory;
            if (bWon && WorldZoom > 0)
                Box({float(P.X + 10), float(P.Y - 5), 5, 5}, Mint);
        }
        else if (bResident)
        {
            const int32 Column = Node.Id % 10, Row = Node.Id / 10;
            Mark = Ice;
            Picture(TEXT("glow"), {float(P.X - Width * 0.39f), float(P.Y - 0.10 * WorldScale), Width * 0.78f,
                float(WorldScale * 0.35)}, Alpha(Ink, 0.72f));
            DrawWorldAtlas(TEXT("overworld/people/residents"), Hit,
                {Column / 10.0, Row / 11.0}, {(Column + 1) / 10.0, (Row + 1) / 11.0});
            if (!bModal && !bNear && P.Y > Map.Y + Height + 14 && P.Y < 861)
            {
                const FFrame Marker{float(P.X) - 10, Hit.Y - 14, 20, 12};
                Box(Marker, Alpha(Ink, 0.88f));
                Stroke(Marker, Alpha(Ice, 0.72f));
                for (int32 Dot = 0; Dot < 3; ++Dot)
                    Box({Marker.X + 5 + Dot * 4, Marker.Y + 5, 2, 2}, Ice);
            }
        }
        else if (bShop)
        {
            Name = TEXT("Rift Shop");
            Box({Hit.X - 3, float(P.Y - WorldScale * 0.17), Hit.W + 6, float(WorldScale * 0.42)}, Alpha(Ink, 0.46f));
            Ring(P + FVector2D(0, 3), Hit.W * 0.51f, WorldScale * 0.17f, Alpha(Brass, 0.46f), 2);
            DrawWorldAtlas(TEXT("overworld/people/shop"), Hit, {0, 0}, {1, 1});
        }
        else if (Node.Kind == ERiftWorldNode::Chest)
        {
            const bool bOpened = Campaign.OpenedChests.Contains(Campaign.Chapter * FRiftCampaign::ChestsPerWorld + Node.Id);
            Name = bOpened ? TEXT("Opened chest") : TEXT("Magic chest");
            const FFrame Chest{float(P.X - 12), float(P.Y - 16), 24, 17};
            Box(Chest, Ink);
            Box({Chest.X + 2, Chest.Y + (bOpened ? 7.0f : 2.0f), 20, 13 - (bOpened ? 5.0f : 0.0f)}, FColor(160, 95, 49));
            Line({P.X - 10, P.Y - 9}, {P.X + 10, P.Y - 9}, Brass, 2);
            if (!bOpened) Box({float(P.X - 2), float(P.Y - 10), 4, 6}, Ivory);
        }
        else if (Node.Kind == ERiftWorldNode::Gate)
        {
            const bool bOpen = Count == FRiftCampaign::Encounters;
            Name = bOpen ? TEXT("Open Rift Gate") : TEXT("Sealed Rift Gate");
            Mark = bOpen ? Mint : Accent;
            const double T = Now * (bReduceFlashes ? 0.6 : 1.8);
            const FVector2D Portal = P - FVector2D(0, 32);
            Box({float(P.X - 23), float(P.Y - 13), 46, 8}, FColor(49, 39, 58));
            Box({float(P.X - 18), float(P.Y - 19), 36, 8}, FColor(99, 75, 86));
            Line(P + FVector2D(-20, -14), P + FVector2D(20, -14), Alpha(Mark, 0.75f), 2);
            Ring(Portal, 17, 26, Alpha(Mark, 0.84f), 3, 0.86f, T);
            Ring(Portal, 12, 20, Alpha(Ice, 0.59f), 2, 0.68f, -T);
            Picture(TEXT("glow"), {float(P.X) - 34, float(P.Y) - 65, 68, 61}, Alpha(Mark, 0.48f));
        }
        else if (Node.Kind == ERiftWorldNode::Door || Node.Kind == ERiftWorldNode::Exit)
        {
            Line(P - FVector2D(6, 6), P + FVector2D(0, -2), Brass, 2);
            Line(P + FVector2D(0, -2), P + FVector2D(6, -6), Brass, 2);
        }
        else if (Node.Kind == ERiftWorldNode::Dock)
        {
            Mark = Ice;
            if (!Campaign.bSailing)
            {
                const FVector2D Tie = P + FVector2D(Node.Side * WorldScale * 0.76, 7);
                DrawSkiff(Tie, float(WorldScale * 1.34), Node.Side < 0, false);
            }
        }
        else if (Node.Kind == ERiftWorldNode::Signal)
        {
            Box({float(P.X - 10), float(P.Y - 27), 20, 27}, Ink);
            Box({float(P.X - 7), float(P.Y - 23), 14, 12}, Alpha(Mint, 0.73f));
            Line({P.X - 5, P.Y - 30}, {P.X - 10, P.Y - 43}, Ink, 2);
            Line({P.X + 5, P.Y - 30}, {P.X + 10, P.Y - 43}, Ink, 2);
        }
        else if (Node.Kind == ERiftWorldNode::Lift || Node.Kind == ERiftWorldNode::Console)
        {
            if (Node.Kind == ERiftWorldNode::Console && Node.Id == 2)
                Box({float(P.X - 12), float(P.Y - 18), 24, 18}, FColor(146, 74, 215));
            Mark = Node.Kind == ERiftWorldNode::Lift && !Campaign.FloorCleared(Duel) ? Brass : Mint;
            Box({float(P.X - 10), float(P.Y - 13), 20, 13}, Ink);
            Line(P - FVector2D(5, 7), P - FVector2D(-5, 7), Mark, 2);
        }
        if (Node.Kind == ERiftWorldNode::Door || Node.Kind == ERiftWorldNode::Gate || Node.Kind == ERiftWorldNode::Exit || Node.Kind == ERiftWorldNode::Lift)
        {
            const float Phase = float(Now * 2.4 + Node.Id);
            const float X = float(P.X), Y = float(P.Y) - 44 + 3 * FMath::Sin(Phase);
            const float W = 2 + 13 * FMath::Abs(FMath::Cos(Phase));
            Picture(TEXT("glow"), {X-26,Y-26,52,52}, Alpha(Brass,0.68f));
            Box({X-W/2,Y-11,W,22}, Ink);
            Stroke({X-W/2,Y-11,W,22}, Brass, 2);
            Line({X-W*.3f,Y},{X,Y-5},Ice,1);
            Line({X,Y-5},{X+W*.3f,Y},Ice,1);
            Line({X+W*.3f,Y},{X,Y+5},Ice,1);
            Line({X,Y+5},{X-W*.3f,Y},Ice,1);

        }
        if (!bModal && P.Y >= Map.Y && P.Y <= 900)
        {
            const float Top = FMath::Max(Hit.Y, Map.Y);
            Register({Hit.X, Top, Hit.W, FMath::Min(Hit.Y + Hit.H, 900.f) - Top}, EAction::MapNode, Index);
        }
        const FVector2D Player = Screen(Campaign.Position);
        if (!bModal && !bNear && Hit.Has(Mouse) && (bShop || bResident || Node.Kind == ERiftWorldNode::Door || FVector2D::Distance(P, Player) > 105) && P.Y > 178 &&
            !(P.X > 1210 && P.Y > 674))
        {
            const float W = FMath::Clamp(TextWidth(Name, 16) + 30, 108.0f, 350.0f);
            const FFrame Nameplate{FMath::Clamp(float(P.X) - W / 2, 14.0f, 1586 - W),
                FMath::Max(Map.Y + 4, Hit.Y - 26), W, 27};
            Box(Nameplate, Alpha(Ink, 0.94f));
            Box({Nameplate.X + 5, Nameplate.Y + 7, 2, 13}, Mark);
            Fit(Name, {Nameplate.X + 12, Nameplate.Y + 3, W - 21, 21}, 16, Mark, 1);
        }
        if (bNear)
        {
            NearbyLabel = Node.Kind == ERiftWorldNode::Dock ? Campaign.bSailing ? TEXT("Disembark") : TEXT("Board Skiff") : Name;
            if (Node.Kind == ERiftWorldNode::Lore) NearbyLabel = TEXT("Talk to ") + Name;
            if (bShop) NearbyLabel = TEXT("Enter Rift Shop");
            Ring(P, 17, 6, Alpha(Mark, 0.80f), 2);
        }
    }

    if (!bModal && WorldZoom == 0)
        for (const auto& LabelAt : Area.Labels)
        {
            const FVector2D P = Screen(LabelAt.At);
            if (!OnScreen(P) || P.X < 120 || P.X > 1480 || P.Y < 148 || P.Y > 692 ||
                FVector2D::Distance(LabelAt.At, Campaign.Position) < 2.5) continue;
            Label(LabelAt.Text, P.X, P.Y, 13, Alpha(Ivory, 0.80f), 1, true);
        }

    const float Fog = Campaign.WorldRoom == 2 ? 0.22f : Campaign.Chapter == 7 || Campaign.Chapter == 8 ? 0.17f : 0.085f;
    Picture(TEXT("fade"), {0, 715, 1600, 185}, Alpha(Ink, Fog + 0.22f));
    Box({0, Map.Y, 1600, 814}, Alpha(Campaign.WorldRoom == 2 ? FLinearColor(FColor(63, 45, 100)) : Ink, Fog));
    if (!bModal && !bReduceFlashes)
        for (int32 I = 0; I < 20; ++I)
        {
            const float X = float(FMath::Fmod(I * 203.0 + Now * (8 + I % 4), 1600.0));
            const float Y = float(110 + FMath::Fmod(I * 85.0 + Now * (4 + I % 4), 770.0));
            Box({X, Y, I % 5 == 0 ? 2.5f : 1.5f, I % 5 == 0 ? 2.5f : 1.5f}, Alpha(Brass, 0.18f + 0.1f * FMath::Sin(float(Now + I))));
        }

    Box({0, 0, 1600, Map.Y}, Ink);
    Box({0, Map.Y - 1, 1600, 1}, Alpha(Accent, 0.79f));
    Box({30, 18, 3, 50}, Accent);
    Fit(Area.Name, {48, 10, 486, 41}, 32, Ivory);
    const FString Detail = Campaign.WorldRoom == 0 ? Campaign.Chapter < FRiftCampaign::Chapters ?
        FString::Printf(TEXT("CHAPTER %02d  /  %s"), Campaign.Chapter + 1, *SeriesName(Campaign.Chapter)) :
        (Campaign.bFinished ? TEXT("RIFT RESTORED") : TEXT("FINALE")) : FString(Campaign.Place());
    Label(Detail, 49, 54, 13, Accent);
    Label(Campaign.Chapter < FRiftCampaign::Chapters ? FString::Printf(TEXT("%d / 25 witnesses"), Count) :
        Campaign.bFinished ? TEXT("JumpVerse safe") : Campaign.CastleFloor > 0 ? FString::Printf(TEXT("Elevator  /  B%02d"), Campaign.CastleFloor) :
        Campaign.bSawCredits ? TEXT("Find the elevator") : FString::Printf(TEXT("%d / 12 crew"), FMath::Min(12, Count + int32(Campaign.Victories.Contains(TEXT("crew-lp"))) + int32(Campaign.Victories.Contains(TEXT("crew-scooby"))))), 705, 21, 20, Ivory, 1);
    Box({565, 58, 280, 4}, Alpha(Ivory, 0.25f));
    const int32 ExtraCrew = int32(Campaign.Victories.Contains(TEXT("crew-lp"))) +
        int32(Campaign.Victories.Contains(TEXT("crew-scooby")));
    const float Progress = Campaign.Chapter < FRiftCampaign::Chapters ? Count / 25.0f :
        Campaign.bSawCredits ? Count / 21.0f : (Count + ExtraCrew) / 12.0f;
    Box({565, 58, 280.0f * FMath::Clamp(Progress, 0.0f, 1.0f), 4}, Accent);
    Button({890, 22, 141, 41}, WorldZoom == 0 ? TEXT("Zoom  1/3") : WorldZoom == 1 ? TEXT("Zoom  2/3") : TEXT("Zoom  3/3"),
        EAction::StoryZoom, 0, !bModal);
    Button({1043, 22, 143, 41}, TEXT("Story Deck"), EAction::StoryDeck, 0, !bModal);
    Button({1198, 22, 169, 41}, Campaign.Chapter > 0 ? TEXT("Previous World") : TEXT("Chapter Brief"),
        Campaign.Chapter > 0 ? EAction::PreviousWorld : EAction::ChapterBrief, 0, !bModal);
    Button({1379, 22, 185, 41}, TEXT("Main Menu"), EAction::Home, 0, !bModal);

    if (!bModal)
    {
        const FFrame Mini{1344, 710, 230, 164};
        Box({Mini.X - 4, Mini.Y - 4, Mini.W + 8, Mini.H + 8}, Alpha(Ink, 0.97f));
        DrawWorldAtlas(Area.Image, Mini, {0,0}, {1,1});
        Box(Mini, Alpha(Ink, 0.18f));
        Stroke(Mini, Alpha(Accent, 0.90f));
        const FVector2D P(Mini.X + Mini.W * Campaign.Position.X / Area.Width(), Mini.Y + Mini.H * Campaign.Position.Y / Area.Height());
        for (const auto& Node : Area.Nodes)
            if (Node.Kind == ERiftWorldNode::Shop || Node.Kind == ERiftWorldNode::Door)
            {
                const float X = float(Mini.X + Mini.W * Node.At.X / Area.Width());
                const float Y = float(Mini.Y + Mini.H * Node.At.Y / Area.Height());
                const FLinearColor Color = Node.Kind == ERiftWorldNode::Shop ? Brass : Ice;
                Box({X - 3, Y - 3, 6, 6}, Ink);
                Box({X - 2, Y - 2, 4, 4}, Color);
            }
        Box({float(P.X - 3), float(P.Y - 3), 6, 6}, Ivory);
        if (!NearbyLabel.IsEmpty() || Now < HintUntil)
        {
            const FString Prompt = Now < HintUntil ? Hint : (bUsingGamepad ? (Pad.bPlayStation ? TEXT("Cross  /  ") : TEXT("A  /  ")) : TEXT("E  /  ")) + NearbyLabel;
            const float W = FMath::Clamp(TextWidth(Prompt, 19) + 44, 200.0f, 1000.0f);
            Box({800 - W / 2, 819, W, 46}, Alpha(Ink, 0.96f));
            Stroke({800 - W / 2, 819, W, 46}, Alpha(Accent, 0.68f));
            Fit(Prompt, {814 - W / 2, 826, W - 28, 30}, 19, Ivory, 1);
        }
        if (Campaign.bSailing)
            Label(TEXT("SAILING"), 33, 846, 17, Ice, 0, true);
    }
    const float Fade = FMath::Clamp(1.0f - float(Now - AreaChangedAt) / 0.36f, 0.0f, 1.0f);
    if (Fade > 0 && !bReduceFlashes && !bModal) Box(Map, Alpha(Ink, Fade * 0.80f));
    if (bModal) DrawStoryDialogue();

    if (Campaign.WorldRoom == 0)
    {
        const FRiftWorldNode* Home = Area.Nodes.FindByPredicate([](const FRiftWorldNode& Node)
        {
            return Node.Kind == ERiftWorldNode::Door && Node.Label == TEXT("Your Home");
        });
        if (Home)
        {
            const FVector2D Door = Screen(Home->At);
            const float Bob = bReduceFlashes ? 0.f : 3.f * FMath::Sin(float(Now * 2.4));
            const float X = FMath::Clamp(float(Door.X), 48.f, 1552.f);
            float Bottom = bModal ? 550.f : 778.f;
            if (!bModal && X > 1300.f) Bottom = 664.f;
            const float Y = FMath::Clamp(float(Door.Y) - 75.f + Bob, Map.Y + 46.f, Bottom);
            const FVector2D Center(X, Y);
            const FVector2D Dir = (Door - Center).GetSafeNormal();
            const FVector2D Side(-Dir.Y, Dir.X);
            const FVector2D Tip = Center + Dir * 46;
            Line(Tip - Dir * 10 + Side * 6, Tip, Ink, 8);
            Line(Tip, Tip - Dir * 10 - Side * 6, Ink, 8);
            Line(Tip - Dir * 10 + Side * 6, Tip, Brass, 4);
            Line(Tip, Tip - Dir * 10 - Side * 6, Brass, 4);
            Box({X-31,Y-30,62,60}, Ink);
            Stroke({X-31,Y-30,62,60}, Brass, 3);
            Box({X-17,Y-4,34,23}, Brass);
            Box({X-5,Y+6,10,13}, Ink);
            Line({X-24,Y},{X,Y-21}, Ivory, 6);
            Line({X,Y-21},{X+24,Y}, Ivory, 6);
            Box({X+12,Y-19,6,10}, Ivory);
        }
    }
}

void ARiftHUD::DrawStoryDialogue()
{
    Hits.Reset();
    Box({0, 86, 1600, 814}, Alpha(Ink, 0.40f));
    const FRiftStoryLine* LineData = StoryLines.IsValidIndex(StoryLine) ? &StoryLines[StoryLine] : nullptr;
    const int32 SpeakerCard = LineData ? LineData->Card : DialogRival;
    const bool bLine = LineData != nullptr, bPlayer = bLine && LineData->bPlayer;
    const bool bResident = bLine && LineData->LoreNpc != INDEX_NONE;
    const bool bPortrait = bPlayer || bResident || Duel.Cards.IsValidIndex(SpeakerCard);
    const bool bDuo = bPortrait && !bPlayer && !bResident && (Duel.Cards[SpeakerCard].Id == TEXT("crew-05") ||
        Duel.Cards[SpeakerCard].Id == TEXT("crew-07") || Duel.Cards[SpeakerCard].Id == TEXT("crew-20"));
    const float PanelLeft = bDuo ? 582.f : bPortrait ? 444.f : 206.f;
    const FFrame Panel{PanelLeft, 604, (bPortrait ? 1462.f : 1394.f) - PanelLeft, 213};

    if (bPortrait)
    {
        const float Entrance = bReduceFlashes || bAvatarReview ? 1.f :
            FMath::SmoothStep(0.f, 1.f, FMath::Clamp(float(Now - StoryLineAt) / 0.22f, 0.f, 1.f));
        const FFrame Portrait{-146 + 10 * (1 - Entrance), 208 + 34 * (1 - Entrance),
            (bDuo ? 900.f : 750.f) - 20 * (1 - Entrance),
            780 - 34 * (1 - Entrance)};
        if (bPlayer)
        {
            const FRiftMarket Look = Campaign.Market.bCustomLook ? Campaign.Market : FRiftMarket::Preset(Campaign.Avatar);
            DrawPlayerModel({Portrait.X + 9, Portrait.Y + 5, Portrait.W, Portrait.H}, Look, true);
            DrawPlayerModel(Portrait, Look);
        }
        else if (bResident)
        {
            const FString PortraitKey = FString::Printf(TEXT("overworld/people/lore%03d"), LineData->LoreNpc);
            if (const UTexture2D* Tex = Texture(PortraitKey))
            {
                const float Aspect = float(Tex->GetSizeX()) / FMath::Max(1, Tex->GetSizeY());
                const float H = 780.f * (0.94f + 0.06f * Entrance);
                const float W = H * Aspect;
                const FFrame Bust{Portrait.X + (Portrait.W - W) * 0.5f, Portrait.Y, W, H};
                Picture(PortraitKey, {Bust.X + 9, Bust.Y + 5, Bust.W, Bust.H}, FLinearColor(0, 0, 0, 0.78), false, false, WaistFraction(PortraitKey));
                Picture(PortraitKey, Bust, FLinearColor::White, false, false, WaistFraction(PortraitKey));
            }
        }
        else
        {
            const FString Key = TEXT("dialogue/") + (SpeakerCard == Duel.Boss ? FString(TEXT("rvs")) : Duel.Cards[SpeakerCard].Id);
            if (const UTexture2D* Tex = Texture(Key))
            {
                const float Aspect = float(Tex->GetSizeX()) / FMath::Max(1, Tex->GetSizeY());
                const float W = Portrait.H * Aspect;
                const float H = W / Aspect;
                const FFrame Bust{Portrait.X + (Portrait.W - W) * 0.5f, Portrait.Y + Portrait.H - H, W, H};
                Picture(Key, {Bust.X + 9, Bust.Y + 5, Bust.W, Bust.H}, FLinearColor(0, 0, 0, 0.78), false, false, WaistFraction(Key));
                Picture(Key, Bust, FLinearColor::White, false, false, WaistFraction(Key));
            }
            else
                DrawCardArt(SpeakerCard, {116, 413, 310, 425});
        }
        Box({0, 843, 1600, 57}, Alpha(Ink, 0.84f));
    }
    const FLinearColor Accent = bPlayer || bResident ? Ice : Brass;
    const float Edge = Panel.X + Panel.W;
    Box({Panel.X + 11, Panel.Y + 10, Panel.W, Panel.H}, Alpha(FLinearColor::Black, 0.82f));
    Box(Panel, Alpha(Ink, 0.97f));
    Line({Panel.X, Panel.Y}, {Edge, Panel.Y}, Accent, 3);
    Line({Panel.X, Panel.Y}, {Panel.X, Panel.Y + Panel.H}, Alpha(Accent, 0.75f), 2);
    Line({Panel.X, Panel.Y + Panel.H}, {Edge, Panel.Y + Panel.H}, Alpha(Accent, 0.54f), 1);
    Line({Edge, Panel.Y}, {Edge, Panel.Y + Panel.H}, Alpha(Accent, 0.54f), 1);
    const float Left = Panel.X + 31;
    if (LineData)
    {
        const float NameW = FMath::Clamp(TextWidth(LineData->Speaker, 25) + 58, 146.f, 495.f);
        Box({Left - 8, 567, NameW + 5, 41}, FLinearColor::Black);
        Ribbon({Left - 9, 584}, {Left + NameW + 8, 584}, 18, 18, Accent);
        Box({Left - 10, 566, NameW + 4, 36}, Accent);
        Fit(LineData->Speaker, {Left + 5, 570, NameW - 24, 27}, 24, Ink);
        Paragraph(LineData->Text, {Left, 628, Panel.W - 64, 121}, 22, Ivory);
    }
    else if (DialogChest != INDEX_NONE)
    {
        const bool bOpened = Campaign.OpenedChests.Contains(Campaign.Chapter * FRiftCampaign::ChestsPerWorld + DialogChest);
        Label(bOpened ? TEXT("Cards Collected") : TEXT("Magic Chest"), Left, 627, 27, Brass);
        const int32 Card = 250 + Campaign.Chapter * 15 + DialogChest * 2;
        Paragraph(Duel.Cards[Card].Name + TEXT("  /  ") + Duel.Cards[Card + 1].Name, {Left, 674, 890, 65}, 20, Ivory);
        if (!bOpened) Button({Edge - 285, 765, 251, 38}, TEXT("Open Chest"), EAction::OpenChest, 0, true, true);
    }
    Button({Left, 765, 148, 38}, TEXT("Close"), EAction::StoryBack);
    if (StoryLines.IsValidIndex(StoryLine + 1))
        Button({Edge - 285, 765, 251, 38}, TEXT("Continue"), EAction::DialogueNext, 0, true, true);
    else if (bResident)
    {
        const int32 Npc = LineData->LoreNpc;
        const FString Id = FString::Printf(TEXT("resident-%03d"),Npc);
        const bool Owned = Campaign.Market.CharacterModels.Contains(Id);
        Button({Left+160,765,143,38},TEXT("More lore"),EAction::MoreLore);
        Button({Left+315,765,250,38},Owned ? TEXT("Equip avatar") : TEXT("Avatar  /  1,000 credits"),EAction::ResidentAvatar,0,
            Campaign.Market.EquippedCharacterModel!=Id && (Owned || Campaign.Market.Credits>=FRiftMarket::ResidentAvatarPrice));
        Button({Edge-225,765,195,38},TEXT("Battle"),EAction::ResidentBattle);
    }
    else if (DialogRival != INDEX_NONE)
        Button({Edge - 285, 765, 251, 38}, Campaign.Victories.Contains(Duel.Cards[DialogRival].Id) ? TEXT("Rematch") : TEXT("Accept Duel"),
            EAction::Challenge, 0, true, true);
    else if (bPortalBrief)
        Button({Edge - 285, 765, 251, 38}, TEXT("Teleport"), EAction::NextWorld, 0, true, true);
    else if (bLine)
        Button({Edge - 285, 765, 251, 38}, TEXT("Continue"), EAction::DialogueNext, 0, true, true);
}

void ARiftHUD::UpdateWorldReview()
{
    if (Now < ReviewAt) return;
    const FString Dir = FPaths::ConvertRelativePathToFull(LastScreenRequest);
    IFileManager::Get().MakeDirectory(*Dir, true);
    const auto Shot = [this,&Dir](const TCHAR* Name, EView Expected, bool bState=true)
    {
        CaptureReview(Dir / Name, Expected, bState);
    };
    const auto Find = [this](ERiftWorldNode Kind, int32 Id)
    {
        return CurrentArea().Nodes.IndexOfByPredicate([=](const FRiftWorldNode& Node) { return Node.Kind == Kind && Node.Id == Id; });
    };
    const auto Settle = [this](FVector2D At, int32 Zoom)
    {
        Campaign.Position = At;
        WorldZoom = Zoom;
        ResetWorldCamera();
        AreaChangedAt = -100;
    };
    ReviewAt = Now + 0.37;
    bool bPass = true;
    if (FParse::Param(FCommandLine::Get(),TEXT("RiftMapAudit")))
    {
        if (ReviewStep++ == 0)
        {
            int32 Doors=0;
            for (int32 World=0; World<Overworld.Chapters.Num(); ++World)
            {
                Campaign.New(); Campaign.Chapter=World; Campaign.CastleFloor=0;
                ReturnStory();
                const auto& Town=CurrentArea();
                for (int32 I=0;I<Town.Nodes.Num();++I)
                {
                    if (Town.Nodes[I].Kind!=ERiftWorldNode::Door) continue;
                    if (!(!Town.Path(Town.Spawn(),Town.Nodes[I].At,false).IsEmpty())) { bPass=false; UE_LOG(LogTemp,Error,TEXT("RIFT_MAP_FAIL world=%d check=9"),World); }
                    UseWorldNode(I);
                    const int32 Inner=CurrentArea().Nodes.IndexOfByPredicate([](const auto& N){return N.Kind==ERiftWorldNode::Door;});
                    if (Inner!=INDEX_NONE)
                    {
                        UseWorldNode(Inner);
                        const int32 Out=Find(ERiftWorldNode::Exit,0);
                        if (Out==INDEX_NONE) {bPass=false;break;}
                        UseWorldNode(Out);
                    }
                    const int32 Out=Find(ERiftWorldNode::Exit,0);
                    if (Out==INDEX_NONE) {bPass=false;break;}
                    UseWorldNode(Out);
                    if (!(Campaign.WorldRoom==0 && Campaign.Position.Equals(Town.Nodes[I].At,.01))) { bPass=false; UE_LOG(LogTemp,Error,TEXT("RIFT_MAP_FAIL world=%d check=22"),World); }
                    ++Doors;
                }
                const int32 Npc=World*10;
                TalkLore(Npc);
                const FString First=StoryLines[0].Text;
                TalkLore(Npc);
                if (!(First!=StoryLines[0].Text)) { bPass=false; UE_LOG(LogTemp,Error,TEXT("RIFT_MAP_FAIL world=%d check=29"),World); }
                Campaign.Market.Credits=1000;
                EquipResident(Npc);
                EquipResident(Npc);
                if (!(Campaign.Market.Credits==0 && Campaign.Market.EquippedCharacterModel==FString::Printf(TEXT("resident-%03d"),Npc))) { bPass=false; UE_LOG(LogTemp,Error,TEXT("RIFT_MAP_FAIL world=%d check=33"),World); }
                StartEncounter(World<10 ? World*25 : Duel.Crew[0],false,Npc);
                const auto& Seat=Duel.Seats[1];
                if (!(Seat.Hand.Num()+Seat.Deck.Num()==30 && RivalName()==Overworld.Lore[Npc].Name)) { bPass=false; UE_LOG(LogTemp,Error,TEXT("RIFT_MAP_FAIL world=%d check=36"),World); }
                for (int32 Card:Seat.Deck) if (!(Duel.Cards[Card].Series==World)) { bPass=false; UE_LOG(LogTemp,Error,TEXT("RIFT_MAP_FAIL world=%d check=37"),World); }
                ReturnStory();
            }
            UE_LOG(LogTemp,Display,TEXT("RIFT_MAP_AUDIT %s worlds=%d doors=%d"),bPass ? TEXT("PASS") : TEXT("FAIL"),Overworld.Chapters.Num(),Doors);
            if (!bPass) { FPlatformMisc::RequestExitWithStatus(false,1);return; }
            Campaign.New();Campaign.Chapter=0; ReturnStory(); CloseStoryDialogue();
            const auto& Town=CurrentArea();
            const int32 Door=Town.Nodes.IndexOfByPredicate([](const auto& N){return N.Kind==ERiftWorldNode::Door && N.Target==4;});
            Settle(Town.Nodes[Door].At,2);
            return;
        }
        if (ReviewStep==2) {Shot(TEXT("doorway-scale.png"), EView::Story, Campaign.WorldRoom==0 && !StoryModal());return;}
        if (ReviewStep==3) {WorldZoom=0;return;}
        if (ReviewStep==4) {Shot(TEXT("doorway-wide.png"), EView::Story, Campaign.WorldRoom==0 && WorldZoom==0);return;}
        FPlatformMisc::RequestExitWithStatus(false,0);return;
    }
    switch (ReviewStep++)
    {
        case 0:
            Campaign = FRiftCampaign{};
            Campaign.New();
            Campaign.Chapter = WorldReviewChapter;
            Campaign.Market.Equip(ERiftLook::Gender, 1);
            Campaign.Market.Equip(ERiftLook::Body, 2);
            Campaign.Market.Wardrobe.Add(Campaign.Market.WardrobeKey(ERiftLook::Outfit, 1));
            Campaign.Market.Equip(ERiftLook::Outfit, 1);
            ReturnStory();
            WorldZoom = 0;
            break;
        case 1: Shot(TEXT("01-town-overview.png"), EView::Story, Campaign.WorldRoom==0 && WorldZoom==0); break;
        case 2:
        {
            const int32 Door = Find(ERiftWorldNode::Door, 1);
            const auto Point = CurrentArea().Nodes.IsValidIndex(Door) ? CurrentArea().Nodes[Door].At :
                CurrentArea().Spawn() - FVector2D(0, 7);
            Settle(Point + FVector2D(0, 1), 2);
            MoveOnMap(Point + FVector2D(-4, 1));
            break;
        }
        case 3: Shot(TEXT("02-street-close.png"), EView::Story, Campaign.WorldRoom==0); break;
        case 4:
            if (WorldReviewChapter == 10)
            {
                for (int32 I = 0; I < 10; ++I) Campaign.Victories.Add(Duel.Cards[Duel.Crew[I]].Id);
                Campaign.Victories.Add(TEXT("crew-lp"));
                Campaign.Victories.Add(TEXT("crew-scooby"));
                const int32 Master = Find(ERiftWorldNode::Rival, 10);
                Settle(CurrentArea().Nodes[Master].At + FVector2D(0, 1.0), 2);
                BeginRival(Duel.Boss);
                ++StoryLine;
                ReviewStep = 17;
                break;
            }
            if (const int32 Hall = Find(ERiftWorldNode::Door, 1); Hall != INDEX_NONE) UseWorldNode(Hall);
            bPass = Campaign.WorldRoom == 1;
            WorldZoom = 1;
            break;
        case 5: Shot(TEXT("03-interior.png"), EView::Story, Campaign.WorldRoom==1); break;
        case 6:
            if (const int32 Exit = Find(ERiftWorldNode::Exit, 0); Exit != INDEX_NONE) UseWorldNode(Exit);
            if (const int32 Cave = Find(ERiftWorldNode::Door, 2); Cave != INDEX_NONE) UseWorldNode(Cave);
            bPass = Campaign.WorldRoom == 2;
            Settle({19.5, 14.5}, 1);
            break;
        case 7: Shot(TEXT("04-cavern.png"), EView::Story, Campaign.WorldRoom==2); break;
        case 8:
            if (const int32 Exit = Find(ERiftWorldNode::Exit, 0); Exit != INDEX_NONE) UseWorldNode(Exit);
            if (const int32 Dock = Find(ERiftWorldNode::Dock, 0); Dock != INDEX_NONE)
                Settle(CurrentArea().Nodes[Dock].At, 1);
            else Settle({30.5, 10.5}, 1);
            bPass = Campaign.WorldRoom == 0;
            break;
        case 9: Shot(TEXT("05-waterfront-or-ridge.png"), EView::Story, Campaign.WorldRoom==0); break;
        case 10:
            if (const int32 Dock = Find(ERiftWorldNode::Dock, 0); Dock != INDEX_NONE)
            {
                UseWorldNode(Dock);
                bPass = Campaign.bSailing;
                const int32 Other = Find(ERiftWorldNode::Dock, 1);
                FVector2D Goal = CurrentArea().Nodes[Other].At;
                for (int32 Offset = 1; Offset <= 4; ++Offset)
                    if (FVector2D Candidate = Goal - FVector2D(Offset, 0); CurrentArea().Fits(Candidate, true))
                    {
                        Goal = Candidate;
                        break;
                    }
                bPass &= !CurrentArea().Path(Campaign.Position, Goal, true).IsEmpty();
                if (bPass) MoveOnMap(Goal);
            }
            ReviewAt = Now + 0.70;
            break;
        case 11:
            if (Campaign.bSailing) Shot(TEXT("06-underway.png"), EView::Story, Campaign.bSailing);
            break;
        case 12:
            if (Campaign.bSailing)
            {
                const auto& Dock = CurrentArea().Nodes[Find(ERiftWorldNode::Dock, 1)];
                bPass &= UseDock(Dock) && CurrentArea().Fits(Campaign.Position, false);
                Settle(Campaign.Position + FVector2D(2, 4), 2);
            }
            else Settle({48.5, 31.5}, 2);
            break;
        case 13: Shot(TEXT("07-far-side.png"), EView::Story, !Campaign.bSailing); break;
        case 14:
        {
            const int32 RivalNode = Find(ERiftWorldNode::Rival, 0);
            if (RivalNode != INDEX_NONE)
            {
                const auto& Node = CurrentArea().Nodes[RivalNode];
                Settle(Node.At + FVector2D(0.8, 1), 2);
                BeginRival(Campaign.RivalAt(0, Duel));
            }
            bPass &= !StoryLines.IsEmpty();
            break;
        }
        case 15: Shot(TEXT("08-voiced-dialogue.png"), EView::Story, StoryLines.IsValidIndex(StoryLine)); break;
        case 16:
            CloseStoryDialogue();
            if (const int32 Gate = Find(ERiftWorldNode::Gate, 0); Gate != INDEX_NONE)
            {
                Settle(CurrentArea().Nodes[Gate].At, 1);
                UseWorldNode(Gate);
                bPass &= !bPortalBrief;
                for (int32 I = 0; I < 25; ++I) Campaign.Victories.Add(Duel.Cards[Campaign.RivalAt(I, Duel)].Id);
                UseWorldNode(Gate);
                bPass &= bPortalBrief && !StoryLines.IsEmpty();
            }
            else
            {
                BeginRival(Duel.Boss);
                bPass &= StoryLines.Num() == 4;
                ++StoryLine;
                PlayStoryLine();
            }
            break;
        case 17: Shot(TEXT("09-reveal-or-gate.png"), EView::Story, StoryLines.IsValidIndex(StoryLine)); break;
        case 18:
            if (WorldReviewChapter == 10)
            {
                CloseStoryDialogue();
                StartEncounter(Duel.Boss);
                FxAt = -100;
                ReviewStep = 28;
                break;
            }
            if (WorldReviewChapter != 0) { ReviewStep = 27; break; }
            CloseStoryDialogue();
            if (const int32 Home = Find(ERiftWorldNode::Door, 3); Home != INDEX_NONE) UseWorldNode(Home);
            bPass = Campaign.WorldRoom == 3;
            WorldZoom = 1;
            ReviewAt = Now + 0.53;
            break;
        case 19: Shot(TEXT("10-home.png"), EView::Story, Campaign.WorldRoom==3); break;
        case 20:
            if (const int32 Console = Find(ERiftWorldNode::Console, 0); Console != INDEX_NONE) UseWorldNode(Console);
            bPass = View == EView::Gamecast && GamecastLibrary.Num() == 40;
            ReviewAt = Now + 0.83;
            break;
        case 21: Shot(TEXT("11-gamecast-boot.png"), EView::Gamecast, !GamecastProcess.IsValid() && Now-GamecastBootAt<2.30); ReviewAt = Now + 1.6; break;
        case 22: Shot(TEXT("12-gamecast-library.png"), EView::Gamecast, !GamecastProcess.IsValid() && Now-GamecastBootAt>=2.30 && !GamecastLibrary.IsEmpty()); break;
        case 23:
            GamecastSelection = 5;
            LaunchGamecast();
            bPass = GamecastProcess.IsValid();
            ReviewAt = Now + 3.0;
            break;
        case 24:
            bPass = GamecastWindow != nullptr && FPlatformProcess::IsProcRunning(GamecastProcess);
            UE_LOG(LogTemp, Display, TEXT("RIFT_GAMECAST_REVIEW: embedded=%d library=%d"), bPass, GamecastLibrary.Num());
            break;
        case 25:
            HandleGamecast({{}, EAction::GamecastExit, 1, 0});
            bPass = !GamecastProcess.IsValid() && View == EView::Story && Campaign.WorldRoom == 3;
            break;
        case 26: Shot(TEXT("13-back-home.png"), EView::Story, Campaign.WorldRoom==3 && !GamecastProcess.IsValid()); break;
        case 27:
            if (WorldReviewChapter == 0)
            {
                HandleFront({{}, EAction::Tutorial, 0, 0});
                HandleFront({{}, EAction::TutorialPage, 3, 0});
                Shot(TEXT("14-tutorial.png"), EView::Tutorial, TutorialPage==3);
                ReviewStep = 37;
            }
            else ReviewStep = 37;
            break;
        case 28: Shot(TEXT("10-gridiron-chamber.png"), EView::Duel, Encounter==Duel.Boss); break;
        case 29: Duel.Winner = 0; break;
        case 30: ReturnStory(); bPass = View == EView::Credits; break;
        case 31: CreditsAt = Now - 3; Shot(TEXT("11-apparent-credits.png"), EView::Credits, !bTrueCredits && Now-CreditsAt<7.8); break;
        case 32: CreditsAt = Now - 8; Shot(TEXT("12-intercept.png"), EView::Credits, !bTrueCredits && Now-CreditsAt>=7.8); break;
        case 33:
            FinishCredits();
            UseWorldNode(Find(ERiftWorldNode::Lift, 0));
            bPass = Campaign.CastleFloor == 1 && !Campaign.FloorCleared(Duel);
            for (int32 I = 1; I <= 10; ++I)
            {
                Campaign.Victories.Add(Duel.Cards[Campaign.CastleRival(Duel)].Id);
                UseWorldNode(Find(ERiftWorldNode::Lift, 0));
                bPass &= Campaign.CastleFloor == I + 1;
            }
            ReviewAt = Now + 0.55;
            break;
        case 34:
            BeginRival(Campaign.CastleRival(Duel));
            bPass = DialogRival == Duel.Crew[20];
            Shot(TEXT("13-bungusly.png"), EView::Story, bPass && DialogRival==Duel.Crew[20]);
            break;
        case 35: ReviewStep = 37; break;
        default:
            UE_LOG(LogTemp, Display, TEXT("RIFT_WORLD_REVIEW PASS chapter=%d"), WorldReviewChapter);
            FPlatformMisc::RequestExitWithStatus(false, 0);
            return;
    }
    if (!bPass)
    {
        UE_LOG(LogTemp, Error, TEXT("RIFT_WORLD_REVIEW FAIL chapter=%d step=%d"), WorldReviewChapter, ReviewStep - 1);
        FPlatformMisc::RequestExitWithStatus(false, 1);
    }
}

void ARiftHUD::UpdatePopulationReview()
{
    if (Now < ReviewAt) return;
    ReviewAt = Now + 0.73;
    const FString Dir = FPaths::ConvertRelativePathToFull(LastScreenRequest);
    IFileManager::Get().MakeDirectory(*Dir, true);
    const auto Shot = [this,&Dir](const TCHAR* Name, EView Expected, bool bState=true)
    {
        CaptureReview(Dir / Name, Expected, bState);
    };
    const auto Find = [this](ERiftWorldNode Kind)
    {
        return CurrentArea().Nodes.IndexOfByPredicate([Kind](const FRiftWorldNode& Node) { return Node.Kind == Kind; });
    };
    const auto Focus = [this](FVector2D Position, int32 Zoom)
    {
        Campaign.Position = Position;
        ResetWorldCamera();
        WorldZoom = Zoom;
        AreaChangedAt = -100;
    };
    bool bPass = true;
    switch (ReviewStep++)
    {
        case 0:
            Campaign = FRiftCampaign{};
            Campaign.New();
            Campaign.Chapter = WorldReviewChapter;
            Campaign.Market.Credits = 2200;
            ReturnStory();
            Focus(CurrentArea().Spawn(), 0);
            Shot(TEXT("01-world-overview.png"), EView::Story, Campaign.WorldRoom==0);
            break;
        case 1:
        {
            const auto& Node = CurrentArea().Nodes[Find(ERiftWorldNode::Rival)];
            PatrolClock = 0.37;
            const FIntPoint Offsets[] = {{2, 1}, {-2, 1}, {2, 0}, {-2, 0}, {1, 2}, {-1, 2}, {0, -2}};
            FVector2D Viewpoint = CurrentArea().Spawn();
            for (const FIntPoint Offset : Offsets)
            {
                const FVector2D Candidate = Node.At + FVector2D(Offset);
                if (CurrentArea().Fits(Candidate, false) && FVector2D::Distance(Candidate, WorldNodePosition(Node)) > 1.65)
                {
                    Viewpoint = Candidate;
                    break;
                }
            }
            Focus(Viewpoint, 2);
            Shot(TEXT("02-challengers-close.png"), EView::Story, Campaign.WorldRoom==0);
            break;
        }
        case 2:
            Shot(TEXT("03-challengers-walking.png"), EView::Story, Campaign.WorldRoom==0);
            break;
        case 3:
        {
            const int32 Index = Find(ERiftWorldNode::Lore);
            const auto& Node = CurrentArea().Nodes[Index];
            FVector2D Approach = Node.At;
            const FVector2D Steps[] = {{0, 0.82}, {0.82, 0}, {-0.82, 0}, {0, -0.82}};
            for (FVector2D Step : Steps)
            {
                const FVector2D Candidate = Node.At + Step;
                if (!CurrentArea().Fits(Candidate, false)) continue;
                Campaign.Position = Candidate;
                if (NearbyWorldNode() == Index) { Approach = Candidate; break; }
            }
            Focus(Approach, 1);
            InteractAtStoryPosition();
            bPass = StoryLines.Num() == 1 && StoryLines[0].LoreNpc == Node.Id &&
                StoryLines[0].Voice == FRiftOverworld::LoreKey(Node.Id, 0);
            Shot(TEXT("04-lore-first.png"), EView::Story, bPass && StoryLines.IsValidIndex(StoryLine));
            break;
        }
        case 4:
        {
            const int32 Npc = CurrentArea().Nodes[Find(ERiftWorldNode::Lore)].Id;
            for (int32 Line = 1; Line < 10; ++Line)
            {
                TalkLore(Npc);
                bPass &= StoryLines[0].Voice == FRiftOverworld::LoreKey(Npc, Line);
            }
            bPass &= Campaign.LoreVisits.FindRef(Npc) == 10;
            TSet<FString> Played;
            for (int32 I = 0; I < 10; ++I)
            {
                TalkLore(Npc);
                Played.Add(StoryLines[0].Voice);
            }
            bPass &= Played.Num() == 10;
            Shot(TEXT("05-lore-shuffled.png"), EView::Story, bPass && StoryLines.IsValidIndex(StoryLine));
            break;
        }
        case 5:
        {
            CloseStoryDialogue();
            const auto& Shop = CurrentArea().Nodes[Find(ERiftWorldNode::Shop)];
            Focus(Shop.At + FVector2D(0, 0.8), 2);
            Shot(TEXT("06-local-shop.png"), EView::Story, !StoryModal());
            break;
        }
        case 6:
        {
            const FVector2D Entry = Campaign.Position;
            InteractAtStoryPosition();
            bPass = View == EView::Shop && ShopReturn == EView::Story;
            HandleMarket({{}, EAction::BuyPack, 0, 0});
            bPass &= Campaign.Market.Credits == 0 && LastPack.Num() == 4;
            HandleMarket({{}, EAction::ShopCelebrate, 0, 0});
            HandleMarket({{}, EAction::Close, 0, 0});
            bPass &= View == EView::Story && Campaign.Position == Entry;
            InteractAtStoryPosition();
            bPass &= View == EView::Shop;
            Shot(TEXT("07-shared-rift-shop.png"), EView::Shop, bPass && ShopReturn==EView::Story);
            break;
        }
        case 7:
            HandleMarket({{}, EAction::Close, 0, 0});
            bPass = View == EView::Story;
            Shot(TEXT("08-return-to-map.png"), EView::Story, bPass);
            break;
        case 8:
        case 9:
        case 10:
        case 11:
        {
            if (Campaign.WorldRoom != 0)
                UseWorldNode(Find(ERiftWorldNode::Exit));
            const int32 Last = Overworld.Chapters[WorldReviewChapter].Num() - FRiftCampaign::BuildingCount;
            const int32 DoorId = Last + ReviewStep - 9;
            const int32 Door = CurrentArea().Nodes.IndexOfByPredicate([DoorId](const FRiftWorldNode& Node)
            {
                return Node.Kind == ERiftWorldNode::Door && Node.Target == DoorId;
            });
            bPass = CurrentArea().Nodes.IsValidIndex(Door);
            if (bPass)
            {
                Focus(CurrentArea().Nodes[Door].At, 2);
                InteractAtStoryPosition();
                bPass = Campaign.WorldRoom != 0 && CurrentArea().Image.StartsWith(TEXT("overworld/buildings/")) &&
                    Find(ERiftWorldNode::Lore) != INDEX_NONE;
                AreaChangedAt = -100;
                WorldZoom = 1;
                Shot(*FString::Printf(TEXT("%02d-interior.png"), ReviewStep), EView::Story, bPass && Campaign.WorldRoom!=0);
            }
            break;
        }
        case 12:
        {
            const int32 Exit = Find(ERiftWorldNode::Exit);
            Focus(CurrentArea().Nodes[Exit].At, 1);
            InteractAtStoryPosition();
            bPass = Campaign.WorldRoom == 0;
            AreaChangedAt = -100;
            Shot(TEXT("13-building-exit.png"), EView::Story, bPass && Campaign.WorldRoom==0);
            break;
        }
        case 13:
        {
            const int32 Door = CurrentArea().Nodes.IndexOfByPredicate([](const FRiftWorldNode& Node)
            {
                return Node.Kind == ERiftWorldNode::Door && Node.Target > 3;
            });
            UseWorldNode(Door);
            const int32 Resident = Find(ERiftWorldNode::Lore);
            bPass = Resident != INDEX_NONE;
            if (bPass) UseWorldNode(Resident);
            AreaChangedAt = -100;
            Shot(TEXT("14-interior-dialogue.png"), EView::Story, bPass && StoryLines.IsValidIndex(StoryLine));
            break;
        }
        default:
            UE_LOG(LogTemp, Display, TEXT("RIFT_POPULATION_REVIEW PASS chapter=%d"), WorldReviewChapter);
            FPlatformMisc::RequestExitWithStatus(false, 0);
            return;
    }
    if (!bPass)
    {
        UE_LOG(LogTemp, Error, TEXT("RIFT_POPULATION_REVIEW FAIL chapter=%d step=%d"), WorldReviewChapter, ReviewStep - 1);
        FPlatformMisc::RequestExitWithStatus(false, 1);
    }
}
