#pragma once

#include "CoreMinimal.h"
#include "HAL/PlatformProcess.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/HUD.h"
#include "RiftRules.h"
#include "RiftCombat25.h"
#include "RiftPractice40.h"
#include "RiftChallenges.h"
#include "RiftOpener.h"
#include "RiftCampaign.h"
#include "RiftGamepad.h"
#include "RiftOverworld.h"
#include "RiftHUD.generated.h"

class UTexture2D;
class UAudioComponent;

UCLASS()
class ARiftMode : public AGameModeBase
{
    GENERATED_BODY()
public:
    ARiftMode();
    virtual void BeginPlay() override;
};

UCLASS()
class ARiftHUD : public AHUD
{
    GENERATED_BODY()
public:
    virtual void BeginPlay() override;
    virtual void DrawHUD() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
    enum class EView { Home, Creator, Story, Arcade, Options, Settings, Cheats, Duel, Deck, Rules, Grave, Shop, Wardrobe, Gamecast, Tutorial, Credits };
    enum class EAction { Hand, Unit, Magic, Field, Battle, End, SkillChoice, SkillPage, UseCardSkill, Sacrifice, Direct, TeamAttack, SpreadAttack, CrewRecovery, Deck, Help, Grave, Close, World, InDeck,
        Catalog, Add, Remove, Page, Preset, Rival, Launch, Practice, Restart, Home, Story, Arcade, Options, Exit,
        Avatar, Accent, OriginChoice, NameEdit, BeginStory, StoryDeck, StoryBack, ChapterBrief, Npc, WalkMap,
        Challenge, Portal, NextWorld, Resolution, WindowMode, Cinematics, Flashes, CameraZoom, ArcadeRival, ArcadeStep, Settings, Cheats, CodeEdit, SubmitCode, OptionsDeck, Chest, OpenChest, BankView, BossSummon, BossPay, PreviousWorld,
        MillDraw, StoryVolume, MusicVolume, FxVolume, VoiceVolume, PadKey, Shop, PackSeries, BuyPack, Wardrobe, LookPart, LookOption, LookPage, EquipLook,
        Favorite, Fusion, ShopTab, ShopCard, ShopPage, BuyCard, BuyCharacterModel, ShopResident, ShopCelebrate, TwinReturn, MapNode, DialogueNext, MoreLore, ResidentBattle, ResidentAvatar, StoryZoom, GamecastRow, GamecastPage, GamecastPlay, GamecastExit,
        Tutorial, TutorialPage, CreditsNext, ClearTributes, DeckPaste, DeckCopy, DeckAccept, DeckCancel, DeckStep,
        ReducedMotion, LowEffects, FixedBackdrop, PlainBoard, AttackCaptions };
    struct FHit
    {
        FBox2D Bounds;
        EAction Action;
        int32 A, B;
        bool bMenuButton = false;
    };
    struct FFrame
    {
        float X, Y, W, H;
        bool Has(FVector2D P) const { return P.X >= X && P.Y >= Y && P.X < X + W && P.Y < Y + H; }
    };

    struct FMenuMotion
    {
        float Hover = 0.0f;
        double UpdatedAt = 0.0, HoverStarted = -100.0;
        bool bHovered = false;
    };
    TMap<uint64, FMenuMotion> MenuMotion;
    TOptional<FHit> PendingMenuClick;
    EView MenuView = EView::Home;
    uint64 PressedMenuKey = 0;
    double MenuOpenedAt = 0.0, MenuPressedAt = -100.0;
    int32 MenuPreviewCard = INDEX_NONE, MenuPreviewReveal = INDEX_NONE;
    FVector2D MenuReviewPointer = {-1000, -1000};
    bool bMenuReview = false, bMenuReviewClick = false, bMarketReview = false, bAvatarReview = false;
    FRiftGamepad Gamepad;
    FRiftPadState Pad, PreviousPad;
    TOptional<FHit> PadFocus;
    EView PadView = EView::Home;
    FVector2D LastRawMouse = {-1000, -1000};
    FIntPoint HeldPadDirection = {};
    double NextPadRepeat = 0;
    bool bUsingGamepad = false, bPadMapFocus = false, bPadKeyboard = false, bPadName = false, bPadUppercase = false, bPadReview = false;
    struct FCursorSample { FVector2D Point; double At; };
    TArray<FCursorSample> CursorTrail;
    FCursorSample CursorSelection{{}, -100.0};
    void DrawCursorTrail(FVector2D Pointer);

