#include "RiftHUD.h"
#include "RiftTrialCheck.h"
#include "Components/AudioComponent.h"
#include "RiftRvsVisual.h"

#include "Algo/Count.h"
#include "Dom/JsonObject.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformApplicationMisc.h"
#include "HighResScreenshot.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

#include "AudioDevice.h"
#include "ISubmixBufferListener.h"
#include "Engine/World.h"

#include "RHIGPUReadback.h"
#include "RHICommandList.h"
#include "Rendering/SlateRenderer.h"
#include "Framework/Application/SlateApplication.h"
#include "HAL/IConsoleManager.h"
#if PLATFORM_WINDOWS
#include "Windows/WindowsHWrapper.h"
#endif

namespace
{
    // Render-thread only. Never wait for a busy slot. Keep the time of the frame
    // offered to Slate, not the later time when its staging buffer can be mapped.
    struct FRiftRecorder
    {
        struct FSlot
        {
            TUniquePtr<FRHIGPUTextureReadback> Copy;
            int32 W=0,H=0,Scene=0;
            double Stamp=0;
            EPixelFormat Format=PF_Unknown;
        } Slots[5];
        int32 Head=0, Count=0, Missed=0, Scene=0;
        bool Record=false;
        FString Frames, Presents;
        TArray<FColor> Prev, Pixels;
        TArray<uint8> Bytes;

        void Encode(FSlot& S)
        {
            int32 Pitch=0;
            const uint32* Raw=static_cast<const uint32*>(S.Copy->Lock(Pitch));
            if (!Raw) { ++Missed; return; }
            const int32 N=S.W*S.H;
            Pixels.SetNumUninitialized(N);
            for(int32 Y=0;Y<S.H;++Y)
            {
                const uint32* Row=Raw+Y*Pitch;
                FColor* Dest=Pixels.GetData()+Y*S.W;
                if(S.Format==PF_B8G8R8A8) FMemory::Memcpy(Dest,Row,S.W*4);
                else for(int32 X=0;X<S.W;++X)
                {
                    const uint32 V=Row[X];
                    Dest[X]=S.Format==PF_A2B10G10R10 ? FColor((V>>2)&255,(V>>12)&255,(V>>22)&255)
                        : FColor(V&255,(V>>8)&255,(V>>16)&255);
                }
            }
            S.Copy->Unlock();
            Frames+=FString::Printf(TEXT("%.7f,%d,%d,%d,%d\n"),S.Stamp,S.Scene,S.W,S.H,Bytes.Num());
            if(Prev.Num()!=N) { Prev.Reset(); Prev.SetNumZeroed(N); }
            for(int32 I=0;I<N;)
            {
                if(Prev[I]==Pixels[I]) { ++I; continue; }
                const int32 Start=I;
                while(I<N && Prev[I]!=Pixels[I]) ++I;
                const int32 Len=I-Start;
                Bytes.Append(reinterpret_cast<const uint8*>(&Start),4);
                Bytes.Append(reinterpret_cast<const uint8*>(&Len),4);
                Bytes.Append(reinterpret_cast<const uint8*>(Pixels.GetData()+Start),Len*4);
            }
            Swap(Prev,Pixels);
        }

        void Sample(const FTextureRHIRef& Buffer)
        {
            const double Stamp=FPlatformTime::Seconds();
            Presents+=FString::Printf(TEXT("%.7f,%d\n"),Stamp,Scene);
            while(Count && Slots[Head].Copy->IsReady())
            {
                Encode(Slots[Head]); Head=(Head+1)%5; --Count;
            }
            if(!Record) return;
            Record=false;
            const EPixelFormat Format=Buffer->GetFormat();
            if(Count==5 || Bytes.Num()>150000000 || Buffer->GetSizeX()>1920 || Buffer->GetSizeY()>1080 ||
                (Format!=PF_B8G8R8A8 && Format!=PF_R8G8B8A8 && Format!=PF_A2B10G10R10)) { ++Missed; return; }
            FSlot& S=Slots[(Head+Count)%5];
            if (!S.Copy) S.Copy=MakeUnique<FRHIGPUTextureReadback>(FName(TEXT("RiftFrame")));
            S.W=Buffer->GetSizeX(); S.H=Buffer->GetSizeY(); S.Stamp=Stamp; S.Scene=Scene; S.Format=Format;
            S.Copy->EnqueueCopy(FRHICommandListExecutor::GetImmediateCommandList(),Buffer.GetReference());
            ++Count;
        }
    };
}

// Opt-in QA. Only game output is sampled. Never open a microphone or desktop capture.
namespace
{
    struct FRiftMixProbe final : ISubmixBufferListener
    {
        FCriticalSection Guard;
        TArray<int16> PCM;
        FString Buffers;
        virtual bool IsRenderingAudio() const override { return true; }
        virtual void OnNewSubmixBuffer(const USoundSubmix*, float* Data, int32 N, int32 Ch, const int32 Hz, double Clock) override
        {
            const double Stamp = FPlatformTime::Seconds();
            if (Ch < 1) return;
            FScopeLock Lock(&Guard);
            if (PCM.Num() > Hz * 40) return;
            Buffers += FString::Printf(TEXT("%.7f,%d,%d,%d\n"), Stamp, PCM.Num(), N/Ch, Hz);
            for (int32 I=0; I+Ch<=N; I+=Ch)
                PCM.Add(int16(FMath::Clamp(Data[I]*32767.f,-32767.f,32767.f)));
        }
    };
}

void ARiftHUD::MotionReview(APlayerController* PC)
{
    static auto Mix = MakeShared<FRiftMixProbe, ESPMode::ThreadSafe>();
    static FString Events, Ticks;
    static auto Recorder = MakeShared<FRiftRecorder,ESPMode::ThreadSafe>();
    static const bool TimingOnly=FParse::Param(FCommandLine::Get(),TEXT("RiftTimingOnly"));
    auto Renderer=FSlateApplication::Get().GetRenderer();
    static FDelegateHandle Grab;
    static double Next = 0, CaptureAt = 0;
    static int32 Pass = 0;
    static bool Hit = false, BoardReady=false;
    auto Device = GetWorld()->GetAudioDevice();
    if (!Grab.IsValid())
    {
        if (!Device) { FPlatformMisc::RequestExitWithStatus(false,2); return; }
        Device->RegisterSubmixBufferListener(Mix, Device->GetMainSubmixObject());
        const SWindow* GameWindow=GetWorld()->GetGameViewport()->GetWindow().Get();
        Grab=Renderer->OnBackBufferReadyToPresent().AddLambda([GameWindow](SWindow& Window,const FTextureRHIRef& Buffer)
        {
            if (&Window==GameWindow) Recorder->Sample(Buffer);
        });
        Next = Now + 1.25;
        if(bReviewTitle)
        {
            Pass=12;
            View=EView::Home;
            MenuOpenedAt=Now;
            MenuPreviewCard=MenuPreviewReveal=0;
            Next=Now+2.5;
        }
    }
    if (Now >= Next)
    {
        if (++Pass <= 12)
        {
            FolioTrial = (Pass-1)%4;
            LaunchFolio();
            Next = Now + 1.48;
        }
        else if (Pass == 13)
        {
            bFolio=false; LastBattle={}; FxAt=-100;
            if(bReviewTitle) View=EView::Duel;
            EnterBattle(); SelectedUnit=0;
            Next=Now+.9;
        }
        else if (Pass == 14)
        {
            BoardReady=ReviewArenaUploads>0;
            Attack(0);
            Next=Now+AttackCutSeconds()+1.6;
        }
        else
        {
            Renderer->OnBackBufferReadyToPresent().Remove(Grab);
            FlushRenderingCommands(); // only at shutdown after the measured interval
            auto* VSync=IConsoleManager::Get().FindConsoleVariable(TEXT("r.VSync"));
            UE_LOG(LogTemp,Display,TEXT("RIFT_PACE VSync=%d timingOnly=%d missed=%d pending=%d bytes=%d"),
                VSync ? VSync->GetInt() : -1,TimingOnly,Recorder->Missed,Recorder->Count,Recorder->Bytes.Num());
            Device->UnregisterSubmixBufferListener(Mix,Device->GetMainSubmixObject());
            FScopeLock Lock(&Mix->Guard);
            auto Save = [&](const TCHAR* File,const FString& Data){
                FFileHelper::SaveStringToFile(Data,*(MotionDir/File),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM); };
            Save(TEXT("ticks.csv"),Ticks); Save(TEXT("presents.csv"),Recorder->Presents);
            Save(TEXT("frames.csv"),Recorder->Frames); Save(TEXT("events.csv"),Events); Save(TEXT("mix.csv"),Mix->Buffers);
            FFileHelper::SaveArrayToFile(Recorder->Bytes,*(MotionDir/TEXT("frames.bin")));
            FFileHelper::SaveArrayToFile(TArrayView<const uint8>(reinterpret_cast<const uint8*>(Mix->PCM.GetData()),Mix->PCM.Num()*2),*(MotionDir/TEXT("mix.pcm")));
            if(bReviewTitle)
                UE_LOG(LogTemp,Display,TEXT("RIFT_TITLE shared=%d title=%d arena=%d allocations=%d preview=%d"),
                    int32(bReviewSharedTitle),ReviewTitleUploads,ReviewArenaUploads,ReviewBoardAllocs,ReviewPreviewUploads);
            const bool MissingVideo=bReviewTitle && (!ReviewTitleUploads || !BoardReady || ReviewPreviewUploads<2);
            FPlatformMisc::RequestExitWithStatus(false, MissingVideo || !LastBattle.bValid || Mix->PCM.IsEmpty() || Recorder->Presents.IsEmpty() || (!TimingOnly && Recorder->Bytes.IsEmpty()) ? 3 : 0);
            return;
        }
        if(bReviewTitle) CaptureAt=Now;
        Hit=false;
        Events+=FString::Printf(TEXT("%d,start,%.7f,%.6f\n"),Pass,FPlatformTime::Seconds(),Now);
    }
    if (Pass>0 && !(bReviewTitle && Pass==12) && Pass!=13 && !Hit && Now-FxAt >= (bFolio ? 0. : AttackCutSeconds())+RiftCombat25::Contact)
    {
        Hit=true;
        Events+=FString::Printf(TEXT("%d,hit,%.7f,%.6f\n"),Pass,FPlatformTime::Seconds(),Now-FxAt);
    }
    if (Pass==13) Mouse=FVector2D(1381,440);
    Ticks+=FString::Printf(TEXT("%.7f,%d\n"),FPlatformTime::Seconds(),Pass);
    const bool Capture = !TimingOnly && (Pass<=4 || Pass>=13 || (bReviewTitle && Next-Now<.6)) && Now>=CaptureAt && (Pass || Next-Now<.3)
        && (Pass!=14 || Next-Now>.15);
    const bool AtCut=bReviewTitle && Pass==13 && Next-Now>.75;
    if (Capture) CaptureAt=Now+(AtCut ? 0. : bReviewTitle ? .033 : .010);
    ENQUEUE_RENDER_COMMAND(RiftSetScene)([Scene=Pass,Capture](FRHICommandListImmediate&)
    {
        Recorder->Scene=Scene;
        Recorder->Record=Capture;
    });
    UpdateAudio();
    if (bReviewTitle && Pass==12) DrawHome();
    else if (bFolio) DrawFolio(PC);
    else { DrawBackdrop(); DrawTop(); DrawBoard(); DrawUnits(); DrawHand(); DrawActions(); DrawEffects(); }
}

namespace
{
    bool CheckAddedSkills(const FRiftDuel& Catalog)
    {
        FRiftDuel G = Catalog;
        for (auto& Card : G.Cards) Card.Skill = 0;
        bool Pass = true;
        for (int32 S = 1; S <= 25; ++S)
        {
            G.Start(G.Starter(0), G.Starter(1), false, 91);
            auto& A = G.Seats[0];
            auto& B = G.Seats[1];
            A.Units[0].Card = 0;
            A.Hand.Reset(); A.Grave = {5}; A.Deck = {1,2,3,4,5,250};
            B.Hand = {6}; B.Units[0].Card = 25;
            G.Cards[0].Skill = S;
            bool Ok = true;
            const int32 Atk = G.Atk(0,0), Def = G.Def(0,0);
            if (S == 3) A.Units[1].Card = 26;
            G.TriggerSkill(0,0);
            if (G.PendingSkill && S != 21) G.ResolveSkill(G.SkillChoices[0]);
            switch (S)
            {
                case 1: G.EndTurn(); Ok = G.Active == 0; break;
                case 2: Ok = A.Hand.Contains(5) && A.Revived.Contains(5); break;
                case 3: Ok = A.Units[0].bWard && A.Units[1].bWard; break;
                case 4: Ok = A.Hand.Contains(250) && A.Deck.Num() == 5; break;
                case 5: Ok = !A.CountUnits() && A.Hand.Num() == 4; break;
                case 6: Ok = G.Atk(0,0) == 2*Atk && A.bSkipBattle; break;
                case 7: G.Field = 250; Ok = G.Atk(0,0) > Atk; break;
                case 8: A.Units[0].DefDamage = Def; G.Destroy(0,0); Ok = A.Units[0].bPrideUsed && G.Def(0,0) == Def; break;
                case 9: G.Active = 1; G.bBattle = true; G.Attack(0,0); Ok = G.Atk(0,0) == 0; break;
                case 10: Ok = G.Atk(0,0) == Atk + Def && G.Def(0,0) == 1; break;
                case 11: Ok = G.SlotLimit(1) == 2; break;
                case 12: Ok = A.Hand.Contains(250) && !A.Deck.Contains(250); break;
                case 13: A.Units[0] = {}; G.DiscardToGrave(0,0); Ok = A.Units[0].Card == 0; break;
                case 14: Ok = B.Hand.IsEmpty() && B.Grave.Contains(6); break;
                case 15: Ok = !B.CountUnits() && B.Hand.Contains(25) && A.Units[0].bSpent; break;
                case 16: Ok = A.CountUnits() == 2 && !B.CountUnits(); G.EndTurn(); Ok &= B.CountUnits() == 1; break;
                case 17: G.EndTurn(); Ok = B.Hand.Num() == 1; break;
                case 18: A.Deck.Add(5); G.TriggerSkill(0,0); G.ResolveSkill(G.SkillChoices[0]); Ok = A.Units[1].Card == 5 && A.Units[1].AtkBonus < 0; break;
                case 19: G.bBattle = true; Ok = G.Attack(0,INDEX_NONE).LifeLoss == Atk; break;
                case 20: A.Units[0].DefDamage = Def-1; G.Active = 1; G.bBattle = true; G.Attack(0,0); Ok = !A.CountUnits() && B.Units[0].DefDamage > 0; break;
                case 21:
                {
                    TArray<int32> Expected;
                    while (G.PendingSkill) { int32 C = G.SkillChoices.Last(); Expected.Add(A.Deck[C]); G.ResolveSkill(C); }
                    Ok = Expected.Num() == 5; for (int32 Id : Expected) Ok &= A.Deck.Pop() == Id;
                    break;
                }
                case 22: A.Units[1].Card=1; A.Units[2].Card=2; G.Destroy(0,1); G.Destroy(0,2); Ok=A.CountUnits()==3 && A.Units[1].AtkBonus<0; break;
                case 23: Ok = !A.CountUnits() && A.LP == 20000+Atk+Def; break;
                case 24: Ok = G.Atk(0,0)==Atk && B.Units[0].DefDamage>0 && B.Units[0].FlatAttack<0; break;
                case 25: Ok = !A.CountUnits() && A.LP==16000 && B.LP==16000; break;
            }
            if (!Ok) UE_LOG(LogTemp, Error, TEXT("RIFT_SKILL failed scenario %d"), S);
            Pass &= Ok;
        }
        return Pass;
    }

