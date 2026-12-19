#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "PulseTypes.h"
#include "MechPawn.generated.h"

class USkeletalMeshComponent;
class USpringArmComponent;
class UCameraComponent;
class UProceduralMeshComponent;
class UAnimSequence;
class AEnemyActor;
class APulsebreakGameMode;
class UMaterialInstanceDynamic;
class UPointLightComponent;

// The Courier. Camera-relative movement, dash (i-frames, harvest, perfect
// window), tiered pulse, jump/glide, auto-fire carbine with upgrades, and the
// tactical / pilot / hero / title cameras.
UCLASS()
class PULSEBREAKUE_API AMechPawn : public APawn
{
	GENERATED_BODY()

public:
	AMechPawn();

	UPROPERTY(VisibleAnywhere) TObjectPtr<USceneComponent> Root;
	UPROPERTY(VisibleAnywhere) TObjectPtr<USkeletalMeshComponent> Mech;
	UPROPERTY(VisibleAnywhere) TObjectPtr<USceneComponent> RifleRoot;
	UPROPERTY() TObjectPtr<UProceduralMeshComponent> Rifle;
	UPROPERTY() TObjectPtr<UMaterialInterface> Finish;
	UPROPERTY() TArray<TObjectPtr<UProceduralMeshComponent>> ArmorParts;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Plumes;
	UPROPERTY() TArray<TObjectPtr<UMaterialInstanceDynamic>> PlumeMIDs;
	UPROPERTY() TArray<TObjectPtr<UProceduralMeshComponent>> GhostParts; // 3 ghosts x armor pieces
	UPROPERTY() TArray<TObjectPtr<UMaterialInstanceDynamic>> GhostMIDs;
	UPROPERTY(VisibleAnywhere) TObjectPtr<USpringArmComponent> GameArm;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UCameraComponent> GameCam;
	UPROPERTY(VisibleAnywhere) TObjectPtr<USpringArmComponent> HeroArm;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UCameraComponent> HeroCam;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> FootRing;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> FootMID;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UPointLightComponent> CoreLight;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UPointLightComponent> Sunset;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UPointLightComponent> SkylightFill;
	float MenuBlur = 0.0f;
	FPBMotion Motion;

	float MaxHealth = 100.0f;
	float Health = 100.0f;
	float PulseCharge = 0.0f;
	bool bDead = false;
	bool bHeroCam = false;
	bool bPilot=false;
	int32 LookSpeed=4;
	float SpeedNotice=0.f;
	float Focus=0.f;
	float FlightPitch=0.f;
	TWeakObjectPtr<AEnemyActor> PilotLock;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UCameraComponent> PilotCam;
	FRotator PilotLook{0,90,0};
	virtual FRotator GetViewRotation() const override;
	int32 DashCharges = 1;
	int32 MaxDashCharges = 1;
	float DashRecharge = 0.0f; // 0..1 progress toward next charge
	double LastHarvestClock = 0.0;
	double LastPulseClock = 0.0;
	float InvulnTime = 0.0f;

	void TakePulseDamage(float Amount, const FVector& FromDir);
	void Heal(float Amount);
	void OnPhaseChanged(EPBPhase Phase);
	void SetHeroCam(bool bOn);
	void DropIn();
	bool IsDashing() const { return DashTime > 0.0f; }
	bool IsGliding() const { return InFlight() && bGlideHeld && Motion.AirTime >= .46f && Motion.AirTime < 2.4f; }
	bool InFlight() const { return bAirborne && !bDropIntro; }
	bool Rising() const { return VerticalVel > 0.f; }
	bool IsAirborne() const { return bAirborne; }
	float Altitude() const { return GetActorLocation().Z; }
	int32 PulseTier() const { return FMath::Clamp(int32(PulseCharge / 25.0f), 0, 4); }
	float FireInterval() const;
	float BoltDamage() const;
	int32 BoltCount() const;
	float DashRechargeTime() const;

	virtual void Tick(float DeltaSeconds) override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
	virtual void BeginPlay() override;

private:
	friend class APulsebreakGameMode; // scripted input for the motion regression route
	FVector Velocity = FVector::ZeroVector;
	float InputFwd = 0.0f;
	float InputRight = 0.0f;
	float LastNavFwd = 0.0f;
	float LastNavRight = 0.0f;
	float VerticalVel = 0.0f;
	bool bAirborne = false;
	TWeakObjectPtr<class UAudioComponent> SailVoice;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Stabilizers;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> Updraft;
	float ExhaustTimer = 0.f;
	float LandingAge = 1.f;
	float LandingForce = 0.f;
	bool bGlideHeld = false;
	float DashTime = 0.0f;
	float TrailTimer = 0.0f;
	FVector DashDir = FVector::ForwardVector;
	float FireTimer = 0.0f;
	float FacingYaw = 90.0f;
	float TitleClock = 0.0f;
	FVector CamFocus = FVector::ZeroVector;
	int32 LastTier = 0;
	bool bAuto = false;
	bool bOrbitInput = false;
	FVector2D AutoWish = FVector2D::ZeroVector;
	float AutoDashCooldown = 0.0f;
	float DashDuration = 0.22f;
	FTransform RifleToTorso;
	bool bRifleBound = false;
	bool bDropIntro = false;
	TArray<TWeakObjectPtr<AActor>> ArcHits;

	UPROPERTY() TObjectPtr<UAnimSequence> AnimIdle;
	UPROPERTY() TObjectPtr<UAnimSequence> AnimRun;
	UPROPERTY() TObjectPtr<UAnimSequence> AnimDash;
	UPROPERTY() TObjectPtr<UAnimSequence> AnimGlide;
	UPROPERTY() TObjectPtr<UAnimSequence> CurrentAnim;

	APulsebreakGameMode* GM() const;
	void AxisFwd(float Value) { InputFwd = Value; }
	void AxisRight(float Value) { InputRight = Value; }
	void OnDash();
	void OnPulse();
	void OnDashEnd();
	void OnJumpPressed();
	void OnJumpReleased() { bGlideHeld = false; }
	void OnCamToggle();
	void TogglePilot();
	void SetPilot(bool Enabled);
	float InspectZoom=0;
	void Zoom(float Amount);
	void SlowerLook() { AdjustLook(-1); }
	void FasterLook() { AdjustLook(1); }
	void AdjustLook(int Step);
	float LookGain() const;
	void MouseYaw(float Delta);
	void MousePitch(float Delta);
	void ApplyView();
	AEnemyActor* PilotTarget() const;
	void OnPauseGame();
	void OnConfirm();
	void OnMusic();
	void OnChoice1();
	void OnChoice2();
	void OnChoice3();
	void SetAnim(UAnimSequence* Anim, bool bLoop, float Rate = 1.0f);
	AEnemyActor* NearestEnemy(float MaxDist) const;
	void BuildRifle();
	void BuildArmor();
	float BoostTimer = 0.0f;
	float GhostAge[3] = {9.0f, 9.0f, 9.0f};
	int32 NextGhost = 0;
	float GhostTimer = 0.0f;
	float SparkTimer = 0.0f;
	float StreakTimer = 0.0f;
	void SnapGhost();
	float BoostW = 0.0f;
	void AutopilotTick(float DeltaSeconds);
	void UpdateCameras(float RealDt, bool bPlaying);
	FVector WishFromInput() const;
};