    struct FAudioClip { TArray<uint8> PCM; int32 Rate = 0, Channels = 0; float Duration = 0; };
    struct FPlayingAudio { TWeakObjectPtr<UAudioComponent> Component; double Until; };
    struct FVoiceCue { int32 Card; FString Event; };
    TMap<FString, FAudioClip> AudioClips;
    TArray<FPlayingAudio> PlayingAudio;
    TArray<FVoiceCue> VoiceQueue;
    TWeakObjectPtr<UAudioComponent> MusicComponent;
    FString MusicKey;
    double MusicUntil = 0, VoiceUntil = 0, AudioNeckAt = -100, LastAudioFrame = 0;
    bool bReducedMotion = false, bLowEffects = false, bFixedBackdrop = false;
    bool bPlainBoard = false, bAttackCaptions = false, bSettingsUnsaved = false;
    int32 StoryVolume = 100;
    int32 MusicVolume = 75, FxVolume = 75, VoiceVolume = 100;
    bool bAudioDisabled = false, bPlayedResult = false;

    struct FGlyph { float X, Y, W, H, BearingX, BearingY, Advance; };
    TMap<TCHAR, FGlyph> Glyphs[2];
    float GlyphAtlas = 1024, GlyphEm = 52;
    bool LoadGlyphs();

