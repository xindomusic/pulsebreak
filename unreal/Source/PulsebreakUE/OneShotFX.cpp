#include "OneShotFX.h"
#include "Kismet/GameplayStatics.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

AOneShotFX::AOneShotFX()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereMesh(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> PlaneMesh(TEXT("/Engine/BasicShapes/Plane.Plane"));
	Sphere = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Sphere"));
	Sphere->SetupAttachment(RootComponent);
	Ring = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Ring"));
	Ring->SetupAttachment(RootComponent);
	for (UStaticMeshComponent* C : {Sphere.Get(), Ring.Get()})
	{
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetCastShadow(false);
		C->SetVisibility(false);
	}
	if (SphereMesh.Succeeded()) Sphere->SetStaticMesh(SphereMesh.Object);
	if (PlaneMesh.Succeeded()) Ring->SetStaticMesh(PlaneMesh.Object);
	Light = CreateDefaultSubobject<UPointLightComponent>(TEXT("Light"));
	Light->SetupAttachment(RootComponent);
	Light->SetIntensity(0.0f);
	Light->SetAttenuationRadius(1400.0f);
	Light->SetCastShadows(false);
}

void AOneShotFX::InitMaterials(UMaterialInterface* GlowMat, UMaterialInterface* RingMat)
{
	if (GlowMat) { SphereMID = UMaterialInstanceDynamic::Create(GlowMat, this); Sphere->SetMaterial(0, SphereMID); }
	if (RingMat) { RingMID = UMaterialInstanceDynamic::Create(RingMat, this); Ring->SetMaterial(0, RingMID); }
}

void AOneShotFX::PlayGlow(const FVector& Origin, const FLinearColor& Color, float InStart, float InEnd, float InDuration, float Intensity, float LightIntensity, const FVector& InStretch, const FRotator& Rot)
{
	bActive = true;
	bCloud = bBallistic = false;
	Drift = FVector::ZeroVector;
	bRing = false;
	bLinear = false;
	bHoldThenFade = false;
	Age = 0.0f;
	Duration = FMath::Max(0.03f, InDuration);
	StartScale = InStart;
	EndScale = InEnd;
	const bool bFriendly = Color.B > Color.R && Color.G > Color.R;
	Intensity *= bFriendly ? 0.22f : 0.83f;
	LightIntensity *= bFriendly ? 0.13f : 0.42f;
	StartIntensity = Intensity;
	StartLight = LightIntensity;
	Stretch = InStretch;
	SetActorLocationAndRotation(Origin, Rot);
	if (SphereMID) { SphereMID->SetVectorParameterValue(TEXT("Color"), Color); SphereMID->SetScalarParameterValue(TEXT("Intensity"), Intensity); }
	Sphere->SetVisibility(true);
	Ring->SetVisibility(false);
	Sphere->SetRelativeScale3D(Stretch * StartScale);
	Light->SetLightColor(Color);
	Light->SetIntensity(StartLight);
}

void AOneShotFX::PlayRing(const FVector& Origin, const FLinearColor& Color, float InStart, float InEnd, float InDuration, float Intensity, float Fill, float Width, float LightIntensity, bool bHold)
{
	bActive = true;
	bCloud = bBallistic = false;
	Drift = FVector::ZeroVector;
	if (RingMID && Ring->GetMaterial(0)!=RingMID) Ring->SetMaterial(0, RingMID);
	bRing = true;
	bLinear = false;
	bHoldThenFade = bHold;
	Age = 0.0f;
	Duration = FMath::Max(0.03f, InDuration);
	StartScale = InStart;
	EndScale = InEnd;
	const bool bFriendly = Color.B > Color.R && Color.G > Color.R;
	Intensity *= bFriendly ? 0.22f : 0.83f;
	LightIntensity *= bFriendly ? 0.13f : 0.42f;
	StartIntensity = Intensity;
	StartLight = LightIntensity;
	Fill *= bFriendly ? 0.12f : 1.0f;
	RingFill = Fill;
	RingWidth = Width;
	SetActorLocationAndRotation(Origin, FRotator::ZeroRotator);
	if (RingMID)
	{
		RingMID->SetVectorParameterValue(TEXT("Color"), Color);
		RingMID->SetScalarParameterValue(TEXT("Intensity"), Intensity);
		RingMID->SetScalarParameterValue(TEXT("Fill"), Fill);
		RingMID->SetScalarParameterValue(TEXT("Width"), Width);
	}
	Ring->SetVisibility(true);
	Sphere->SetVisibility(false);
	Ring->SetRelativeScale3D(FVector(StartScale, StartScale, 1.0f));
	Light->SetLightColor(Color);
	Light->SetIntensity(StartLight);
}