    bool CheckProgression(FRiftDuel& Game)
    {
        bool bPass = true;
        FRiftCard Threshold;
        Threshold.Atk = 2000; Threshold.Def = 2000;
        bPass &= Threshold.Tributes() == 0;
        Threshold.Def = 2001;
        bPass &= Threshold.Tributes() == 1;
        Threshold.Def = 3500;
        bPass &= Threshold.Tributes() == 1;
        Threshold.Def = 3501;
        bPass &= Threshold.Tributes() == 2;
        for (int32 Series = 0; Series < Game.Worlds.Num(); ++Series)
        {
            int32 Counts[3] = {};
            TSet<int32> FreeAtk, FreeDef;
            for (int32 Id = Series * 25; Id < (Series + 1) * 25; ++Id)
            {
                const auto& Card = Game.Cards[Id];
                ++Counts[Card.Tributes()];
                if (Card.Tributes() == 0) { FreeAtk.Add(Card.Atk); FreeDef.Add(Card.Def); }
            }
            bPass &= Counts[0] == 14 && Counts[1] == 7 && Counts[2] == 4 && FreeAtk.Num() == 14 && FreeDef.Num() == 14;
        }
        Game.Start(Game.Starter(0), Game.Starter(2), false, 643);
        Game.Seats[0].Hand = {0, 1, 4, 2, 3};
        bPass &= Game.Summon(0, 0, 0, 0.1) && Game.Summon(0, 1, 0, 0.2);
        bPass &= !Game.Summon(0, 0, 1, 0.3) && Game.Summon(0, 0, 3, 0.4);
        bPass &= Game.Seats[0].Summons == 3 && Game.Seats[0].Units[0].Card == 4 && !Game.Summon(0, 1, 0, 0.5);
        Game.EndTurn();
        Game.EndTurn();
        bPass &= Game.Seats[0].Summons == 0 && Game.Summon(0, 1, 0, 0.6) && Game.Summon(0, 1, 2, 0.7);
        Game.Start(Game.Starter(0), Game.Starter(2), false, 643);
        Game.Seats[0].Hand = {0, 1, 2};
        bPass &= Game.Summon(0, 0, 0, 0.1) && Game.Summon(0, 1, 0, 0.2) && Game.Summon(0, 2, 0, 0.3);
        UE_LOG(LogTemp, Display, TEXT("RIFT_SUMMON %s: 10 series, 14/7/4, thresholds, same-turn tributes and three-summon cap."),
            bPass ? TEXT("PASS") : TEXT("FAIL"));

        FRiftMarket Market;
        FRiftDuel Catalog = Game;
        const FRandomStream RNG(540121);
        bPass &= Market.OpenPack(Catalog, 0, RNG).IsEmpty() && Market.Credits == 0;
        Market.AddCredits(220 * FRiftMarket::DuelPay);
        int32 PackCount = 0;
        for (int32 Series = 0; Series < Game.Worlds.Num(); ++Series)
        {
            const auto Pack = Market.OpenPack(Catalog, Series, RNG);
            int32 TributeCards = 0;
            for (int32 Id : Pack)
            {
                const auto& Card = Catalog.Cards[Id];
                const auto& Base = Catalog.Cards[Card.Base];
                TributeCards += Card.Tributes() > 0;
                bPass &= Card.Series == Series && Card.Rank >= 1 && Card.Rank <= 20;
                if (Card.Kind == ERiftKind::Character)
                    bPass &= Card.Atk == Base.Atk + (Card.Rank - 1) * 200 && Card.Def == Base.Def + (Card.Rank - 1) * 200;
            }
            bPass &= Pack.Num() == 4 && TSet<int32>(Pack).Num() == 4 && TributeCards == 1;
            PackCount += Pack.Num() == 4;
        }
        bPass &= Market.Credits == 0 && PackCount == 10;
        int32 Ranks[6] = {};
        for (int32 Roll = 0; Roll < 40000; ++Roll)
        {
            const int32 Rank = FRiftMarket::RollRank(RNG);
            ++Ranks[Rank == 1 ? 0 : Rank <= 4 ? 1 : Rank <= 9 ? 2 : Rank <= 15 ? 3 : Rank <= 19 ? 4 : 5];
        }
        const int32 Expected[] = {27200, 6000, 4000, 2000, 600, 200};
        for (int32 I = 0; I < UE_ARRAY_COUNT(Ranks); ++I)
            bPass &= FMath::Abs(Ranks[I] - Expected[I]) < 350;
        const int32 Rank20 = Catalog.RankedCard(0, 20);
        bPass &= Catalog.Cards[Rank20].Atk == Game.Cards[0].Atk + 3800 &&
            Catalog.Cards[Rank20].Tributes() == 2 && Catalog.RankedCard(0, 21) == INDEX_NONE;
        Market.AddCredits(1000);
        bPass &= Market.Equip(ERiftLook::Gender, 1) && Market.Equip(ERiftLook::Body, 2) && !Market.Equip(ERiftLook::Hair, 20);
        Market.Wardrobe.Add(Market.WardrobeKey(ERiftLook::Hair, 20));
        bPass &= Market.Equip(ERiftLook::Hair, 20);
        const auto Save = MakeShared<FJsonObject>();
        Market.Save(Save);
        FRiftMarket Reload;
        FRiftDuel Fresh = Game;
        Reload.Load(Save, Fresh);
        bPass &= Reload.Credits == 1000 && Reload.Look == Market.Look && Reload.Wardrobe.Num() == 1 &&
            Reload.Copies.OrderIndependentCompareEqual(Market.Copies) && Reload.bCustomLook;
        for (const auto& Copy : Reload.Copies) bPass &= Fresh.Find(*Copy.Key) != INDEX_NONE;
        bPass &= Reload.Equip(ERiftLook::Gender, 0) && Reload.Value(ERiftLook::Hair) == 0 && !Reload.Owns(ERiftLook::Hair, 20);
        UE_LOG(LogTemp, Display, TEXT("RIFT_MARKET %s: packs=%d rank samples=%d,%d,%d,%d,%d,%d save round trip."),
            bPass ? TEXT("PASS") : TEXT("FAIL"), PackCount, Ranks[0], Ranks[1], Ranks[2], Ranks[3], Ranks[4], Ranks[5]);
        return bPass;
    }
}

ARiftMode::ARiftMode()
{
    HUDClass = ARiftHUD::StaticClass();
    DefaultPawnClass = nullptr;
    bStartPlayersAsSpectators = false;
}

