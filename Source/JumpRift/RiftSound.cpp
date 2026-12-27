#include "RiftHUD.h"

#include "Audio.h"
#include "RiftFamily.h"
#include "Misc/Crc.h"
#include "Components/AudioComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"
#include "UnrealClient.h"
#include "Sound/SoundWaveProcedural.h"

namespace
{
    // Use the same decoder for the fixed combat set and on-demand music and voices.
    template <typename TClip>
    void LoadRiftWave(const FString& Path, TClip& Loaded)
    {
        TArray<uint8> File;
        FWaveModInfo Wave;
        if (FFileHelper::LoadFileToArray(File, *Path) &&
            Wave.ReadWaveInfo(File.GetData(), File.Num()) && *Wave.pBitsPerSample == 16 &&
            *Wave.pChannels >= 1 && *Wave.pChannels <= 2 && *Wave.pSamplesPerSec > 0 && Wave.SampleDataSize > 0)
        {
            Loaded.Rate = *Wave.pSamplesPerSec;
            Loaded.Channels = *Wave.pChannels;
            Loaded.Duration = float(Wave.SampleDataSize) / (2 * Loaded.Channels * Loaded.Rate);
            Loaded.PCM.Append(Wave.SampleDataStart, Wave.SampleDataSize);
        }
    }

    FString RiftWavePath(const FString& Key)
    {
        return FPaths::ProjectContentDir() / TEXT("Duel/Audio") / (Key + TEXT(".wav"));
    }
}

void ARiftHUD::PreloadCombatFx()
{
    if (bAudioDisabled) return;
    static constexpr const TCHAR* Keys[] = {
        TEXT("Fx/charge"), TEXT("Fx/slash"), TEXT("Fx/shot"), TEXT("Fx/hit"),
        TEXT("Fx/ward"), TEXT("Fx/beam"), TEXT("Fx/teleport"), TEXT("Fx/defeat"),
        TEXT("Fx/phase"), TEXT("Fx/draw"),
        TEXT("Fx/R20/flare"), TEXT("Fx/R20/block"), TEXT("Fx/R20/boss"), TEXT("Fx/R20/barrage"),
        TEXT("Fx/R20/clear"), TEXT("Fx/R20/dash"), TEXT("Fx/R20/depth"), TEXT("Fx/R20/slice"),
        TEXT("Fx/R20/kick"), TEXT("Fx/R20/burst"), TEXT("Fx/R20/debris"), TEXT("Fx/R20/fist"),
        TEXT("Fx/R20/crush"), TEXT("Fx/R20/energy"), TEXT("Fx/R20/echo"), TEXT("Fx/R20/rapid"),
        TEXT("Fx/R20/ray"), TEXT("Fx/R20/flame"), TEXT("Fx/R20/grab"), TEXT("Fx/R20/gun"),
        TEXT("Fx/R20/heavy"), TEXT("Fx/R20/light"), TEXT("Fx/R20/jump"), TEXT("Fx/R20/kick2"),
        TEXT("Fx/R20/land"), TEXT("Fx/R20/pickup"), TEXT("Fx/R20/magic"), TEXT("Fx/R20/double"),
        TEXT("Fx/R20/slam"), TEXT("Fx/R20/fist2"), TEXT("Fx/R20/super"), TEXT("Fx/R20/swing"),
        TEXT("Fx/R20/shot"), TEXT("Fx/R20/lock"), TEXT("Fx/R20/move"), TEXT("Fx/R20/fist3"),
        TEXT("Fx/R20/hit"), TEXT("Fx/R20/shade"), TEXT("Fx/R20/fall"), TEXT("Fx/R20/fall2"),
        TEXT("Fx/R20/ground"), TEXT("Fx/R20/fall3"), TEXT("Fx/R20/horror"), TEXT("Fx/R20/boom"),
        TEXT("Fx/R20/metal"), TEXT("Fx/R20/power"), TEXT("Fx/R20/punch"), TEXT("Fx/R20/punch2"),
        TEXT("Fx/R20/punch3"), TEXT("Fx/R20/shotgun"), TEXT("Fx/R20/water"), TEXT("Fx/R20/kick3"),
        TEXT("Fx/R20/kick4"), TEXT("Fx/R20/thud"), TEXT("Fx/R20/blast"), TEXT("Fx/R20/beam1"),
        TEXT("Fx/R20/beam2"), TEXT("Fx/R20/beam3")
    };
    // Keep short cues resident to avoid opening files on the impact frame.
    int32 ReadyCount = 0, PCMBytes = 0;
    for (const TCHAR* Name : Keys)
    {
        const FString Key(Name);
        if (AudioClips.Contains(Key)) continue;
        const FString Path = RiftWavePath(Key);
        if (IFileManager::Get().FileSize(*Path) > 128 * 1024) continue;
        FAudioClip& Clip = AudioClips.Add(Key);
        LoadRiftWave(Path, Clip);
        if (!Clip.PCM.IsEmpty()) ++ReadyCount;
        PCMBytes += Clip.PCM.Num();
    }
    UE_LOG(LogTemp, Display, TEXT("RIFT_COMBAT_FX: cached %d/%d clips, %d PCM bytes"), ReadyCount, int32(UE_ARRAY_COUNT(Keys)), PCMBytes);
}