    UPROPERTY(Transient) TMap<FString, TObjectPtr<UTexture2D>> Textures;
    FRiftDuel Duel;
    FRiftDuel Folio;
    bool bFolio = false;
    int32 FolioTrial = 0, ShotIndex = 0;
    FString FieldReview, MotionDir;
    bool bReviewTitle=false, bReviewSharedTitle=false;
    int32 ReviewPreviewUploads=0, ReviewTitleUploads=0, ReviewArenaUploads=0, ReviewBoardAllocs=0;
    void MotionReview(APlayerController* PC);
    // Alternate by side and base card. Opposing turns must not consume a variation.
    TMap<int32, uint64> FighterStrikes[2];
    FVector2D LaunchOrigin = FVector2D::ZeroVector;
    uint64 OriginStrike = 0;
    bool bOriginLocked = false, bOriginSet = false;
    bool bLaunchCheck = false, bTestSigil = false, bFromSigil = false;
    int32 LaunchTests = 0, LaunchIndex = 0, LaunchFailures = 0;
    void CheckLaunchPoints();
    void CheckPortraits();
    uint64 AttackVariation = 0;
    // The mixer starts on the next audio buffer. Keep travel and contact independent.
    static constexpr double ReleaseCue = .16 - .018, ImpactCue = RiftCombat25::Contact - .018;
    uint64 PresentedResolution = 0;
    uint64 StrikeNumber = 0, HeardRelease = 0, HeardStrike = 0, HeardFall = 0;
    void StrikeAudio(double Beat, bool bBegin = false);
    void CancelStrikeAudio() { HeardRelease = HeardStrike = HeardFall = StrikeNumber; }
    void BankFx(const TCHAR* Name, const TCHAR* Fallback, float Gain = 1.f);
    double NextShot = 0;
    void DrawFolio(APlayerController* PC);
    void LaunchFolio();
    void FieldStrike(float T, FVector2D Start, FVector2D End, FLinearColor Accent);
    float BattleLead = 0;
    FRiftBattle LastBattle;
    TArray<FHit> Hits;
    FString TheaterChanges[2][3];
    int32 TheaterPreviewCard=INDEX_NONE;
    TArray<int32> Draft;
    TArray<int32> ImportCards, ImportAdded, ImportRemoved, ImportMissing;
    FString ImportError;
    int32 ImportPage=0;
    bool bImportOpen=false;
    void BeginDeckImport(const FString& Text);
    void CloseDeckImport();
    void DrawDeckImport();
    int32 ImportPages() const;
    TArray<int32> UserDeck, StarterBank;
    TArray<int32> Collection;
    TArray<int32> CurrentList;
    TArray<double> HandEntered;
    EView View = EView::Home, OverlayReturn = EView::Duel;
    FRiftCampaign Campaign;
    EView WardrobeReturn = EView::Shop;
    EView ShopReturn = EView::Options;
    ERiftLook LookPart = ERiftLook::Gender;
    int32 LookOption = 0, LookPage = 0, PackSeries = 0;
    int32 ShopPage = 0, ShopCard = 0;
    bool bShopSingles = false;
    bool bShopModels = false;
    TArray<int32> LastPack;
    int32 ShopCelebration = 0;
    int32 ShopCelebrateCard = INDEX_NONE;
    double ShopCelebrateAt = -100.0;
    FString ShopCelebrateItem;
    FRiftOverworld Overworld;
    TArray<FVector2D> WorldPath;
    FVector2D WorldCamera = {}, WorldFacing = {0, 1};
    FVector2D WorldMapStart = {};
    double WorldScale = 39.0, WalkClock = 0, AreaChangedAt = -100;
    double PatrolClock = 0, RepathAt = 0;
    TMap<int32, int32> LastLoreLines;
    TMap<int32, uint16> LoreReplayMasks;
    int32 WorldZoom = 1, PathNode = INDEX_NONE;
    RiftReactions40::Practice Lab40;
    RiftTrials::Session Trials100;
    int32 TutorialPage = 0, LessonDetail = 0;
    double CreditsAt = 0;
    bool bWorldReview = false;
    bool bPopulationReview = false;
    bool bGamecastReview = false;
    int32 WorldReviewChapter = 0;
    TArray<FRiftStoryLine> StoryLines;
    int32 StoryLine = 0;
    TWeakObjectPtr<UAudioComponent> StoryVoice;
    struct FGamecastGame { FString File, Title, Image; };
    TArray<FGamecastGame> GamecastLibrary;
    int32 GamecastSelection = 0, GamecastPage = 0;
    bool bGamecast2 = false, bDolphin = false;
    double GamecastBootAt = 0, GamecastWindowAt = 0;
    FProcHandle GamecastProcess;
    uint32 GamecastProcessId = 0;
    uint16 GamecastKeyMask = 0;
    bool bGamecastF12Down = false;
    void* GamecastWindow = nullptr;
    bool LoadGamecast();
    void OpenGamecast(int32 System = 0);
    void DrawGamecast();
    void TickGamecast(APlayerController* PC);
    bool HandleGamecast(const FHit& Hit);
    void LaunchGamecast();
    void StopGamecast(bool bForce = false);
    FVector2D MarkerMouse = {};
    double LastFrame = 0.0;
    int32 Encounter = INDEX_NONE, DialogRival = INDEX_NONE;
    double StoryLineAt = 0;
    bool bNameFocus = false;
    bool bPortalBrief = false, bStoryReview = false, bResultRecorded = false, bReduceFlashes = false, bEarnedCard = false, bMovingAvatar = false;
    bool bUnlockAll = false, bCodeFocus = false, bBankOnly = false;
    bool bRedeemedRvsCard = false;
    bool bChoosingTwinReturn = false;
    bool bReviewCleanCapture = false;
    int32 DialogChest = INDEX_NONE, BossPayment = 1000;
    FString CheatCode, CheatFeedback;
    FVector2D Mouse = {-1000, -1000}, Origin = {};
    bool bTouchHeld = false, bTouchPressed = false;
    float Scale = 1.0f, ArtZoom = 1.0f;
    int32 SkillPage = 0;
    void DrawSkillChoices();
    bool bOfferedRivalTeamAttack = false;
    double Now = 0.0, AiAt = 0.0, FxAt = -100.0, TheaterAt = -100.0, HintUntil = 0.0;
    int32 SelectedHand = INDEX_NONE, SelectedUnit = INDEX_NONE, SelectedMagic = INDEX_NONE;
    int32 Shelf = 0, Page = 0, Inspect = INDEX_NONE, Rival = 2, GraveSide = 0, Seed = 0;
    int32 FxCard = INDEX_NONE, FxSide = 0, FxTarget = INDEX_NONE, FxTargetSide = 0;
    uint8 Tributes = 0;
    bool bChoosingSacrifice = false, bReady = false, bPractice = true, bMagicFx = false, bCompactCinematics = false;
    FString Hint, PreviousTheater;
    int32 MotionCard = INDEX_NONE;
    double MotionAt = -100.0;
    FVector2D MotionFrom, MotionTo;
    FString LastScreenRequest;
    bool bAutoReview = false;
    int32 ReviewStep = 0;
    double ReviewAt = 0.0;
    bool bReviewZoom = false, bDeckOnly = false;