void ARiftMode::BeginPlay()
{
    Super::BeginPlay();
#if PLATFORM_WINDOWS
    // Keep the render thread close to the current frame in VSync games.
    if (!GIsEditor && !FParse::Param(FCommandLine::Get(), TEXT("RiftDefaultQueue")))
    {
        auto* SyncSetting = IConsoleManager::Get().FindConsoleVariable(TEXT("r.VSync"));
        auto* LagSetting = IConsoleManager::Get().FindConsoleVariable(TEXT("r.OneFrameThreadLag"));
        if (SyncSetting && SyncSetting->GetInt() && LagSetting)
        {
            LagSetting->Set(0, ECVF_SetByGameSetting);
            UE_LOG(LogTemp, Display, TEXT("RIFT_QUEUE lag=%d"), LagSetting->GetInt());
        }
    }
#endif
    if (FParse::Param(FCommandLine::Get(), TEXT("RiftCheck")))
    {
        FRiftDuel Game;
        bool bPass = Game.Load();
        int32 Resolved = 0;
        if (bPass)
        {
            bool bOpenerPass = true;
            for (int32 Seed = 0; Seed < 200; ++Seed)
            {
                FRiftOpener O; O.Reset(Seed);
                bOpenerPass &= O.MashRate >= 10 && O.MashRate <= 23;
                for (int32 V : O.RivalValues) bOpenerPass &= V >= 61 && V <= 100;
                O.bTiming = false; O.Press(-0.01,1); O.Press(0,2); O.Press(2.99,1); O.Press(3,1);
                bOpenerPass &= O.Score() == 3 && O.RivalScore(3) == 3 * O.MashRate;
                O.bTiming = true; O.Press(0.475,2); O.Press(0.49,1); O.Press(0.9,1); O.Press(1.25,1); O.Press(2.4,1);
                bOpenerPass &= O.Score() == 225 && O.Stops.Num() == 3;
            }
            for (const int32 Opp : {0,Game.Crew[2],Game.Crew[4],Game.Boss})
                for (int32 First = 0; First < 2; ++First)
                {
                    Game.Start(Game.Starter(0),Game.EncounterDeck(Opp),false,31,Opp);
                    bOpenerPass &= Game.Seats[0].Hand.Num()==2 && Game.Seats[1].Hand.Num()==2;
                    Game.FirstDraw(First); Game.FirstDraw(1-First);
                    bOpenerPass &= Game.Active==First && Game.Seats[First].Hand.Num()==3 &&
                        Game.Seats[First].DrawPhases==1 && Game.Seats[1-First].Hand.Num()==2;
                }
            UE_LOG(LogTemp,Display,TEXT("RIFT_OPENER %s"), bOpenerPass ? TEXT("PASS") : TEXT("FAIL"));
            bPass &= bOpenerPass;
            {
                FRiftDuel Trial = Game;
                Trial.Start(Trial.Starter(0), Trial.EncounterDeck(0), false, 57, 0);
                Trial.Active = 1;
                auto& Cpu = Trial.Seats[1];
                Cpu.Hand.Reset();
                const int32 Before = Cpu.Deck.Num();
                const int32 Expected = Cpu.Deck[Before - 6];
                const bool Used = Trial.AiMain(0);
                const bool Correct = Used && Cpu.bMilledThisTurn && Cpu.Grave.Num() == 5 &&
                    Cpu.Deck.Num() == Before - 6 && Cpu.Hand.Num() == 1 && Cpu.Hand[0] == Expected &&
                    !Trial.MillDraw();
                UE_LOG(LogTemp, Display, TEXT("RIFT_CPU_MILL %s"), Correct ? TEXT("PASS") : TEXT("FAIL"));
                bPass &= Correct;
            }
            bPass &= CheckAddedSkills(Game);
            FRiftDuel Baseline = Game;
            for (auto& Card : Baseline.Cards) Card.Skill = 0;
            bPass &= CheckProgression(Baseline);
            int32 Totals[26] = {};
            bool bSkillsPass = true;
            for (int32 Show = 0; Show < 10; ++Show)
            {
                int32 Counts[26] = {};
                for (const auto& Card : Game.Cards)
                    if (Card.Series == Show)
                    {
                        if (Card.Skill < 1 || Card.Skill > 25) { bSkillsPass = false; continue; }
                        ++Counts[Card.Skill]; ++Totals[Card.Skill];
                    }
                int32 Pairs = 0;
                for (int32 S = 1; S <= 25; ++S) { bSkillsPass &= Counts[S] == 1 || Counts[S] == 2; Pairs += Counts[S] == 2; }
                bSkillsPass &= Pairs == 15;
            }
            for (int32 S = 1; S <= 25; ++S) bSkillsPass &= Totals[S] == 16;
            UE_LOG(LogTemp, Display, TEXT("RIFT_SKILL_DISTRIBUTION %s"), bSkillsPass ? TEXT("PASS") : TEXT("FAIL"));
            bPass &= bSkillsPass;
            bool bTeamPass = true;
            for (int32 Side = 0; Side < 2; ++Side)
            {
                Game.Start(Game.Starter(0), Game.Starter(1), false, 52);
                Game.Active = Side;
                Game.bBattle = true;
                FRiftSeat& Allies = Game.Seats[Side];
                FRiftSeat& Enemy = Game.Seats[1 - Side];
                for (int32 Slot = 0; Slot < 3; ++Slot) Allies.Units[Slot].Card = 0;
                const int32 Power = Game.Atk(Side, 0);
                const int32 Life = Enemy.LP;
                bTeamPass &= Game.DirectAttackers() == 3 && Game.TeamDirectAttack() == 3 * Power &&
                    Enemy.LP == Life - 3 * Power && Game.TeamDirectAttack() == 0;
                for (auto& Unit : Allies.Units) Unit.bSpent = false;
                Enemy.Units[0].Card = 0;
                Enemy.Units[0].DefDamage = Game.MaxDef(1 - Side, 0) - 1;
                bTeamPass &= Game.TeamDirectAttack() == 0 && Game.Attack(0, 0).bValid && Game.DirectAttackers() == 2;
                Enemy.LP = 1;
                bTeamPass &= Game.TeamDirectAttack() == 1 && Game.Winner == Side && Allies.Units[1].bSpent && Allies.Units[2].bSpent;
            }
            UE_LOG(LogTemp, Display, TEXT("RIFT_TEAM_DIRECT %s"), bTeamPass ? TEXT("PASS") : TEXT("FAIL"));
            bPass &= bTeamPass;
            {
                const int32 Randy = Game.Find(TEXT("crew-08"));
                const int32 Naz = Game.Find(TEXT("crew-09"));
                const int32 Scooby = Game.Find(TEXT("crew-scooby"));
                const int32 LP = Game.Find(TEXT("crew-lp"));
                Game.Start(Game.Starter(0), Game.Starter(1), false, 325);
                Game.Seats[0].Units[0].Card = Randy;
                Game.Seats[0].Units[1].Card = LP;
                Game.Seats[0].Grave = {Naz};
                Game.Seats[0].Deck.Add(Scooby);
                const int32 HandBefore = Game.Seats[0].Hand.Num();
                bool bCrewPass = Game.RecoverCrewCard(1, 3) && Game.Seats[0].Hand.Num() == HandBefore + 1 &&
                    Game.Seats[0].Hand.Last() == Naz && !Game.Seats[0].Grave.Contains(Naz) && !Game.RecoverCrewCard(1, 2);
                Game.Seats[1].Units[0].Card = Naz;
                Game.Seats[1].Units[1].Card = Scooby;
                Game.Seats[1].Units[2].Card = Scooby;
                const int32 StunCard = Game.Cards.IndexOfByPredicate([](const FRiftCard& Card)
                    { return Card.Kind == ERiftKind::Magic && Card.Effect == ERiftEffect::Stun; });
                Game.Seats[0].Magic[0] = StunCard;
                bCrewPass &= Game.ActivateMagic(0, 1) && Game.Seats[1].Units[1].Stun == 0;
                Game.bBattle = true;
                const int32 HalfPower = Game.Atk(0, 0) / 2;
                const FRiftBattle Spread = Game.Attack(0, FRiftDuel::SpreadTarget);
                bCrewPass &= Spread.bValid && Spread.HitLanes == 7 && Spread.EvadedLanes == 1 &&
                    Game.Seats[1].Units[0].DefDamage == 0 && Game.Seats[1].Units[1].DefDamage == HalfPower &&
                    Game.Seats[1].Units[2].DefDamage == HalfPower;
                Game.Seats[0].Units[0].bSpent = false;
                const FRiftBattle FollowUp = Game.Attack(0, 0);
                bCrewPass &= FollowUp.bValid && FollowUp.EvadedLanes == 0 && FollowUp.DefLoss > 0;
                UE_LOG(LogTemp, Display, TEXT("RIFT_CHECK MYWAY %s"), bCrewPass ? TEXT("PASS") : TEXT("FAIL"));
                bPass &= bCrewPass;
            }
            for (int32 Series = 0; Series < 10; ++Series)
            {
                const bool bLegal = Game.LegalDeck(Game.Starter(Series));
                const bool bHasAce = Game.Cards.ContainsByPredicate([Series](const FRiftCard& Card)
                {
                    return Card.Series == Series && Card.Kind == ERiftKind::Character && Card.Atk > 4000 && Card.Def > 4000;
                });
                if (!bLegal) UE_LOG(LogTemp, Error, TEXT("Rift starter failed: %d"), Series);
                bPass &= bLegal && bHasAce;
            }
            {
                FRiftDuel Probe = Game;
                Probe.Start(Probe.Starter(0), Probe.Starter(1), false, 325);
                for (auto& C : Probe.Cards) C.Skill = 0;
                Probe.Seats[0].Units[0].Card = Probe.Find(TEXT("crew-08"));
                Probe.Seats[1].Units[0].Card = Probe.Find(TEXT("crew-09"));
                for (int32 I : {1,2}) Probe.Seats[1].Units[I].Card = Probe.Find(TEXT("crew-scooby"));
                Probe.bBattle = true;
                bool bOk25 = Probe.CanSpreadAttack(0);
                if (bOk25)
                {
                    for (int32 I : {1,2})
                    {
                        auto& U = Probe.Seats[1].Units[I];
                        U.bWard = I == 1;
                        U.DefDamage = FMath::Max(0, Probe.MaxDef(1,I) - 1);
                    }
                    const uint64 Prior = Probe.ResolutionSerial;
                    const FString Preview25 = Probe.Forecast(0, FRiftDuel::SpreadTarget, true);
                    bOk25 &= !Preview25.IsEmpty() && Probe.ResolutionSerial == Prior;
                    const auto Shot25 = Probe.Attack(0, FRiftDuel::SpreadTarget);
                    uint64 Seen25 = Prior;
                    bOk25 &= Shot25.bValid && Shot25.Lanes[0].bEvaded && Shot25.Lanes[1].bWard &&
                        Shot25.Lanes[1].After == 1 && Shot25.Lanes[2].bFallen &&
                        RiftCombat25::Accept(Shot25.ResolutionId, Seen25) &&
                        !RiftCombat25::Accept(Shot25.ResolutionId, Seen25) &&
                        !Probe.Attack(0, FRiftDuel::SpreadTarget).bValid && Probe.ResolutionSerial == Seen25;
                }
                UE_LOG(LogTemp, Display, TEXT("RIFT_CHECK R25 %s"), bOk25 ? TEXT("PASS") : TEXT("FAIL"));
                bPass &= bOk25;
            }
            // This scripted fixture measures printed abilities and exact base damage.
            for (auto& Card : Game.Cards) Card.Skill = 0;
            Game.Start(Game.Starter(0), Game.Starter(2), true, 741, INDEX_NONE, true);
            bPass &= !Game.Summon(0, 0, 0, 1.0);
            bPass &= Game.Summon(0, 2, 0, 1.0);
            bPass &= Game.SetMagic(1, 0) && Game.ActivateMagic(0, 0);
            // Three Trigun units give 30% resonance. July City adds a fourth match and its own theater bonus.
            bPass &= Game.Atk(0, 0) == 3487;
            bPass &= Game.PlayField(2) && Game.Atk(0, 0) == 4316 && Game.Def(0, 0) == 3276;
            bPass &= Game.Atk(1, 0) == 5460;
            Game.BeginBattle();
            bPass &= !Game.Attack(0, INDEX_NONE).bValid;
            const auto Result = Game.Attack(0, 0);
            bPass &= Result.bValid && Result.DefLoss == 4316 && Result.LifeLoss == 0 && Game.Def(1, 0) == 604;
            bPass &= Game.Seats[0].LP == FRiftSeat::StartingLP && Game.Seats[1].LP == FRiftSeat::StartingLP && Game.Def(0, 0) == 3276;
            bPass &= !Game.Attack(0, 0).bValid;
            const auto Finish = Game.Attack(1, 0);
            bPass &= Finish.bValid && Finish.DefLoss == 604 && Finish.Fallen != INDEX_NONE && Game.Seats[1].Units[0].Card == INDEX_NONE;
            bPass &= Game.Seats[1].LP == FRiftSeat::StartingLP;
            Game.EndTurn();
            bPass &= Game.Active == 1 && !Game.bBattle && Game.Seats[1].Hand.Num() == 6;

            Game.Start(Game.Starter(0), Game.Starter(2), true, 741, INDEX_NONE, true);
            Game.Seats[0].Units[1].DefDamage = 500;
            Game.Seats[0].Units[1].AtkBonus = 200;
            bPass &= !Game.SacrificeAlly(0, 0) && Game.SacrificeAlly(0, 1);
            // Wolfwood transfers 3,780 ATK and 2,380 current DEF, leaving Vash with one Trigun match.
            bPass &= Game.Atk(0, 0) == 6358 && Game.Def(0, 0) == 4763 && Game.Seats[0].Grave.Contains(3);
            bPass &= Game.Summon(0, 1, 0, 1.0) && !Game.SacrificeAlly(0, 1);
            Game.EndTurn();
            Game.EndTurn();
            bPass &= Game.CanSacrificeAlly(0, 1);
            Game.BeginBattle();
            bPass &= !Game.SacrificeAlly(0, 1);

            Game.Start(Game.Starter(0), Game.Starter(2), true, 741, INDEX_NONE, true);
            Game.EndTurn();
            Game.BeginBattle();
            const auto Saved = Game.Attack(0, 0);
            bPass &= Saved.bWardSaved && Game.Def(0, 0) == 1 && !Game.Seats[0].Units[0].bWard;
            bPass &= Game.Attack(1, 0).Fallen == 0 && Game.Seats[0].Grave.Contains(0);
            Game.EndTurn();
            Game.Destroy(1, 0);
            Game.Destroy(1, 1);
            Game.BeginBattle();
            bPass &= Game.Attack(1, INDEX_NONE).LifeLoss == 3245 && Game.Seats[1].LP == 16755;
            UE_LOG(LogTemp, Display, TEXT("RIFT_COMBAT: LP=%d DEF damage, destruction, Ward, direct attacks and Vash sacrifice checked."),
                FRiftSeat::StartingLP);

            for (int32 Series = 0; Series < 10; ++Series)
            {
                if (Series == 0) Game.AssignSkills();
                Game.Start(Game.Starter(Series), Game.Starter((Series + 1) % 10), false, Series + 17);
                for (int32 Turn = 0; Turn < 120 && Game.Winner == INDEX_NONE; ++Turn)
                {
                    for (int32 Move = 0; Move < 20 && Game.AiMain(Turn); ++Move)
                        while (Game.PendingSkill) Game.ResolveSkill(INDEX_NONE);
                    Game.BeginBattle();
                    while (Game.AiBattle().bValid) {}
                    Game.EndTurn();
                }
                Resolved += Game.Winner != INDEX_NONE;
            }
            bPass &= Resolved == 10;

            const auto Bank = Game.StarterBank();
            const auto Starter = Game.RandomStarter(57);
            int32 OwnedPerSeries[10] = {};
            for (const int32 Card : Bank) ++OwnedPerSeries[Game.Cards[Card].Series];
            for (const int32 Count : OwnedPerSeries) bPass &= Count == 5;
            bPass &= Bank.Num() == 50 && TSet<int32>(Bank).Num() == 50;
            bPass &= Starter.Num() == 30 && TSet<int32>(Starter).Num() == 30 && Game.LegalDeck(Starter);
            for (const int32 Card : Starter) bPass &= Bank.Contains(Card);
            bPass &= Starter != Game.RandomStarter(74);

            int32 LegalEncounters = 0;
            TSet<FString> DeckLists;
            for (int32 Id = 0; Id < 250; ++Id)
            {
                auto Deck = Game.EncounterDeck(Id);
                if (Game.LegalDeck(Deck) && Deck.Contains(Id)) ++LegalEncounters;
                Deck.Sort();
                FString Key;
                for (const int32 Card : Deck) Key += FString::FromInt(Card) + TEXT(",");
                DeckLists.Add(Key);
            }
            bPass &= LegalEncounters == 250 && DeckLists.Num() == 10;
            bool bAceDecksPass = true;
            int32 AceDecks = 0;
            for (int32 Id = 0; Id < Game.Cards.Num(); ++Id)
            {
                if (Id >= 250 && Id != Game.Boss &&
                    (!Game.Crew.Contains(Id) || Id == Game.Crew[21] || Id == Game.Crew[22])) continue;
                const auto Deck = Game.EncounterDeck(Id);
                bAceDecksPass &= Game.LegalDeck(Deck) && Deck.Num() == 40;
                for (int32 Card = 0; Card < Game.Cards.Num(); ++Card)
                    if (Game.Cards[Card].Base == Card && Game.Cards[Card].Series == Game.Cards[Id].Series)
                        bAceDecksPass &= Deck.Contains(Card);
                for (int32 Card : Deck)
                    bAceDecksPass &= Game.Cards[Card].Series == Game.Cards[Id].Series ||
                        (Game.Cards[Id].Series == 10 && Game.Cards[Card].Kind == ERiftKind::Magic);
                ++AceDecks;
            }
            UE_LOG(LogTemp, Display, TEXT("RIFT_ACE_DECKS %s: checked %d themed decks."),
                bAceDecksPass ? TEXT("PASS") : TEXT("FAIL"), AceDecks);
            bPass &= bAceDecksPass;
            FRiftCampaign Story;
            Story.New();
            bPass &= !Story.Advance(Game);
            for (int32 World = 0; World < 10; ++World)
            {
                for (int32 I = 0; I < FRiftCampaign::Encounters; ++I)
                    Story.Victories.Add(Game.Cards[Story.RivalAt(I, Game)].Id);
                bPass &= Story.Advance(Game);
            }
            bPass &= Story.Chapter == 10 && Story.CanFight(Game.Crew[9], Game) && !Story.CanFight(Game.Boss, Game);
            for (int32 I = 9; I >= 0; --I)
            {
                bPass &= Story.CanFight(Game.Crew[I], Game) && Game.LegalDeck(Game.EncounterDeck(Game.Crew[I]));
                Story.Victories.Add(Game.Cards[Game.Crew[I]].Id);
            }
            bPass &= !Story.CanFight(Game.Boss, Game);
            for (const TCHAR* GuardId : {TEXT("crew-lp"), TEXT("crew-scooby")})
            {
                const int32 Guard = Game.Find(GuardId);
                bPass &= Story.CanFight(Guard, Game) && Game.LegalDeck(Game.EncounterDeck(Guard));
                Story.Victories.Add(GuardId);
            }
            bPass &= Story.CanFight(Game.Boss, Game) && !Story.FloorCleared(Game);
            Story.bSawCredits = true;
            for (int32 Floor = 1; Floor <= 11; ++Floor)
            {
                Story.CastleFloor = Floor;
                const int32 Crew = Story.CastleRival(Game);
                bPass &= Story.CanFight(Crew, Game) && !Story.FloorCleared(Game) && Game.LegalDeck(Game.EncounterDeck(Crew));
                Story.Victories.Add(Game.Cards[Crew].Id);
                bPass &= Story.FloorCleared(Game);
            }
            UE_LOG(LogTemp, Display, TEXT("RIFT_FINALE: verified crew 10 through 1, credits gate and floors 1 through 11."));

            Game.Start(Starter, Game.EncounterDeck(Game.Boss), false, 621, Game.Boss);
            Game.EndTurn();
            Game.Seats[1].DrawPhases = 3;
            bPass &= !Game.SummonBoss(3.0);
            Game.Seats[1].DrawPhases = 4;
            Game.Seats[1].Deck.RemoveSingle(Game.Boss);
            Game.Seats[1].Hand.RemoveSingle(Game.Boss);
            Game.Seats[1].Grave.Add(Game.Boss);
            Game.Seats[0].Units[0].Card = 0;
            Game.Seats[0].Units[1].Card = 1;
            Game.Seats[0].Units[2].Card = 2;
            Game.Seats[0].Magic[0] = 250;
            Game.Seats[0].Magic[1] = 251;
            Game.Seats[0].Magic[2] = 252;
            bPass &= Game.SummonBoss(4.0) && Game.Seats[0].LP == FRiftSeat::StartingLP - 6000 && !Game.Seats[1].Grave.Contains(Game.Boss);
            const int32 Prior = Game.Seats[1].LP;
            Game.BeginBattle();
            bPass &= Game.Atk(1, 0) == Game.Def(1, 0) && Game.Atk(1, 0) == (Prior - Game.Seats[1].LP) * 12;
            Game.EndTurn();
            Game.Seats[1].Units[0].BossPower = 1000;
            Game.bBattle = true;
            bPass &= Game.Attack(0, 0).bImmune && Game.Def(1, 0) == 0 && Game.Seats[1].Units[0].Card == Game.Boss;
            UE_LOG(LogTemp, Display, TEXT("RIFT_STORY: bank=%d starter=%d encounters=%d uniqueDecks=%d finalChapter=%d"),
                Bank.Num(), Starter.Num(), LegalEncounters, DeckLists.Num(), Story.Chapter);
        }
        const int32 FailedTrial = RiftTrials::CheckAll();
        bPass &= FailedTrial == 0;
        UE_LOG(LogTemp, Display, TEXT("RIFT_TRIALS %s: count=%d failed=%d"),
            FailedTrial == 0 ? TEXT("PASS") : TEXT("FAIL"), RiftTrials::Total, FailedTrial);
        UE_LOG(LogTemp, Display, TEXT("RIFT_CHECK %s: base cards=%d crew cards=%d starters=10 resolved=%d"), bPass ? TEXT("PASS") : TEXT("FAIL"), Game.Boss, Game.Crew.Num(), Resolved);
        FPlatformMisc::RequestExitWithStatus(false, bPass ? 0 : 1);
    }
}