UAudioComponent* ARiftHUD::PlayClip(const FString& Key, float Volume, float FadeIn)
{
    if (bAudioDisabled || Volume <= 0.001f) return nullptr;
    FAudioClip* Clip = AudioClips.Find(Key);
    if (!Clip)
    {
        Clip = &AudioClips.Add(Key);
        LoadRiftWave(RiftWavePath(Key), *Clip);
    }
    if (Clip->PCM.IsEmpty()) return nullptr;

    USoundWaveProcedural* Sound = NewObject<USoundWaveProcedural>(this);
    Sound->SetSampleRate(Clip->Rate);
    Sound->NumChannels = Clip->Channels;
    Sound->Duration = Clip->Duration;
    Sound->QueueAudio(Clip->PCM.GetData(), Clip->PCM.Num());
    UAudioComponent* Component = UGameplayStatics::CreateSound2D(this, Sound);
    if (!Component) return nullptr;
    if (FadeIn > 0) Component->FadeIn(FadeIn, Volume);
    else { Component->SetVolumeMultiplier(Volume); Component->Play(); }
    PlayingAudio.Add({Component, Now + Clip->Duration + 0.18});
    if (bAutoReview || bStoryReview || bMenuReview)
        UE_LOG(LogTemp, Display, TEXT("RIFT_AUDIO: %s"), *Key);
    return Component;
}

void ARiftHUD::PlayFx(const FString& Key, float Gain)
{
    if (PlayingAudio.Num() < 18) PlayClip(TEXT("Fx/") + Key, float(FxVolume) * 0.0055f * Gain);
}

void ARiftHUD::BankFx(const TCHAR* Name, const TCHAR* Fallback, float Gain)
{
    if (bAudioDisabled || FxVolume <= 0 || PlayingAudio.Num() >= 18) return;
    const FString Key = FString(TEXT("R20/")) + Name;
    const FAudioClip* Clip = AudioClips.Find(TEXT("Fx/") + Key);
    if (Clip && !Clip->PCM.IsEmpty())
    {
        PlayFx(Key, Gain);
        if (!MotionDir.IsEmpty())
            UE_LOG(LogTemp, Display, TEXT("RIFT_FX %s at %.7f"), Name, FPlatformTime::Seconds());
    }
    else if (Fallback) PlayFx(Fallback, Gain);
}

