#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "PulseTypes.h"
#include "SkyRoute.h"
#include "PulsebreakGameMode.generated.h"

class APulseProjectile;
class AOneShotFX;
class AEnemyActor;
class AMechPawn;
class UMaterialInterface;
class USoundBase;
class UAudioComponent;
class AWeatherActor;

struct FPBBanner
{
	FString Text;
	FString Sub;
	FLinearColor Color = FLinearColor::White;
	float Duration = 2.0f;
	int32 Priority = 1;
};

struct FPBFloater
{
	TWeakObjectPtr<AActor> Owner;
	float Value = 0.0f;
	FVector World;
	FString Text;
	FLinearColor Color;
	float Age = 0.0f;
	float Life = 0.9f;
	float Size = 1.0f;
};

struct FPBShockwave
{
	FVector Origin;
	float Radius = 0.0f;
	float MaxRadius = 900.0f;
	float Speed = 1200.0f;
	float Damage = 16.0f;
	bool bHitPlayer = false;
};

struct FPBPendingSpawn
{
	FName Kind;
	FVector Pos;
	float Delay = 1.0f;
	bool bElite = false;
};

// Run director and presentation hub: phases (title/run/upgrade/results),
// scripted threat waves with telegraphed spawns, Guardian finale, combo
// scoring, upgrade drafts, weapon ranks, hit-stop/shake/slow-mo, audio, and
// the -PulsebreakAuto capture timeline.
UCLASS()
class PULSEBREAKUE_API APulsebreakGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	APulsebreakGameMode();

	// ---- phase / menus
	EPBPhase Phase = EPBPhase::Title;
	float PhaseTime = 0.0f; // real seconds in phase
	int32 MenuIndex = 0;
	bool bPauseMenu = false;
	bool bHowTo = false;
	int32 MusicLevel = 2;
	void CycleMusic();
	const TCHAR* MusicLabel() const { return MusicLevel == 2 ? TEXT("MUSIC ON") : MusicLevel == 1 ? TEXT("MUSIC LOW") : TEXT("MUSIC OFF"); }

	// ---- run state
	float Elapsed = 0.0f;
	float BossTime = 300.0f;
	int32 Score = 0;
	int32 Kills = 0;
	int32 Combo = 0;
	int32 MaxCombo = 0;
	float ComboTimer = 0.0f;
	static constexpr float ComboWindow = 3.5f;
	int32 Harvested = 0;
	int32 Pulses = 0;
	int32 Perfects = 0;
	float DamageTaken = 0.0f;
	int32 BestScore = 0;
	bool bNewBest = false;
	bool bVictory = false;
	bool bMatchOver = false;
	float EndTime = 0.0f;
	int32 Threat = 1;
	int32 WeaponRank = 1;
	bool bBossSpawned = false;
	TWeakObjectPtr<AEnemyActor> Boss;

	// ---- upgrades
	TMap<FName, int32> Marks;
	TArray<FName> Offer;
	TArray<FName> InstallOrder;
	int32 CheckpointIndex = 0;
	TArray<float> CheckpointTimes;

	// ---- presentation
	FString Announcement;
	FString AnnouncementSub;
	FLinearColor AnnouncementColor = FLinearColor::White;
	float AnnouncementTime = 0.0f;
	float AnnouncementDuration = 1.0f;
	FString Hint;
	FString HintKey;
	float HintTime = 0.0f;
	float HintAge = 0.0f;
	FName HintId;
	TSet<FName> HintsShown;
	float LightningFlash = 0.0f;
	float Trauma = 0.0f;
	float DamageFlash = 0.0f;
	float PulseFlash = 0.0f;
	float IceFlash = 0.0f;
	float BossGhost = 1.0f;
	TArray<FPBFloater> Floaters;
	TArray<FPBShockwave> Shockwaves;
	TArray<FPBBanner> BannerQueue;
	int32 BannerPriority = 0;
	TArray<FString> Resonances; // unlocked family names
	int32 PulseKills = 0;
	int32 EnemyShotsFired = 0;
	int32 Dashes = 0;
	TArray<FPBPendingSpawn> Pending;

	UPROPERTY() TArray<TObjectPtr<APulseProjectile>> PlayerShots;
	UPROPERTY() TArray<TObjectPtr<APulseProjectile>> EnemyShots;
	UPROPERTY() TArray<TObjectPtr<AOneShotFX>> FXPool;
	UPROPERTY() TObjectPtr<UMaterialInterface> MatCinder;
	UPROPERTY() TObjectPtr<UMaterialInterface> MatGlow;
	UPROPERTY() TObjectPtr<UMaterialInterface> MatRing;
	UPROPERTY() TObjectPtr<UMaterialInterface> MatFlash;
	UPROPERTY() TMap<FName, TObjectPtr<USoundBase>> Sounds;
	UPROPERTY() TObjectPtr<UAudioComponent> Music;
	UPROPERTY() TObjectPtr<AWeatherActor> Weather;

	// ---- API used by pawn / enemies / HUD
	AMechPawn* Player() const;
	int32 Mark(FName Id) const { return Marks.FindRef(Id); }
	float ComboMultiplier() const { return 1.0f + 0.05f * FMath::Min(Combo, 40); }
	bool InRun() const { return Phase == EPBPhase::Playing && !bMatchOver; }
	void StartRun();
	bool bSky=false, bExitOpen=false, bBanked=false;
	FSkyRoute Sector;
	int32 Relay=0, SectorKills=0, Seed=0, TotalRelays=0;
	float SectorTime=0, BossClear=-1.f;
	FVector Objective() const;
	void EnterSector(int32 N);
	void SkyTick(float Dt);
	void BlockGate(const FVector& Old,FVector& Next,float Radius) const;
	void Bank();
	void BuildStage();
	void UpdateStage();
	UPROPERTY() TObjectPtr<AActor> Stage;
	UPROPERTY() TArray<TObjectPtr<class UStaticMeshComponent>> Doors;
	UPROPERTY() TArray<TObjectPtr<class UStaticMeshComponent>> Beacon;
	UPROPERTY() TArray<TObjectPtr<class UStaticMeshComponent>> ExitLights;
	float HazardClock=0, FirePad=-1;
	int32 SpawnWave=0, PadIndex=0;
	TArray<FVector> Pads;
	void ReloadLevel(bool bQuickStart);
	void TogglePause();
	void MenuMove(int32 Dir);
	void MenuConfirm();
	void Choose(int32 Index);
	void Back();

	void Shake(float Amount) { Trauma = FMath::Min(1.0f, Trauma + Amount); }
	void HitStop(float Seconds) { HitStopTime = FMath::Max(HitStopTime, Seconds); }
	void SlowMo(float Seconds) { SlowMoTime = FMath::Max(SlowMoTime, Seconds); }
	void Announce(const FString& Text, const FString& Sub, float Duration, const FLinearColor& Color, int32 Priority = 1);
	void AddDamageNumber(AActor* Owner, const FVector& At, float Amount, const FLinearColor& Color, float Size);
	bool HasResonance(const TCHAR* Family) const { return Resonances.Contains(FString(Family)); }
	int32 FamilyMarks(const TCHAR* Family) const;
	void ShowHint(FName Key, const FString& KeyCap, const FString& Text, float Duration = 10.0f);
	void ClearHint(FName Key);
	void SpawnBolt(const FVector& From, const FVector& To, const FLinearColor& Color, float Width, float Duration);
	void AddFloater(const FVector& At, const FString& Text, const FLinearColor& Color, float Size = 1.0f);
	void SfxAt(FVector Position, FName Name, float Volume, float Pitch, float MinGap);
	void Sfx(FName Name, float Volume = 1.0f, float Pitch = 1.0f, float MinGap = 0.04f);

	bool ShotBlocked(const FVector& Start,const FVector& End,float Radius) const;
	void FirePlayerShot(const FVector& Origin, const FVector& Dir, float Damage, float Size, float Speed=3000.f);
	void FireEnemyShot(const FVector& Origin, const FVector& Dir, float Speed, float Size = 1.0f);
	void SpawnGlow(const FVector& At, const FLinearColor& Color, float StartScale, float EndScale, float Duration, float Intensity, float Light, const FVector& Stretch = FVector(1.0f), const FRotator& Rot = FRotator::ZeroRotator, const FVector& Drift = FVector::ZeroVector);
	void SpawnRing(const FVector& At, const FLinearColor& Color, float StartRadius, float EndRadius, float Duration, float Intensity, float Fill, float Width, float Light, bool bHold = false);
	void SpawnBurst(const FVector& At, float Scale, const FLinearColor& Color);
	void SpawnShockwave(const FVector& Origin, float MaxRadius, float Speed, float Damage);
	void QueueSpawn(FName Kind, const FVector& Pos, float Delay, bool bElite = false);
	AEnemyActor* SpawnEnemyNow(FName Kind, const FVector& Pos, bool bElite, bool bDrop);
	void OnEnemyKilled(AEnemyActor* Enemy);
	void OnPlayerHit(float Amount);
	void OnHarvest(const FVector& At, float Charge);
	void OnMultiKill(int32 Count);
	void EndMatch(bool bWin);
	void DebugSkipTo(float T);

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