void ARiftHUD::BeginPlay()
{
    Super::BeginPlay();
#if PLATFORM_WINDOWS
    // Keep the render thread close to the current frame in VSync games.
    if (!GIsEditor && !FParse::Param(FCommandLine::Get(), TEXT("RiftDefaultQueue")))
    {
        auto* SyncSetting = IConsoleManager::Get().FindConsoleVariable(TEXT("r.VSync"));
        auto* LagSetting = IConsoleManager::Get().FindConsoleVariable(TEXT("r.OneFrameThreadLag"));
        if (SyncSetting && SyncSetting->GetInt() && LagSetting)
        {
            LagSetting->Set(0, ECVF_SetByGameSetting);
            UE_LOG(LogTemp, Display, TEXT("RIFT_QUEUE lag=%d"), LagSetting->GetInt());
        }
    }
#endif
    bAudioDisabled = FParse::Param(FCommandLine::Get(), TEXT("nosound")) || IsRunningDedicatedServer();
    if (APlayerController* PC = GetOwningPlayerController())
    {
        PC->bShowMouseCursor = true;
        FInputModeGameAndUI Input;
        Input.SetHideCursorDuringCapture(false);
        Input.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
        PC->SetInputMode(Input);
    }
    bReady = Duel.Load() && LoadGlyphs() && Overworld.Load();
    if (bReady)
    {
        StarterBank = Duel.StarterBank();
        LoadOptions();
        PreloadCombatFx();
        Campaign.Load(Duel);
        Draft = StarterForPlayer(FMath::Rand());
        LoadDeck();
        if (CanUseDeck(UserDeck)) Draft = UserDeck;
        bAutoReview = FParse::Value(FCommandLine::Get(), TEXT("RiftReview="), LastScreenRequest);
        bStoryReview = FParse::Value(FCommandLine::Get(), TEXT("RiftStoryReview="), LastScreenRequest);
        bWorldReview = FParse::Value(FCommandLine::Get(), TEXT("RiftWorldReview="), LastScreenRequest);
        bFilmReview = FParse::Value(FCommandLine::Get(), TEXT("RiftFilmReview="), LastScreenRequest);
        bStoryReview |= bFilmReview;
        bPopulationReview = FParse::Value(FCommandLine::Get(), TEXT("RiftPopulationReview="), LastScreenRequest);
        bGamecastReview = FParse::Value(FCommandLine::Get(), TEXT("RiftGamecastReview="), LastScreenRequest);
        FParse::Value(FCommandLine::Get(), TEXT("RiftChapter="), WorldReviewChapter);
        WorldReviewChapter = FMath::Clamp(WorldReviewChapter, 0, FRiftCampaign::Chapters);
        bStoryReview |= bWorldReview || bGamecastReview || bPopulationReview;
        bMenuReview = FParse::Value(FCommandLine::Get(), TEXT("RiftMenuReview="), LastScreenRequest);
        bMarketReview = FParse::Value(FCommandLine::Get(), TEXT("RiftMarketReview="), LastScreenRequest);
        bAvatarReview = FParse::Value(FCommandLine::Get(), TEXT("RiftAvatarReview="), LastScreenRequest);
        bStoryReview |= bAvatarReview;
        bPadReview = FParse::Param(FCommandLine::Get(), TEXT("RiftPadReview"));
        FParse::Value(FCommandLine::Get(), TEXT("RiftFieldReview="), FieldReview);
        FParse::Value(FCommandLine::Get(), TEXT("RiftMotion="), MotionDir);
        if (!MotionDir.IsEmpty())
        {
            IFileManager::Get().MakeDirectory(*MotionDir,true);
            bReviewTitle=FParse::Param(FCommandLine::Get(),TEXT("RiftTitleCheck"));
            bReviewSharedTitle=bReviewTitle && FParse::Param(FCommandLine::Get(),TEXT("RiftSharedTitle"));
            bAutoReview=true; bFolio=!bReviewTitle; bCompactCinematics=true;
            bReducedMotion=bReduceFlashes=bPlainBoard=bFixedBackdrop=bLowEffects=false;
            bAttackCaptions=true;
            MusicVolume=VoiceVolume=0; FxVolume=80;
        }
        bLaunchCheck = FParse::Param(FCommandLine::Get(), TEXT("RiftSocketCheck"));
        bAutoReview |= bLaunchCheck;
        Start(true);
        if (bFolio || !FieldReview.IsEmpty()) WarmFolio();
        if (!FieldReview.IsEmpty() && FParse::Param(FCommandLine::Get(),TEXT("RiftQuietCheck")))
            bReducedMotion=bReduceFlashes=bAttackCaptions=true;
        if (!FieldReview.IsEmpty()) { bFolio = true; NextShot = Now + 1.5; IFileManager::Get().MakeDirectory(*FieldReview, true); }
        if (!bAutoReview) View = EView::Home;
        ReviewAt = Now + 2.0;
    }
    else UE_LOG(LogTemp, Error, TEXT("Jump Rift failed to load its 400-card catalog."));
}

void ARiftHUD::Start(bool Practice)
{
    bArcadeEncounter = false;
    ResidentOpponent = INDEX_NONE;
    bPractice = Practice;
    bResultRecorded = bEarnedCard = false;
    Encounter = INDEX_NONE;
    Seed = FMath::Rand();
    Duel.Start(Practice ? Duel.Starter(0) : Draft, Duel.EncounterDeck((Practice ? 2 : Rival) * FRiftCampaign::Encounters), Practice, Seed, INDEX_NONE, bAutoReview);
    Opener.Reset(Seed);
    StartVersus();
    Opener.bPending = !bAutoReview;
    ResetSelection();
    View = EView::Duel;
    Hint.Reset();
    for (auto& Counts : FighterStrikes) Counts.Reset();
    PresentedResolution = 0;
    LastBattle = {};
    FxAt = TheaterAt = MotionAt = -100.0;
    HandEntered.Init(-100.0, Duel.Seats[0].Hand.Num());
}

#include "RiftDeckText.inl"

void ARiftHUD::CloseDeckImport()
{
    ImportCards.Reset();
    ImportAdded.Reset();
    ImportRemoved.Reset();
    ImportMissing.Reset();
    ImportError.Reset();
    ImportPage=0;
    bImportOpen=false;
    PendingMenuClick.Reset();
    PadFocus.Reset();
}

int32 ARiftHUD::ImportPages() const
{
    return FMath::Max(1,(FMath::Max(ImportRemoved.Num(),FMath::Max(ImportAdded.Num(),ImportMissing.Num()))+9)/10);
}

void ARiftHUD::BeginDeckImport(const FString& Text)
{
    CloseDeckImport();
    bImportOpen=true;
    if(!ParseRiftDeck(Text,Duel,ImportCards,ImportError)) return;
    for(const int32 Id : ImportCards)
    {
        if(!Draft.Contains(Id)) ImportAdded.Add(Id);
        if(OwnCopies(Id)<1) ImportMissing.Add(Id);
    }
    for(const int32 Id : Draft) if(!ImportCards.Contains(Id)) ImportRemoved.Add(Id);
}

void ARiftHUD::LoadDeck()
{
    const FString Path=FPaths::ProjectSavedDir()/TEXT("RiftDeck.txt");
    const int64 Bytes=IFileManager::Get().FileSize(*Path);
    if(Bytes<0) return; // First launch has no saved Arcade deck.
    FString Source;
    if(Bytes==0 || Bytes>16384 || !FFileHelper::LoadFileToString(Source,*Path))
    {
        UE_LOG(LogTemp,Warning,TEXT("Arcade deck unreadable or outside the 16 KiB limit."));
        return;
    }

    // Count before splitting or looking up IDs. Accept LF and CRLF, with or without a final newline.
    int32 Rows=0;
    bool InRow=false;
    for(int32 I=0; I<Source.Len(); ++I)
    {
        const TCHAR C=Source[I];
        if(C=='\r' || C=='\n') InRow=false;
        else if(C==0)
        {
            UE_LOG(LogTemp,Warning,TEXT("Arcade deck contains an invalid character."));
            return;
        }
        else if(!InRow)
        {
            InRow=true;
            if(++Rows>40) break;
        }
    }
    if(Rows<30 || Rows>40)
    {
        UE_LOG(LogTemp,Warning,TEXT("Arcade deck must contain 30 to 40 entries."));
        return;
    }
    TArray<FString> Ids;
    Source.ParseIntoArrayLines(Ids);
    TArray<int32> Parsed;
    for(const FString& Id : Ids)
    {
        const int32 Index=Duel.Find(*Id);
        if(Index==INDEX_NONE)
        {
            UE_LOG(LogTemp,Warning,TEXT("Arcade deck contains an unknown card at entry %d."),Parsed.Num()+1);
            return;
        }
        Parsed.Add(Index);
    }
    if(CanUseDeck(Parsed)) UserDeck=MoveTemp(Parsed);
    else UE_LOG(LogTemp,Warning,TEXT("Arcade deck failed ownership or duplicate checks."));
}

bool ARiftHUD::SaveDeck()
{
    if(!CanUseDeck(Draft)) return false;
    FString Saved;
    for(const int32 Card : Draft) Saved+=Duel.Cards[Card].Id+TEXT("\n");
    const FString Path=FPaths::ProjectSavedDir()/TEXT("RiftDeck.txt");
    const FString Stage=Path+TEXT(".")+FGuid::NewGuid().ToString()+TEXT(".tmp");
    IFileManager& Files=IFileManager::Get();
    FString Verify;
    bool Ready=FFileHelper::SaveStringToFile(Saved,*Stage,FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM)
        && Files.FileSize(*Stage)<=16384 && FFileHelper::LoadFileToString(Verify,*Stage)
        && Saved.Equals(Verify,ESearchCase::CaseSensitive);
    if(Ready)
    {
#if PLATFORM_WINDOWS
        // A generic replace can delete the old save before renaming the new one.
        const FString From=Files.ConvertToAbsolutePathForExternalAppForWrite(*Stage);
        const FString To=Files.ConvertToAbsolutePathForExternalAppForWrite(*Path);
        Ready=::MoveFileExW(*From,*To,MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)!=0;
#else
        Ready=Files.Move(*Path,*Stage,true);
#endif
    }
    if(!Ready)
    {
        Files.Delete(*Stage,false,true,true);
        return false;
    }
    UserDeck=Draft;
    return true;
}

void ARiftHUD::RefreshCollection()
{
    Collection.Reset();
    for (int32 Id = 0; Id < Duel.Cards.Num(); ++Id)
        if (bDeckOnly ? Draft.Contains(Id) : bBankOnly ? OwnCopies(Id) > 0 :
            Duel.Cards[Id].Series == Shelf && (Id <= Duel.Boss || OwnCopies(Id) > 0)) Collection.Add(Id);
    Page = FMath::Clamp(Page, 0, FMath::Max(0, (Collection.Num() - 1) / 10));
    if (!Collection.IsEmpty() && !Collection.Contains(Inspect)) Inspect = Collection[0];
}

void ARiftHUD::ResetSelection()
{
    TheaterPreviewCard=INDEX_NONE;
    SelectedHand = SelectedUnit = SelectedMagic = INDEX_NONE;
    Tributes = 0;
    bChoosingSacrifice = false;
    bChoosingTwinReturn = false;
}

bool ARiftHUD::Locked() const
{
    if (bMagicFx && FxCard == Duel.Boss && FxSide == 1 && FxTarget == INDEX_NONE)
        return Now - FxAt < (bCompactCinematics ? RiftRvsVisual::ShortIntroSeconds : RiftRvsVisual::FullIntroSeconds);
    if (!bMagicFx && LastBattle.bValid && Duel.Cards.IsValidIndex(LastBattle.Card))
    {
        const auto& Attacker = Duel.Cards[LastBattle.Card];
        return Now - FxAt < AttackCutSeconds() + FMath::Max(1.14, Attacker.PostFrames * Attacker.PostMs / 1000.0);
    }
    return Now - FxAt < (bMagicFx ? FMath::Max(0.74f, AttackClipSeconds) : AttackCutSeconds() + 0.8);
}

void ARiftHUD::Message(FString NewHint)
{
    Hint = MoveTemp(NewHint);
    HintUntil = Now + 3.2;
}

FString ARiftHUD::TheaterKey() const
{
    if (Encounter == Duel.Boss && Duel.Field == INDEX_NONE) return TEXT("overworld/gridiron");
    if (Duel.Crew.Contains(Encounter) && Duel.Field == INDEX_NONE)
        return TEXT("rvs-crew");
    if (Duel.Field == INDEX_NONE)
    {
        if (Encounter == Duel.Boss) return TEXT("rift_boss");
        if (Encounter != INDEX_NONE)
        {
            const int32 World = bArcadeEncounter ? Duel.Cards[Encounter].Series : Campaign.Chapter;
            return FString::Printf(TEXT("world%d_%d"), World, World == 5 ? 1 : 0);
        }
        return bPractice ? TEXT("arena") : FString::Printf(TEXT("world%d_0"), Rival);
    }
    const FRiftCard& Card = Duel.Cards[Duel.Field];
    return FString::Printf(TEXT("world%d_%d"), Card.Series, Card.Variant);
}

void ARiftHUD::TheaterChanged(const FString& OldKey)
{
    PreviousTheater = OldKey;
    TheaterAt = Now;
}

void ARiftHUD::UpdateHand(int32 PreviousCount)
{
    if (Duel.Seats[0].Hand.Num() > PreviousCount) DeckDrawAt = Now;
    HandEntered.SetNum(Duel.Seats[0].Hand.Num());
    for (int32 I = FMath::Max(0, PreviousCount); I < HandEntered.Num(); ++I) HandEntered[I] = Now;
}

void ARiftHUD::MoveCard(int32 Id, int32 Hand, int32 Count, FVector2D Target)
{
    const float Step = FMath::Min(135.0f, 820.0f / FMath::Max(1, Count - 1));
    MotionCard = Id;
    MotionFrom = FVector2D(755 + (Hand - (Count - 1) * 0.5f) * Step, 812);
    MotionTo = Target;
    MotionAt = Now;
    if (!bReducedMotion) BankFx(TEXT("move"), TEXT("draw"), .38f);
}

void ARiftHUD::BeginImpact(FRiftBattle Battle)
{
    // The rules have committed this result. Playback must never call Attack again.
    if (!Battle.bValid || !RiftCombat25::Accept(Battle.ResolutionId, PresentedResolution)) return;
    const auto& Attacker=Duel.Cards[Battle.Card];
    for(int32 I=0;I<FMath::Min(Attacker.PostFrames,4);++I)
        QueueArt(FString::Printf(TEXT("post/%s_%03d"),*Duel.Cards[Attacker.Base].Id,I));
    if(bReducedMotion && Attacker.PostFrames>4)
        for(int32 Index : {Attacker.PostFrames/2,Attacker.PostFrames-1})
            QueueArt(FString::Printf(TEXT("post/%s_%03d"),*Duel.Cards[Attacker.Base].Id,Index));
    const bool SkipClip=bCompactCinematics || bReducedMotion || bReduceFlashes;
    AttackVariation = ++FighterStrikes[Battle.Side].FindOrAdd(Attacker.Base);
    ++StrikeNumber;
    UE_LOG(LogTemp, Verbose, TEXT("RIFT_RESOLVE id=%llu strike=%llu"),
        (unsigned long long)Battle.ResolutionId, (unsigned long long)StrikeNumber);
    LastBattle = MoveTemp(Battle);
    FString Frames;
    const FString& BaseId = Duel.Cards[Duel.Cards[LastBattle.Card].Base].Id;
    AttackClipSeconds = !SkipClip && FFileHelper::LoadFileToString(Frames,
        *(FPaths::ProjectContentDir() / TEXT("Duel/Art/video/attacks") / BaseId / TEXT("frames.txt")))
        ? FMath::Clamp(FCString::Atoi(*Frames), 0, 240) / 12.0f : 0.0f;
    BattleLead = SkipClip ? 0.f : FMath::Max(1.15f, AttackClipSeconds);
    FxAt = Now;
    bMagicFx = false;
    StrikeAudio(0., true);
    QueueVoice(LastBattle.Card, TEXT("attack"));
}

