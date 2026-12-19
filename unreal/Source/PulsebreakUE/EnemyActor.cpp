#include "EnemyActor.h"
#include "MachineShop.h"
#include "Components/AudioComponent.h"
#include "Sound/SoundBase.h"
#include "PulsebreakGameMode.h"
#include "MechPawn.h"
#include "PartManifest.h"
#include "PulseTypes.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Kismet/GameplayStatics.h"
#include "EngineUtils.h"
#include "UObject/ConstructorHelpers.h"

static const FLinearColor PBHostileColor(1.0f, 0.16f, 0.04f);
static const FLinearColor PBWarnColor(1.0f, 0.05f, 0.02f);

AEnemyActor::AEnemyActor()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> PlaneMesh(TEXT("/Engine/BasicShapes/Plane.Plane"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	Marker = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Marker"));
	Marker->SetupAttachment(RootComponent);
	AimLine = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("AimLine"));
	AimLine->SetupAttachment(RootComponent);
	for (UStaticMeshComponent* C : {Marker.Get(), AimLine.Get()})
	{
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetCastShadow(false);
		C->SetUsingAbsoluteRotation(true);
		C->SetUsingAbsoluteScale(true);
	}
	if (PlaneMesh.Succeeded()) Marker->SetStaticMesh(PlaneMesh.Object);
	if (CubeMesh.Succeeded()) AimLine->SetStaticMesh(CubeMesh.Object);
	AimLine->SetUsingAbsoluteLocation(true);
	AimLine->SetVisibility(false);
}

void AEnemyActor::BuildParts(const FString& Folder)
{
	for (const FString& Path : PB_GetPartPaths(Folder))
	{
		UStaticMesh* MeshAsset = LoadObject<UStaticMesh>(nullptr, *Path);
		if (!MeshAsset) continue;
		UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(this);
		Part->SetStaticMesh(MeshAsset);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->AttachToComponent(RootComponent, FAttachmentTransformRules::KeepRelativeTransform);
		Part->SetRelativeScale3D(FVector(VisualScale));
		AddInstanceComponent(Part);
		Part->RegisterComponent();
		Parts.Add(Part);
		BaseMaterials.Add(Part->GetMaterial(0));
	}
}