// Reuse the ring plane for a camera-facing billow. Advect the noise in
// material space while the volume expands, rises, cools and disperses.
void AOneShotFX::Cloud(UMaterialInterface* Material, FVector Origin, FVector Flow, float Size, float Life, bool Cold)
{
	if (!CloudMID) CloudMID = UMaterialInstanceDynamic::Create(Material,this);
	bActive = bCloud = true;
	bRing = bLinear = bBallistic = bHoldThenFade = false;
	bCold = Cold;
	Age = StartLight = 0.f;
	Duration = Life;
	Seed = FMath::FRandRange(.1f,71.f);
	Drift = Flow;
	StartScale = Size*.29f;
	EndScale = Size;
	SetActorLocation(Origin);
	Light->SetIntensity(0.f);
	Sphere->SetVisibility(false);
	Ring->SetMaterial(0,CloudMID);
	Ring->SetRelativeScale3D(FVector(StartScale));
	Ring->SetVisibility(true);
	CloudMID->SetVectorParameterValue(TEXT("Control"),FLinearColor(0,Seed,bCold,1));
}

void AOneShotFX::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!bActive) return;
	Age += DeltaSeconds;
	const float P = FMath::Clamp(Age / Duration, 0.0f, 1.0f);
	const float Ease = 1.0f - FMath::Pow(1.0f - P, 3.0f);
	const float S = FMath::Lerp(StartScale, EndScale, (bHoldThenFade || bLinear) ? P : Ease);
	float Fade = bHoldThenFade ? (P < 0.75f ? (0.7f + 0.3f * FMath::Abs(FMath::Sin(Age * 14.0f))) : (1.0f - P) * 4.0f)
		: (bLinear ? 0.4f + 0.6f * P : FMath::Square(1.0f - P));
	if (bBallistic)
	{
		Drift.Z -= 1850.f * DeltaSeconds;
		if (GetActorLocation().Z < 12.f && Drift.Z < 0)
		{
			Drift.Z *= -.32f;
			Drift *= .64f;
		}
		SetActorRotation(Drift.Rotation());
	}
	if (Drift.SizeSquared() > 0.0f) AddActorWorldOffset(Drift * DeltaSeconds);
	if (bCloud)
	{
		if (const APlayerCameraManager* Cam = UGameplayStatics::GetPlayerCameraManager(this,0))
		{
			const FVector Normal = (Cam->GetCameraLocation() - GetActorLocation()).GetSafeNormal();
			const FVector Right = Cam->GetActorRightVector();
			SetActorRotation(FRotationMatrix::MakeFromZX(Normal,Right).ToQuat());
		}
		Ring->SetRelativeScale3D(FVector(S));
		CloudMID->SetVectorParameterValue(TEXT("Control"),FLinearColor(P,Seed,bCold,.94f));
	}
	else if (bRing)
	{
		Ring->SetRelativeScale3D(FVector(S, S, 1.0f));
		if (RingMID) RingMID->SetScalarParameterValue(TEXT("Intensity"), StartIntensity * Fade);
	}
	else
	{
		Sphere->SetRelativeScale3D(Stretch * S);
		if (SphereMID) SphereMID->SetScalarParameterValue(TEXT("Intensity"), StartIntensity * Fade);
	}
	Light->SetIntensity(StartLight * Fade);
	if (P >= 1.0f)
	{
		bActive = false;
		bLinear = false;
		Drift = FVector::ZeroVector;
		Sphere->SetVisibility(false);
		Ring->SetVisibility(false);
		Light->SetIntensity(0.0f);
	}
}