private:
	friend class FPulsebreakRegressionTest;
	float SpawnTimer = 2.0f;
	float ResultsHold = 0.0f;
	float EmberTimer = 0.0f;
	float HitStopTime = 0.0f;
	float SlowMoTime = 0.0f;
	int32 Barrel=0;
	TMap<FName, double> LastSfx;
	TArray<TPair<FVector, float>> PendingChain;
	TSet<int32> BeatsFired;
	FRandomStream Rng;
	bool bQuick = false;
	bool bWaveLive = false;
	float WaveCalm = 0.0f;

	// autopilot capture timeline (-PulsebreakAuto)
	bool bAuto = false;
	bool bSkyPilot=false;
	void SkyPilotTick(float Dt);
	bool bSkyReview = false;
	void VisorReviewTick(AMechPawn* P,float T);
	void SkyReviewTick(float Dt);
	bool bMotionReview = false;
	bool bOrbitReview = false;
	int32 ReviewFrame = 0;
	void MotionReviewTick(float Dt);
	bool bAutoQuick = false;
	float AutoClock = 0.0f;
	TSet<FName> AutoDone;
	int32 AssistHeals = 0;
	double FpsAccum = 0.0;
	int32 FpsFrames = 0;
	void AutoTick(float RealDt);
	bool AutoOnce(FName Key, bool bCond);
	void Shot(const FString& Name);

	APulseProjectile* GetPooledShot(TArray<TObjectPtr<APulseProjectile>>& Pool);
	AOneShotFX* GetPooledFX();
	void SetPhase(EPBPhase NewPhase);
	void OpenCheckpoint();
	void DirectorTick(float Dt);
	void SpawnGroup(const TArray<FName>& Kinds, float Spread, float Delay);
	FVector PickSpawnPoint(float MinDist, float MaxDist);
	void PlayerShotsTick();
	void ShockwavesTick(float Dt);
	int32 AliveEnemies() const;
	float MusicBase = .5f;
	float MusicGain() const;
	void PlayMusic(FName Name, float Volume);
	void SaveBest();
};
