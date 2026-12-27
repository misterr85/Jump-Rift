#include "RiftFamily.h"
// Included once by RiftDraw.cpp. The board is already resolved when we get here.
// This is a pure presentation pass: replay, slow frames and skip cannot apply damage.
void ARiftHUD::FieldStrike(float T, FVector2D Start, FVector2D End, FLinearColor Accent)
{
    constexpr float Release = .16f, Contact = RiftCombat25::Contact, Finish = 1.14f;
    const auto& Match = bFolio ? Folio : Duel;
    if (T < 0.f || T >= Finish || !LastBattle.bValid || !Match.Cards.IsValidIndex(LastBattle.Card)) return;

    const auto& Attacker = Match.Cards[LastBattle.Card];
    const FString& Key = Match.Cards.IsValidIndex(Attacker.Base) ? Match.Cards[Attacker.Base].Id : Attacker.Id;
    using RiftFamily::ECue;
    const ECue Cue = RiftFamily::CueFor(Key);
    const bool bDirect = !LastBattle.bSpread && LastBattle.Target == INDEX_NONE;
    const bool bQuiet = bReduceFlashes;
    const bool bSparse = bQuiet || bLowEffects || bReducedMotion;
    const float Sign = LastBattle.Side == 0 ? 1.f : -1.f;
    // Snapshot parity comes from the strike event, never the number of redraws.
    const float Sweep = (AttackVariation & 1u) ? 1.f : -1.f;
    const float SeedAngle = (FCrc::StrCrc32(*Key) % 360u) * (PI / 180.f);
    const float Travel = FMath::Clamp((T - Release) / (Contact - Release), 0.f, 1.f);
    const float Since = T - Contact;
    const float Spread = LastBattle.bSpread ? .62f : 1.f;
    // Folio uses the same draw and cast sockets in every presentation mode.
    const FVector2D DrawNib(522, 430);
    const FVector2D SourcePoint = bFolio && T < Release ? DrawNib : Start;
    const FLinearColor Pigment = FMath::Lerp(Accent, Ivory, .15f);

    // Batch the hard-edged brushwork. Reusing the same geometry for the dark
    // keyline and the paper core preserves contrast on both day and night maps.
    TArray<FCanvasUVTri> Mesh;
    Mesh.Reserve(256);
    auto Tri = [&](FVector2D A, FVector2D B, FVector2D C, FLinearColor Color)
    {
        FCanvasUVTri& Face = Mesh.AddDefaulted_GetRef();
        Face.V0_Pos = Origin + A * Scale;
        Face.V1_Pos = Origin + B * Scale;
        Face.V2_Pos = Origin + C * Scale;
        Face.V0_UV = Face.V1_UV = Face.V2_UV = FVector2D::ZeroVector;
        Face.V0_Color = Face.V1_Color = Face.V2_Color = Color;
    };
    auto Flush = [&]()
    {
        if (Mesh.IsEmpty()) return;
        FCanvasTriangleItem Item(Mesh, GWhiteTexture);
        Item.BlendMode = SE_BLEND_Translucent;
        Canvas->DrawItem(Item);
        Mesh.Reset();
    };
    auto Wedge = [&](FVector2D A, FVector2D B, float Width, FLinearColor Color)
    {
        const FVector2D D = (B - A).GetSafeNormal();
        const FVector2D N(-D.Y, D.X);
        const FVector2D Middle = A + (B - A) * .62f;
        Tri(A, Middle - N * Width, Middle + N * Width, Color);
        Tri(B, Middle + N * Width, Middle - N * Width, Color);
    };
    auto Polar = [](float Radians) { return FVector2D(FMath::Cos(Radians), FMath::Sin(Radians)); };
    auto Seal = [&](FVector2D C, float R, float Gap, FLinearColor Color, float Opacity)
    {
        for (int32 Side = -1; Side <= 1; Side += 2)
        {
            const FVector2D P = C + FVector2D(Side * Gap, 0);
            for (int32 Layer = 0; Layer < 3; ++Layer)
            {
                const float Size = R * (1.f - .13f * Layer);
                Tri(P - FVector2D(0, Size), P + FVector2D(Side * Size, 0), P + FVector2D(0, Size),
                    Alpha(Layer == 1 ? Color : Ink, Opacity));
            }
            Tri(P + FVector2D(Side * R * .04f, R * .46f), P + FVector2D(Side * R * .53f, -R * .19f),
                P + FVector2D(Side * R * .05f, -R * .04f), Alpha(Side > 0 ? Ivory : Color, Opacity));
            Tri(P + FVector2D(Side * R * .04f, -R * .11f), P + FVector2D(Side * R * .32f, -R * .22f),
                P + FVector2D(Side * R * .04f, -R * .49f), Alpha(Ivory, Opacity));
        }
    };

    if (T < Release)
    {
        const float Charge = T / Release;
        if (bSparse)
        {
            // A fixed socket stamp reads as anticipation even without trails.
            Seal(SourcePoint, 17.f, 0, Pigment, 1.f);
        }
        else
        {
            for (int32 J = 0; J < 9; ++J)
            {
                const FVector2D D = Polar(SeedAngle + J * (2.f * PI / 9.f) + Charge * .38f);
                const float Dist = (1.f - Charge) * (58.f + 8.f * (J % 3));
                Wedge(SourcePoint + D * (Dist + 24.f), SourcePoint + D * Dist, 2.5f, J % 2 ? Ink : Pigment);
            }
            Seal(SourcePoint, 5.f + Charge * 15.f, 0, Pigment, 1.f);
        }
    }
    else if (!bSparse && T < Release + .09f)
    {
        // Bridge the pose change with an ink drag that contracts to the muzzle.
        const float U = (T - Release) / .09f;
        const FVector2D Rear = bFolio ? DrawNib : SourcePoint - FVector2D(Sign * 62.f, 7);
        const FVector2D Tail = Rear + (SourcePoint - Rear) * U;
        Wedge(Tail, SourcePoint, 7.f * (1.f - U), Alpha(Ink, 1.f - U));
        Wedge(Tail, SourcePoint, 3.f * (1.f - U), Alpha(Gold, 1.f - U));
        for (int32 Side = -1; Side <= 1; Side += 2)
        {
            const FVector2D D(-Sign * .75f, Side);
            Wedge(SourcePoint + D * (7.f + U * 32.f), SourcePoint + D * (42.f + U * 18.f),
                  5.f * (1.f - U), Alpha(Pigment, 1.f - U));
        }
    }

    // The same marker denotes the destination at every frame, including a saved
    // defender in a spread attack. Outcomes come from the pre-replacement card.
    auto PaintHit = [&](int32 Slot, FVector2D Aim, const FRiftBattle::FLane& Result)
    {
        const bool bSeal = Result.bWard || Result.bPierced || Result.bImmune;
        if (bSeal && !bFolio) Aim.X -= Sign * 59.f;
        const FVector2D Ray = Aim - SourcePoint;
        const FVector2D Axis = Ray.GetSafeNormal();
        const FVector2D Normal(-Axis.Y, Axis.X);
        const float Bend = bDirect ? 0.f : LastBattle.bSpread ? (Slot - 1) * 82.f :
            Cue == ECue::Meteor ? -134.f - Sweep * 20.f : Cue == ECue::Orbit ? -53.f : Cue == ECue::Blade ? Sweep * 38.f : 0.f;
        auto Along = [&](float U)
        {
            return SourcePoint + Ray * U + FVector2D(0, Bend * 4.f * U * (1.f - U));
        };
        if (Since < 0.f)
        {
            if (bSeal) Seal(Aim, 29.f * Spread, 0, Result.bImmune ? Gold : Cyan, .96f);
            // Give a direct shot a visible destination on the empty board.
            if (bDirect)
            {
                const float Radius = bSparse ? 38.f : 52.f - 14.f * Travel;
                Seal(Aim, Radius, 0, Gold, .98f);
                Flush();
                Box({float(Aim.X) - 20.f, float(Aim.Y) - 14.f, 40, 28}, Ink);
                Fit(TEXT("LP"), {float(Aim.X) - 18.f, float(Aim.Y) - 12.f, 36, 24}, 21.f, Ivory, 1);
            }
            if (T < Release) return;
            if (bReducedMotion)
            {
                // Telegraph the recipient locally. No line sweeps across the board.
                const float Radius = bDirect ? 46.f : 36.f * Spread;
                for (int32 J = 0; J < 4; ++J)
                {
                    const FVector2D Direction = Polar(J * PI * .5f);
                    const FVector2D A = Aim + Direction * Radius;
                    const FVector2D B = Aim + Direction * (Radius + 15.f);
                    Line(A, B, Ink, 9.f);
                    Line(A, B, Pigment, 4.f);
                }
                return;
            }
            const float U = Cue == ECue::Rush ? Travel * Travel : Travel;
            const FVector2D Tip = Along(U);
            if (bSparse)
            {
                // Keep a single ink-edged point moving along the family's arc.
                const FVector2D Back = Tip - Axis * (42.f * Spread);
                Wedge(Back, Tip, 11.f * Spread, Ink);
                Wedge(Back + Axis * 5.f, Tip - Axis * 4.f, 5.f * Spread, Pigment);
                return;
            }
            const float Width = Spread * (Cue == ECue::Lance ? 17.f : Cue == ECue::Rush ? 32.f : 10.f);
            const float Tail = Cue == ECue::Lance ? 0.f : FMath::Max(0.f, U - .38f);
            if (Cue == ECue::Volley || Cue == ECue::Orbit)
            {
                // Three paths fan out, then converge on one shared contact.
                for (int32 J = -1; J <= 1; ++J)
                {
                    const float Fan = Cue == ECue::Volley ? (51.f + Sweep * 12.f) : 51.f;
                    const float Offset = FMath::Sin(U * PI) * Fan * Spread;
                    const float Angle = Sweep * U * 8.f + J * 2.f * PI / 3.f;
                    const FVector2D Shift = Cue == ECue::Volley ? Normal * (J * Offset) :
                        Normal * (FMath::Sin(Angle) * Offset) + Axis * (FMath::Cos(Angle) * Offset * .3f);
                    const FVector2D Head = Tip + Shift;
                    const FVector2D Back = Along(FMath::Max(0.f, U - .14f)) + Shift * .65f;
                    Wedge(Back, Head, Width, Ink);
                    Wedge(Back, Head, Width * .62f, J ? Pigment : Ivory);
                    if (Cue == ECue::Orbit) Seal(Head, 12.f * Spread, 0, Pigment, 1.f);
                }
            }
            else if (Cue == ECue::Spark)
            {
                FVector2D A = Along(Tail);
                for (int32 J = 1; J <= 8; ++J)
                {
                    const float Distance = J == 8 ? 0.f : 25.f * Spread * FMath::Sin(J * 15.3f + SeedAngle + Sweep * U * 6.f);
                    const FVector2D B = Along(FMath::Lerp(Tail, U, J / 8.f)) + Normal * Distance;
                    Line(A, B, Ink, 10.f * Spread);
                    Line(A, B, Pigment, 6.f * Spread);
                    Line(A, B, Ivory, 2.f);
                    A = B;
                }
            }
            else
            {
                const FVector2D Back = Along(Tail);
                Wedge(Back, Tip, Width * 1.24f, Ink);
                Wedge(Back, Tip, Width, Pigment);
                Wedge(Back, Tip, Width * .33f, Ivory);
                if (Cue == ECue::Blade)
                {
                    // A thin curved leading edge swings through the direction of travel.
                    const float Angle = Sweep * (-.76f + 1.35f * U);
                    const FVector2D Edge = (Normal * FMath::Cos(Angle) + Axis * FMath::Sin(Angle)) * (100.f * Spread);
                    for (int32 S = -1; S <= 1; S += 2)
                    {
                        const FVector2D Wing = Tip + Edge * S - Axis * 51.f;
                        Tri(Tip, Tip - Axis * 34.f, Wing, Ink);
                        Tri(Tip - Axis * 4.f, Tip - Axis * 24.f, Wing, Pigment);
                        Tri(Tip - Axis * 4.f, Tip - Axis * 10.f, Wing, Ivory);
                    }
                }
                else if (Cue == ECue::Shock)
                {
                    for (int32 J = 0; J < 3; ++J)
                    {
                        const float R = Spread * (26.f + 12.f * (Sweep > 0 ? J : 2 - J));
                        const FVector2D C = Along(FMath::Max(0.f, U - J * .08f));
                        Ring(C, R * .34f, R, J == 1 ? Pigment : Ink, 3.5f, .67f, Sign > 0 ? -2.1f : 1.04f);
                    }
                }
                else if (Cue == ECue::Meteor)
                {
                    Seal(Tip, Spread * (18.f + U * 15.f), 0, Gold, 1.f);
                    Wedge(Tip - Axis * 13.f, Tip + Axis * 13.f, 7.f, Ivory);
                }
                else
                {
                    for (int32 J = -2; J <= 2; ++J)
                    {
                        if (J == 0) continue;
                        // The outer speed lines trade leading edges with each attack.
                        const float Stagger = Sweep * J * 7.f * Spread;
                        const FVector2D Shift = Normal * (J * Width * 1.12f);
                        Wedge(Back + Shift, Tip + Shift - Axis * (28.f - Stagger), J % 2 ? 2.8f : 1.6f, J % 2 ? Ink : Pigment);
                    }
                }
            }
            return;
        }

        // Hold the contact silhouette for roughly three frames at 60 Hz,
        // without delaying any battle result, label or input.
        const float K = FMath::Clamp((Since - .05f) / .37f, 0.f, 1.f);
        const float Fade = 1.f - K * K;
        const FLinearColor Mark = Result.bEvaded || Result.bWard || Result.bRestored ? Cyan :
            Result.bPierced || Result.bImmune || bDirect ? Gold : Result.bFallen ? Coral : Ivory;
        if (K < 1.f && !bSparse)
        {
            // Retract the trailing stroke along the actual incoming tangent.
            // A missed shot passes through the original destination instead.
            if (Since < .13f)
            {
                const float U = Since / .13f;
                const FVector2D Tail = Along(1.f - (1.f - U) * (Cue == ECue::Lance ? .76f : .17f));
                const FVector2D Tip = Result.bEvaded ? Aim + Axis * (U * 128.f) : Aim;
                Wedge(Tail, Tip, Spread * 8.f * (1.f - U), Alpha(Ink, 1.f - U));
                Wedge(Tail, Tip, Spread * 4.f * (1.f - U), Alpha(Pigment, 1.f - U));
            }
            if (Result.bEvaded)
            {
                for (int32 J = -3; J <= 3; ++J)
                {
                    const FVector2D C = Aim + FVector2D(J * 12, -K * 84.f + J * 6.f);
                    Wedge(C - FVector2D(0, 53), C + FVector2D(0, 45), 3.f, Alpha(Cyan, Fade));
                }
            }
            else
            {
                const float Size = bDirect ? .76f : Spread;
                for (int32 J = 0; J < 14; ++J)
                {
                    const FVector2D D = Polar(SeedAngle + J * 2.39996f);
                    const float Dist = Size * (28.f + (36.f + J % 5 * 12.f) * FMath::Sqrt(K));
                    Wedge(Aim + D * Dist, Aim + D * (Dist + 51.f * Fade * Size),
                        3.8f * Size, Alpha(J % 2 ? Mark : Ink, Fade));
                }
                if (bDirect)
                {
                    // The LP crest breaks at contact. The matching underline
                    // travels under the life rail while the number counts down.
                    const float Break = 1.f - (1.f - K) * (1.f - K);
                    Seal(Aim, 38.f + 13.f * Break, 85.f * Break, Gold, Fade);
                    const FVector2D Cut = Axis * (47.f + 76.f * Break);
                    Wedge(Aim - Cut, Aim + Cut, 13.f * Fade, Alpha(Ink, Fade));
                    Wedge(Aim - Cut, Aim + Cut, 7.f * Fade, Alpha(Gold, Fade));
                    Wedge(Aim - Cut, Aim + Cut, 3.f * Fade, Alpha(Ivory, Fade));
                    const float RailCenter = bFolio ? 1374.f : 800.f + Sign * 418.f;
                    const float Extent = (bFolio ? 191.f : 277.f) * (1.f - FMath::Sqrt(1.f - Break));
                    const float RailY = bFolio ? 175.f : 177.f;
                    Box({RailCenter - Extent - 3.f, RailY, 2.f * Extent + 6.f, 4.f}, Alpha(Gold, Fade));
                }
                else if (bSeal)
                {
                    const float Split = Result.bPierced ? (1.f - (1.f - K) * (1.f - K)) * 87.f * Size : 0.f;
                    Seal(Aim, Size * (54.f + 10.f * FMath::Sin(K * PI)), Split,
                         Result.bImmune ? Gold : Cyan, Fade);
                    if (Result.bPierced)
                        Wedge(Aim - Axis * 97.f, Aim + Axis * 126.f, 7.f * Size, Alpha(Gold, Fade));
                    else
                    {
                        // A successful block deflects the ink back toward the caster.
                        for (int32 J = -1; J <= 1; J += 2)
                        {
                            const FVector2D D = (Normal * J - Axis * .74f) * Size;
                            Wedge(Aim + D * (38.f + 37.f * K), Aim + D * (60.f + 63.f * K),
                                  6.f * Size, Alpha(Mark, Fade));
                        }
                    }
                }
                else
                {
                    const float Tilt = Cue == ECue::Blade ? Sweep : 1.f;
                    const FVector2D Slash = FVector2D(Sign, -.82f * Tilt) * (Size * (64.f + K * 52.f));
                    if (Cue == ECue::Blade && Since >= .06f)
                    {
                        const FVector2D Cross(-Slash.X, Slash.Y);
                        Wedge(Aim - Cross, Aim + Cross, 14.f * Size, Alpha(Ink, Fade));
                        Wedge(Aim - Cross, Aim + Cross, 7.f * Size, Alpha(Accent, Fade));
                        Wedge(Aim - Cross, Aim + Cross, 2.f * Size, Alpha(Ivory, Fade));
                    }
                    Wedge(Aim - Slash, Aim + Slash, 24.f * Size, Alpha(Ink, Fade));
                    Wedge(Aim - Slash, Aim + Slash, 17.f * Size, Alpha(Pigment, Fade));
                    Wedge(Aim - Slash, Aim + Slash, 6.f * Size, Alpha(Ivory, Fade));
                }
            }
        }
        Flush();

        // A stationary contact mark remains legible on a still or monochrome
        // display. Use silhouette, not just hue, to separate protective outcomes.
        // Restoration takes priority over a broken Ward, as on the receipt.
        const bool bProtected = Result.bRestored || Result.bWard || Result.bPierced;
        if (bProtected || bSparse)
        {
            const float R = LastBattle.bSpread ? 30.f : 37.f;
            const float Opacity = bReducedMotion || bQuiet ? 1.f : 1.f - FMath::SmoothStep(.46f,.70f,Since);
            const FLinearColor Base = Alpha(Ink, Opacity);
            const FLinearColor Pen = Alpha(Ivory, Opacity);
            const FLinearColor Edge = Alpha(Mark, Opacity);
            // Bound the contact accent to a dark octagon. Avoid screen fills.
            for (int32 J=0; J<8; ++J)
            {
                const float A = (J+.5f) * (PI / 4.f);
                Tri(Aim, Aim+Polar(A)*R, Aim+Polar(A+PI/4.f)*R, Base);
            }
            Flush();
            auto P = [&](float X,float Y){ return Aim + FVector2D(X*R,Y*R); };
            auto StrokeMark = [&](FVector2D A, FVector2D B){ Line(A,B,Pen,R*.145f); };
            if (Result.bRestored)
            {
                // Cradle and lifted jewel.
                Ring(P(0,-.13f),R*.63f,R*.61f,Pen,R*.145f,.5f,0);
                StrokeMark(P(-.3f,.66f),P(.3f,.66f));
                Tri(P(0,-.68f),P(-.32f,-.28f),P(0,.12f),Pen);
                Tri(P(0,-.68f),P(.32f,-.28f),P(0,.12f),Edge);
            }
            else if (Result.bWard || Result.bPierced)
            {
                const float Phase25 = RiftCombat25::Fold(Since, bReducedMotion || bQuiet);
                const bool Cut25 = Result.bPierced;
                const float Gap25 = Cut25 ? .24f + Phase25*.22f : .34f*(1.f-Phase25);
                const FLinearColor Teal25 = Alpha(Cyan, Opacity);
                for (int32 S : {-1,1})
                {
                    const float Hinge = S*(.50f + Gap25);
                    const float Toe = S*(.09f + Gap25);
                    Line(P(Hinge,-.43f),P(Hinge,.43f),Teal25,R*.17f);
                    StrokeMark(P(Hinge,-.43f),P(Toe,-.23f));
                    StrokeMark(P(Hinge,.43f),P(Toe,.23f));
                }
                if (Cut25)
                {
                    const FVector2D Exit25 = Aim + Axis*(R*(.2f+Phase25));
                    Line(Aim-Axis*R,Exit25,Edge,R*.16f);
                    Wedge(Exit25-Axis*(.32f*R), Exit25, R*.19f, Pen);
                }
                else Line(P(-.32f,0),P(.32f,0),Teal25,R*.18f);
            }
            else if (Result.bImmune)
            {
                Ring(Aim,R*.59f,R*.59f,Pen,R*.13f,1.f,0);
                StrokeMark(P(-.41f,-.41f),P(.41f,.41f));
            }
            else if (Result.bEvaded)
            {
                for (int32 S : {-1,1})
                {
                    StrokeMark(P(.18f*S,-.42f),P(.57f*S,0));
                    StrokeMark(P(.57f*S,0),P(.18f*S,.42f));
                }
            }
            else
            {
                Wedge(P(-.63f,.49f),P(.63f,-.49f),R*.22f,Pen);
                if (Result.bFallen || bDirect) Wedge(P(-.63f,-.49f),P(.63f,.49f),R*.16f,Edge);
            }
            Flush();
        }
        const FString Title = bDirect ? TEXT("DIRECT HIT") : Result.bEvaded ? TEXT("EVADED") :
            Result.bRestored ? TEXT("RESTORED") : Result.bImmune ? TEXT("IMMUNE") :
            Result.bWard ? TEXT("WARD SAVED") : Result.bPierced ? TEXT("WARD PIERCED") :
            Result.bFallen ? TEXT("DESTROYED") : TEXT("DEF HIT");
        const FString Detail = bDirect ?
            FString::Printf(TEXT("-%d LP"), LastBattle.LifeLoss) :
            FString::Printf(TEXT("%d > %d DEF"), Result.Before, Result.After);
        // Keep every receipt outside the center Theater banner, including
        // all three simultaneous lanes. Folio has a clear central title area.
        const float Center = bFolio ? 800.f : bDirect ? float(Aim.X) :
            LastBattle.bSpread ? 800.f + Sign * (665.f - Slot * 174.f) :
            800.f + Sign * FMath::Max(342.f, (float(End.X) - 800.f) * Sign);
        const float Width = LastBattle.bSpread ? 170.f : 222.f;
        const float Left = Center - Width * .5f;
        Box({Left, 188, Width, 58}, Alpha(Ink, .96f));
        Box({Left, 188, Width, 3}, Mark);
        Fit(Title, {Left + 6, 193, Width - 12, 24}, 21.f, Mark, 1);
        Fit(Detail, {Left + 6, 217, Width - 12, 24}, 19.f, Ivory, 1);
    };

    if (bDirect)
    {
        const FRiftBattle::FLane Empty;
        PaintHit(INDEX_NONE, FVector2D(LastBattle.Side == 0 ? 1225 : 375, bFolio ? 374 : 346), Empty);
    }
    else if (!LastBattle.bSpread && LastBattle.Target >= 0 && LastBattle.Target < 3)
    {
        PaintHit(LastBattle.Target, End, LastBattle.Lanes[LastBattle.Target]);
    }
    else
    {
        for (int32 Lane = 0; Lane < 3; ++Lane)
        {
            if (!(LastBattle.HitLanes & (1 << Lane))) continue;
            const FVector2D Aim = Zone(1 - LastBattle.Side, Lane) - FVector2D(0, 117);
            PaintHit(Lane, Aim, LastBattle.Lanes[Lane]);
        }
    }
    Flush();
}
