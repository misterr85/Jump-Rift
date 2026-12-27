#include "RiftHUD.h"

#include "CanvasItem.h"
#include "Engine/Canvas.h"
#include "GlobalRenderResources.h"
#include "HAL/FileManager.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

namespace
{
    const FLinearColor Pearl = FColor(255, 242, 221);
    const FLinearColor Night = FColor(11, 15, 27);
    constexpr double MenuConfirmTime = 0.145;

    FLinearColor Opacity(FLinearColor Color, float Alpha)
    {
        Color.A = FMath::Clamp(Alpha, 0.0f, 1.0f);
        return Color;
    }

    struct FPlateStop
    {
        float Y;
        FLinearColor Color;
    };

    struct FPlateVertex
    {
        FVector2D Position;
        FLinearColor Color;
    };

    class FMenuPlate
    {
    public:
        FMenuPlate(UCanvas* InCanvas, FVector2D InOrigin, float InScale)
            : Canvas(InCanvas), Origin(InOrigin), Scale(InScale)
        {
            Triangles.Reserve(64);
        }

        void Surface(FBox2D Bounds, float Cut, std::initializer_list<FPlateStop> Stops)
        {
            const float Height = Bounds.GetSize().Y;
            TArray<float, TInlineAllocator<10>> Rows{0.0f, Cut / Height, 1.0f - Cut / Height, 1.0f};
            for (const FPlateStop& Stop : Stops) Rows.Add(Stop.Y);
            Rows.Sort();
            const auto Sample = [Stops](float Y)
            {
                auto A = Stops.begin();
                for (auto B = A + 1; B != Stops.end(); A = B++)
                    if (Y <= B->Y) return FMath::Lerp(A->Color, B->Color, (Y - A->Y) / (B->Y - A->Y));
                return A->Color;
            };
            for (int32 I = 1; I < Rows.Num(); ++I)
            {
                if (Rows[I] - Rows[I - 1] < 0.001f) continue;
                const float Top = Height * Rows[I - 1], Bottom = Height * Rows[I];
                const FLinearColor A = Sample(Rows[I - 1]), B = Sample(Rows[I]);
                const FPlateVertex LT{{Bounds.Min.X + FMath::Max(0.0f, Cut - Top), Bounds.Min.Y + Top}, A};
                const FPlateVertex RT{{Bounds.Max.X - FMath::Max(0.0f, Cut - Height + Top), Bounds.Min.Y + Top}, A};
                const FPlateVertex LB{{Bounds.Min.X + FMath::Max(0.0f, Cut - Bottom), Bounds.Min.Y + Bottom}, B};
                const FPlateVertex RB{{Bounds.Max.X - FMath::Max(0.0f, Cut - Height + Bottom), Bounds.Min.Y + Bottom}, B};
                Triangle(LT, RT, RB);
                Triangle(LT, RB, LB);
            }
        }

        void Reflection(FBox2D Face, float Cut, float Center, float Width, FLinearColor Light, float Alpha)
        {
            if (Alpha <= 0.003f) return;
            const float Lean = Face.GetSize().Y * 0.72f;
            const FPlateVertex TL{{Center - Width + Lean, Face.Min.Y}, Opacity(Light, 0)};
            const FPlateVertex TC{{Center + Lean, Face.Min.Y}, Opacity(Light, Alpha)};
            const FPlateVertex TR{{Center + Width + Lean, Face.Min.Y}, Opacity(Light, 0)};
            const FPlateVertex BL{{Center - Width, Face.Max.Y}, Opacity(Light, 0)};
            const FPlateVertex BC{{Center, Face.Max.Y}, Opacity(Light, Alpha * 0.4f)};
            const FPlateVertex BR{{Center + Width, Face.Max.Y}, Opacity(Light, 0)};
            ClipReflection({TL, TC, BC, BL}, Face, Cut);
            ClipReflection({TC, TR, BR, BC}, Face, Cut);
        }

        void Draw()
        {
            FCanvasTriangleItem Item(Triangles, GWhiteTexture);
            Item.BlendMode = SE_BLEND_Translucent;
            Canvas->DrawItem(Item);
        }

    private:
        UCanvas* Canvas;
        FVector2D Origin;
        float Scale;
        TArray<FCanvasUVTri> Triangles;

        void Triangle(const FPlateVertex& A, const FPlateVertex& B, const FPlateVertex& C)
        {
            FCanvasUVTri& Tri = Triangles.AddDefaulted_GetRef();
            Tri.V0_Pos = Origin + A.Position * Scale;
            Tri.V1_Pos = Origin + B.Position * Scale;
            Tri.V2_Pos = Origin + C.Position * Scale;
            Tri.V0_UV = Tri.V1_UV = Tri.V2_UV = FVector2D::ZeroVector;
            Tri.V0_Color = A.Color;
            Tri.V1_Color = B.Color;
            Tri.V2_Color = C.Color;
        }

