#include "WeatherActor.h"
#include "PulsebreakGameMode.h"
#include "MechPawn.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/StaticMeshActor.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/App.h"
#include "UObject/ConstructorHelpers.h"

static const int32 GDropCount = 650;
static const FVector GRainBox(2600.0f, 2100.0f, 1700.0f); // half extents around the focus
static const FVector GRainVel(-160.0f, -260.0f, -2900.0f);

AWeatherActor::AWeatherActor()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bTickEvenWhenPaused = true;
	Rain = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Rain"));
	RootComponent = Rain;
	Rain->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Rain->SetCastShadow(false);
	Rain->SetMobility(EComponentMobility::Movable);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cyl(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	if (Cyl.Succeeded()) Rain->SetStaticMesh(Cyl.Object);
}

FVector AWeatherActor::Focus() const
{
	if (const APawn* P = UGameplayStatics::GetPlayerPawn(this, 0))
	{
		const FVector L = P->GetActorLocation();
		return FVector(L.X, L.Y + 300.0f, 0.0f);
	}
	return FVector::ZeroVector;
}

void AWeatherActor::BeginPlay()
{
	Super::BeginPlay();
	Rng.Initialize(FParse::Param(FCommandLine::Get(), TEXT("PulsebreakAuto")) ? 77 : int32(FDateTime::Now().GetTicks() % 9973));
	if (UMaterialInterface* M = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_Rain.M_Rain"))) Rain->SetMaterial(0, M);
	SetActorLocation(FVector::ZeroVector);
	Rain->SetUsingAbsoluteLocation(true);
	const FVector C = Focus();
	Drops.SetNum(GDropCount);
	Xf.SetNum(GDropCount);
	for (int32 i = 0; i < GDropCount; ++i)
	{
		Drops[i] = C + FVector(Rng.FRandRange(-1.f, 1.f) * GRainBox.X, Rng.FRandRange(-1.f, 1.f) * GRainBox.Y, Rng.FRandRange(0.0f, 2.0f * GRainBox.Z));
		const float Len = Rng.FRandRange(0.9f, 1.6f);
		Xf[i] = FTransform(FRotationMatrix::MakeFromZ(GRainVel.GetSafeNormal()).Rotator(), Drops[i], FVector(0.014f, 0.014f, Len));
		Rain->AddInstance(Xf[i], true);
	}
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		if (It->ActorHasTag(TEXT("PB_Flash")))
		{
			if (UStaticMeshComponent* SM = It->FindComponentByClass<UStaticMeshComponent>())
			{
				if (UMaterialInterface* Base = SM->GetMaterial(0))
				{
					if (Base->GetName()==TEXT("M_StormSky"))
					{
						if (auto* Horizon=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Materials/M_KestrelSky.M_KestrelSky")))
							Base=Horizon;
					}
					UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(Base, this);
					SM->SetMaterial(0, MID);
					FlashMIDs.Add(MID);
				}
			}
		}
		if (ADirectionalLight* DL = Cast<ADirectionalLight>(*It))
		{
			Moon = Cast<UDirectionalLightComponent>(DL->GetLightComponent());
			if (Moon) { MoonBase = Moon->Intensity; MoonColor = Moon->GetLightColor(); }
		}
	}
	NextStrike = Rng.FRandRange(2.5f, 4.0f);
}

void AWeatherActor::Strike(bool bNear)
{
	StrikeAge = 0.0f;
	StrikeGain = bNear ? 1.0f : Rng.FRandRange(0.45f, 0.8f);
	APulsebreakGameMode* GM = Cast<APulsebreakGameMode>(UGameplayStatics::GetGameMode(this));
	if (!GM) return;
	// A jagged bolt on the horizon (seen from the title / hero cameras) and a soft
	// sky glow where it lands.
	const float A = Rng.FRandRange(0.0f, 2.0f * PI);
	const float D = Rng.FRandRange(9000.0f, 14000.0f);
	FVector P(FMath::Cos(A) * D, FMath::Sin(A) * D, 7000.0f);
	const FVector Bottom(P.X + Rng.FRandRange(-900.f, 900.f), P.Y + Rng.FRandRange(-900.f, 900.f), -1500.0f);
	const int32 Segs = 12;
	for (int32 i = 0; i < Segs; ++i)
	{
		const float K = float(i + 1) / Segs;
		FVector N = FMath::Lerp(FVector(P.X, P.Y, 7000.0f), Bottom, K);
		if (i < Segs - 1) N += FVector(Rng.FRandRange(-500.f, 500.f), Rng.FRandRange(-500.f, 500.f), 0.0f);
		const FVector Seg = N - P;
		const float Len = Seg.Size();
		GM->SpawnGlow((P + N) * 0.5f, FLinearColor(0.7f, 0.85f, 1.0f), 1.6f, 1.6f, 0.32f, 60.0f, 0.0f, FVector(Len / 160.0f, 1.0f, 1.0f), Seg.Rotation());
		if (i == 4 || i == 8)
		{
			const FVector Fork = N + FVector(Rng.FRandRange(-1400.f, 1400.f), Rng.FRandRange(-1400.f, 1400.f), -Rng.FRandRange(900.f, 2000.f));
			const FVector FS = Fork - N;
			GM->SpawnGlow((N + Fork) * 0.5f, FLinearColor(0.6f, 0.75f, 1.0f), 0.9f, 0.9f, 0.22f, 40.0f, 0.0f, FVector(FS.Size() / 90.0f, 1.0f, 1.0f), FS.Rotation());
		}
		P = N;
	}
	GM->SpawnGlow(FVector(Bottom.X, Bottom.Y, 3000.0f), FLinearColor(0.45f, 0.6f, 1.0f), 40.0f, 60.0f, 0.5f, 3.0f, 0.0f);
	GM->Sfx(TEXT("boss"), bNear ? 0.22f : 0.12f, Rng.FRandRange(0.38f, 0.5f), 0.5f);
}

void AWeatherActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const float Dt = FMath::Min(float(FApp::GetDeltaTime()), 0.1f);
	const bool bPaused = UGameplayStatics::IsGamePaused(this);

	// Lightning: double flicker then a slow decay.
	NextStrike -= Dt;
	if (NextStrike <= 0.0f)
	{
		Strike(Rng.FRand() < 0.35f);
		NextStrike = Rng.FRandRange(6.0f, 13.0f);
	}
	StrikeAge += Dt;
	float F = 0.0f;
	if (StrikeAge < 0.07f) F = 1.0f;
	else if (StrikeAge < 0.13f) F = 0.15f;
	else if (StrikeAge < 0.2f) F = 0.85f;
	else F = 0.85f * FMath::Exp(-(StrikeAge - 0.2f) * 7.0f);
	Flash = F * StrikeGain;
	if (Moon)
	{
		Moon->SetIntensity(MoonBase * (1.0f + 1.35f * Flash));
		Moon->SetLightColor(FMath::Lerp(MoonColor, FLinearColor(0.75f, 0.85f, 1.0f), FMath::Min(1.0f, Flash)));
	}
	for (UMaterialInstanceDynamic* MID : FlashMIDs)
	{
		if (MID) MID->SetScalarParameterValue(TEXT("Flash"), Flash);
	}

	// Rain: wrap drops inside a box that follows the action.
	const FVector C = Focus();
	const float Step = bPaused ? 0.0f : Dt;
	for (int32 i = 0; i < Drops.Num(); ++i)
	{
		FVector& D = Drops[i];
		D += GRainVel * Step;
		if (D.Z < -60.0f) D.Z += 2.0f * GRainBox.Z;
		const FVector Rel = D - C;
		if (Rel.X > GRainBox.X) D.X -= 2.0f * GRainBox.X;
		else if (Rel.X < -GRainBox.X) D.X += 2.0f * GRainBox.X;
		if (Rel.Y > GRainBox.Y) D.Y -= 2.0f * GRainBox.Y;
		else if (Rel.Y < -GRainBox.Y) D.Y += 2.0f * GRainBox.Y;
		Xf[i].SetLocation(D);
	}
	Rain->BatchUpdateInstancesTransforms(0, Xf, true, true, true);
	// From the high tactical camera rain reads as scratches on the deck: show it only in close views.
	const AMechPawn* MP = Cast<AMechPawn>(UGameplayStatics::GetPlayerPawn(this, 0));
	Rain->SetVisibility(MP == nullptr || MP->bHeroCam);
}