void ARiftHUD::StrikeAudio(double Beat, bool bBegin)
{
    if (!LastBattle.bValid || bAudioDisabled || (HeardFall == StrikeNumber && !bBegin)) return;
    if (!bBegin && Beat < ReleaseCue) return;
    const auto& Match = bFolio ? Folio : Duel;
    if (!Match.Cards.IsValidIndex(LastBattle.Card)) return;
    const auto& Card = Match.Cards[LastBattle.Card];
    const FString& Id = Match.Cards.IsValidIndex(Card.Base) ? Match.Cards[Card.Base].Id : Card.Id;
    using enum RiftFamily::ECue;
    const auto Family = RiftFamily::CueFor(Id);
    const uint64 Choice = uint64(FCrc::StrCrc32(*Id)) + AttackVariation;
    if (bBegin)
    {
        BankFx(Id == TEXT("rvs-8509") ? TEXT("boss") : Family == Rush || Family == Blade ?
            TEXT("grab") : Family == Meteor ? TEXT("super") : TEXT("energy"), TEXT("charge"), .56f);
        return;
    }
    if (HeardRelease != StrikeNumber)
    {
        HeardRelease = StrikeNumber;
        if (Beat < ImpactCue && HeardStrike != StrikeNumber)
        {
            const TCHAR* Launch = TEXT("swing");
            switch (Family)
            {
                case Lance:
                {
                    static const TCHAR* Beams[] = {TEXT("beam1"),TEXT("beam2"),TEXT("beam3"),TEXT("ray")};
                    Launch = Beams[Choice % UE_ARRAY_COUNT(Beams)]; break;
                }
                case Volley:
                {
                    static const TCHAR* Shots[] = {TEXT("shot"),TEXT("echo"),TEXT("rapid"),TEXT("double"),TEXT("gun"),TEXT("shotgun")};
                    Launch = Shots[Choice % UE_ARRAY_COUNT(Shots)]; break;
                }
                case Blade: Launch = TEXT("swing"); break;
                case Orbit: Launch = TEXT("jump"); break;
                case Shock: Launch = TEXT("barrage"); break;
                case Rush: Launch = TEXT("dash"); break;
                case Meteor: Launch = TEXT("flare"); break;
                case Spark: Launch = TEXT("flame"); break;
            }
            BankFx(Launch, Family == Volley ? TEXT("shot") : TEXT("slash"), .78f);
        }
    }
    if (Beat >= ImpactCue && HeardStrike != StrikeNumber)
    {
        HeardStrike = StrikeNumber;
        const bool Evaded = LastBattle.HitLanes && LastBattle.HitLanes == LastBattle.EvadedLanes;
        bool Pierced = false, Restored = false;
        for (const auto& Lane : LastBattle.Lanes)
        {
            Pierced |= Lane.bPierced;
            Restored |= Lane.bRestored;
        }
        if (Evaded) BankFx(TEXT("dash"), TEXT("teleport"));
        else if (LastBattle.bWardSaved || LastBattle.bImmune) BankFx(TEXT("block"), TEXT("ward"));
        else if (Restored) BankFx(TEXT("clear"), TEXT("ward"), .85f);
        else if (Pierced) BankFx(TEXT("metal"), TEXT("hit"));
        else
        {
            static const TCHAR* Punches[] = {TEXT("punch"),TEXT("punch2"),TEXT("punch3"),TEXT("power"),TEXT("fist"),TEXT("fist2"),TEXT("fist3"),TEXT("hit")};
            static const TCHAR* Kicks[] = {TEXT("kick"),TEXT("kick2"),TEXT("kick3"),TEXT("kick4"),TEXT("heavy"),TEXT("slam")};
            static const TCHAR* Bursts[] = {TEXT("boom"),TEXT("ground"),TEXT("burst"),TEXT("debris"),TEXT("crush")};
            // Rotate contact samples independently of the launch. Keep result cues exclusive.
            static const TCHAR* Lances[] = {TEXT("blast"),TEXT("burst"),TEXT("boom")};
            static const TCHAR* Blades[] = {TEXT("slice"),TEXT("light"),TEXT("hit")};
            static const TCHAR* Volleys[] = {TEXT("light"),TEXT("thud"),TEXT("heavy")};
            static const TCHAR* Orbits[] = {TEXT("magic"),TEXT("super"),TEXT("shade")};
            static const TCHAR* Sparks[] = {TEXT("shade"),TEXT("magic"),TEXT("burst")};
            static const TCHAR* BossHits[] = {TEXT("horror"),TEXT("shade"),TEXT("crush")};
            static const TCHAR* WaterHits[] = {TEXT("depth"),TEXT("water"),TEXT("magic")};
            const auto PickImpact = [Choice](const auto& Samples)
            {
                return Samples[Choice % UE_ARRAY_COUNT(Samples)];
            };
            const TCHAR* Mark = TEXT("thud");
            if (Id == TEXT("rvs-8509")) Mark = PickImpact(BossHits);
            else if (Id == TEXT("bungusly-lurking-fisherman")) Mark = PickImpact(WaterHits);
            else switch (Family)
            {
                case Rush: Mark = PickImpact(Punches); break;
                case Shock: Mark = PickImpact(Kicks); break;
                case Lance: Mark = PickImpact(Lances); break;
                case Blade: Mark = PickImpact(Blades); break;
                case Volley: Mark = PickImpact(Volleys); break;
                case Meteor: Mark = PickImpact(Bursts); break;
                case Orbit: Mark = PickImpact(Orbits); break;
                case Spark: Mark = PickImpact(Sparks); break;
            }
            BankFx(Mark, Family == Lance ? TEXT("beam") : TEXT("hit"));
        }
        if (LastBattle.Fallen == INDEX_NONE) HeardFall = StrikeNumber;
        else if (!bFolio) QueueVoice(LastBattle.Fallen, TEXT("defeat"));
    }
    if (Beat >= .64 && HeardFall != StrikeNumber)
    {
        HeardFall = StrikeNumber;
        static const TCHAR* Falls[] = {TEXT("fall"),TEXT("fall2"),TEXT("fall3")};
        if (Beat < 1.14) BankFx(Falls[Choice % UE_ARRAY_COUNT(Falls)], TEXT("defeat"), .60f);
    }
}