        using FPolygon = TArray<FPlateVertex, TInlineAllocator<8>>;

        void ClipReflection(FPolygon Polygon, FBox2D Face, float Cut)
        {
            const auto Clip = [&Polygon](auto Distance)
            {
                if (Polygon.IsEmpty()) return;
                FPolygon Next;
                FPlateVertex Previous = Polygon.Last();
                double PreviousDistance = Distance(Previous.Position);
                for (const FPlateVertex& Point : Polygon)
                {
                    const double CurrentDistance = Distance(Point.Position);
                    if ((CurrentDistance >= 0.0) != (PreviousDistance >= 0.0))
                    {
                        const float Fraction = PreviousDistance / (PreviousDistance - CurrentDistance);
                        Next.Add({FMath::Lerp(Previous.Position, Point.Position, Fraction),
                                  FMath::Lerp(Previous.Color, Point.Color, Fraction)});
                    }
                    if (CurrentDistance >= 0.0) Next.Add(Point);
                    Previous = Point;
                    PreviousDistance = CurrentDistance;
                }
                Polygon = MoveTemp(Next);
            };
            Clip([&](FVector2D P) { return P.X - Face.Min.X; });
            Clip([&](FVector2D P) { return Face.Max.X - P.X; });
            Clip([&](FVector2D P) { return P.X + P.Y - Face.Min.X - Face.Min.Y - Cut; });
            Clip([&](FVector2D P) { return Face.Max.X + Face.Max.Y - Cut - P.X - P.Y; });
            for (int32 I = 2; I < Polygon.Num(); ++I) Triangle(Polygon[0], Polygon[I - 1], Polygon[I]);
        }
    };
}

uint64 ARiftHUD::MenuKey(EAction Action, int32 A) const
{
    return (uint64(View) << 48) | (uint64(Action) << 32) | uint32(A);
}

void ARiftHUD::ClickMenuButton(const FHit& Hit)
{
    if (PendingMenuClick.IsSet()) return;
    PressedMenuKey = MenuKey(Hit.Action, Hit.A);
    MenuPressedAt = Now;
    PlayFx(TEXT("confirm"), 0.72f);
    switch (Hit.Action)
    {
        case EAction::Home:
        case EAction::Story:
        case EAction::Arcade:
        case EAction::Options:
        case EAction::Exit:
        case EAction::OptionsDeck:
        case EAction::Settings:
        case EAction::Cheats:
        case EAction::Shop:
        case EAction::Wardrobe:
        case EAction::Deck:
        case EAction::StoryDeck:
        case EAction::BeginStory:
        case EAction::Challenge:
        case EAction::Launch:
        case EAction::Practice:
        case EAction::Close:
            PendingMenuClick = Hit;
            break;
        default:
            Click(Hit);
            break;
    }
}

void ARiftHUD::UpdateMenuMotion()
{
    if (MenuView == View && PendingMenuClick.IsSet() && Now - MenuPressedAt >= MenuConfirmTime)
    {
        const FHit Choice = PendingMenuClick.GetValue();
        PendingMenuClick.Reset();
        Click(Choice);
    }
    if (MenuView != View)
    {
        MenuView = View;
        MenuOpenedAt = Now;
        MenuMotion.Reset();
        PendingMenuClick.Reset();
    }
}