    void Start(bool Practice);
    void LoadDeck();
    void LoadOptions();
    bool SaveOptions() const;
    void SaveCampaign();
    bool bCrewArcade = false, bArcadeEncounter = false;
    int32 ArcadeStep = 0;
    TArray<int32> ArcadeRoster() const;
    TArray<int32> ArcadeRoster(bool bCrew) const;
    int32 ArcadeUnlocked(const TArray<int32>& Roster) const;
    void StartEncounter(int32 Id, bool bArcade = false, int32 Resident = INDEX_NONE);
    bool bResidentShop = false;
    int32 ResidentOpponent = INDEX_NONE;
    void EquipResident(int32 Npc);
    void ReturnStory();
    void UpdateStory(APlayerController* PC);
    void UpdateStoryReview();
    void UpdateMenuReview();
    void UpdateMenuMotion();
    void ClickMenuButton(const FHit& Hit);
    void PollGamepad(APlayerController* PC);
    void UpdatePadReview();
    void UpdateGamepad();
    void DrawGamepadKeyboard();
    void UsePadKey(int32 Key);
    void Back();
    void InteractAtStoryPosition();
    bool StoryModal() const { return !StoryLines.IsEmpty() || DialogRival != INDEX_NONE || DialogChest != INDEX_NONE || bPortalBrief; }
    const FRiftWorldArea& CurrentArea() const { return Overworld.Area(Campaign.Chapter,
        Campaign.Chapter == FRiftCampaign::Chapters && Campaign.WorldRoom == 0 ? Campaign.CastleFloor :
        Campaign.Chapter == FRiftCampaign::Chapters ? FRiftCampaign::CastleRooms - 1 + Campaign.WorldRoom : Campaign.WorldRoom); }
    int32 NearbyWorldNode() const;
    bool WorldNodeVisible(const FRiftWorldNode& Node) const;
    void UpdateOverworld(APlayerController* PC, float Delta);
    void ResetWorldCamera();
    void MoveOnMap(FVector2D Goal, int32 Node = INDEX_NONE);
    void UseWorldNode(int32 Index);
    bool UseDock(const FRiftWorldNode& Node);
    void BeginRival(int32 Card);
    void AddStoryLine(const FString& Key, int32 Card = INDEX_NONE);
    FString SceneKey(const TCHAR* Moment) const;
    void PlayStoryLine();
    void CloseStoryDialogue();
    void BriefStory(bool bRepeat = false);
    void DrawStoryDialogue();
    void DrawWorldAtlas(const FString& Key, FFrame R, FVector2D UV0, FVector2D UV1);
    void DrawWorldPlayer(FVector2D At, double Pixel, int32 Facing, int32 Step);
    void DrawSkiff(FVector2D At, float Width, bool bLeft, bool bMoving);
    void UpdateWorldReview();
    void UpdatePopulationReview();
    FVector2D WorldNodePosition(const FRiftWorldNode& Node, FVector2D* Facing = nullptr, int32* Frame = nullptr) const;
    void TalkLore(int32 Npc);
    void UpdateGamecastReview();
    void PreloadCombatFx();
    void UpdateAudio();
    void PlayFx(const FString& Key, float Gain = 1.0f);
    void QueueVoice(int32 Card, const TCHAR* Event);
    UAudioComponent* PlayClip(const FString& Key, float Volume, float FadeIn = 0.0f);
    void HandleFront(const FHit& Hit);
    FString RivalName() const;
    FString SeriesName(int32 Index) const;
    FLinearColor AvatarColor() const;
    TArray<int32> StoryDeck() const;
    static FFrame MapBounds();
    void DrawHome();
    void DrawMenuCardPreview();
    int32 BattlePreview = INDEX_NONE, PreviewLine = 0;
    FString PreviewStats;
    int32 PreviewSide=INDEX_NONE, PreviewSlot=INDEX_NONE;
    FString LifePortrait(bool bRival, FString& Model) const;
    mutable TMap<FString,bool> ArtAvailability;
    bool ArtExists(const FString& Relative) const;
    void DrawBattlePreview(APlayerController* PC);
    double IntroStartedAt = -1.0;
    bool bIntroFinished = false;
    TWeakObjectPtr<UAudioComponent> IntroAudio;
    TWeakObjectPtr<UAudioComponent> StoryFilmAudio;
    FString StoryFilm;
    double StoryFilmAt = 0, StoryFilmLength = 0;
    bool bTrueCredits = false, bBriefAfterFilm = false;
    void StartStoryFilm(const FString& Key, double Length, bool Brief = false);
    bool DrawStoryFilm(APlayerController* PC);
    bool bFilmReview = false;
    void UpdateFilmReview();
    struct FDecodedArena
    {
        int32 W=0,H=0;
        TArray64<uint8> Pixels;
    };
    TMap<FString,TSharedPtr<FDecodedArena, ESPMode::ThreadSafe>> ArenaQueue, PreviewQueue;
    FString ArenaDisplayed, PreviewDisplayed;
    TSet<FString> PendingArt;
    void QueueArt(const FString& Key, int32 ClipSlot=INDEX_NONE, const FString& Clip=FString());
    void WarmBoard();
    void WarmFolio();
    FString ActiveVideoKeys[3];
    int32 ActiveVideoFrameCounts[3] = {};
    double CardPreviewStartedAt = 0;
    bool DrawVideoFrames(const FString& Key, FFrame Bounds, double Elapsed, bool bLoop, bool bFlip = false);
    void DrawCreator();
    void DrawStory();
    void DrawArcade();
    void DrawOptions();
    void DrawTutorial();
    void DrawCredits();
    void FinishCredits();
    void DrawSettings();
    void DrawCheats();
    void DrawShop();
    void DrawShopCelebration();
    void DrawShopSingles(FFrame Panel);
    void DrawWardrobe();
    void UpdateMarketReview();
    void UpdateAvatarReview();
    void DrawDuelist(FFrame Frame, const FRiftMarket& Look, bool bHeadshot = false, bool bSilhouette = false, bool bWaist = false);
    void DrawPlayerModel(FFrame Frame, const FRiftMarket& Look, bool bSilhouette = false);
    void DrawWardrobeItem(FFrame Frame, const FRiftMarket& Look, ERiftLook Part);
    bool HandleMarket(const FHit& Hit);
    bool CommitMarket(FRiftMarket Previous);
    FString LookName(ERiftLook Part, int32 Index) const;
    int32 CardStock(int32 Id) const;
    TArray<int32> StarterForPlayer(int32 StarterSeed) const;
    int32 ReservedCopies(int32 Id) const;
    bool CanFuse(int32 Id) const;
    int32 OwnCopies(int32 Id) const;
    bool CanUseDeck(const TArray<int32>& Deck) const;
    void FrontHeader(const FString& Title, const FString& Subtitle);
    bool SaveDeck();
    void RefreshCollection();
    void ResetSelection();
    FRiftOpener Opener;
    double VersusStarted = -1;
    TArray<int32> Showcase[2];
    void StartVersus();
    void DrawVersus(APlayerController* PC);
    void DrawOpener(APlayerController* PC);
    void UpdateAi();
    bool bCaptureFilmFrame=false;
    void CaptureReview(const FString& Path, EView Expected, bool bState=true);
    void UpdateReview();
    void Click(const FHit& Hit);
    void SelectHand(int32 Hand);
    void SelectZone(int32 Side, int32 Slot);
    void SelectMagic(int32 Side, int32 Slot);
    void EnterBattle();
    void EndTurn();
    void Attack(int32 Target);
    void PlayMagic(int32 Target);
    void UpdateHand(int32 PreviousCount);
    void MoveCard(int32 Id, int32 Hand, int32 Count, FVector2D Target);
    void Message(FString NewHint);
    bool Locked() const;
    bool TributeMarked(int32 Card) const;
    bool CanMarkTribute(const FRiftCard& Card, int32 Slot) const;
    FString ForcedAttackHint() const;
    FString Guidance() const;
    FString TheaterKey() const;
    void TheaterChanged(const FString& OldKey);
    void BeginImpact(FRiftBattle Battle);
    float AttackClipSeconds = 0;
    float AttackCutSeconds() const { return BattleLead; }
    void MagicImpact(int32 Card, int32 Side, int32 TargetSide, int32 Target);
    int32 SelectedCard() const;
    int32 CountCopies(int32 Card) const;
    int32 CountBaseCopies(int32 Card) const;