void ARiftHUD::QueueVoice(int32 Card, const TCHAR* Event)
{
    if (!bAudioDisabled && VoiceVolume > 0 && Duel.Cards.IsValidIndex(Card) && VoiceQueue.Num() < 8)
        VoiceQueue.Add({Card, Event});
}

void ARiftHUD::UpdateAudio()
{
    if (bAudioDisabled) { Duel.AudioCues.Reset(); return; }
    if (View == EView::Gamecast)
    {
        if (UAudioComponent* Music = MusicComponent.Get()) Music->FadeOut(0.25f, 0.0f);
        MusicComponent.Reset();
        MusicKey.Reset();
        MusicUntil = 0;
    }
    for (int32 I = PlayingAudio.Num() - 1; I >= 0; --I)
    {
        FPlayingAudio& Playing = PlayingAudio[I];
        if (UAudioComponent* Component = Playing.Component.Get())
        {
            if (Now < Playing.Until) continue;
            Component->Stop();
        }
        PlayingAudio.RemoveAtSwap(I);
    }

    if (View == EView::Gamecast) return;
    int32 SeriesIndex = 0, Variant = 0;
    if (View == EView::Story)
    {
        SeriesIndex = Campaign.Chapter;
        if (SeriesIndex < FRiftCampaign::Chapters)
            Variant = Campaign.WorldRoom == 0 ? 0 : Campaign.WorldRoom == 2 ? 2 : 1;
        else if (Campaign.CastleFloor > 0)
        {
            SeriesIndex = 9;
            Variant = Campaign.CastleFloor == 11 ? 2 : 1;
        }
    }
    else if (View == EView::Duel && Duel.Field != INDEX_NONE)
    {
        const FRiftCard& Field = Duel.Cards[Duel.Field];
        SeriesIndex = Field.Series;
        Variant = Field.Variant;
    }
    else if (View == EView::Duel && Encounter == Duel.Boss) SeriesIndex = 10;
    else if (View == EView::Duel && Encounter != INDEX_NONE)
    {
        SeriesIndex = Campaign.Chapter;
        Variant = Campaign.Chapter == 5 ? 1 : 0;
    }
    else if (View == EView::Duel)
    {
        SeriesIndex = bPractice ? 0 : Rival;
        Variant = bPractice ? 2 : 0;
    }
    FString Desired = FString::Printf(TEXT("Music/%02d_%d"), SeriesIndex, Variant);
    FString Track;
    if (View == EView::Home) Track = TEXT("menu_main");
    else if (View == EView::Arcade) Track = TEXT("menu_arcade");
    else if (View == EView::Shop) Track = TEXT("menu_shop");
    else if (View == EView::Options) Track = TEXT("menu_options");
    else if (View == EView::Creator) Track = TEXT("07_1");
    else if (View == EView::Wardrobe) Track = TEXT("08_1");
    else if (View == EView::Deck) Track = TEXT("01_0");
    else if (View == EView::Settings) Track = TEXT("00_1");
    else if (View == EView::Cheats) Track = TEXT("09_0");
    else if (View == EView::Rules) Track = TEXT("05_1");
    else if (View == EView::Tutorial) Track = TEXT("06_1");
    else if (View == EView::Grave) Track = TEXT("04_2");
    else if (View == EView::Credits) Track = TEXT("credits");
    else if (View == EView::Story && CurrentArea().Name == TEXT("Your Home"))
        Track = Campaign.Chapter == 0 ? FString(TEXT("07_2")) :
            FString::Printf(TEXT("home_%02d"), Campaign.Chapter);
    else if (View == EView::Story && Campaign.WorldRoom == 0)
        Track = Campaign.Chapter == FRiftCampaign::Chapters ? FString(TEXT("boss_map")) :
            FString::Printf(TEXT("map_%02d"), Campaign.Chapter);
    else if (View == EView::Duel && Encounter == Duel.Boss)
        Track = Duel.Seats[1].LP < 8500 ? TEXT("boss_low") : Duel.Seats[1].LP < 14000 ? TEXT("boss_mid") : TEXT("boss_full");
    else if (View == EView::Duel && Duel.Cards.IsValidIndex(Encounter) && Duel.Cards[Encounter].Id == TEXT("crew-17"))
        Track = TEXT("lewnatic");
    const FString Supplied = TEXT("Music/") + Track;
    if (!Track.IsEmpty() && (MusicKey == Supplied ||
        FPaths::FileExists(FPaths::ProjectContentDir() / TEXT("Duel/Audio") / (Supplied + TEXT(".wav")))))
        Desired = Supplied;
    if (MusicKey != Desired || Now >= MusicUntil)
    {
        if (UAudioComponent* Music = MusicComponent.Get()) Music->FadeOut(0.22f, 0.0f);
        MusicKey = Desired;
        MusicComponent = PlayClip(Desired, float(MusicVolume) * 0.0026f, 0.22f);
        const FAudioClip* Clip = AudioClips.Find(Desired);
        MusicUntil = Now + (Clip && Clip->Duration > 1 ? Clip->Duration - 0.22f : 3.0);
    }
    else if (UAudioComponent* Music = MusicComponent.Get())
    {
        // FadeIn handles the transition. The settings action restarts this stream at its new level.
        if (MusicVolume == 0) Music->Stop();
        else
        {
            const UAudioComponent* Dialogue = StoryVoice.Get();
            Music->AdjustVolume(0.18f, float(MusicVolume) * 0.0026f *
                (Dialogue && Dialogue->IsPlaying() ? 0.36f : 1.0f));
        }
    }

    if (bFolio || View != EView::Duel)
    {
        Duel.AudioCues.Reset();
        VoiceQueue.Reset();
        if (View != EView::Credits) bPlayedResult = false;
        LastAudioFrame = Now;
        return;
    }
    for (const FRiftCue& Cue : Duel.AudioCues)
    {
        switch (Cue.Type)
        {
            case ERiftCue::Draw: BankFx(TEXT("pickup"), TEXT("draw"), .44f); break;
            case ERiftCue::Set: BankFx(TEXT("lock"), TEXT("set"), .64f); break;
            case ERiftCue::Summon: BankFx(TEXT("land"), TEXT("summon"), .84f); QueueVoice(Cue.Character, TEXT("summon")); break;
            case ERiftCue::Use: BankFx(TEXT("magic"), TEXT("use"), .72f); QueueVoice(Cue.Character, TEXT("use")); break;
            case ERiftCue::Theater: BankFx(TEXT("super"), TEXT("theater"), .64f); break;
            case ERiftCue::Defeat: BankFx(TEXT("fall"), TEXT("defeat"), .68f); QueueVoice(Cue.Character, TEXT("defeat")); break;
            case ERiftCue::Sacrifice: BankFx(TEXT("slice"), TEXT("sacrifice"), .7f); QueueVoice(Cue.Character, TEXT("use")); break;
        }
    }
    Duel.AudioCues.Reset();

    if (bMagicFx && FxCard == Duel.Boss && FxSide == 1 && FxTarget == INDEX_NONE &&
        AudioNeckAt != FxAt && Now - FxAt >= (bCompactCinematics ? 0.12 : 0.29))
    {
        AudioNeckAt = FxAt;
        PlayFx(TEXT("neck"));
        QueueVoice(Duel.Boss, TEXT("summon"));
    }
    if (!bMagicFx && LastBattle.bValid)
        StrikeAudio(Now - FxAt - AttackCutSeconds());
    if (Duel.Winner == INDEX_NONE) bPlayedResult = false;
    else if (!bPlayedResult && !Locked()) { bPlayedResult = true; PlayFx(Duel.Winner == 0 ? TEXT("win") : TEXT("lose")); }

    if (!Locked() && LastAudioFrame > 0.0)
    {
        for (const FRiftSeat& Seat : Duel.Seats)
            for (const FRiftUnit& Unit : Seat.Units)
                if (Unit.Card != INDEX_NONE &&
                    FMath::FloorToInt((Now - Unit.Entered) / 30.0) > FMath::FloorToInt((LastAudioFrame - Unit.Entered) / 30.0) &&
                    Now - Unit.Entered >= 30.0)
                    PlayFx(TEXT("taunt"), 0.5f);
    }
    LastAudioFrame = Now;

    if (VoiceQueue.IsEmpty() || Now < VoiceUntil) return;
    const FVoiceCue Cue = MoveTemp(VoiceQueue[0]);
    VoiceQueue.RemoveAt(0);
    const FRiftCard& Card = Duel.Cards[Duel.Cards[Cue.Card].Base];
    FString Key = TEXT("Voice/") + Card.Id + TEXT("_") + Cue.Event;
    if (!FPaths::FileExists(FPaths::ProjectContentDir() / TEXT("Duel/Audio") / (Key + TEXT(".wav"))))
    {
        const FString Profile = Card.Voice.IsEmpty() ? (Card.Atk >= 3300 ? TEXT("rival") : TEXT("hero")) : Card.Voice;
        Key = FString::Printf(TEXT("Voice/%s_%s_%d"), *Profile, *Cue.Event, FMath::RandRange(0, 1));
    }
    if (PlayClip(Key, float(VoiceVolume) * 0.008f))
        VoiceUntil = Now + AudioClips.FindChecked(Key).Duration;
}

