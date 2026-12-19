#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "EnemyActor.generated.h"

class UStaticMeshComponent;
class UMaterialInstanceDynamic;
class APulsebreakGameMode;
class AMechPawn;

// One hostile machine built from its imported mesh parts (baked in model
// space at a shared origin). Roles: gunner (ranged, aim-line telegraph),
// charger (red lane then dash), bruiser (armored front, jumpable slam),
// splitter (splits into mites), mite (fast rusher), boss (two phases).
UCLASS()
class PULSEBREAKUE_API AEnemyActor : public AActor
{
	GENERATED_BODY()

public:
	AEnemyActor();

	FName Kind = TEXT("gunner");
	bool bElite = false;
	float Health = 30.0f;
	float MaxHealth = 30.0f;
	float Speed = 240.0f;
	FVector TravelVelocity=FVector::ZeroVector;
	float ContactRadius = 85.0f;
	float VisualScale = 1.4f;
	float LastDamagedTime = -10.0f;
	float StunTime = 0.0f;
	float ArmorBreakTime = 0.0f;
	bool bDropping = false;
	bool bLastHitPulse = false;
	int32 BossPhase = 1;
	bool bBeam = false;
	float BeamClock = 0.0f;
	float BeamYaw = 0.0f;
	float BeamLength = 0.0f;

	void Init(FName InKind, const FVector& Origin, bool bInElite, bool bDrop);
	void Damage(float Amount, const FVector& FromDir, bool bPulse);
	void Stun(float Seconds);
	bool IsAlive() const { return Health > 0.0f && !bDying; }
	float HealthFrac() const { return FMath::Clamp(Health / MaxHealth, 0.0f, 1.0f); }
	virtual void Tick(float DeltaSeconds) override;

private:
	friend class APulsebreakGameMode; // repeatable sweep direction and timing for capture
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Parts;
	UPROPERTY() TObjectPtr<USceneComponent> Turbine;
	UPROPERTY() TArray<TObjectPtr<UMaterialInterface>> BaseMaterials;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Marker;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> MarkerMID;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> AimLine;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Ray;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> RayMID;
	TWeakObjectPtr<class UAudioComponent> BeamVoice;
	float ContactTimer = 0.f;
	void DrawBeam(APulsebreakGameMode* GM, const FVector& D, float Dt, bool bLive, AMechPawn* Contact);
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> AimMID;
	UPROPERTY() TObjectPtr<UMaterialInterface> FlashMat;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> OverlayMID;
	float OverlayLevel = -1.0f;
public:
	TWeakObjectPtr<AActor> LastArcBy;
	float LastArcAt = -10.0f;
private:

	int32 State = 0;
	float StateTime = 0.0f;
	float FireTimer = 1.2f;
	float SlamTimer = 4.0f;
	float PatternTimer = 2.0f;
	int32 PatternIndex = 0;
	int32 BurstLeft = 0;
	float BurstTimer = 0.0f;
	float FlashTime = 0.0f;
	float LastFlashAt = -1.0f;
	float HitCooldown = 0.0f;
	float Age = 0.0f;
	float DropTime = 0.0f;
	float Strafe = 1.0f;
	FVector ChargeDir = FVector::ForwardVector;
	FVector AimDir = FVector::ForwardVector;
	FVector Knock = FVector::ZeroVector;
	bool bDying = false;
	float DyingTime = 0.0f;
	TArray<FVector> PartVel;
	TArray<FRotator> PartSpin;

	void BuildParts(const FString& Folder);
	void SetFlash(bool bOn);
	void SetMarker(const FLinearColor& Color, float Intensity, float Fill);
	void ShowAim(const FVector& Dir, float Length, float Width, const FLinearColor& Color, float Intensity);
	void HideAim();
	void FireSpread(APulsebreakGameMode* GM, const FVector& Dir, int32 Count, float SpreadDeg, float ShotSpeed, float Size = 1.0f);
	void BeginDying();
	void TickDying(float Dt);
	void TickBoss(float Dt, APulsebreakGameMode* GM, AMechPawn* Mech, const FVector& Dir, float Dist, FVector& Move);
};