void ARiftHUD::MagicImpact(int32 Card, int32 Side, int32 TargetSide, int32 Target)
{
    FxCard = Card;
    FxSide = Side;
    FxTarget = Target;
    FxTargetSide = TargetSide;
    bMagicFx = true;
    AttackClipSeconds = 0.0f;
    if (!bCompactCinematics && !bReducedMotion && !bReduceFlashes && Duel.Cards.IsValidIndex(Card) && Duel.Cards[Card].Kind == ERiftKind::Magic)
    {
        FString Frames;
        const FString Clip = TEXT("Duel/Art/video/card-previews/") + Duel.Cards[Duel.Cards[Card].Base].Id;
        if (FFileHelper::LoadFileToString(Frames, *(FPaths::ProjectContentDir() / Clip / TEXT("frames.txt"))))
            AttackClipSeconds = FMath::Clamp(FCString::Atoi(*Frames), 0, 240) / 12.0f;
    }
    FxAt = Now;
}

void ARiftHUD::UpdateAi()
{
    if (Duel.Active != 1 || Duel.Winner != INDEX_NONE || Now < AiAt || Locked() || View != EView::Duel) return;
    AiAt = Now + 0.68;
    if (!Duel.bBattle)
    {
        const int32 OldField = Duel.Field, Before = Duel.Seats[1].Grave.Num();
        const bool bBossReady = Duel.CanSummonBoss();
        const FString OldKey = TheaterKey();
        if (Duel.AiMain(Now))
        {
            if (bBossReady && !Duel.CanSummonBoss())
                for (int32 Slot = 0; Slot < 3; ++Slot)
                    if (Duel.Seats[1].Units[Slot].Card == Duel.Boss) MagicImpact(Duel.Boss, 1, 1, Slot);
            if (OldField != Duel.Field) TheaterChanged(OldKey);
            else if (Before < Duel.Seats[1].Grave.Num() && Duel.Cards[Duel.Seats[1].Grave.Last()].Kind == ERiftKind::Magic)
                MagicImpact(Duel.Seats[1].Grave.Last(), 1, 1, INDEX_NONE);
            return;
        }
        bOfferedRivalTeamAttack = false;
        Duel.BeginBattle(BossPayment);
        Duel.Log(TEXT("Rival entered Battle."));
        return;
    }
    if (!bOfferedRivalTeamAttack && Duel.DirectAttackers())
    {
        bOfferedRivalTeamAttack = true;
        AiAt = Now + 3.0;
        return;
    }
    const FRiftBattle Result = Duel.AiBattle();
    if (Result.bValid) { BeginImpact(Result); return; }
    const int32 Before = Duel.Seats[0].Hand.Num();
    Duel.EndTurn();
    UpdateHand(Before);
}

// Review scripts advance before the HUD draws. Refuse a mislabeled image if
// a click was blocked, a transition is late, or another request owns this frame.
void ARiftHUD::CaptureReview(const FString& Path, EView Expected, bool bState)
{
    if(!bReady || View!=Expected || !bState || FScreenshotRequest::IsScreenshotRequested())
    {
        UE_LOG(LogTemp,Error,TEXT("RIFT_CAPTURE rejected %s step=%d expected=%d actual=%d state=%d"),
            *FPaths::GetCleanFilename(Path),ReviewStep,int32(Expected),int32(View),int32(bState));
        FPlatformMisc::RequestExitWithStatus(false,4);
        return;
    }
    FScreenshotRequest::RequestScreenshot(Path,false,false);
}

void ARiftHUD::UpdateReview()
{
    if (!bAutoReview || Now < ReviewAt) return;
    const FString Dir = FPaths::ConvertRelativePathToFull(LastScreenRequest);
    IFileManager::Get().MakeDirectory(*Dir, true);
    const auto Shot = [this,&Dir](const TCHAR* Name, EView Expected, bool bState=true)
    {
        CaptureReview(Dir / Name, Expected, bState);
    };
    if(FParse::Param(FCommandLine::Get(),TEXT("RiftDeckCheck")))
    {
        // Isolated review fixtures. Never save the edited deck or award progress.
        auto& Seat=Duel.Seats[0];
        const auto Fail=[this]()
        {
            UE_LOG(LogTemp,Error,TEXT("RIFT_WORKSHOP failed step %d"),ReviewStep-1);
            FPlatformMisc::RequestExitWithStatus(false,4);
        };
        ReviewAt=Now+.75;
        switch(ReviewStep++)
        {
            case 0:
                if(View!=EView::Duel || !Duel.CanSacrificeAlly(0,1)) return Fail();
                SelectZone(0,0);
                Click({{},EAction::Sacrifice,0,0});
                break;
            case 1:
                if(!bChoosingSacrifice) return Fail();
                Shot(TEXT("sacrifice.png"), EView::Duel, bChoosingSacrifice); break;
            case 2:
                ResetSelection();
                Seat.Deck.RemoveAll([this](int32 Id){ return Duel.Cards[Id].Skill==13; });
                if(Seat.Deck.Num()<7) return Fail();
                Seat.Deck.SetNum(7);
                break;
            case 3: Shot(TEXT("seven.png"), EView::Duel, Seat.Deck.Num()==7 && !Seat.bMilledThisTurn); break;
            case 4:
                Click({{},EAction::MillDraw,0,0});
                if(Seat.Deck.Num()!=1 || Seat.Grave.Num()!=5 || !Seat.bMilledThisTurn || Seat.Hand.Num()!=6) return Fail();
                break;
            case 5: Shot(TEXT("one.png"), EView::Duel, Seat.Deck.Num()==1 && Seat.bMilledThisTurn); break;
            case 6: Duel.Draw(0); break;
            case 7:
                if(Seat.Deck.Num()!=0 || Seat.Hand.Num()!=7) return Fail();
                Shot(TEXT("empty.png"), EView::Duel, Seat.Deck.IsEmpty()); break;
            case 8:
                if(!Duel.Crew.IsValidIndex(22) || !Duel.Cards.IsValidIndex(Duel.TwinEmbraceCard)) return Fail();
                Seat.Units[0].Card=Duel.Crew[21];
                Seat.Units[1].Card=Duel.Crew[22];
                Seat.Hand[0]=Duel.TwinEmbraceCard;
                SelectHand(0);
                SelectZone(0,0);
                break;
            case 9:
                if(Tributes!=1 || !Guidance().Contains(TEXT("Choose Bel"))) return Fail();
                Shot(TEXT("missing-bel.png"), EView::Duel, Tributes==1); break;
            case 10: SelectZone(0,1); break;
            case 11:
                if(Tributes!=3) return Fail();
                Shot(TEXT("pair.png"), EView::Duel, Tributes==3); break;
            case 12:
                Click({{},EAction::ClearTributes,0,0});
                if(Tributes || SelectedHand!=0 || Seat.Units[0].Card!=Duel.Crew[21] ||
                    Seat.Units[1].Card!=Duel.Crew[22] || Seat.Summons!=0) return Fail();
                break;
            case 13: Shot(TEXT("cleared.png"), EView::Duel, Tributes==0 && SelectedHand==0); break;
            case 14:
                ResetSelection();
                Draft=StarterForPlayer(4271);
                Click({{},EAction::Deck,0,0});
                break;
            case 15:
                if(View!=EView::Deck || bDeckOnly || bBankOnly) return Fail();
                Shot(TEXT("collection.png"), EView::Deck, !bDeckOnly && !bBankOnly); break;
            case 16: Click({{},EAction::InDeck,0,0}); break;
            case 17:
                if(View!=EView::Deck || !bDeckOnly || Draft.Num()!=30 || CountCopies(Inspect)!=1) return Fail();
                Shot(TEXT("in-deck.png"), EView::Deck, bDeckOnly && !bBankOnly); break;
            case 18: Click({{},EAction::Remove,0,0}); break;
            case 19:
                if(View!=EView::Deck || Draft.Num()!=29 || CanUseDeck(Draft)) return Fail();
                Shot(TEXT("short.png"), EView::Deck, bDeckOnly && !bBankOnly); break;
            case 20:
                Click({{},EAction::Close,0,0});
                Seat.bMilledThisTurn=false;
                for(int32 I=0; I<5; ++I) Seat.Deck.Add(Draft[I]);
                break;
            case 21:
                if(View!=EView::Duel || Seat.Deck.Num()!=5 || Duel.MillDraw()) return Fail();
                Shot(TEXT("five.png"), EView::Duel, Seat.Deck.Num()==5 && !Seat.bMilledThisTurn); break;
            case 22:
                Seat.Deck.Reset();
                Duel.Seats[1].Deck.Reset();
                Duel.EndTurn();
                break;
            case 23:
                if(View!=EView::Duel || Duel.Winner!=2) return Fail();
                Shot(TEXT("draw.png"), EView::Duel, Duel.Winner==2 && !Locked()); break;
            case 24:
                Start(true);
                Draft=StarterForPlayer(4271);
                Click({{},EAction::Deck,0,0});
                BeginDeckImport(ExportRiftDeck(StarterForPlayer(4272),Duel));
                break;
            case 25:
                Shot(TEXT("import.png"),EView::Deck,bImportOpen && ImportError.IsEmpty() && ImportCards.Num()==30);
                break;
            case 26:
            {
                Back();
                if(bImportOpen || View!=EView::Deck || Draft!=StarterForPlayer(4271)) return Fail();
                FString Broken=ExportRiftDeck(Draft,Duel);
                Broken.ReplaceInline(*Duel.Cards[Draft[4]].Id,TEXT("!"));
                BeginDeckImport(Broken);
                break;
            }
            case 27:
                Shot(TEXT("invalid.png"),EView::Deck,bImportOpen && ImportError.Contains(TEXT("Line 6 ")));
                break;
            case 28:
                BeginDeckImport(ExportRiftDeck(StarterForPlayer(4272),Duel));
                Click({{},EAction::DeckAccept,0,0});
                if(bImportOpen || Draft!=StarterForPlayer(4272)) return Fail();
                break;
            case 29:
                Shot(TEXT("applied.png"),EView::Deck,!bImportOpen && bDeckOnly && CanUseDeck(Draft));
                break;
            case 30:
                Start(true); HintUntil=Now;
                Seat.Magic[0]=Duel.Cards.IndexOfByPredicate([](const FRiftCard& C){
                    return C.Kind==ERiftKind::Magic && C.Series==0 && C.TargetsUnit() && !C.TargetsEnemy() && C.Value>0; });
                if(Seat.Magic[0]==INDEX_NONE) return Fail();
                SelectedMagic=0; break;
            case 31: Shot(TEXT("magic.png"),EView::Duel,SelectedMagic==0); break;
            case 32:
                Seat.Magic[0]=Duel.Cards.IndexOfByPredicate([](const FRiftCard& C){return C.Kind==ERiftKind::Magic && C.Effect==ERiftEffect::Stun;});
                Duel.Seats[1].Units[0].Card=Duel.Find(TEXT("crew-scooby"));
                if(Seat.Magic[0]==INDEX_NONE || Duel.Seats[1].Units[0].Card==INDEX_NONE) return Fail();
                break;
            case 33: Shot(TEXT("immunity.png"),EView::Duel,SelectedMagic==0); break;
            case 34:
                Start(true); SelectedUnit=0;
                Seat.Units[0].Card=Duel.FishermanCard;
                Seat.Units[2].Card=Duel.Find(TEXT("00-c01"));
                Seat.Units[1].bWaterOverride=Seat.Units[2].bWaterOverride=true;
                Seat.Units[0].WaterBonus=Seat.Units[0].AtkBonus=Seat.Units[0].DefBonus=2000;
                break;
            case 35: Shot(TEXT("water.png"),EView::Duel,SelectedUnit==0 && Duel.FishermanCard!=INDEX_NONE); break;
            case 36:
                Start(true); SelectedUnit=0;
                Seat.Units[0].Card=Duel.Find(TEXT("crew-lp"));
                Seat.Grave={Duel.Find(TEXT("crew-09"))};
                Seat.Deck.Add(Duel.Find(TEXT("crew-scooby")));
                break;
            case 37: Shot(TEXT("recovery.png"),EView::Duel,Duel.CrewRecoveryCard(0,2)!=INDEX_NONE && Duel.CrewRecoveryCard(0,3)!=INDEX_NONE); break;
            case 38:
                Start(true); SelectedUnit=0; Duel.bBattle=true;
                Seat.Units[0].Card=Duel.Find(TEXT("crew-08"));
                Duel.Seats[1].Units[0].Card=Duel.Find(TEXT("crew-09")); break;
            case 39: Shot(TEXT("spread.png"),EView::Duel,Duel.CanSpreadAttack(0)); break;
            case 40: Shot(TEXT("escape.png"),EView::Duel,Duel.CanAttack(0)); break;
            case 41:
                Start(true); SelectHand(4); break;
            case 42: Shot(TEXT("theater.png"),EView::Duel,TheaterPreviewCard!=INDEX_NONE && !TheaterChanges[0][0].IsEmpty() && Duel.Field==INDEX_NONE); break;
            case 43:
                View=EView::Settings;
                bReducedMotion=bAttackCaptions=bFixedBackdrop=bReduceFlashes=true;
                break;
            case 44: Shot(TEXT("settings.png"),EView::Settings,bReducedMotion && bAttackCaptions); break;
            case 45:
                Start(true); EnterBattle(); SelectedUnit=0; Attack(0);
                if(!LastBattle.bValid || AttackCutSeconds()!=0) return Fail();
                break;
            case 46: case 47: case 48:
            {
                const int32 Pose=ReviewStep-47;
                const double Times[]={.09,.26,.53};
                FxAt=Now-Times[Pose];
                Shot(Pose==0 ? TEXT("ready.png") : Pose==1 ? TEXT("release.png") : TEXT("contact.png"),
                    EView::Duel,LastBattle.bValid && bReducedMotion && !bMagicFx);
                break;
            }
            case 49:
                bPlainBoard=bLowEffects=true;
                bReducedMotion=false;
                bReduceFlashes=false;
                FxAt=Now-.34;
                Shot(TEXT("light.png"),EView::Duel,bLowEffects && bPlainBoard);
                break;
            default:
                UE_LOG(LogTemp,Display,TEXT("RIFT_WORKSHOP PASS"));
                FPlatformMisc::RequestExitWithStatus(false,0); break;
        }
        return;
    }
    if (ReviewStep == 5 && LastBattle.bValid && Now - FxAt < AttackCutSeconds() + .49) { ReviewAt = Now + .008; return; }
    if (ReviewStep >= 6 && ReviewStep <= 7 && Locked()) { ReviewAt = Now + .05; return; }
    switch (ReviewStep++)
    {
        case 0:
            if(FParse::Param(FCommandLine::Get(),TEXT("RiftRankCheck")))
            {
                auto& Unit=Duel.Seats[0].Units[0];
                if(Duel.Cards.IsValidIndex(Unit.Card))
                {
                    const int32 Ranked=Duel.RankedCard(Duel.Cards[Unit.Card].Base,5);
                    if(Ranked!=INDEX_NONE) Unit.Card=Ranked;
                }
            }
            Shot(TEXT("01-arena.png"), EView::Duel, !bReviewZoom && !Locked()); ReviewAt = Now + 1.4; break;
        case 1: bReviewZoom = true; ReviewAt = Now + 0.8; break;
        case 2: Shot(TEXT("02-close.png"), EView::Duel, bReviewZoom); ReviewAt = Now + 0.8; break;
        case 3:
            bReviewZoom = false;
            SelectHand(4);
            Click({{}, EAction::Field, 0, 0});
            EnterBattle();
            SelectedUnit = 0;
            Attack(0);
            ReviewAt = Now + 0.38;
            break;
        case 4: Shot(TEXT("03-signature.png"), EView::Duel, LastBattle.bValid && Locked()); ReviewAt = Now + 1.10; break;
        case 5: Shot(TEXT("04-impact.png"), EView::Duel, LastBattle.bValid && Now-FxAt>=AttackCutSeconds()+RiftCombat25::Contact); ReviewAt = Now + 0.7; break;
        case 6: Shot(TEXT("05-theater.png"), EView::Duel, !Locked() && Duel.Field!=INDEX_NONE); ReviewAt = Now + 1.0; break;
        case 7: Click({{}, EAction::Deck, 0, 0}); ReviewAt = Now + 0.7; break;
        case 8:
            if(View!=EView::Deck || bDeckOnly || bBankOnly) { FPlatformMisc::RequestExitWithStatus(false,4); return; }
            Shot(TEXT("06-collection.png"), EView::Deck, !bDeckOnly && !bBankOnly); ReviewAt = Now + 0.55; break;
        case 9: Click({{}, EAction::InDeck, 0, 0}); ReviewAt = Now + 0.55; break;
        case 10:
            if(View!=EView::Deck || !bDeckOnly || bBankOnly) { FPlatformMisc::RequestExitWithStatus(false,4); return; }
            Shot(TEXT("07-in-deck.png"), EView::Deck, bDeckOnly && !bBankOnly); ReviewAt = Now + 0.55; break;
        case 11: Start(true); ReviewAt = Now + 0.55; break;
        case 12: Shot(TEXT("08-card-review.png"), EView::Duel, bPractice && !Locked()); ReviewAt = Now + 0.55; break;
        case 13:
            SelectZone(0, 0);
            Click({{}, EAction::Sacrifice, 0, 0});
            ReviewAt = Now + 0.3;
            break;
        case 14: Shot(TEXT("09-sacrifice-target.png"), EView::Duel, bChoosingSacrifice); ReviewAt = Now + 0.3; break;
        case 15: SelectZone(0, 1); ReviewAt = Now + 0.7; break;
        case 16:
            if (Duel.Atk(0, 0) != 6094 || Duel.Def(0, 0) != 5313 || !Duel.Seats[0].Grave.Contains(3))
            {
                FPlatformMisc::RequestExitWithStatus(false, 1);
                break;
            }
            Shot(TEXT("10-vash-after-sacrifice.png"), EView::Duel, !bChoosingSacrifice && Duel.Seats[0].Units[0].bSacrificeUsed); ReviewAt = Now + 0.55; break;
        default: FPlatformMisc::RequestExit(false); break;
    }
}