void ARiftHUD::StartStoryFilm(const FString& Key, double Length, bool Brief)
{
    if (bStoryReview || bAutoReview) return;
    StoryFilm = Key;
    StoryFilmLength = Length;
    StoryFilmAt = Now;
    bBriefAfterFilm = Brief;
    if (UAudioComponent* Audio = MusicComponent.Get()) Audio->FadeOut(0.2f, 0);
    MusicComponent.Reset();
    MusicKey.Reset();
    MusicUntil = 0;
    StoryFilmAudio = PlayClip(TEXT("Music/storyfilm/") + Key, MusicVolume * 0.008f);
}

bool ARiftHUD::DrawStoryFilm(APlayerController* PC)
{
    if (StoryFilm.IsEmpty()) return false;
    const double Time = Now - StoryFilmAt;
    const bool Skip = !bFilmReview && Time > 0.35 &&
        (bTouchPressed || (PC && (PC->WasInputKeyJustPressed(EKeys::Enter) || PC->WasInputKeyJustPressed(EKeys::Escape))) ||
         (Pad.bStart && !PreviousPad.bStart));
    if (Time >= StoryFilmLength || Skip)
    {
        const bool bWarehouse = StoryFilm == TEXT("world10");
        if (UAudioComponent* Audio = StoryFilmAudio.Get()) Audio->Stop();
        StoryFilmAudio.Reset();
        StoryFilm.Reset();
        if (bWarehouse)
        {
            FString Frames;
            if (FFileHelper::LoadFileToString(Frames, *(FPaths::ProjectContentDir() /
                TEXT("Duel/Art/video/warehouse-arrival/frames.txt"))))
            {
                StartStoryFilm(TEXT("warehouse-arrival"), FCString::Atoi(*Frames) / 12.0, bBriefAfterFilm);
                return true;
            }
        }
        CreditsAt = Now;
        if (bBriefAfterFilm) BriefStory();
        else if (View == EView::Story && !StoryLines.IsEmpty()) PlayStoryLine();
        return true;
    }
    Hits.Reset();
    Box({0, 0, 1600, 900}, FLinearColor::Black);
    const int32 Segment = int32(Time / 7.5);
    const bool bWarehouse = StoryFilm == TEXT("warehouse-arrival");
    const bool bRendered=DrawVideoFrames(bWarehouse ? StoryFilm : FString::Printf(TEXT("storyfilm/%s/%02d"), *StoryFilm, Segment),
        {0, 0, 1600, 900}, bWarehouse ? Time : Time - Segment * 7.5, false);
    if(bCaptureFilmFrame)
    {
        bCaptureFilmFrame=false;
        const FString Dir=FPaths::ConvertRelativePathToFull(LastScreenRequest);
        CaptureReview(Dir / (StoryFilm + TEXT(".png")),EView::Home,bFilmReview && bRendered);
    }
    Label(PLATFORM_ANDROID ? TEXT("Tap to skip") : TEXT("Enter / Esc / Start to skip"),
        1552, 858, 15, FLinearColor::White, 2, true);
    return true;
}