void ARiftHUD::DrawMenuButton(FFrame R, const FString& Value, EAction Action, int32 A, bool bEnabled, bool bPrimary)
{
    const bool bFeature = View == EView::Home || (View == EView::Options && R.W > 400);
    const uint64 Key = MenuKey(Action, A);
    FMenuMotion& Motion = MenuMotion.FindOrAdd(Key);
    const bool bOver = bEnabled && R.Has(Mouse) && (!PendingMenuClick.IsSet() || PressedMenuKey == Key);
    if (bOver && !Motion.bHovered)
    {
        Motion.HoverStarted = Now;
        if (!bUsingGamepad) PlayFx(TEXT("hover"), 0.55f);
    }
    Motion.bHovered = bOver;
    const float Delta = FMath::Clamp(float(Now - Motion.UpdatedAt), 0.0f, 0.05f);
    Motion.UpdatedAt = Now;
    Motion.Hover = FMath::Clamp(Motion.Hover + Delta * (bOver ? 8.5f : -7.0f), 0.0f, 1.0f);
    const float Hover = FMath::SmoothStep(0.0f, 1.0f, Motion.Hover);
    const float PressAge = PressedMenuKey == Key ? float(Now - MenuPressedAt) : 10.0f;
    const float Press = 1.0f - FMath::SmoothStep(0.04f, 0.23f, PressAge);
    const float Confirm = (1.0f - FMath::SmoothStep(0.02f, 0.24f, PressAge)) * (bReduceFlashes ? 0.16f : 1.0f);

    FLinearColor Accent = bPrimary ? FColor(255, 184, 91) : FColor(151, 159, 192);
    if (Action == EAction::ArcadeRival) Accent = Series(A);
    else if (Action == EAction::Arcade || Action == EAction::Settings) Accent = FColor(107, 225, 249);
    else if (Action == EAction::Options || Action == EAction::Cheats) Accent = FColor(198, 145, 255);
    else if (Action == EAction::Shop || Action == EAction::Wardrobe) Accent = FColor(250, 184, 103);
    else if (Action == EAction::Exit) Accent = FColor(153, 155, 178);

    const float Stagger = bFeature ? FMath::Clamp((R.Y - (View == EView::Home ? 406.0f : 227.0f)) * 0.00062f, 0.0f, 0.15f) : 0.0f;
    const float Arrival = bFeature ? FMath::SmoothStep(0.0f, 0.27f, float(Now - MenuOpenedAt) - Stagger) : 1.0f;
    const float Op = (bEnabled ? 1.0f : 0.46f) * FMath::Lerp(0.45f, 1.0f, Arrival);
    const float Lift = bFeature ? 3.8f : 2.0f;
    const float Shrink = Press * (bFeature ? 5.0f : 2.5f);
    const float W = R.W + (bFeature ? 8.0f : 2.0f) * Hover - Shrink;
    const float H = R.H - Shrink * 0.52f;
    const float X = R.X + (R.W - W) * 0.5f - (1.0f - Arrival) * 24.0f;
    const float Y = R.Y + (R.H - H) * 0.5f - Hover * Lift + Press * 3.5f + (1.0f - Arrival) * 8.0f;
    const float Cut = bFeature ? 15.0f : 9.0f;
    const float Border = bFeature ? 2.7f : 1.8f;
    const FBox2D Outer(FVector2D(X, Y), FVector2D(X + W, Y + H));
    const FBox2D Face = Outer.ExpandBy(-Border);

    if (bEnabled && (bFeature || bPrimary || Hover > 0.01f))
    {
        const float Light = (bPrimary ? 0.36f : 0.13f) + Hover * 0.46f + Confirm * 0.32f;
        Picture(TEXT("glow"), {X - 55.0f, Y - 32.0f, W + 110.0f, H + 67.0f}, Opacity(Accent, Light * Op));
        Picture(TEXT("glow"), {X - 11.0f, Y + H - 13.0f, W + 22.0f, 28.0f}, Opacity(Accent, Light * Op * 0.69f));
    }

    const float Metal = bPrimary ? 0.78f : 0.53f;
    const FLinearColor Rim = FMath::Lerp(Night, Accent, Metal + (1.0f - Metal) * Hover);
    const FLinearColor Tint = bEnabled ? Accent : FColor(85, 90, 110);
    const bool bIdleRival = Action == EAction::ArcadeRival && !bPrimary;
    const float Glass = bPrimary ? 0.22f : bIdleRival ? 0.07f : 0.11f;
    const float TopGloss = bIdleRival ? 0.22f : 0.28f;
    const FLinearColor Body = FMath::Lerp(Night, Tint, Glass + Hover * 0.21f + Confirm * 0.07f);
    FMenuPlate Plate(Canvas, Origin, Scale);
    Plate.Surface(Outer.ShiftBy(FVector2D(2.0, bFeature ? 7.0 : 4.0)), Cut,
        {{0, Opacity(FLinearColor::Black, 0.66f * Op)}, {1, Opacity(FLinearColor::Black, 0.54f * Op)}});
    Plate.Surface(Outer, Cut,
        {{0, Opacity(FMath::Lerp(Rim, Pearl, 0.53f), Op)},
         {0.37f, Opacity(Rim, Op)}, {0.68f, Opacity(FMath::Lerp(Night, Rim, 0.52f), Op)},
         {1, Opacity(FMath::Lerp(Rim, Pearl, 0.25f), Op)}});
    Plate.Surface(Face, Cut - Border,
        {{0, Opacity(FMath::Lerp(Body, Pearl, TopGloss + Hover * 0.06f), Op)},
         {0.27f, Opacity(FMath::Lerp(Body, Pearl, 0.09f), Op)},
         {0.52f, Opacity(FMath::Lerp(Body, Night, 0.23f), Op)},
         {0.73f, Opacity(FMath::Lerp(Body, Night, 0.58f), Op)},
         {1, Opacity(FMath::Lerp(Body, Tint, 0.26f + Hover * 0.08f), Op)}});
    Plate.Reflection(Face, Cut - Border, X + W * 0.88f, W * 0.24f, Accent, (bFeature ? 0.20f : 0.11f) * Op);
    if (bEnabled && !bReduceFlashes)
    {
        const float IdleTime = float(Now - MenuOpenedAt) - 1.4f;
        const bool bIdleShine = bFeature && Action != EAction::Exit && !PendingMenuClick.IsSet() && IdleTime >= 0.0f;
        const float Elapsed = bOver ? float(Now - Motion.HoverStarted) :
            bIdleShine ? FMath::Fmod(IdleTime, 6.0f) - Stagger * 14.0f : -1.0f;
        if (Elapsed >= 0.0f && Elapsed < 0.65f)
        {
            const float Sweep = Elapsed / 0.65f;
            const float Start = X - 115.0f, End = X + W + 36.0f;
            const float Position = FMath::Lerp(Start, End, FMath::InterpEaseInOut(0.0f, 1.0f, Sweep, 1.6f));
            Plate.Reflection(Face, Cut - Border, Position, bFeature ? 55.0f : 35.0f, Pearl,
                FMath::Sin(Sweep * UE_PI) * (bOver ? (bFeature ? 0.53f : 0.36f) : 0.20f) * Op);
        }
    }
    if (Confirm > 0.01f)
        Plate.Reflection(Face, Cut - Border, X + W * (0.34f + PressAge * 2.1f), W * 0.54f, Pearl, Confirm * 0.44f * Op);
    Plate.Draw();

    const float Top = Y + Border + 1.4f;
    const float Bottom = Y + H - Border - 2.0f;
    Line({X + Cut + 1, Top}, {X + W * (0.56f + Hover * 0.22f), Top}, Opacity(Pearl, Op * (0.28f + Hover * 0.37f)), 1.0f);
    Line({X + W * 0.43f, Bottom}, {X + W - Cut - 1, Bottom}, Opacity(Accent, Op * (0.49f + Hover * 0.29f)), 1.2f);
    if (bFeature && bEnabled && Hover > 0.08f && !bReduceFlashes)
    {
        const float Glint = Hover * FMath::Max(0.0f, 1.0f - float(Now - Motion.HoverStarted) * 1.9f);
        Picture(TEXT("glow"), {X + W - 49, Y - 12, 50, 25}, Opacity(Pearl, Glint * 0.84f));
    }

    const float CenterY = Y + H * 0.5f;
    const FLinearColor Text = Opacity(Pearl, Op);
    if (bFeature)
    {
        const FVector2D Icon(X + 32.0f, CenterY);
        const FLinearColor IconColor = Opacity(FMath::Lerp(Accent, Pearl, Hover * 0.48f), Op);
        const auto Mark = [this, Icon, IconColor](FVector2D From, FVector2D To)
        {
            Line(Icon + From, Icon + To, IconColor, 1.6f);
        };
        switch (Action)
        {
            case EAction::Story:
                Mark({-10, -7}, {0, -4}); Mark({0, -4}, {10, -7}); Mark({10, -7}, {10, 5});
                Mark({10, 5}, {0, 8}); Mark({0, 8}, {-10, 5}); Mark({-10, 5}, {-10, -7}); Mark({0, -4}, {0, 8});
                break;
            case EAction::Arcade:
                Mark({-9, -9}, {8, 8}); Mark({9, -9}, {-8, 8}); Mark({2, 8}, {8, 2}); Mark({-2, 8}, {-8, 2});
                break;
            case EAction::Options:
            case EAction::Settings:
                Mark({-9, -6}, {9, -6}); Mark({-9, 0}, {9, 0}); Mark({-9, 6}, {9, 6});
                Mark({-3, -9}, {-3, -3}); Mark({5, -3}, {5, 3}); Mark({-4, 3}, {-4, 9});
                break;
            case EAction::OptionsDeck:
                Stroke({float(Icon.X) - 9, CenterY - 7, 12, 16}, IconColor, 1.4f);
                Stroke({float(Icon.X) - 3, CenterY - 10, 12, 16}, IconColor, 1.4f);
                break;
            case EAction::Cheats:
                Ring(Icon + FVector2D(-5, 0), 4, 4, IconColor, 1.5f);
                Mark({-1, 0}, {10, 0}); Mark({6, 0}, {6, 4}); Mark({9, 0}, {9, 3});
                break;
            case EAction::Exit:
                Mark({-1, -8}, {-9, -8}); Mark({-9, -8}, {-9, 8}); Mark({-9, 8}, {-1, 8});
                Mark({-4, 0}, {9, 0}); Mark({4, -5}, {9, 0}); Mark({9, 0}, {4, 5});
                break;
            default: break;
        }
        Line({X + 52, CenterY - H * 0.23f}, {X + 52, CenterY + H * 0.23f}, Opacity(Accent, Op * 0.48f));
        const float TextSize = R.H >= 58.0f ? 28.0f : 20.0f;
        Fit(Value, {X + 66.0f + Hover * 3.0f, CenterY - TextSize * 0.51f, W - 111.0f, TextSize}, TextSize, Text);
        const float Arrow = X + W - 28.0f + Hover * 3.0f;
        Line({Arrow - 4, CenterY - 6}, {Arrow + 2, CenterY}, IconColor, 1.6f);
        Line({Arrow + 2, CenterY}, {Arrow - 4, CenterY + 6}, IconColor, 1.6f);
    }
    else
    {
        const float TextSize = R.H >= 50.0f ? 22.0f : 18.0f;
        Fit(Value, {X + 14.0f, CenterY - TextSize * 0.51f, W - 28.0f, TextSize}, TextSize, Text, 1);
        if (bPrimary && bEnabled)
        {
            const float Tip = X + 13.0f;
            const float Size = Action == EAction::ArcadeRival ? 6.0f : 4.0f;
            Line({Tip, CenterY - Size}, {Tip + Size, CenterY}, Opacity(Accent, Op), 2.0f);
            Line({Tip + Size, CenterY}, {Tip, CenterY + Size}, Opacity(Accent, Op), 2.0f);
        }
    }
    if (bEnabled) Register(R, Action, A, 0, true);
}