void ARiftHUD::SelectHand(int32 Hand)
{
    if (Duel.Active || Duel.bBattle || Locked() || !Duel.Seats[0].Hand.IsValidIndex(Hand)) return;
    const bool bSame = SelectedHand == Hand;
    ResetSelection();
    if (bSame) return;
    SelectedHand=Hand;
    const int32 Id=Duel.Seats[0].Hand[Hand];
    if(Duel.Cards[Id].Kind!=ERiftKind::Field) return;
    // Resolve once per selection, including loss of DEF and any automatic effects.
    FRiftDuel Trial=Duel;
    if(!Trial.PlayField(Hand)) return;
    TheaterPreviewCard=Id;
    for(int32 Side=0; Side<2; ++Side)
        for(int32 Lane=0; Lane<3; ++Lane)
        {
            FString& Change=TheaterChanges[Side][Lane];
            Change.Reset();
            const int32 Before=Duel.Seats[Side].Units[Lane].Card;
            if(Before==INDEX_NONE) continue;
            const int32 After=Trial.Seats[Side].Units[Lane].Card;
            if(After!=Before)
            {
                Change=After==INDEX_NONE ? TEXT("Falls") : TEXT("Replaced");
                continue;
            }
            const int32 A=Trial.Atk(Side,Lane)-Duel.Atk(Side,Lane);
            const int32 D=Trial.Def(Side,Lane)-Duel.Def(Side,Lane);
            if(A || D) Change=FString::Printf(TEXT("ATK %+d / DEF %+d"),A,D);
        }
}

bool ARiftHUD::TributeMarked(int32 Card) const
{
    for(int32 Lane=0; Lane<3; ++Lane)
        if((Tributes & (1 << Lane)) && Duel.Seats[0].Units[Lane].Card==Card) return true;
    return false;
}

bool ARiftHUD::CanMarkTribute(const FRiftCard& Card, int32 Slot) const
{
    if(Slot<0 || Slot>=3 || (Tributes & (1 << Slot))) return false;
    const int32 Id=Duel.Seats[0].Units[Slot].Card;
    if(Id==INDEX_NONE || Id==Duel.Boss) return false;
    if(!Card.bFusion) return true;
    // Use the same two exact crew identities as FRiftDuel::Summon.
    return Duel.Crew.IsValidIndex(22) && (Id==Duel.Crew[21] || Id==Duel.Crew[22]) && !TributeMarked(Id);
}

void ARiftHUD::SelectZone(int32 Side, int32 Slot)
{
    if (Duel.Active || Locked()) return;
    const FRiftUnit& Unit = Duel.Seats[Side].Units[Slot];
    if (bChoosingTwinReturn)
    {
        if (Side == 1 && Unit.Card != INDEX_NONE && Duel.UseTwinReturn(SelectedUnit, Slot))
        {
            bChoosingTwinReturn = false;
            Message(TEXT("The target returned to hand. Draw 1."));
        }
        else Message(TEXT("Choose a rival card to return."));
        return;
    }
    if (bChoosingSacrifice)
    {
        if (Side != 0 || !Duel.CanSacrificeAlly(SelectedUnit, Slot))
        {
            Message(TEXT("Choose a highlighted ally to sacrifice."));
            return;
        }
        const int32 Source = SelectedUnit, Id = Duel.Seats[0].Units[Source].Card;
        const int32 GainAtk = Duel.Atk(0, Slot), GainDef = Duel.Def(0, Slot);
        if (Duel.SacrificeAlly(Source, Slot))
        {
            MagicImpact(Id, 0, 0, Source);
            ResetSelection();
            Message(FString::Printf(TEXT("Vash gained %d ATK and %d DEF."), GainAtk, GainDef));
        }
        return;
    }
    if (SelectedMagic != INDEX_NONE)
    {
        const FRiftCard& Card = Duel.Cards[Duel.Seats[0].Magic[SelectedMagic]];
        if (Unit.Card != INDEX_NONE && Side == (Card.TargetsEnemy() ? 1 : 0)) PlayMagic(Slot);
        else Message(Card.TargetsEnemy() ? TEXT("Choose a rival character.") : TEXT("Choose an allied character."));
        return;
    }
    if (Duel.bBattle)
    {
        if (Side == 0)
        {
            if (Duel.CanAttack(Slot)) SelectedUnit = SelectedUnit == Slot ? INDEX_NONE : Slot;
            else if (Unit.Card != INDEX_NONE) Message(TEXT("This character cannot attack this turn."));
        }
        else if (SelectedUnit != INDEX_NONE && Unit.Card != INDEX_NONE) Attack(Slot);
        return;
    }

    if (SelectedHand != INDEX_NONE && Side == 0)
    {
        const FRiftCard& Card = Duel.Cards[Duel.Seats[0].Hand[SelectedHand]];
        if (Card.Kind != ERiftKind::Character) return;
        if (!Duel.Seats[0].CanSummon()) { Message(TEXT("You have used all three summons this turn.")); return; }
        const int32 Need = Card.Tributes();
        int32 Count = ((Tributes & 1) != 0) + ((Tributes & 2) != 0) + ((Tributes & 4) != 0);
        if (Count < Need)
        {
            if ((Tributes & (1 << Slot)) || CanMarkTribute(Card,Slot))
            {
                Tributes ^= (1 << Slot);
                HintUntil=Now;
            }
            else if (Card.bFusion) HintUntil=Now;
            else Message(TEXT("Choose your tributes before choosing a zone."));
            return;
        }
        const int32 HandCount = Duel.Seats[0].Hand.Num(), Id = Duel.Seats[0].Hand[SelectedHand];
        if (Duel.Summon(SelectedHand, Slot, Tributes, Now))
        {
            if (HandEntered.IsValidIndex(SelectedHand)) HandEntered.RemoveAt(SelectedHand);
            UpdateHand(HandEntered.Num());
            MoveCard(Id, SelectedHand, HandCount, Zone(0, Slot));
            ResetSelection();
        }
        else Message(TEXT("Choose an empty zone or a marked tribute zone."));
    }
    else if (Side == 0 && Unit.Card != INDEX_NONE) SelectedUnit = SelectedUnit == Slot ? INDEX_NONE : Slot;
}

void ARiftHUD::SelectMagic(int32 Side, int32 Slot)
{
    if (bChoosingTwinReturn)
    {
        if (Side == 1 && Duel.UseTwinReturn(SelectedUnit, Slot + 3))
        {
            bChoosingTwinReturn = false;
            Message(TEXT("The target returned to hand. Draw 1."));
        }
        else Message(TEXT("Choose a rival card to return."));
        return;
    }
    if (Side || Duel.Active || Duel.bBattle || Locked()) return;
    FRiftSeat& Seat = Duel.Seats[0];
    if (Seat.Magic[Slot] != INDEX_NONE)
    {
        ResetSelection();
        SelectedMagic = Slot;
        if (!Duel.Cards[Seat.Magic[Slot]].TargetsUnit()) PlayMagic(INDEX_NONE);
        return;
    }
    const int32 Id = SelectedCard(), HandCount = Seat.Hand.Num();
    if (SelectedHand != INDEX_NONE && Duel.SetMagic(SelectedHand, Slot))
    {
        MoveCard(Id, SelectedHand, HandCount, Zone(0, Slot) + FVector2D(0, 77));
        if (HandEntered.IsValidIndex(SelectedHand)) HandEntered.RemoveAt(SelectedHand);
        ResetSelection();
    }
}

void ARiftHUD::PlayMagic(int32 Target)
{
    if (SelectedMagic == INDEX_NONE) return;
    const int32 Id = Duel.Seats[0].Magic[SelectedMagic], Before = Duel.Seats[0].Hand.Num();
    if (Duel.ActivateMagic(SelectedMagic, Target))
    {
        MagicImpact(Id, 0, Duel.Cards[Id].TargetsEnemy() ? 1 : 0, Target);
        ResetSelection();
        UpdateHand(Before);
    }
}

void ARiftHUD::EnterBattle()
{
    if (Duel.PendingSkill || Duel.Active || Duel.Winner != INDEX_NONE || Duel.bBattle || Locked()) return;
    Duel.BeginBattle(BossPayment);
    Duel.Log(TEXT("You entered Battle."));
    PlayFx(TEXT("phase"));
    ResetSelection();
}

FString ARiftHUD::ForcedAttackHint() const
{
    FString Required;
    for (int32 Lane=0; Lane<3; ++Lane)
    {
        if (!Duel.MustAttack(0,Lane)) continue;
        if (!Required.IsEmpty()) Required+=TEXT(" + ");
        const FString& Name=Duel.Cards[Duel.Seats[0].Units[Lane].Card].Name;
        const FString Short=Name.Len()>20 ? Name.Left(19)+TEXT("…") : Name;
        Required+=FString::Printf(TEXT("%d %s"),Lane+1,*Short);
    }
    if (Required.IsEmpty()) return {};
    FString Target=TEXT("Direct Attack");
    for (int32 Lane=0; Lane<3; ++Lane)
        if (Duel.Seats[1].Units[Lane].Card!=INDEX_NONE)
        {
            Target=FString::Printf(TEXT("Rival lane %d"),Lane+1);
            break;
        }
    return FString::Printf(TEXT("Twin Embrace / %s / %s / %s"),*Required,
        Duel.bBattle ? TEXT("Must attack") : TEXT("Enter Battle"),*Target);
}

void ARiftHUD::EndTurn()
{
    if (Duel.PendingSkill || Duel.Active || Duel.Winner != INDEX_NONE || Locked()) return;
    const FString Required=ForcedAttackHint();
    if (!Required.IsEmpty()) { Message(Required); return; }
    ResetSelection();
    Duel.EndTurn();
    AiAt = Now + 0.8;
    PlayFx(TEXT("phase"), 0.66f);
}

void ARiftHUD::Attack(int32 Target)
{
    if (Duel.Active || Locked() || SelectedUnit == INDEX_NONE) return;
    FRiftBattle Battle = Duel.Attack(SelectedUnit, Target);
    if (Battle.bValid)
    {
        BeginImpact(MoveTemp(Battle));
        ResetSelection();
    }
}

int32 ARiftHUD::SelectedCard() const
{
    const FRiftSeat& Player = Duel.Seats[0];
    if (Player.Hand.IsValidIndex(SelectedHand)) return Player.Hand[SelectedHand];
    if (SelectedUnit != INDEX_NONE) return Player.Units[SelectedUnit].Card;
    if (SelectedMagic != INDEX_NONE) return Player.Magic[SelectedMagic];
    return INDEX_NONE;
}

int32 ARiftHUD::CountCopies(int32 Card) const
{
    int32 Count = 0;
    for (const int32 Id : Draft) Count += Id == Card;
    return Count;
}

int32 ARiftHUD::CountBaseCopies(int32 Card) const
{
    const int32 Base = Duel.Cards[Card].Base;
    return int32(Algo::CountIf(Draft, [this, Base](int32 Id) { return Duel.Cards[Id].Base == Base; }));
}