void AEnemyActor::Init(FName InKind, const FVector& Origin, bool bInElite, bool bDrop)
{
	Kind = InKind;
	bElite = bInElite;
	struct FStats { float HP; float Spd; float Radius; float Scale; };
	static const TMap<FName, FStats> Table = {
		{TEXT("gunner"), {55.0f, 250.0f, 100.0f, 1.95f}},
		{TEXT("charger"), {30.0f, 290.0f, 100.0f, 1.95f}},
		{TEXT("bruiser"), {140.0f, 150.0f, 145.0f, 1.9f}},
		{TEXT("splitter"), {40.0f, 220.0f, 105.0f, 1.95f}},
		{TEXT("mite"), {10.0f, 370.0f, 62.0f, 1.9f}},
		{TEXT("boss"), {5000.0f, 110.0f, 360.0f, 2.7f}},
	};
	const FStats& S = Table.FindChecked(Kind);
	MaxHealth = Health = S.HP * (bElite ? 1.8f : 1.0f);
	Speed = S.Spd;
	ContactRadius = S.Radius * (bElite ? 1.12f : 1.0f);
	VisualScale = S.Scale * (bElite ? 1.15f : 1.0f);
	FireTimer = FMath::FRandRange(0.7f, 1.2f);
	SlamTimer = FMath::FRandRange(2.5f, 3.5f);
	Strafe = FMath::RandBool() ? 1.0f : -1.0f;
	FlashMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_GlowWhite.M_GlowWhite"));
	BuildParts(Kind.ToString());
	if (Parts.Num()) Turbine=MachineShop::Weapon(Parts[0],Kind);
	if (Kind == TEXT("boss") || Kind == TEXT("gunner"))
	{
		UMaterialInterface* Material = LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Materials/M_Corona.M_Corona"));
		if (Material)
		{
			Ray = NewObject<UStaticMeshComponent>(this);
			Ray->SetStaticMesh(Marker->GetStaticMesh());
			Ray->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Ray->SetCastShadow(false);
			Ray->SetupAttachment(RootComponent);
			Ray->SetAbsolute(true,true,true);
			RayMID = UMaterialInstanceDynamic::Create(Material,this);
			Ray->SetMaterial(0,RayMID);
			Ray->SetVisibility(false);
			AddInstanceComponent(Ray);
			Ray->RegisterComponent();
		}
	}
	if (UMaterialInterface* RingMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_FXRing.M_FXRing")))
	{
		MarkerMID = UMaterialInstanceDynamic::Create(RingMat, this);
		Marker->SetMaterial(0, MarkerMID);
	}
	if (UMaterialInterface* GlowMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_FXGlow.M_FXGlow")))
	{
		AimMID = UMaterialInstanceDynamic::Create(GlowMat, this);
		AimLine->SetMaterial(0, AimMID);
	}
	// Additive overlay shell: white-hot hit flash, and a slow gold pulse on elites.
	if (UMaterialInterface* GlowMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_FXGlow.M_FXGlow")))
	{
		OverlayMID = UMaterialInstanceDynamic::Create(GlowMat, this);
		OverlayMID->SetScalarParameterValue(TEXT("Intensity"), 0.0f);
		for (UStaticMeshComponent* Part : Parts) Part->SetOverlayMaterial(OverlayMID);
	}
	Marker->SetRelativeLocation(FVector(0, 0, 4.0f));
	Marker->SetWorldScale3D(FVector(ContactRadius * 1.3f / 46.0f, ContactRadius * 1.3f / 46.0f, 1.0f));
	SetMarker(bElite ? PB::Gold() : PB::RoleColor(Kind), 2.4f, 0.0f);
	bDropping = bDrop;
	DropTime = 0.0f;
	SetActorLocation(Origin + FVector(0, 0, bDrop ? 900.0f : 0.0f));
}

void AEnemyActor::SetMarker(const FLinearColor& Color, float Intensity, float Fill)
{
	if (!MarkerMID) return;
	MarkerMID->SetVectorParameterValue(TEXT("Color"), Color);
	MarkerMID->SetScalarParameterValue(TEXT("Intensity"), Intensity);
	MarkerMID->SetScalarParameterValue(TEXT("Fill"), Fill);
	MarkerMID->SetScalarParameterValue(TEXT("Width"), 0.022f);
}

void AEnemyActor::ShowAim(const FVector& Dir, float Length, float Width, const FLinearColor& Color, float Intensity)
{
	const FVector Me = GetActorLocation();
	const FVector D = FVector(Dir.X, Dir.Y, 0.0f).GetSafeNormal();
	AimLine->SetVisibility(true);
	AimLine->SetWorldLocation(FVector(Me.X, Me.Y, 10.0f) + D * (ContactRadius + Length * 0.5f));
	AimLine->SetWorldRotation(D.Rotation());
	AimLine->SetWorldScale3D(FVector(Length / 100.0f, Width / 100.0f, 0.01f));
	if (AimMID)
	{
		AimMID->SetVectorParameterValue(TEXT("Color"), Color);
		AimMID->SetScalarParameterValue(TEXT("Intensity"), Intensity);
	}
}

void AEnemyActor::DrawBeam(APulsebreakGameMode* GM, const FVector& D, float Dt, bool bLive, AMechPawn* Contact)
{
	// Preserve the damage lane on the deck. The luminous ray links the
	// elevated optical core to the first obstruction, including on slopes.
	const FVector From = GetActorLocation();
	const FVector Eye = From + GetActorRightVector()*141.f + FVector(0,0,770.f);
	const FVector End = Contact ? Contact->GetActorLocation() + FVector(0,0,175)
		: From + D*BeamLength + FVector(0,0,105);
	const float VisibleRange = Contact ? FVector::Dist2D(From,End) : BeamLength;
	const FVector Span = End - Eye;
	ShowAim(D, FMath::Max(0.f,VisibleRange-ContactRadius), 170.f,
		FLinearColor(1.f,.027f,.004f), bLive ? .116f : .034f+.024f*BeamClock);
	if (RayMID)
	{
		Ray->SetVisibility(true);
		Ray->SetWorldLocationAndRotation((Eye+End)*.5, Span.Rotation());
		Ray->SetWorldScale3D(FVector(Span.Size()/100.,3.3f,1.f));
		RayMID->SetVectorParameterValue(TEXT("Control"),FLinearColor(BeamClock,bLive ? 1.f:0.f,Span.Size(),1.f));
	}
	if (bLive && BeamClock-Dt <= 1.f)
		BeamVoice = UGameplayStatics::SpawnSound2D(this, GM->Sounds.FindRef(TEXT("discharge")), .43f);
	ContactTimer -= Dt;
	if (ContactTimer > 0.f) return;
	ContactTimer = .042f;
	const float Heat = bLive ? 1.f : .2f+.55f*BeamClock;
	const FLinearColor Ion(1.f,.21f,.012f);
	GM->SpawnGlow(Eye, Ion, 1.25f*Heat,.28f,.114f,5.f,1400.f*Heat);
	GM->SpawnGlow(Eye + FVector(0,0,32), Ion, Heat,.14f,.105f, 4.f,0,FVector(4,.14f,.14f));
	if (!bLive)
	{
		const FVector Offset = FMath::VRand()*(215.f-90.f*Heat);
		GM->SpawnGlow(Eye+Offset,Ion,.12f,.03f,.16f,8.f,0,FVector(3,.66,.66),Offset.Rotation(),-Offset*6.f);
		return;
	}
	if (Contact || BeamLength < 2900.f)
	{
		// Keep the flare in front of solid cover even on grazing strikes.
		const FVector Strike = End-D*45.f;
		GM->SpawnGlow(Strike,Ion,.88f,1.74f,.17f,5.f,8500.f);
		GM->SpawnGlow(Strike,FLinearColor(1,.78f,.32f),.74f,.04f,.12f,7.f,0,FVector(4,.19,.19));
		GM->SpawnRing(FVector(Strike.X,Strike.Y,8), Ion, 22, 182, .26f, 3.f, .11f, .016f, 0);
		for(int i=0; i<5; ++i)
		{
			const FVector V = (FMath::VRand() - D*.52f + FVector::UpVector)*920.f;
			GM->SpawnGlow(Strike,Ion,.19f,.02f,.33f,12.f,0,FVector(5,.6,.6),V.Rotation(),V);
		}
	}
}

void AEnemyActor::HideAim()
{
	if (Ray) Ray->SetVisibility(false);
	if (BeamVoice.IsValid()) { BeamVoice->FadeOut(.13f,0.f); BeamVoice.Reset(); }
	AimLine->SetVisibility(false);
}

void AEnemyActor::SetFlash(bool bOn)
{
	for (int32 i = 0; i < Parts.Num(); ++i)
	{
		Parts[i]->SetMaterial(0, bOn && FlashMat ? FlashMat.Get() : BaseMaterials[i].Get());
	}
}

void AEnemyActor::Stun(float Seconds)
{
	StunTime = FMath::Max(StunTime, Kind == TEXT("boss") ? Seconds * 0.25f : Seconds);
	HideAim();
	if (State == 1 && Kind != TEXT("boss")) { State = 0; StateTime = 0.0f; }
}

void AEnemyActor::Damage(float Amount, const FVector& FromDir, bool bPulse)
{
	if (!IsAlive()) return;
	APulsebreakGameMode* GM = Cast<APulsebreakGameMode>(UGameplayStatics::GetGameMode(this));
	float Dmg = Amount;
	if (Kind == TEXT("bruiser") && !bPulse && ArmorBreakTime <= 0.0f)
	{
		const float Yaw = FMath::DegreesToRadians(GetActorRotation().Yaw);
		const FVector Facing(FMath::Sin(Yaw), -FMath::Cos(Yaw), 0.0f);
		if (FVector::DotProduct(FromDir.GetSafeNormal2D(), Facing) < -0.35f)
		{
			Dmg *= 0.25f;
			if (GM) GM->SpawnGlow(GetActorLocation() + Facing * ContactRadius + FVector(0, 0, 130), PB::Gold(), 0.2f, 0.7f, 0.1f, 18.0f, 0.0f);
		}
	}
	if (Kind == TEXT("bruiser") && bPulse && ArmorBreakTime <= 0.0f && Amount >= 20.0f)
	{
		ArmorBreakTime = 4.0f;
		if (GM) GM->AddFloater(GetActorLocation() + FVector(0, 0, 300), TEXT("ARMOR BROKEN"), PB::Gold(), 1.3f);
	}
	if (Kind == TEXT("charger") && State == 3) Dmg *= 1.5f;
	if (Kind == TEXT("boss") && !bPulse) Dmg *= 0.5f; // Guardian plating: pulses do the real work
	Health -= Dmg;
	bLastHitPulse = bPulse;
	LastDamagedTime = GetWorld()->GetTimeSeconds();
	// Throttled flash: big machines would otherwise read as permanently white under fire.
	const float Now = GetWorld()->GetTimeSeconds();
	const float Gap = (Kind == TEXT("boss") || Kind == TEXT("bruiser")) ? 0.22f : 0.09f;
	const bool bBigMachine = Kind == TEXT("boss") || Kind == TEXT("bruiser");
	if (bBigMachine && !bPulse && GM)
	{
		// Big machines keep their silhouette: hot sparks at the impact instead of a full flash.
		if (Now - LastFlashAt > Gap)
		{
			LastFlashAt = Now;
			GM->SpawnGlow(GetActorLocation() - FromDir.GetSafeNormal2D() * ContactRadius * 0.8f + FVector(0, 0, 150), FLinearColor(1.0f, 0.8f, 0.5f), 0.3f, 1.2f, 0.1f, 18.0f, 1500.0f);
		}
	}
	else if (Now - LastFlashAt > Gap)
	{
		// Keep silhouette + role colour: a scale punch and a hot spark instead of a white swap.
		LastFlashAt = Now;
		FlashTime = 0.08f;
		if (GM) GM->SpawnGlow(GetActorLocation() - FromDir.GetSafeNormal2D() * ContactRadius * 0.6f + FVector(0, 0, 110), bPulse ? FLinearColor(1.0f, 0.55f, 0.15f) : FLinearColor(0.6f, 0.85f, 1.0f), 0.2f, 0.8f, 0.09f, 14.0f, 800.0f);
	}
	const float Mass = Kind == TEXT("boss") ? 8.0f : (Kind == TEXT("bruiser") ? 3.0f : 1.0f);
	Knock += FromDir.GetSafeNormal2D() * (bPulse ? 1400.0f : 190.0f) / Mass;
	if (GM)
	{
		if (Kind != TEXT("boss")) GM->AddDamageNumber(this, GetActorLocation() + FVector(0, 0, ContactRadius * 2.2f), Dmg, bPulse ? PB::Storm() : PB::Bone(), bPulse ? 1.1f : 0.75f);
		GM->SfxAt(GetActorLocation(),TEXT("spall"), .27f, FMath::FRandRange(.79f, 1.09f), .12f);
	}
	if (Health <= 0.0f)
	{
		BeginDying();
		if (GM) GM->OnEnemyKilled(this);
		return;
	}
	if (Kind == TEXT("boss") && BossPhase == 1 && Health <= MaxHealth * 0.55f && GM)
	{
		BossPhase = 2;
		PatternTimer = 2.0f;
		PatternIndex = 0;
		GM->Announce(TEXT("GUARDIAN OVERDRIVE"), TEXT("CORE EXPOSED  ·  RADIAL BARRAGES INCOMING"), 2.6f, PB::Red(), 6);
		GM->SpawnBurst(GetActorLocation() + FVector(0, 0, 200), 2.5f, FLinearColor(1.0f, 0.2f, 0.05f));
		GM->SpawnShockwave(GetActorLocation(), 1300.0f, 1300.0f, 14.0f);
		GM->Sfx(TEXT("boss"), 0.8f, 1.15f);
		GM->Shake(0.6f);
		GM->HitStop(0.15f);
		GM->SlowMo(0.8f);
		for (int32 i = 0; i < 4; ++i)
		{
			const float A = i * PI * 0.5f + PI * 0.25f;
			GM->QueueSpawn(TEXT("mite"), GetActorLocation() + FVector(FMath::Cos(A), FMath::Sin(A), 0.0f) * 700.0f, 1.2f);
		}
	}
}

void AEnemyActor::FireSpread(APulsebreakGameMode* GM, const FVector& Dir, int32 Count, float SpreadDeg, float ShotSpeed, float Size)
{
	if (!GM) return;
	const FVector Me = GetActorLocation();
	for (int32 i = 0; i < Count; ++i)
	{
		const float Off = Count > 1 ? (float(i) - (Count - 1) * 0.5f) * SpreadDeg : 0.0f;
		const FVector D = Dir.RotateAngleAxis(Off, FVector::UpVector);
		GM->FireEnemyShot(Me + D * (ContactRadius + 40.0f), D, ShotSpeed, Size);
	}
	GM->SfxAt(GetActorLocation(),TEXT("kinetic_fire"), .33f, Kind == TEXT("boss") ? 0.8f : 1.1f, 0.06f);
}

void AEnemyActor::BeginDying()
{
	bDying = true;
	DyingTime = 0.0f;
	HideAim();
	Marker->SetVisibility(false);
	SetFlash(false);
	const FVector Me = GetActorLocation();
	FRandomStream Spread(GetUniqueID());
	for (UStaticMeshComponent* Part : Parts)
	{
		Part->SetCastShadow(false);
		const FVector Radial = (Part->Bounds.Origin - Me).GetSafeNormal2D();
		const FVector Scatter = FRotator(Spread.FRandRange(7.f,59.f), PartVel.Num()*137.51f,0).Vector();
		const FVector Dir = (Scatter + Radial*.25f).GetSafeNormal();
		PartVel.Add(Dir*Spread.FRandRange(570.f,1390.f)*(Kind==TEXT("boss") ? 1.45f : 1.f));
		PartSpin.Add(FRotator(Spread.FRandRange(-263.f,263.f), Spread.FRandRange(-320.f,320.f), Spread.FRandRange(-248.f,248.f)));
	}
}

void AEnemyActor::TickDying(float Dt)
{
	const bool Finale = Kind == TEXT("boss");
	const float Life = Finale ? 1.42f : .86f;
	// Secondary detonations peel off opposing sides in the slow-motion finish.
	if (Finale)
	{
		for (float Beat : {.093f,.215f,.32f})
		{
			if (DyingTime < Beat && DyingTime + Dt >= Beat)
			{
				if (APulsebreakGameMode* G = Cast<APulsebreakGameMode>(UGameplayStatics::GetGameMode(this)))
				{
					const FVector Offset = FRotator(0,Beat*1150.f,0).Vector()*330.f + FVector(0,0,235);
					G->SpawnBurst(GetActorLocation()+Offset,1.37f,FLinearColor(1,.13f,.013f));
					G->Shake(.17f);
				}
			}
		}
	}
	DyingTime += Dt;
	const float Fracture = FMath::SmoothStep(.013f,.23f,DyingTime);
	const float Decay = 1.f-FMath::SmoothStep(Life*.52f,Life,DyingTime);
	for (int32 i = 0; i < Parts.Num(); ++i)
	{
		PartVel[i].Z -= 2200.f * Dt;
		if (Parts[i]->GetRelativeLocation().Z <= 0.f && PartVel[i].Z < 0.f)
		{
			PartVel[i].Z *= -.4f;
			PartVel[i] *= .69f;
			PartSpin[i] *= .61f;
		}
		Parts[i]->AddRelativeLocation(PartVel[i] * Dt);
		Parts[i]->AddRelativeRotation(PartSpin[i] * Dt);
		const float Broken = Finale ? .25f+.052f*(i%4) : .71f;
		Parts[i]->SetRelativeScale3D(FVector(VisualScale*Decay*FMath::Lerp(1.f,Broken,Fracture)));
	}
	if (DyingTime > Life) Destroy();
}

void AEnemyActor::TickBoss(float Dt, APulsebreakGameMode* GM, AMechPawn* Mech, const FVector& Dir, float Dist, FVector& Move)
{
	const float Hold = 950.0f;
	if (Dist > Hold + 200.0f) Move = Dir * Speed;
	else if (Dist < Hold - 300.0f) Move = -Dir * Speed * 0.8f;
	else Move = FVector(-Dir.Y, Dir.X, 0) * Speed * 0.6f * Strafe;
	if (!bBeam && FMath::Sin(Age*.4f) > .97f && FMath::Sin((Age-Dt)*.4f) <= .97f) Strafe = -Strafe;
	if (bBeam)
	{
		// Sweeping core beam: 1.0 s warning line, then a 1.4 s sweep. Pylons and barricades block it.
		BeamClock += Dt;
		Move *= 0.2f;
		const bool bFiring = BeamClock > 1.0f;
		if (bFiring) BeamYaw += 50.0f * Dt * Strafe;
		const FVector D = FRotator(0.0f, BeamYaw, 0.0f).Vector();
		const FVector From = GetActorLocation();
		BeamLength = 2900.0f;
		for (float t = ContactRadius; t < 2900.0f; t += 40.0f)
		{
			if (PB::PointBlocked(From + D * t + FVector(0, 0, 100))) { BeamLength = t; break; }
		}
		const float W = bFiring ? 170.0f : 26.0f;
		const FVector Offset = Mech->GetActorLocation() - From;
		const float Along = FVector::DotProduct(Offset,D);
		const float Perp = FMath::Abs(Offset.X*D.Y - Offset.Y*D.X);
		const bool bHit = bFiring && Along>0.f && Along<BeamLength && Perp<W*.5f+60.f;
		DrawBeam(GM,D,Dt,bFiring,bHit ? Mech : nullptr);
		SetMarker(PBWarnColor,4.f,.05f);
		if (bFiring) GM->Shake(.04f);
		if (bHit) Mech->TakePulseDamage(14.f,FVector(-D.Y,D.X,0));
		if (BeamClock > 2.4f) { bBeam = false; HideAim(); PatternTimer = 1.6f; }
		return;
	}
	PatternTimer -= Dt;
	const float Tele = 0.65f;
	if (PatternTimer < Tele && PatternTimer > 0.0f)
	{
		const float Pulse = 0.5f + 0.5f * FMath::Sin(Age * 30.0f);
		SetMarker(PBWarnColor, 6.0f + 8.0f * Pulse, 0.35f + 0.3f * Pulse);
		const int32 Next = PatternIndex % 4;
		if (BossPhase == 1 && (Next == 0 || Next == 3)) ShowAim(Dir, 1200.0f, 40.0f, PBWarnColor, 6.0f + 6.0f * Pulse);
	}
	if (PatternTimer > 0.0f) return;
	HideAim();
	const int32 P = PatternIndex++ % 4;
	if (BossPhase == 1)
	{
		PatternTimer = 2.6f;
		if (P == 0 || P == 3) FireSpread(GM, Dir, 5, 11.0f, 780.0f, 1.3f);
		else if (P == 1) GM->SpawnShockwave(GetActorLocation(), 1200.0f, 1050.0f, 16.0f);
		else
		{
			for (int32 i = 0; i < 3; ++i)
			{
				const float A = FMath::DegreesToRadians(120.0f * i + Age * 40.0f);
				GM->QueueSpawn(TEXT("mite"), GetActorLocation() + FVector(FMath::Cos(A), FMath::Sin(A), 0) * 380.0f, 0.8f);
			}
		}
	}
	else
	{
		PatternTimer = 1.9f;
		if (P == 0)
		{
			bBeam = true;
			BeamClock = 0.0f;
			BeamYaw = FMath::RadiansToDegrees(FMath::Atan2(Dir.Y, Dir.X)) - 35.0f * Strafe;
			GM->Sfx(TEXT("focus"), .41f, 1.f, 0.f);
			GM->ShowHint(TEXT("beam"), TEXT("COVER"), TEXT("HIDE BEHIND A PYLON"), 4.5f);
			return;
		}
		if (P == 3)
		{
			const float Base = Age * 37.0f;
			for (int32 i = 0; i < 16; ++i)
			{
				const FVector D = FVector(1, 0, 0).RotateAngleAxis(Base + i * 22.5f, FVector::UpVector);
				GM->FireEnemyShot(GetActorLocation() + D * (ContactRadius + 40.0f), D, 640.0f, 1.2f);
			}
			GM->SfxAt(GetActorLocation(),TEXT("kinetic_fire"), .43f, 0.7f, 0.0f);
			GM->Shake(0.15f);
		}
		else if (P == 1) FireSpread(GM, Dir, 7, 8.0f, 900.0f, 1.2f);
		else
		{
			GM->SpawnShockwave(GetActorLocation(), 1300.0f, 1150.0f, 16.0f);
			if (P == 2) GM->QueueSpawn(TEXT("mite"), GetActorLocation() + Dir * 420.0f, 0.8f);
		}
	}
}

void AEnemyActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const float Dt = DeltaSeconds;
	Age += Dt;
	if (FlashTime > 0.0f)
	{
		FlashTime = FMath::Max(0.0f, FlashTime - Dt);
		const float Punch = VisualScale * (1.0f + 0.9f * FlashTime);
		if (!bDying) for (UStaticMeshComponent* Part : Parts) Part->SetRelativeScale3D(FVector(Punch));
	}
	if (OverlayMID)
	{
		const float Hit = FlashTime / 0.08f;
		const float Elite = bElite && !bDying ? 0.35f + 0.25f * FMath::Sin(Age * 5.0f) : 0.0f;
		const float Level = bDying ? 0.0f : FMath::Max(Hit * .48f, Elite);
		if (FMath::Abs(Level - OverlayLevel) > 0.01f)
		{
			OverlayLevel = Level;
			OverlayMID->SetVectorParameterValue(TEXT("Color"), Hit > Elite ? FLinearColor(1.0f, 0.95f, 0.85f) : FLinearColor(1.0f, 0.62f, 0.12f));
			OverlayMID->SetScalarParameterValue(TEXT("Intensity"), Level);
		}
	}
	if (bDying) { TickDying(Dt); return; }
	if (Turbine) Turbine->AddLocalRotation(FRotator(0,Dt*(bBeam?440.f:State==1?320.f:90.f),0));
	HitCooldown = FMath::Max(0.0f, HitCooldown - Dt);
	ArmorBreakTime = FMath::Max(0.0f, ArmorBreakTime - Dt);
	APulsebreakGameMode* GM = Cast<APulsebreakGameMode>(UGameplayStatics::GetGameMode(this));

	if (bDropping)
	{
		DropTime += Dt;
		const float T = FMath::Clamp(DropTime / 0.3f, 0.0f, 1.0f);
		FVector L = GetActorLocation();
		L.Z = 900.0f * (1.0f - T * T);
		SetActorLocation(L);
		if (T >= 1.0f)
		{
			bDropping = false;
			if (GM)
			{
				GM->SpawnRing(FVector(L.X, L.Y, 8.0f), FLinearColor(1.0f, 0.55f, 0.25f), ContactRadius * 0.6f, ContactRadius * 2.6f, 0.4f, 6.0f, 0.3f, 0.05f, 1500.0f);
				GM->Shake(Kind == TEXT("boss") ? 0.7f : (Kind == TEXT("bruiser") ? 0.25f : 0.06f));
				if (Kind == TEXT("boss") || Kind == TEXT("bruiser")) GM->Sfx(TEXT("armor_impact"), 0.7f, 0.6f);
			}
		}
		return;
	}

	AMechPawn* Mech = Cast<AMechPawn>(UGameplayStatics::GetPlayerPawn(this, 0));
	if (!Mech || Mech->bDead || !GM || !GM->InRun())
	{
		HideAim();
		return;
	}
	const FVector Me = GetActorLocation();
	FVector ToPlayer = Mech->GetActorLocation() - Me;
	ToPlayer.Z = 0.0f;
	const float Dist = ToPlayer.Size();
	const FVector Dir = Dist > 1.0f ? ToPlayer / Dist : FVector::ForwardVector;

	// Face the player (part meshes face +Y at identity in UE import space).
	const FVector FaceDir = (Kind == TEXT("charger") && State >= 1 && State <= 2) ? ChargeDir : Dir;
	const float DesiredYaw = Kind == TEXT("boss") ? (bBeam ? BeamYaw : Dir.Rotation().Yaw) - 90.f : FaceDir.Rotation().Yaw + 90.f;
	FRotator Rot = GetActorRotation();
	Rot.Yaw = FMath::FixedTurn(Rot.Yaw, DesiredYaw, (StunTime > 0.0f ? 0.0f : 260.0f) * Dt);
	Rot.Pitch = (Kind == TEXT("charger") && State == 2) ? -9.0f : FMath::Sin(Age * 7.0f) * 1.4f;
	Rot.Roll = StunTime > 0.0f ? FMath::Sin(Age * 40.0f) * 4.0f : 0.0f;
	SetActorRotation(Rot);

	FVector Move = FVector::ZeroVector;
	StateTime += Dt;
	const FLinearColor Idle = bElite ? PB::Gold() : PB::RoleColor(Kind);
	SetMarker(Idle, 2.4f, 0.0f);

	if (StunTime > 0.0f)
	{
		StunTime -= Dt;
		SetMarker(PB::Ice(), 4.0f, 0.25f);
	}
	else if (Kind == TEXT("gunner"))
	{
		const float Hold = 1000.0f;
		if (Dist > Hold + 150.0f) Move = Dir * Speed;
		else if (Dist < Hold - 300.0f) Move = -Dir * Speed * 0.7f;
		else Move = FVector(-Dir.Y, Dir.X, 0) * Speed * 0.45f * Strafe;
		if (BurstLeft > 0)
		{
			BurstTimer -= Dt;
			if (BurstTimer <= 0.0f) { FireSpread(GM, AimDir, 1, 0.0f, 780.0f); BurstLeft--; BurstTimer = 0.16f; }
		}
		FireTimer -= Dt;
		if (FireTimer < 0.6f && FireTimer > 0.0f && Dist < 1900.0f)
		{
			if (FireTimer > 0.2f) AimDir = Dir; // tracks, then locks for the last 0.2 s
			const float K = 1.0f - FireTimer / 0.6f;
			// Project the warning from the same height and direction as the burst.
			const FVector Port = GetActorLocation() + AimDir*(ContactRadius+40.f) + FVector(0,0,120);
			float Range = 0.f;
			while (Range < 960.f && !PB::PointBlocked(Port+AimDir*Range)) Range += 20.f;
			if (RayMID)
			{
				Ray->SetVisibility(Range > 0.f);
				Ray->SetWorldLocationAndRotation(Port+AimDir*Range*.5f, AimDir.Rotation());
				Ray->SetWorldScale3D(FVector(Range/100.f,.94f,1.f));
				RayMID->SetVectorParameterValue(TEXT("Control"), FLinearColor(K,0,Range,.62f+.5f*K));
			}
			else ShowAim(AimDir, Range, 10.f, PBWarnColor, .7f+K);
			ContactTimer -= Dt;
			if (ContactTimer <= 0.f)
			{
				ContactTimer = .065f;
				GM->SpawnGlow(Port, PB::FXAmber(), .23f+.46f*K, .12f, .12f, 5.f, 700.f);
			}
			SetMarker(PBWarnColor, 3.0f + 6.0f * K, 0.2f);
		}
		else if (FireTimer <= 0.0f)
		{
			HideAim();
			if (Dist < 1900.0f)
			{
				if (bElite) FireSpread(GM, AimDir, 3, 12.0f, 780.0f);
				else if (GM->Threat >= 3) { BurstLeft = 3; BurstTimer = 0.0f; }
				else { BurstLeft = 2; BurstTimer = 0.0f; }
				GM->ShowHint(TEXT("harvest"), TEXT("SPACE"), TEXT("DASH THROUGH ORANGE SHOTS"), 14.0f);
			}
			FireTimer = FMath::FRandRange(1.5f, 2.1f);
		}
		if (FMath::Sin(Age * 0.5f + Strafe) > 0.98f) Strafe = -Strafe;
	}
	else if (Kind == TEXT("charger"))
	{
		if (State == 0)
		{
			Move = Dir * Speed;
			if (Dist < 720.0f) { State = 1; StateTime = 0.0f; ChargeDir = Dir; }
		}
		else if (State == 1)
		{
			Move = -Dir * 50.0f;
			if (StateTime < 0.35f) ChargeDir = Dir;
			const float Pulse = 0.5f + 0.5f * FMath::Sin(Age * 28.0f);
			ShowAim(ChargeDir, 1350.0f, 150.0f, PBWarnColor, 0.9f + 1.6f * Pulse);
			SetMarker(PBWarnColor, 6.0f + 6.0f * Pulse, 0.4f);
			if (StateTime > 0.75f) { State = 2; StateTime = 0.0f; HideAim(); GM->Sfx(TEXT("dash"), 0.45f, 0.7f); }
		}
		else if (State == 2)
		{
			Move = ChargeDir * 1500.0f;
			if (StateTime > 0.62f || FMath::Abs(Me.X) > 2080.0f || FMath::Abs(Me.Y) > 2080.0f) { State = 3; StateTime = 0.0f; }
		}
		else
		{
			SetMarker(PB::Slate(), 2.0f, 0.1f);
			if (StateTime > 0.9f) { State = 0; StateTime = 0.0f; }
		}
	}
	else if (Kind == TEXT("bruiser"))
	{
		if (State == 0)
		{
			Move = Dist > 360.0f ? Dir * Speed : FVector::ZeroVector;
			SlamTimer -= Dt;
			if (SlamTimer <= 0.0f && Dist < 1000.0f)
			{
				State = 1;
				StateTime = 0.0f;
				GM->Sfx(TEXT("warning"), 0.4f, 0.8f, 0.3f);
				// Show the full danger radius for the whole wind-up.
				GM->SpawnRing(FVector(Me.X, Me.Y, 9.0f), PBWarnColor, 1000.0f, 1000.0f, 0.95f, 3.5f, 0.0f, 0.006f, 0.0f, true);
			}
			FireTimer -= Dt;
			if (FireTimer <= 0.0f)
			{
				if (GM->Threat >= 4 || bElite) FireSpread(GM, Dir, 3, 13.0f, 720.0f, 1.15f);
				FireTimer = 3.2f;
			}
		}
		else
		{
			const float K = StateTime / 0.95f;
			const float Pulse = 0.5f + 0.5f * FMath::Sin(Age * 26.0f);
			Marker->SetWorldScale3D(FVector(ContactRadius * (1.3f + 1.6f * K) / 46.0f, ContactRadius * (1.3f + 1.6f * K) / 46.0f, 1.0f));
			SetMarker(PBWarnColor, 6.0f + 8.0f * Pulse, 0.35f + 0.35f * K);
			GM->ShowHint(TEXT("jump"), TEXT("F"), TEXT("JUMP THE SHOCKWAVE"), 4.0f);
			if (StateTime > 0.95f)
			{
				Marker->SetWorldScale3D(FVector(ContactRadius * 1.3f / 46.0f, ContactRadius * 1.3f / 46.0f, 1.0f));
				GM->SpawnShockwave(Me, 1000.0f, 1100.0f, 16.0f);
				State = 0;
				SlamTimer = FMath::FRandRange(4.5f, 5.8f);
			}
		}
		if (ArmorBreakTime > 0.0f) SetMarker(PB::Gold(), 3.0f + 3.0f * FMath::Abs(FMath::Sin(Age * 10.0f)), 0.2f);
	}
	else if (Kind == TEXT("boss"))
	{
		TickBoss(Dt, GM, Mech, Dir, Dist, Move);
	}
	else // splitter / mite rushers with a weave so they are not trivially kited
	{
		const float Weave = Kind == TEXT("mite") ? 0.55f : 0.3f;
		Move = (Dir + FVector(-Dir.Y, Dir.X, 0) * FMath::Sin(Age * 5.0f + Strafe) * Weave).GetSafeNormal() * Speed;
	}

	// Separation so groups read as individuals rather than a blob.
	for (TActorIterator<AEnemyActor> It(GetWorld()); It; ++It)
	{
		if (*It == this || !It->IsAlive()) continue;
		const FVector D = Me - It->GetActorLocation();
		const float Min = (ContactRadius + It->ContactRadius) * 0.9f;
		const float L = D.Size2D();
		if (L < Min && L > 1.0f) Move += FVector(D.X, D.Y, 0) / L * (Min - L) * 6.0f;
	}

	Knock *= FMath::Exp(-7.0f * Dt);
	FVector NewLoc = Me + (Move + Knock) * Dt;
	NewLoc.X = FMath::Clamp(NewLoc.X, -2120.0f, 2120.0f);
	NewLoc.Y = FMath::Clamp(NewLoc.Y, -2120.0f, 2120.0f);
	NewLoc.Z = (Kind == TEXT("mite") || Kind == TEXT("splitter")) ? FMath::Abs(FMath::Sin(Age * 9.0f)) * 10.0f : 0.0f;
	if (PB::ResolveObstacles(NewLoc, ContactRadius * 0.8f) && Kind == TEXT("charger") && State == 2)
	{
		// Baited into cover: the charger crashes, takes damage and is stunned.
		State = 3;
		StateTime = -1.0f;
		Stun(1.6f);
		GM->SpawnBurst(NewLoc + FVector(0, 0, 120), 1.0f, PB::Gold());
		GM->AddFloater(NewLoc + FVector(0, 0, 300), TEXT("CRASHED"), PB::Gold(), 1.1f);
		GM->Shake(0.2f);
		GM->Sfx(TEXT("armor_impact"), 0.8f, 0.8f, 0.0f);
		Damage(20.0f, -ChargeDir, false);
		if (!IsAlive()) return;
	}
	if (GM->bSky && Kind != TEXT("boss")) GM->BlockGate(Me,NewLoc,ContactRadius*.7f);
	TravelVelocity=Dt>0 ? (NewLoc-Me)/Dt : FVector::ZeroVector;
	SetActorLocation(NewLoc);

	// Contact damage (dash grants i-frames; mites detonate).
	if (Dist < ContactRadius + 70.0f && HitCooldown <= 0.0f && !Mech->IsDashing() && Mech->Altitude() < 120.0f)
	{
		const float Dmg = Kind == TEXT("boss") ? 20.0f : (Kind == TEXT("charger") && State == 2 ? 18.0f : (Kind == TEXT("mite") ? 8.0f : 11.0f));
		Mech->TakePulseDamage(Dmg, Dir);
		HitCooldown = 0.9f;
		if (Kind == TEXT("mite"))
		{
			GM->SpawnBurst(GetActorLocation() + FVector(0, 0, 60), 0.6f, FLinearColor(1.0f, 0.35f, 0.05f));
			Health = 0.0f;
			BeginDying();
		}
	}
}