void ARiftHUD::UpdateFilmReview()
{
    if (Now < ReviewAt) return;
    ReviewAt = Now + .55;
    const FString Dir = FPaths::ConvertRelativePathToFull(LastScreenRequest);
    IFileManager::Get().MakeDirectory(*Dir, true);
    const TCHAR* Keys[] = {TEXT("world00"), TEXT("world05"), TEXT("rvs_entrance"), TEXT("rvs_victory"), TEXT("finale")};
    const int32 Step = ReviewStep++;
    if (Step < UE_ARRAY_COUNT(Keys))
    {
        StoryFilm = Keys[Step];
        const double Times[] = {3, 3, 10, 3, 55};
        StoryFilmAt = Now - Times[Step];
        StoryFilmLength = 60;
        bCaptureFilmFrame=true;
    }
    else if (Step < 7)
    {
        StoryFilm.Reset();
        View = EView::Credits;
        bTrueCredits = Step == 5;
        CreditsAt = Now - (bTrueCredits ? 24 : 9);
        CaptureReview(Dir / (bTrueCredits ? TEXT("true-credits.png") : TEXT("intercept.png")),
            EView::Credits,StoryFilm.IsEmpty() && bTrueCredits==(Step==5));
    }
    else
    {
        UE_LOG(LogTemp, Display, TEXT("RIFT_FILM_REVIEW PASS"));
        FPlatformMisc::RequestExitWithStatus(false, 0);
    }
}