FString ARiftHUD::Guidance() const
{
    if (Now < HintUntil) return Hint;
    if (Duel.Active) return TEXT("Rival is taking their turn.");
    if (Duel.Winner != INDEX_NONE) return TEXT("Duel complete.");
    if (bChoosingSacrifice) return TEXT("Choose a highlighted ally. Vash gains its current ATK and remaining DEF.");
    if (bChoosingTwinReturn) return TEXT("Choose an opposing character or set card to return, then draw 1.");
    if (SelectedUnit>=0 && SelectedUnit<3 && SelectedHand==INDEX_NONE && SelectedMagic==INDEX_NONE)
    {
        const auto& Fisher=Duel.Seats[0].Units[SelectedUnit];
        if (Duel.Cards.IsValidIndex(Fisher.Card) && Duel.Cards[Fisher.Card].Effect==ERiftEffect::Fisherman)
        {
            // The grant happens before copies enter. Later Water changes affect immunity only.
            int32 OtherWater=0;
            for (int32 Lane=0; Lane<3; ++Lane)
            {
                const auto& Other=Duel.Seats[0].Units[Lane];
                if (Lane!=SelectedUnit && Duel.Cards.IsValidIndex(Other.Card) &&
                    (Other.bWaterOverride || Duel.Cards[Other.Card].Attribute.Equals(TEXT("water"),ESearchCase::IgnoreCase)))
                    ++OtherWater;
            }
            return FString::Printf(TEXT("Water allies now %d   /   At summon %d   /   +%d ATK   +%d DEF"),
                OtherWater,Fisher.WaterBonus/1000,Fisher.WaterBonus,Fisher.WaterBonus);
        }
    }
    if (Duel.bBattle)
    {
        if (SelectedUnit == INDEX_NONE) return TEXT("Choose an allied character to attack.");
        return Duel.Seats[1].CountUnits() ? TEXT("Choose a rival character to damage its remaining DEF.") : TEXT("The rival field is open. Attack their LP directly.");
    }
    if (SelectedMagic != INDEX_NONE)
        return Duel.Cards[Duel.Seats[0].Magic[SelectedMagic]].TargetsEnemy() ? TEXT("Choose a rival character for this magic.") : TEXT("Choose an allied character for this magic.");
    if (SelectedHand != INDEX_NONE)
    {
        if (Duel.Seats[0].Hand[SelectedHand] == Duel.Boss) return TEXT("RVS can be Special Summoned from your fourth draw phase.");
        const FRiftCard& Card = Duel.Cards[Duel.Seats[0].Hand[SelectedHand]];
        if (Card.Kind == ERiftKind::Field) return TEXT("Theater preview   /   Only changed lanes are marked. Choose the Theater zone to play.");
        if (Card.Kind == ERiftKind::Magic) return TEXT("Choose an empty Magic zone, then select it to activate.");
        if (!Duel.Seats[0].CanSummon()) return TEXT("You have used all three summons this turn.");
        const int32 Paid = ((Tributes & 1) != 0) + ((Tributes & 2) != 0) + ((Tributes & 4) != 0);
        if (Card.bFusion && Duel.Crew.IsValidIndex(22))
        {
            const bool Shim=TributeMarked(Duel.Crew[21]), Bel=TributeMarked(Duel.Crew[22]);
            if(Shim && Bel) return TEXT("Shim and Bel marked   /   Choose an empty or marked lane to fuse.");
            if(Shim) return TEXT("Shim marked   /   Choose Bel to complete the pair.");
            if(Bel) return TEXT("Bel marked   /   Choose Shim to complete the pair.");
            return TEXT("Fusion   /   Mark Shim and Bel on your field.");
        }
        if(Card.Tributes()>0)
            return FString::Printf(TEXT("%s %d   /   Tributes %d of %d   /   %s"),
                Card.Atk>=Card.Def ? TEXT("ATK") : TEXT("DEF"), FMath::Max(Card.Atk,Card.Def), Paid,Card.Tributes(),
                Paid<Card.Tributes() ? TEXT("Mark an ally") : TEXT("Choose an empty or marked lane"));
        return TEXT("Choose a character zone to summon.");
    }
    if (SelectedUnit>=0 && SelectedUnit<3)
    {
        const auto& Ally=Duel.Seats[0].Units[SelectedUnit];
        if (Ally.bSacrificeUsed) return TEXT("Sacrifice Ally spent   /   Resets on your next turn.");
        if (Ally.bTwinEffectUsed) return TEXT("Twin Return spent   /   Resets on your next turn.");
        if (Ally.bRecoveredThisTurn) return TEXT("Crew recovery spent   /   Resets on your next turn.");
        if (Duel.Seats[0].bSkipBattle && Duel.Cards.IsValidIndex(Ally.Card) && Duel.Cards[Ally.Card].Skill==6)
            return TEXT("Card skill spent   /   Battle skipped   /   Resets on your next turn.");
        if (Ally.bSpent) return TEXT("Attack spent   /   Resets on your next turn.");
    }
    if (Duel.CanSacrificeAlly(SelectedUnit)) return TEXT("Use Sacrifice Ally to add an ally's ATK and remaining DEF to Vash.");
    if (bPractice && Duel.Turn == 1)
    {
        if (Duel.CanSacrificeAlly(0)) return TEXT("Select Vash to try Sacrifice Ally, or enter Battle to attack.");
        if (Duel.Field == INDEX_NONE) return TEXT("Try July City to raise your Trigun characters' ATK and DEF.");
    }
    return TEXT("Play a card from your hand or enter Battle.");
}

void ARiftHUD::Click(const FHit& Hit)
{
    if (View == EView::Duel && Locked()) return;
    if (View == EView::Duel && Duel.PendingSkill && Hit.Action != EAction::SkillChoice && Hit.Action != EAction::SkillPage) return;
    if(View==EView::Deck && bImportOpen && Hit.Action!=EAction::DeckPaste)
    {
        if(Hit.Action==EAction::DeckCancel || Hit.Action==EAction::Close) CloseDeckImport();
        else if(Hit.Action==EAction::DeckStep) ImportPage=FMath::Clamp(ImportPage+Hit.A,0,ImportPages()-1);
        else if(Hit.Action==EAction::DeckAccept && ImportError.IsEmpty() && CanUseDeck(ImportCards))
        {
            Draft=MoveTemp(ImportCards);
            CloseDeckImport();
            bDeckOnly=true;
            bBankOnly=false;
            Page=0;
            RefreshCollection();
            Message(TEXT("Draft updated. Save to keep it."));
        }
        return;
    }
    if (View == EView::Gamecast && HandleGamecast(Hit)) return;
    if (HandleMarket(Hit)) return;
    switch (Hit.Action)
    {
        case EAction::DeckPaste:
            if(View==EView::Deck)
            {
                FString Text;
                FPlatformApplicationMisc::ClipboardPaste(Text);
                BeginDeckImport(Text);
            }
            break;
        case EAction::DeckCopy:
            if(View==EView::Deck && CanUseDeck(Draft))
            {
                const FString Text=ExportRiftDeck(Draft,Duel);
                FPlatformApplicationMisc::ClipboardCopy(*Text);
                FString Check;
                FPlatformApplicationMisc::ClipboardPaste(Check);
                Check.ReplaceInline(TEXT("\r\n"),TEXT("\n"));
                Message(Check==Text ? TEXT("Deck copied to clipboard.") : TEXT("Clipboard unavailable. Try again."));
            }
            break;
        case EAction::ClearTributes:
            if (View==EView::Duel && !Duel.Active && !Duel.bBattle && Duel.Winner==INDEX_NONE &&
                Duel.Seats[0].Hand.IsValidIndex(SelectedHand))
            {
                Tributes=0;
                HintUntil=Now;
            }
            break;
        case EAction::MillDraw:
            if (View == EView::Duel && Duel.Active == 0 && Duel.MillDraw()) ResetSelection();
            break;
        case EAction::Hand: SelectHand(Hit.A); break;
        case EAction::Unit: SelectZone(Hit.A, Hit.B); break;
        case EAction::Magic: SelectMagic(Hit.A, Hit.B); break;
        case EAction::Field:
            if (!Duel.Active && SelectedHand != INDEX_NONE)
            {
                const FString Old = TheaterKey();
                const int32 Id = SelectedCard(), HandCount = Duel.Seats[0].Hand.Num();
                if (Duel.PlayField(SelectedHand))
                {
                    if (HandEntered.IsValidIndex(SelectedHand)) HandEntered.RemoveAt(SelectedHand);
                    TheaterChanged(Old);
                    MoveCard(Id, SelectedHand, HandCount, FVector2D(800, 553));
                    ResetSelection();
                }
            }
            break;
        case EAction::Battle: EnterBattle(); break;
        case EAction::End: EndTurn(); break;
        case EAction::Sacrifice:
            if (!Duel.Active && Duel.CanSacrificeAlly(SelectedUnit))
            {
                bChoosingSacrifice = !bChoosingSacrifice;
                HintUntil = 0.0;
            }
            break;
        case EAction::TwinReturn:
            if (bChoosingTwinReturn) { bChoosingTwinReturn = false; Message(TEXT("Twin Return cancelled.")); }
            else if (SelectedUnit != INDEX_NONE && Duel.Seats[0].Units[SelectedUnit].Card == Duel.TwinEmbraceCard &&
                !Duel.Seats[0].Units[SelectedUnit].bTwinEffectUsed)
            {
                bChoosingTwinReturn = true;
                Message(TEXT("Choose one rival character or set card to return, then draw 1."));
            }
            break;
        case EAction::SpreadAttack: Attack(FRiftDuel::SpreadTarget); break;
        case EAction::CrewRecovery:
            if (!Duel.Active && !Locked() && Duel.RecoverCrewCard(SelectedUnit, Hit.A))
            {
                BankFx(Hit.A < 3 ? TEXT("pickup") : TEXT("grab"), TEXT("draw"), .72f);
                ResetSelection();
            }
            break;
        case EAction::TeamAttack:
            if (View == EView::Duel && Duel.DirectAttackers())
            {
                const int32 Loss = Duel.TeamDirectAttack();
                if (!RiftCombat25::Accept(Duel.ResolutionSerial, PresentedResolution)) break;
                ResetSelection();
                Message(FString::Printf(TEXT("Direct attack: -%d LP"), Loss));
            }
            break;
        case EAction::SkillChoice:
            Duel.ResolveSkill(Hit.A); SkillPage = 0; PadFocus.Reset(); break;
        case EAction::SkillPage:
            SkillPage = Hit.A; PadFocus.Reset(); break;
        case EAction::UseCardSkill:
            if (!Duel.Active && Duel.CanUseFieldSkill(SelectedUnit))
                Duel.TriggerSkill(Duel.Seats[0].Units[SelectedUnit].Card, SelectedUnit);
            break;
        case EAction::Direct: Attack(INDEX_NONE); break;
        case EAction::Deck: OverlayReturn = View; View = EView::Deck; RefreshCollection(); break;
        case EAction::Help: OverlayReturn = View; View = EView::Rules; break;
        case EAction::Grave: OverlayReturn = View; View = EView::Grave; GraveSide = Hit.A; Page = 0; break;
        case EAction::Close: View = OverlayReturn; break;
        case EAction::World: bDeckOnly = bBankOnly = false; Shelf = Hit.A; Page = 0; RefreshCollection(); break;
        case EAction::InDeck: bDeckOnly = !bDeckOnly; bBankOnly = false; Page = 0; RefreshCollection(); break;
        case EAction::BankView: bBankOnly = !bBankOnly; bDeckOnly = false; Page = 0; RefreshCollection(); break;
        case EAction::Catalog: Inspect = Hit.A; break;
        case EAction::Add:
            if (Duel.Cards.IsValidIndex(Inspect) && Draft.Num() < 40 && CountCopies(Inspect) < OwnCopies(Inspect) &&
                CountBaseCopies(Inspect) == 0) Draft.Add(Inspect);
            break;
        case EAction::Remove: Draft.RemoveSingle(Inspect); if (bDeckOnly) RefreshCollection(); break;
        case EAction::Page:
            if (View == EView::Grave) Page = FMath::Clamp(Page + Hit.A, 0, FMath::Max(0, (Duel.Seats[GraveSide].Grave.Num() - 1) / 10));
            else { Page += Hit.A; RefreshCollection(); }
            break;
        case EAction::Preset: Draft = StarterForPlayer(FMath::Rand()); if (bDeckOnly) RefreshCollection(); break;
        case EAction::Rival: Rival = (Rival + 1) % Duel.Worlds.Num(); break;
        case EAction::Launch:
            if (CanUseDeck(Draft))
            {
                if (View == EView::Deck && OverlayReturn == EView::Story)
                {
                    TArray<FString> PreviousDeck = MoveTemp(Campaign.DeckIds);
                    for (const int32 Id : Draft) Campaign.DeckIds.Add(Duel.Cards[Id].Id);
                    if (bStoryReview || bMarketReview || bPadReview || Campaign.Save())
                        View = EView::Story;
                    else
                    {
                        Campaign.DeckIds = MoveTemp(PreviousDeck);
                        Message(TEXT("Story save failed. Your draft is still open."));
                    }
                }
                else if (View == EView::Deck)
                {
                    if (SaveDeck()) View = OverlayReturn;
                    else Message(TEXT("Arcade save failed. Your draft is still open."));
                }
                else if (View == EView::Arcade)
                {
                    const auto Roster = ArcadeRoster();
                    StartEncounter(Roster[FMath::Clamp(ArcadeStep, 0, ArcadeUnlocked(Roster))], true);
                }
                else Start(false);
            }
            break;
        case EAction::Practice:
            if (Hit.A == 1) { WarmFolio(); bFolio = true; FolioTrial = 0; LastBattle = {}; FxAt = -100; }
            else Start(true);
            break;
        case EAction::Restart: if (Encounter == INDEX_NONE) Start(bPractice); else StartEncounter(Encounter, bArcadeEncounter, ResidentOpponent); break;
        case EAction::PadKey: UsePadKey(Hit.A); break;
        default: HandleFront(Hit); break;
    }
}

