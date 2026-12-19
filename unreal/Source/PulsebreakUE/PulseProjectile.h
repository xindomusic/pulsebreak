#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "PulseProjectile.generated.h"

class UStaticMeshComponent;
class UPointLightComponent;
class UMaterialInstanceDynamic;

// Pooled projectile for player bolts and enemy shots. Movement and hits are
// manual distance checks owned by the game mode / pawn (deterministic, like
// the Godot build). Hostile shots are the orange, absorbable "storm" bolts.
UCLASS()
class PULSEBREAKUE_API APulseProjectile : public AActor
{
	GENERATED_BODY()

public:
	APulseProjectile();

	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Core;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Glow;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Trail;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> TrailMID;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UPointLightComponent> Light;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> CoreMID;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> GlowMID;

	bool bActive = false;
	bool bHostile = false;
	FVector Velocity = FVector::ZeroVector;
	FVector PreviousPosition = FVector::ZeroVector;
	float Life = 0.0f;
	float Damage = 10.0f;
	float Radius = 22.0f;
	float Size = 1.0f;
	float VisualSize = 1.0f;
	int32 Pierce = 0;
	TSet<TWeakObjectPtr<AActor>> HitActors;

	void InitMaterials(UMaterialInterface* GlowMat);
	void Launch(const FVector& Origin, const FVector& Dir, float Speed, float InDamage, bool InHostile, float InSize = 1.0f, float VisualScale = 1.0f);
	void Deactivate();
	virtual void Tick(float DeltaSeconds) override;
};
