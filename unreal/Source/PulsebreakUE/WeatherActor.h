#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "WeatherActor.generated.h"

class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UDirectionalLightComponent;

// Storm ambience: instanced rain streaks that follow the action, and lightning
// strikes that flash the moonlight, the sky dome and the storm sea (actors
// tagged PB_Flash / PB_Moon by Content/Python/setup_assets.py).
UCLASS()
class PULSEBREAKUE_API AWeatherActor : public AActor
{
	GENERATED_BODY()

public:
	AWeatherActor();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	// 0..1 brightness of the current lightning flash (HUD uses it for a faint screen flash).
	float Flash = 0.0f;
	void Strike(bool bNear);

private:
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Rain;
	UPROPERTY() TArray<TObjectPtr<UMaterialInstanceDynamic>> FlashMIDs;
	UPROPERTY() TObjectPtr<UDirectionalLightComponent> Moon;

	TArray<FVector> Drops;
	TArray<FTransform> Xf;
	float MoonBase = 8.0f;
	FLinearColor MoonColor = FLinearColor::White;
	float NextStrike = 4.0f;
	float StrikeAge = 10.0f;
	float StrikeGain = 1.0f;
	FRandomStream Rng;

	FVector Focus() const;
};