void ARiftHUD::DrawHUD()
{
    Super::DrawHUD();
    if (!Canvas || Canvas->ClipX <= 0 || Canvas->ClipY <= 0) return;
    Now = GetWorld()->GetRealTimeSeconds();
    Scale = FMath::Min(Canvas->ClipX / 1600.0f, Canvas->ClipY / 900.0f);
    Origin = FVector2D((Canvas->ClipX - Scale * 1600.0f) * 0.5f, (Canvas->ClipY - Scale * 900.0f) * 0.5f);
    APlayerController* PC = GetOwningPlayerController();
    float MX, MY;
    Mouse = PC && PC->GetMousePosition(MX, MY) ? (FVector2D(MX, MY) - Origin) / Scale : FVector2D(-1000, -1000);
    float TouchX = 0, TouchY = 0;
    bool bPressed = false;
    if (PC) PC->GetInputTouchState(ETouchIndex::Touch1, TouchX, TouchY, bPressed);
    bTouchPressed = bPressed && !bTouchHeld;
    bTouchHeld = bPressed;
    if (bPressed) Mouse = (FVector2D(TouchX, TouchY) - Origin) / Scale;
    Hits.Reset();
    if (!bReady)
    {
        Box({0, 0, 1600, 900}, FLinearColor::Black);
        Label(TEXT("The card catalog could not be loaded."), 800, 420, 34, FLinearColor::White, 1);
        return;
    }
    if (bAutoReview && !LastScreenRequest.IsEmpty() && FParse::Param(FCommandLine::Get(), TEXT("RiftPortraitCheck"))) { CheckPortraits(); return; }
    if (bLaunchCheck) { CheckLaunchPoints(); return; }
    if (!MotionDir.IsEmpty() && PC) { MotionReview(PC); return; }
    if (bFolio && PC) { UpdateAudio(); DrawFolio(PC); return; }
    if (BattlePreview != INDEX_NONE && PC)
    {
        DrawBattlePreview(PC);
        if (bAutoReview && FParse::Param(FCommandLine::Get(),TEXT("RiftUnitCheck")))
        {
            if (ReviewStep==7 && Now-CardPreviewStartedAt>.65)
            {
                const int32 ExpectedSide=FParse::Param(FCommandLine::Get(),TEXT("RiftRivalCheck")) ? 1 : 0;
                CaptureReview(LastScreenRequest/TEXT("unit.png"),EView::Duel,
                    PreviewSlot==0 && PreviewSide==ExpectedSide && BattlePreview!=INDEX_NONE &&
                    BattlePreview==Duel.Seats[ExpectedSide].Units[0].Card);
                ++ReviewStep;
            }
            else if (ReviewStep==8 && Now-CardPreviewStartedAt>1.) FPlatformMisc::RequestExitWithStatus(false,PreviewSlot==0 ? 0 : 1);
        }
        if (bAutoReview && FParse::Param(FCommandLine::Get(), TEXT("RiftPreviewCheck")))
        {
            if (ReviewStep == 2 && Now - CardPreviewStartedAt > .5)
            {
                CaptureReview(LastScreenRequest / TEXT("preview.png"),EView::Duel,
                    PreviewSlot==INDEX_NONE && Duel.Seats[0].Hand.Contains(BattlePreview));
                ++ReviewStep;
            }
            else if (ReviewStep == 3 && Now - CardPreviewStartedAt > 1.2)
            {
                CaptureReview(LastScreenRequest / TEXT("preview-next.png"),EView::Duel,
                    PreviewSlot==INDEX_NONE && Duel.Seats[0].Hand.Contains(BattlePreview));
                ++ReviewStep;
            }
            else if (ReviewStep == 4 && Now - CardPreviewStartedAt > 1.6) FPlatformMisc::RequestExit(false);
        }
        return;
    }
    const FVector2D RawPointer = Mouse;
    PollGamepad(PC);
    if (View == EView::Duel && Opener.bPending) { if (VersusStarted >= 0) DrawVersus(PC); else DrawOpener(PC); return; }
    if (View == EView::Duel && PC && ((!bMagicFx && LastBattle.bValid) || (bMagicFx && AttackClipSeconds > 0)) &&
        Locked() && Now - FxAt > 0.15)
    {
        static TArray<FKey> Keys;
        if (Keys.IsEmpty()) EKeys::GetAllKeys(Keys);
        if (bTouchPressed || Keys.ContainsByPredicate([PC](const FKey& Key) { return 
            Key != EKeys::F3 && Key != EKeys::F4 && !Key.IsAxis1D() && !Key.IsAxis2D() && !Key.IsAxis3D() && PC->WasInputKeyJustPressed(Key); }))
        {
            CancelStrikeAudio();
            FxAt = Now - 120.0;
            PreviousPad = Pad;
            return;
        }
    }
    if (!bIntroFinished && View == EView::Home && !bAutoReview && !bStoryReview &&
        !bWorldReview && !bMenuReview && !bGamecastReview && !bMarketReview && !bPadReview)
    {
        if (IntroStartedAt < 0)
        {
            IntroStartedAt = Now;
            if (FPaths::FileExists(FPaths::ProjectContentDir() / TEXT("Duel/Art/video/intro/06/frames.txt")))
                IntroAudio = PlayClip(TEXT("Music/intro"), float(MusicVolume) * 0.007f);
        }
        const double Elapsed = Now - IntroStartedAt;
        const int32 Scene = FMath::FloorToInt(Elapsed / 10.0);
        const bool bSkip = (bTouchPressed && Elapsed > 0.35) || (PC && (PC->WasInputKeyJustPressed(EKeys::Escape) ||
            PC->WasInputKeyJustPressed(EKeys::Enter) || PC->WasInputKeyJustPressed(EKeys::SpaceBar))) ||
            (Pad.bConfirm && !PreviousPad.bConfirm) || (Pad.bStart && !PreviousPad.bStart);
        if (!bSkip && Scene < 6 &&
            DrawVideoFrames(FString::Printf(TEXT("intro/%02d"), Scene + 1), {0, 0, 1600, 900}, Elapsed - Scene * 10, false))
        {
            if (Elapsed >= 57) Label(TEXT("SHONEN JUMP: SPIRIT CARD WARS"), 800, 384, 52, FLinearColor::White, 1, true);
            Label(PLATFORM_ANDROID ? TEXT("Tap to skip") : TEXT("Enter / Esc / Start to skip"),
                1540, 848, 17, FLinearColor::White, 2, true);
            PreviousPad = Pad;
            return;
        }
        if (UAudioComponent* Audio = IntroAudio.Get()) Audio->Stop();
        bIntroFinished = true;
        MenuOpenedAt = Now;
    }
    if (bFilmReview) UpdateFilmReview();
    if (DrawStoryFilm(PC)) { PreviousPad = Pad; return; }
    if (View == EView::Gamecast) TickGamecast(PC);
    UpdateStory(PC);
    UpdateAi();
    UpdateReview();
    if (bGamecastReview) UpdateGamecastReview();
    else if (bPopulationReview) UpdatePopulationReview();
    else if (bWorldReview) UpdateWorldReview();
    else UpdateStoryReview();
    UpdateMenuMotion();
    UpdateMenuReview();
    if (bMarketReview) UpdateMarketReview();
    if (bAvatarReview) UpdateAvatarReview();
    UpdateAudio();
    if (bAutoReview) Mouse = bChoosingSacrifice ? Zone(0,1) :
        ReviewStep == 13 ? FVector2D(505, 792) : FVector2D(-1000, -1000);
    if (bAutoReview && FParse::Param(FCommandLine::Get(),TEXT("RiftDeckCheck")))
    {
        if(ReviewStep==32) Mouse=Zone(0,0);
        if(ReviewStep==34 || ReviewStep==41) Mouse=Zone(1,0);
        if(ReviewStep==40) Mouse=FVector2D(1345,872);
    }
    if (View == EView::Home) DrawHome();
    else if (View == EView::Creator) DrawCreator();
    else if (View == EView::Story) DrawStory();
    else if (View == EView::Arcade) DrawArcade();
    else if (View == EView::Options) DrawOptions();
    else if (View == EView::Settings) DrawSettings();
    else if (View == EView::Cheats) DrawCheats();
    else if (View == EView::Shop) DrawShop();
    else if (View == EView::Wardrobe) DrawWardrobe();
    else if (View == EView::Gamecast) DrawGamecast();
    else if (View == EView::Tutorial) DrawTutorial();
    else if (View == EView::Credits) DrawCredits();
    else
    {
        if (View != EView::Duel || bMagicFx || !LastBattle.bValid || Now-FxAt >= AttackCutSeconds()) DrawBackdrop();
        if (View == EView::Duel)
    {
        DrawTop();
        DrawBoard();
        DrawUnits();
        DrawHand();
        DrawActions();
        DrawEffects();
        if (Duel.PendingSkill && !Locked() && Duel.Winner == INDEX_NONE) DrawSkillChoices();
        if (Duel.Winner != INDEX_NONE)
        {
            if (!bResultRecorded)
            {
                bResultRecorded = true;
                if (!bPractice && Encounter != INDEX_NONE && !bAutoReview && !bStoryReview && !bMenuReview && !bPadReview)
                    Campaign.Market.AddCredits(Duel.Winner == 0 ? FRiftMarket::DuelPay : FRiftMarket::LossPay);
                if (ResidentOpponent == INDEX_NONE && Encounter != INDEX_NONE && Duel.Winner == 0)
                {
                    const FString& Id = Duel.Cards[Encounter].Id;
                    if (Id == TEXT("crew-03") && Duel.Find(TEXT("crew-03-character")) != INDEX_NONE)
                    {
                        ++Campaign.Market.CharacterWins.FindOrAdd(TEXT("crew-03-character"));
                        ++Campaign.Market.Copies.FindOrAdd(TEXT("crew-03-character"));
                    }
                    if (Duel.Cards[Encounter].Kind == ERiftKind::Character)
                        Campaign.Market.CharacterWins.FindOrAdd(Id) = FMath::Min(
                            Campaign.Market.CharacterWins.FindRef(Id) + 1, MAX_int32);
                    if (bArcadeEncounter)
                    {
                        Campaign.ArcadeVictories.Add(Id);
                        ++Campaign.Market.Copies.FindOrAdd(Id);
                        bEarnedCard = true;
                    }
                    else
                    {
                        // The existing Story victory flag already grants the first copy.
                        bEarnedCard = !Campaign.Victories.Contains(Id);
                        if (!bEarnedCard) ++Campaign.Market.Copies.FindOrAdd(Id);
                        Campaign.Victories.Add(Id);
                        if (Encounter == Duel.Crew[20]) Campaign.bFinished = true;
                    }
                }
                if (!bPractice && !bAutoReview && !bMenuReview && !bPadReview) SaveCampaign();
            }
            if (!Locked()) DrawWin();
        }
    }
    else if (View == EView::Deck) DrawDeck();
    else if (View == EView::Grave) DrawGrave();
    else DrawRules();
    }
    if (bAutoReview && FParse::Param(FCommandLine::Get(),TEXT("RiftDeckCheck"))) return;
    const bool PreviewReview = bAutoReview && ReviewStep == 2 && FParse::Param(FCommandLine::Get(), TEXT("RiftPreviewCheck"));
    const bool InspectUnit=bAutoReview && ReviewStep==7 && FParse::Param(FCommandLine::Get(),TEXT("RiftUnitCheck"));
    if(InspectUnit)
    {
        const int32 Side=FParse::Param(FCommandLine::Get(),TEXT("RiftRivalCheck")) ? 1 : 0;
        Mouse=Zone(Side,0)-FVector2D(0,90);
    }
    else if (PreviewReview)
        for (const auto& Hit : Hits)
            if (Hit.Action == EAction::Hand) { Mouse = Hit.Bounds.GetCenter(); break; }
    if (PC && View == EView::Duel && !Locked() && Duel.Winner == INDEX_NONE &&
        !Duel.PendingSkill && (InspectUnit || PreviewReview || PC->WasInputKeyJustPressed(EKeys::RightMouseButton)))
    {
        PreviewStats.Reset();
        PreviewSide=PreviewSlot=INDEX_NONE;
        for (int32 I = Hits.Num()-1; I >= 0; --I)
        {
            const auto& Hit = Hits[I];
            if (!Hit.Bounds.IsInside(Mouse)) continue;
            if (Hit.Action == EAction::Hand && Duel.Seats[0].Hand.IsValidIndex(Hit.A))
                BattlePreview = Duel.Seats[0].Hand[Hit.A];
            else if (Hit.Action == EAction::Unit)
            {
                PreviewSide=Hit.A; PreviewSlot=Hit.B;
                BattlePreview = Duel.Seats[Hit.A].Units[Hit.B].Card;
                if (BattlePreview != INDEX_NONE)
                    PreviewStats = FString::Printf(TEXT("In play    ATK %d    DEF %d"), Duel.Atk(Hit.A,Hit.B), Duel.Def(Hit.A,Hit.B));
            }
            else if (Hit.Action == EAction::Magic && Hit.A == 0) BattlePreview = Duel.Seats[0].Magic[Hit.B];
            else if (Hit.Action == EAction::Field || Hit.Action == EAction::TeamAttack) BattlePreview = Duel.Field;
            break;
        }
        if (BattlePreview != INDEX_NONE)
        {
            PreviewLine = 0;
            CardPreviewStartedAt = Now;
            return;
        }
    }
    if (bPadKeyboard) DrawGamepadKeyboard();
    if (!PC) return;
    if (PC->WasInputKeyJustPressed(EKeys::Escape) ||
        (PLATFORM_ANDROID && PC->WasInputKeyJustPressed(EKeys::Android_Back)))
        Back();
    else if (bTouchPressed || PC->WasInputKeyJustPressed(EKeys::LeftMouseButton) || bMenuReviewClick)
    {
        for (int32 Index = Hits.Num() - 1; Index >= 0; --Index)
        {
            const FHit& Hit = Hits[Index];
            if (!Hit.Bounds.IsInside(Mouse)) continue;
            CursorSelection = {Mouse, Now};
            if (bTouchPressed && (Hit.Action == EAction::NameEdit || Hit.Action == EAction::CodeEdit))
            {
                bPadKeyboard = true;
                bPadName = Hit.Action == EAction::NameEdit;
                bPadUppercase = true;
                PadFocus.Reset();
            }
            else if (Hit.bMenuButton) ClickMenuButton(Hit);
            else Click(Hit);
            break;
        }
    }
    bMenuReviewClick = false;
    UpdateGamepad();
    DrawCursorTrail(bAutoReview || bStoryReview || bMenuReview ? Mouse : RawPointer);
    if (View == EView::Duel)
    {
        if (PC->WasInputKeyJustPressed(EKeys::SpaceBar)) EnterBattle();
        if (PC->WasInputKeyJustPressed(EKeys::Enter)) EndTurn();
        if (PC->WasInputKeyJustPressed(EKeys::F1)) Click({{}, EAction::Help, 0, 0});
        if (PC->WasInputKeyJustPressed(EKeys::F2)) Click({{}, EAction::Deck, 0, 0});
        if (!bReducedMotion && !bReduceFlashes && PC->WasInputKeyJustPressed(EKeys::F3)) { bCompactCinematics = !bCompactCinematics; SaveOptions(); }
        if (PC->WasInputKeyJustPressed(EKeys::F4)) { ArtZoom = ArtZoom > 1.0f ? 1.0f : 1.14f; SaveOptions(); }
    }
}











// Standalone development fixture. No resolver, inventory changes or campaign writes.
void ARiftHUD::CheckLaunchPoints()
{
    while (Duel.Cards.IsValidIndex(LaunchIndex) &&
        (Duel.Cards[LaunchIndex].Kind != ERiftKind::Character || Duel.Cards[LaunchIndex].Base != LaunchIndex))
        ++LaunchIndex;
    if (!Duel.Cards.IsValidIndex(LaunchIndex))
    {
        const bool Complete = LaunchTests == 278 * 6 && LaunchFailures == 0;
        UE_LOG(LogTemp, Display, TEXT("RIFT_SOCKET %s checks=%d failed=%d"), Complete ? TEXT("PASS") : TEXT("FAIL"), LaunchTests, LaunchFailures);
        FPlatformMisc::RequestExitWithStatus(false, Complete ? 0 : 5);
        return;
    }
    const int32 Side = LaunchTests % 2;
    bTestSigil = LaunchTests % 6 >= 4;
    bReducedMotion = !bTestSigil && LaunchTests % 6 >= 2;
    bReduceFlashes = false;
    ArtZoom = Side ? 1.14f : 1.f;
    bMagicFx = false;
    BattleLead = 0;
    ++StrikeNumber;
    LastBattle = {};
    LastBattle.bValid = true;
    LastBattle.Card = LaunchIndex;
    LastBattle.Side = Side;
    LastBattle.Target = 0;
    Duel.Seats[Side].Units[0].Card = LaunchIndex;
    FxAt = Now - .161;
    DrawUnit(Side, 0, LaunchIndex);
    const auto Initial = LaunchOrigin;
    const auto Foot = Zone(Side,0);
    bool OK = bFromSigil == bTestSigil && bOriginSet && bOriginLocked && OriginStrike == StrikeNumber &&
        FMath::Abs(Initial.X - Foot.X) <= 155 && Initial.Y >= Foot.Y - 350 && Initial.Y <= Foot.Y + 40;
    DrawEffects();
    FxAt = Now - .31;
    DrawUnit(Side, 0, LaunchIndex);
    OK &= LaunchOrigin.Equals(Initial,.001);
    DrawEffects();
    FxAt = Now - .43;
    DrawEffects();
    FxAt = Now - 2.5;
    OK &= !Locked();
    if (!OK)
    {
        ++LaunchFailures;
        UE_LOG(LogTemp, Error, TEXT("RIFT_SOCKET missing %s side=%d held=%d"), *Duel.Cards[LaunchIndex].Id, Side, int32(bReducedMotion));
    }
    ++LaunchTests;
    if (LaunchTests % 6 == 0) ++LaunchIndex;
}
