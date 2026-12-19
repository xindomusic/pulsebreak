#include "PulseProjectile.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

APulseProjectile::APulseProjectile()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereMesh(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	Core = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Core"));
	Glow = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Glow"));
	Trail = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Trail"));
	Core->SetupAttachment(RootComponent);
	Glow->SetupAttachment(RootComponent);
	Trail->SetupAttachment(RootComponent);
	for (UStaticMeshComponent* C : {Core.Get(), Glow.Get(), Trail.Get()})
	{
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetCastShadow(false);
		if (SphereMesh.Succeeded()) C->SetStaticMesh(SphereMesh.Object);
	}
	Light = CreateDefaultSubobject<UPointLightComponent>(TEXT("Light"));
	Light->SetupAttachment(RootComponent);
	Light->SetIntensity(0.0f);
	Light->SetAttenuationRadius(380.0f);
	Light->SetCastShadows(false);
	SetActorHiddenInGame(true);
}

void APulseProjectile::InitMaterials(UMaterialInterface* GlowMat)
{
	if (!GlowMat) return;
	CoreMID = UMaterialInstanceDynamic::Create(GlowMat, this);
	GlowMID = UMaterialInstanceDynamic::Create(GlowMat, this);
	TrailMID = UMaterialInstanceDynamic::Create(GlowMat, this);
	Core->SetMaterial(0, CoreMID);
	Glow->SetMaterial(0, GlowMID);
	Trail->SetMaterial(0, TrailMID);
}

void APulseProjectile::Launch(const FVector& Origin, const FVector& Dir, float Speed, float InDamage, bool InHostile, float InSize, float VisualScale)
{
	HitActors.Reset();
	bActive = true;
	bHostile = InHostile;
	Damage = InDamage;
	Size = InSize;
	VisualSize = InSize*VisualScale;
	Velocity = Dir.GetSafeNormal() * Speed;
	Life = bHostile ? 5.0f : 1.0f;
	Radius = (bHostile ? 30.0f : 22.0f) * Size;
	PreviousPosition = Origin;
	SetActorLocation(Origin);
	SetActorRotation(Velocity.Rotation());
	// Engine sphere = 100 cm. Hostile: fat glowing orange slug with white-hot core.
	// Player: long thin ice bolt.
	if (bHostile)
	{
		// Saturated storm-orange slug + ember tail: unmistakable vs the ice-blue player bolts.
		Core->SetRelativeScale3D(FVector(0.55f, 0.3f, 0.3f) * Size);
		Glow->SetRelativeScale3D(FVector(0.95f, 0.55f, 0.55f) * Size);
		Trail->SetRelativeScale3D(FVector(2.4f, 0.22f, 0.22f) * Size);
		Trail->SetRelativeLocation(FVector(-120.0f * Size, 0.0f, 0.0f));
		Trail->SetVisibility(true);
		if (CoreMID) { CoreMID->SetVectorParameterValue(TEXT("Color"), FLinearColor(1.0f, 0.42f, 0.04f)); CoreMID->SetScalarParameterValue(TEXT("Intensity"), 7.0f); }
		if (GlowMID) { GlowMID->SetVectorParameterValue(TEXT("Color"), FLinearColor(1.0f, 0.12f, 0.0f)); GlowMID->SetScalarParameterValue(TEXT("Intensity"), 4.5f); }
		if (TrailMID) { TrailMID->SetVectorParameterValue(TEXT("Color"), FLinearColor(1.0f, 0.18f, 0.0f)); TrailMID->SetScalarParameterValue(TEXT("Intensity"), 2.6f); }
		Light->SetIntensity(1400.0f);
		Light->SetLightColor(FLinearColor(1.0f, 0.36f, 0.08f));
	}
	else
	{
		// Grow the streak after launch so the tail never pokes through the rifle.
		Trail->SetVisibility(false);
		Core->SetRelativeScale3D(FVector(.92f, .15f, .15f) * VisualSize);
		Glow->SetRelativeScale3D(FVector(1.25f, .28f, .28f) * VisualSize);
		if (TrailMID)
		{
			TrailMID->SetVectorParameterValue(TEXT("Color"), FLinearColor(.015f,.38f,1.f));
			TrailMID->SetScalarParameterValue(TEXT("Intensity"), 4.6f);
		}
		if (CoreMID) { CoreMID->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.85f, 0.95f, 1.0f)); CoreMID->SetScalarParameterValue(TEXT("Intensity"), 5.0f); }
		if (GlowMID) { GlowMID->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.25f, 0.6f, 1.0f)); GlowMID->SetScalarParameterValue(TEXT("Intensity"), 2.5f); }
		Light->SetLightColor(FLinearColor(.09f,.52f,1.f));
		Light->SetIntensity(650.f);
	}
	SetActorHiddenInGame(false);
}

void APulseProjectile::Deactivate()
{
	bActive = false;
	Velocity = FVector::ZeroVector;
	SetActorHiddenInGame(true);
	Light->SetIntensity(0.0f);
}

void APulseProjectile::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!bActive) return;
	Life -= DeltaSeconds;
	PreviousPosition = GetActorLocation();
	SetActorLocation(PreviousPosition + Velocity * DeltaSeconds);
	if (!bHostile)
	{
		const float Length = FMath::Min(235.f, float(Velocity.Size()) * (1.f-Life));
		Trail->SetVisibility(true);
		Trail->SetRelativeLocation(FVector(-.5f*Length,0,0));
		Trail->SetRelativeScale3D(FVector(Length/100.f,.115f*VisualSize,.115f*VisualSize));
	}
	if (bHostile)
	{
		const float Throb = 1.0f + 0.14f * FMath::Sin(GetGameTimeSinceCreation() * 34.0f);
		Glow->SetRelativeScale3D(FVector(0.95f, 0.55f, 0.55f) * Size * Throb);
	}
	const FVector L = GetActorLocation();
	if (Life <= 0.0f || FMath::Abs(L.X) > 3000.0f || FMath::Abs(L.Y) > 3000.0f || L.Z < -50.0f)
	{
		Deactivate();
	}
}