    UTexture2D* Texture(const FString& Key);
    FString CardArt(int32 Card) const;
    FVector2D Zone(int32 Side, int32 Slot) const;
    FLinearColor Series(int32 Index) const;
    FLinearColor CardColor(int32 Index) const;
    float TextWidth(const FString& Value, float Size) const;
    void Box(FFrame R, FLinearColor Color);
    void Picture(const FString& Key, FFrame R, FLinearColor Tint = FLinearColor::White, bool bFlip = false, bool bCrop = false, float VisibleHeight = 1.f);
    float WaistFraction(const FString& Key);
    void Line(FVector2D A, FVector2D B, FLinearColor Color, float Width = 1.0f);
    void Ribbon(FVector2D From, FVector2D To, float Tail, float Head, FLinearColor Color);
    void Stroke(FFrame R, FLinearColor Color, float Width = 1.0f);
    void Ring(FVector2D Center, float Rx, float Ry, FLinearColor Color, float Width = 1.0f, float Arc = 1.0f, float Offset = 0.0f);
    void Label(const FString& Value, float X, float Y, float Size, FLinearColor Color, int32 Align = 0, bool bShadow = false);
    void Fit(const FString& Value, FFrame R, float Size, FLinearColor Color, int32 Align = 0);
    void Paragraph(FString Value, FFrame R, float Size, FLinearColor Color);
    void Register(FFrame R, EAction Action, int32 A = 0, int32 B = 0, bool bMenuButton = false);
    void Button(FFrame R, const FString& Value, EAction Action, int32 A = 0, bool bEnabled = true, bool bPrimary = false);
    void DrawMenuButton(FFrame R, const FString& Value, EAction Action, int32 A, bool bEnabled, bool bPrimary);
    uint64 MenuKey(EAction Action, int32 A) const;
    void Chip(FFrame R, const FString& Value, FLinearColor Color);
    void DrawCardArt(int32 Card, FFrame R, bool bAnimated = false, bool bHandPortrait = false);
    void CardFace(int32 Card, FFrame R, bool bSelected = false, bool bMinimal = false, bool bAnimated = false, bool bHandPortrait = false);
    void CardBack(FFrame R, FLinearColor Color);
    void DrawBackdrop();
    void DrawTop();
    double DeckDrawAt = -100;
    void DrawLowerBlur(const FString& Key, FFrame Bounds);
    void DrawLife(int32 Side);
    void DrawBoard();
    void DrawUnits();
    void DrawUnit(int32 Side, int32 Slot, int32 Card, float Fade = 1.0f, float Fall = 0.0f);
    void DrawHand();
    void DrawActions();
    void DrawPreview(int32 Card, FFrame R);
    void DrawDeck();
    void DrawRules();
    void DrawGrave();
    void DrawEffects();
    void DrawWin();
};