void ARiftHUD::UpdateMenuReview()
{
    if (!bMenuReview) return;
    Mouse = MenuReviewPointer;
    if (Now < ReviewAt)
    {
        if (ReviewStep == 2) Mouse.X -= FMath::Clamp((ReviewAt - Now) / 0.22, 0.0, 1.0) * 123.0;
        return;
    }
    const FString Dir = FPaths::ConvertRelativePathToFull(LastScreenRequest);
    IFileManager::Get().MakeDirectory(*Dir, true);
    const auto Shot = [this,&Dir](const TCHAR* Name, EView Expected, bool bState=true)
    {
        CaptureReview(Dir / Name, Expected, bState);
    };
    ReviewAt = Now + 0.32;
    switch (ReviewStep++)
    {
        case 0: Shot(TEXT("01-menu.png"), EView::Home); break;
        case 1: MenuReviewPointer = {322, 509}; ReviewAt = Now + 0.22; break;
        case 2: Shot(TEXT("02-hover.png"), EView::Home); ReviewAt = Now + 0.24; break;
        case 3: Shot(TEXT("03-sheen.png"), EView::Home); ReviewAt = Now + 0.12; break;
        case 4: MenuReviewPointer = {505, 541}; bMenuReviewClick = true; ReviewAt = Now + 0.04; break;
        case 5: Shot(TEXT("04-press.png"), EView::Home, PendingMenuClick.IsSet()); ReviewAt = Now + 0.36; break;
        case 6:
            if (View != EView::Arcade) { FPlatformMisc::RequestExitWithStatus(false, 1); return; }
            MenuReviewPointer = {245, 395};
            break;
        case 7: Shot(TEXT("05-arcade-hover.png"), EView::Arcade); break;
        case 8: bMenuReviewClick = true; break;
        case 9:
            if (Rival != 4) { FPlatformMisc::RequestExitWithStatus(false, 1); return; }
            Shot(TEXT("06-arcade-selected.png"), EView::Arcade, Rival==4);
            break;
        case 10: MenuReviewPointer = {1490, 43}; bMenuReviewClick = true; ReviewAt = Now + 0.46; break;
        case 11: MenuReviewPointer = {320, 581}; bMenuReviewClick = true; ReviewAt = Now + 0.52; break;
        case 12:
            if (View != EView::Options) { FPlatformMisc::RequestExitWithStatus(false, 1); return; }
            MenuReviewPointer = {279, 456};
            bReduceFlashes = true;
            break;
        case 13: Shot(TEXT("07-options-reduced.png"), EView::Options, bReduceFlashes); break;
        default: FPlatformMisc::RequestExit(false); break;
    }
    Mouse = MenuReviewPointer;
}
