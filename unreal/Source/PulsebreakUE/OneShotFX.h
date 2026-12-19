#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "OneShotFX.generated.h"

class UStaticMeshComponent;
class UPointLightComponent;
class UMaterialInstanceDynamic;

// Pooled additive effect: soft glow sphere (bursts, sparks, muzzle) or a flat
// ground ring (pulse wave, shockwave, spawn/aim warnings). Fades via the
// material's Intensity parameter.
UCLASS()
class PULSEBREAKUE_API AOneShotFX : public AActor
{
	GENERATED_BODY()

public:
	AOneShotFX();

	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Sphere;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Ring;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UPointLightComponent> Light;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> SphereMID;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> RingMID;

	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> CloudMID;
	bool bCloud = false;
	bool bBallistic = false;
	bool bCold = false;
	float Seed = 0.f;
	void Cloud(UMaterialInterface* Material, FVector Origin, FVector Flow, float Size, float Life, bool Cold);
	bool bActive = false;
	bool bRing = false;
	float Age = 0.0f;
	float Duration = 0.4f;
	float StartScale = 1.0f;
	float EndScale = 6.0f;
	float StartIntensity = 4.0f;
	float StartLight = 0.0f;
	float RingFill = 0.0f;
	float RingWidth = 0.03f;
	FVector Stretch = FVector(1.0f);
	FVector Drift = FVector::ZeroVector;
	bool bHoldThenFade = false; // warnings: hold brightness, fade in last 25%
	bool bLinear = false;       // countdown rings: linear scale, steady brightness

	void InitMaterials(UMaterialInterface* GlowMat, UMaterialInterface* RingMat);
	void PlayGlow(const FVector& Origin, const FLinearColor& Color, float InStart, float InEnd, float InDuration, float Intensity, float LightIntensity, const FVector& InStretch = FVector(1.0f), const FRotator& Rot = FRotator::ZeroRotator);
	void PlayRing(const FVector& Origin, const FLinearColor& Color, float InStart, float InEnd, float InDuration, float Intensity, float Fill, float Width, float LightIntensity, bool bHold = false);
	virtual void Tick(float DeltaSeconds) override;
};
