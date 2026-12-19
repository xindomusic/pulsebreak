#include "MechPawn.h"
#include "Kestrel.h"
#include "ProceduralMeshComponent.h"
#include "Components/AudioComponent.h"
#include "Sound/SoundBase.h"
#include "PulsebreakGameMode.h"
#include "PulseProjectile.h"
#include "WeatherActor.h"
#include "EnemyActor.h"
#include "PBAnimInstance.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimSingleNodeInstance.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/InputComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "EngineUtils.h"
#include "GameFramework/SpringArmComponent.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/App.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "GameFramework/PlayerController.h"
#include "UObject/ConstructorHelpers.h"

static const TCHAR* G_CourierMesh = TEXT("/Game/Mech/courier.courier");
static const TCHAR* G_AnimIdle = TEXT("/Game/Mech/courier_Anim_Idle.courier_Anim_Idle");
static const TCHAR* G_AnimRun = TEXT("/Game/Mech/courier_Anim_Run.courier_Anim_Run");
static const TCHAR* G_AnimDash = TEXT("/Game/Mech/courier_Anim_Dash.courier_Anim_Dash");
static const TCHAR* G_AnimGlide = TEXT("/Game/Mech/courier_Anim_Glide.courier_Anim_Glide");

static const float GCamPitch = -58.0f;
static const float GCamYaw = 90.0f; // gameplay camera looks north (+Y)
static FString LookSettingsPath() { return FPaths::ProjectSavedDir()/TEXT("pilot_speed.txt"); }
static const float GMechScale = 1.85f;

AMechPawn::AMechPawn()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bTickEvenWhenPaused = true;
	bUseControllerRotationYaw = false;
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;
	Mech = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Mech"));
	Mech->SetupAttachment(Root);
	Mech->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mech->SetRelativeScale3D(FVector(GMechScale));
	Mech->SetRenderCustomDepth(true); // x-ray silhouette when occluded (M_PPHeroXray)
	RifleRoot = CreateDefaultSubobject<USceneComponent>(TEXT("RifleRoot"));
	RifleRoot->SetupAttachment(Root);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> PlaneMesh(TEXT("/Engine/BasicShapes/Plane.Plane"));
	FootRing = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("FootRing"));
	FootRing->SetupAttachment(Root);
	FootRing->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	FootRing->SetCastShadow(false);
	FootRing->SetUsingAbsoluteLocation(true);
	FootRing->SetUsingAbsoluteRotation(true);
	FootRing->SetUsingAbsoluteScale(true);
	if (PlaneMesh.Succeeded()) FootRing->SetStaticMesh(PlaneMesh.Object);

	// The Courier carries its own storm light: it always stands in a pool of cyan.
	CoreLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("CoreLight"));
	CoreLight->SetupAttachment(Root);
	CoreLight->SetRelativeLocation(FVector(0.0f, 0.0f, 70.0f));
	CoreLight->SetIntensityUnits(ELightUnits::Candelas);
	CoreLight->SetIntensity(120.0f);
	CoreLight->SetAttenuationRadius(700.0f);
	CoreLight->SetLightColor(FLinearColor(0.35f, 0.8f, 1.0f));
	CoreLight->SetCastShadows(false);

	// Low sunset edge and sky bounce for the exterior inspection camera.
	Sunset=CreateDefaultSubobject<UPointLightComponent>(TEXT("Sunset"));
	SkylightFill=CreateDefaultSubobject<UPointLightComponent>(TEXT("SkylightFill"));
	for(auto* Light:{Sunset.Get(),SkylightFill.Get()})
	{
		Light->SetupAttachment(Root);
		const bool Back=Light==Sunset;
		Light->SetRelativeLocation(Back?FVector(-302,-65,451):FVector(300,150,337));
		Light->SetLightColor(Back?FLinearColor(1.f,.263f,.053f):FLinearColor(.38f,.6f,1.f));
		Light->SetIntensityUnits(ELightUnits::Candelas);
		Light->SetIntensity(Back?618:85);
		Light->SetAttenuationRadius(710);
		Light->SetSourceRadius(39);
		Light->SetCastShadows(false);
		Light->SetVisibility(false);
	}

	GameArm = CreateDefaultSubobject<USpringArmComponent>(TEXT("GameArm"));
	GameArm->SetupAttachment(Root);
	GameArm->SetUsingAbsoluteLocation(true);
	GameArm->SetUsingAbsoluteRotation(true);
	GameArm->TargetArmLength = 4050.0f;
	GameArm->bUsePawnControlRotation = false;
	GameArm->bDoCollisionTest = false;
	GameCam = CreateDefaultSubobject<UCameraComponent>(TEXT("GameCam"));
	GameCam->SetupAttachment(GameArm, USpringArmComponent::SocketName);
	GameCam->SetFieldOfView(40.0f);

	HeroArm = CreateDefaultSubobject<USpringArmComponent>(TEXT("HeroArm"));
	HeroArm->SetupAttachment(Root);
	HeroArm->SetUsingAbsoluteRotation(true);
	HeroArm->TargetArmLength = 820.0f;
	HeroArm->TargetOffset = FVector(0.0f, 0.0f, 150.0f);
	HeroArm->bUsePawnControlRotation = false;
	HeroArm->bDoCollisionTest = false;
	HeroCam = CreateDefaultSubobject<UCameraComponent>(TEXT("HeroCam"));
	HeroCam->SetupAttachment(HeroArm, USpringArmComponent::SocketName);
	HeroCam->SetFieldOfView(42.0f);

	PilotCam=CreateDefaultSubobject<UCameraComponent>(TEXT("PilotCam"));
	PilotCam->SetupAttachment(Root);
	PilotCam->SetUsingAbsoluteRotation(true);
	PilotCam->SetRelativeLocation(FVector(10,0,268));
	PilotCam->SetFieldOfView(87.f);
	PilotCam->SetAutoActivate(false);
}

APulsebreakGameMode* AMechPawn::GM() const
{
	return Cast<APulsebreakGameMode>(UGameplayStatics::GetGameMode(this));
}

void AMechPawn::BeginPlay()
{
	Super::BeginPlay();
	if (USkeletalMesh* SkelMesh = LoadObject<USkeletalMesh>(nullptr, G_CourierMesh))
	{
		Mech->SetSkeletalMesh(SkelMesh);
		Mech->SetAnimationMode(EAnimationMode::AnimationBlueprint);
		Mech->SetAnimInstanceClass(UPBAnimInstance::StaticClass());
		// Carbine follows the torso bone (lean, twist, rolls) from its bind-pose offset.
		const FReferenceSkeleton& Ref = SkelMesh->GetRefSkeleton();
		const int32 TorsoIdx = Ref.FindBoneIndex(TEXT("torso"));
		if (TorsoIdx != INDEX_NONE)
		{
			FTransform TorsoCS = FTransform::Identity;
			for (int32 i = TorsoIdx; i != INDEX_NONE; i = Ref.GetParentIndex(i)) TorsoCS = TorsoCS * Ref.GetRefBonePose()[i];
			// Carbine in the right hand, barrel along the pawn's forward; expressed in the (yawed) mesh frame.
			const FTransform RifleActor(FRotator(0.0f, -90.0f, 0.0f));
			const FTransform RifleCS = RifleActor * FTransform(FRotator(0.0f, -90.0f, 0.0f)).Inverse();
			RifleToTorso = RifleCS * TorsoCS.Inverse();
			bRifleBound = true;
		}
	}
	AnimIdle = LoadObject<UAnimSequence>(nullptr, G_AnimIdle);
	AnimRun = LoadObject<UAnimSequence>(nullptr, G_AnimRun);
	AnimDash = LoadObject<UAnimSequence>(nullptr, G_AnimDash);
	AnimGlide = LoadObject<UAnimSequence>(nullptr, G_AnimGlide);
	Finish=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Materials/M_Kestrel.M_Kestrel"));
	BuildRifle();
	if (UMaterialInterface* RingMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_FXRing.M_FXRing")))
	{
		FootMID = UMaterialInstanceDynamic::Create(RingMat, this);
		FootRing->SetMaterial(0, FootMID);
	}
	FacingYaw = 90.0f;
	CamFocus = FVector(GetActorLocation().X, GetActorLocation().Y, 0.0f);
	bAuto = FParse::Param(FCommandLine::Get(), TEXT("PulsebreakAuto"));
	FString SavedSpeed;
	if (!bAuto && FFileHelper::LoadFileToString(SavedSpeed,*LookSettingsPath()) && SavedSpeed.IsNumeric())
		LookSpeed=FMath::Clamp(FCString::Atoi(*SavedSpeed),1,10);
	// The rig's bind pose faces +Y (the reactor pack sits at -Y), so turn it to face the pawn's +X.
	Mech->SetRelativeRotation(FRotator(0.0f, -90.0f, 0.0f));
	BuildArmor();
	SetHeroCam(GM() && GM()->Phase==EPBPhase::Title);
}

void AMechPawn::BuildArmor()
{
	// Retain the animation driver only. Each rigid section is built directly
	// in the bind frame, with no imported render meshes or kit manifest.
	auto* Rig=Cast<USkeletalMesh>(Mech->GetSkinnedAsset());
	if (!Rig) return;
	const FReferenceSkeleton& Ref=Rig->GetRefSkeleton();
	for(const TCHAR* Name:{TEXT("body"),TEXT("torso"),TEXT("head"),TEXT("reactor"),
		TEXT("shoulder_l"),TEXT("shoulder_r"),TEXT("elbow_l"),TEXT("elbow_r"),TEXT("fist_l"),TEXT("fist_r"),
		TEXT("hip_l"),TEXT("hip_r"),TEXT("knee_l"),TEXT("knee_r"),TEXT("ankle_l"),TEXT("ankle_r"),
		TEXT("wing_l"),TEXT("wing_r"),TEXT("thruster_l"),TEXT("thruster_r")})
	{
		const int Idx=Ref.FindBoneIndex(Name);
		if(!ensure(Idx!=INDEX_NONE)) continue;
		FTransform Pose=FTransform::Identity;
		for(int I=Idx;I!=INDEX_NONE;I=Ref.GetParentIndex(I)) Pose=Pose*Ref.GetRefBonePose()[I];
		const FTransform Bind=FTransform(FQuat::Identity,Pose.GetLocation())*Pose.Inverse();
		ArmorParts.Add(Kestrel::Fabricate(Mech,Name,Bind,Finish));
	}
	UE_LOG(LogTemp,Display,TEXT("KESTREL sections=%d finish=%d"),ArmorParts.Num(),Finish!=nullptr);
	Mech->SetRenderInMainPass(false);
	Mech->SetRenderInDepthPass(false);
	Mech->SetCastShadow(false);
	Mech->SetRenderCustomDepth(false);
	Mech->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	// Afterimage pool: three ghost copies of the armor in an additive storm material.
	if (UMaterialInterface* GhostMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_FXGlow.M_FXGlow")))
	{
		for (int32 g = 0; g < 3; ++g)
		{
			UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(GhostMat, this);
			MID->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.04f, 0.42f, 1.0f));
			MID->SetScalarParameterValue(TEXT("Intensity"), 0.0f);
			GhostMIDs.Add(MID);
			for (UProceduralMeshComponent* Src : ArmorParts)
			{
				auto* GP = NewObject<UProceduralMeshComponent>(this);
				GP->SetProcMeshSection(0,*Src->GetProcMeshSection(0));
				GP->SetCollisionEnabled(ECollisionEnabled::NoCollision);
				GP->SetCastShadow(false);
				GP->SetUsingAbsoluteLocation(true);
				GP->SetUsingAbsoluteRotation(true);
				GP->SetUsingAbsoluteScale(true);
				GP->SetupAttachment(Root);
				for (int32 m = 0; m < FMath::Max(1, GP->GetNumMaterials()); ++m) GP->SetMaterial(m, MID);
				GP->SetVisibility(false);
				AddInstanceComponent(GP);
				GP->RegisterComponent();
				GhostParts.Add(GP);
			}
		}
	}
	if (UMaterialInterface* Material = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_Updraft.M_Updraft")))
	{
		Updraft = UMaterialInstanceDynamic::Create(Material,this);
		for (int Index=0; Index<2; ++Index)
		{
			UStaticMeshComponent* Ribbon = NewObject<UStaticMeshComponent>(this);
			Ribbon->SetStaticMesh(FootRing->GetStaticMesh());
			Ribbon->SetMaterial(0,Updraft);
			Ribbon->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Ribbon->SetCastShadow(false);
			Ribbon->SetupAttachment(RootComponent);
			Ribbon->SetAbsolute(true,true,true);
			Ribbon->SetVisibility(false);
			AddInstanceComponent(Ribbon);
			Ribbon->RegisterComponent();
			Stabilizers.Add(Ribbon);
		}
	}
	// Thruster plumes: stretched additive glows on the thruster bells.
	if (UMaterialInterface* GlowMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_FXGlow.M_FXGlow")))
	{
		UStaticMesh* Sphere = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
		for (const TCHAR* Bone : {TEXT("thruster_l"), TEXT("thruster_r")})
		{
			const int32 Idx = Ref.FindBoneIndex(Bone);
			if (Idx == INDEX_NONE || !Sphere) continue;
			FTransform BoneCS = FTransform::Identity;
			for (int32 i = Idx; i != INDEX_NONE; i = Ref.GetParentIndex(i)) BoneCS = BoneCS * Ref.GetRefBonePose()[i];
			UStaticMeshComponent* Plume = NewObject<UStaticMeshComponent>(this);
			Plume->SetStaticMesh(Sphere);
			Plume->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Plume->SetCastShadow(false);
			UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(GlowMat, this);
			MID->SetVectorParameterValue(TEXT("Color"), PB::FXStorm());
			MID->SetScalarParameterValue(TEXT("Intensity"), 0.0f);
			Plume->SetMaterial(0, MID);
			Plume->SetupAttachment(Mech, Bone);
			Plume->SetRelativeTransform(FTransform(FQuat::Identity, BoneCS.GetLocation() + FVector(0.f, -14.f, -31.f), FVector(.10f, .10f, .53f)) * BoneCS.Inverse());
			AddInstanceComponent(Plume);
			Plume->RegisterComponent();
			Plumes.Add(Plume);
			PlumeMIDs.Add(MID);
		}
	}
}

void AMechPawn::SnapGhost()
{
	// Quick-boost afterimage: a full-body storm ghost frozen at the current pose.
	const int32 N = ArmorParts.Num();
	if (N == 0 || GhostMIDs.Num() < 3) return;
	const int32 G = NextGhost;
	NextGhost = (NextGhost + 1) % 3;
	GhostAge[G] = 0.0f;
	for (int32 i = 0; i < N; ++i)
	{
		UProceduralMeshComponent* GP = GhostParts[G * N + i];
		GP->SetWorldTransform(ArmorParts[i]->GetComponentTransform());
		GP->SetVisibility(true);
	}
}

void AMechPawn::BuildRifle()
{
	Rifle=Kestrel::Fabricate(RifleRoot,TEXT("carbine"),FTransform(FQuat::Identity,FVector::ZeroVector,FVector(GMechScale)),Finish);
	RifleRoot->SetUsingAbsoluteRotation(true);
}

void AMechPawn::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);
	PlayerInputComponent->BindAxis(TEXT("MoveForward"), this, &AMechPawn::AxisFwd).bExecuteWhenPaused = true;
	PlayerInputComponent->BindAxis(TEXT("MoveRight"), this, &AMechPawn::AxisRight).bExecuteWhenPaused = true;
	PlayerInputComponent->BindAction(TEXT("Dash"), IE_Pressed, this, &AMechPawn::OnDash);
	PlayerInputComponent->BindAction(TEXT("Pulse"), IE_Pressed, this, &AMechPawn::OnPulse).bExecuteWhenPaused = true;
	PlayerInputComponent->BindAction(TEXT("JumpGlide"), IE_Pressed, this, &AMechPawn::OnJumpPressed);
	PlayerInputComponent->BindAction(TEXT("JumpGlide"), IE_Released, this, &AMechPawn::OnJumpReleased).bExecuteWhenPaused = true;
	PlayerInputComponent->BindAction(TEXT("PilotView"),IE_Pressed,this,&AMechPawn::TogglePilot);
	PlayerInputComponent->BindAxisKey(EKeys::MouseWheelAxis,this,&AMechPawn::Zoom);
	PlayerInputComponent->BindKey(EKeys::LeftBracket,IE_Pressed,this,&AMechPawn::SlowerLook).bExecuteWhenPaused=true;
	PlayerInputComponent->BindKey(EKeys::RightBracket,IE_Pressed,this,&AMechPawn::FasterLook).bExecuteWhenPaused=true;
	PlayerInputComponent->BindAxisKey(EKeys::MouseX,this,&AMechPawn::MouseYaw);
	PlayerInputComponent->BindAxisKey(EKeys::MouseY,this,&AMechPawn::MousePitch);
	PlayerInputComponent->BindAction(TEXT("CamToggle"), IE_Pressed, this, &AMechPawn::OnCamToggle);
	PlayerInputComponent->BindAction(TEXT("PauseGame"), IE_Pressed, this, &AMechPawn::OnPauseGame).bExecuteWhenPaused = true;
	PlayerInputComponent->BindKey(EKeys::M, IE_Pressed, this, &AMechPawn::OnMusic).bExecuteWhenPaused = true;
	PlayerInputComponent->BindAction(TEXT("Confirm"), IE_Pressed, this, &AMechPawn::OnConfirm).bExecuteWhenPaused = true;
	PlayerInputComponent->BindAction(TEXT("Choice1"), IE_Pressed, this, &AMechPawn::OnChoice1).bExecuteWhenPaused = true;
	PlayerInputComponent->BindAction(TEXT("Choice2"), IE_Pressed, this, &AMechPawn::OnChoice2).bExecuteWhenPaused = true;
	PlayerInputComponent->BindAction(TEXT("Choice3"), IE_Pressed, this, &AMechPawn::OnChoice3).bExecuteWhenPaused = true;
}

float AMechPawn::FireInterval() const
{
	const APulsebreakGameMode* G = GM();
	const int32 Rank = G ? G->WeaponRank : 1;
	const int32 Rapid = G ? G->Mark(TEXT("Rapid")) : 0;
	return 0.16f * FMath::Pow(0.92f, float(Rank - 1)) * FMath::Pow(0.82f, float(Rapid)) * (G && G->HasResonance(TEXT("WEAPON")) ? 0.85f : 1.0f);
}

float AMechPawn::BoltDamage() const
{
	const APulsebreakGameMode* G = GM();
	const int32 Rank = G ? G->WeaponRank : 1;
	const int32 Heavy = G ? G->Mark(TEXT("Heavy")) : 0;
	const int32 Over = G ? G->Mark(TEXT("Overcharge")) : 0;
	const float Storm = (Over > 0 && PulseCharge >= 75.0f) ? 1.0f + 0.4f * Over : 1.0f;
	return 8.0f * (1.0f + 0.08f * (Rank - 1)) * (1.0f + 0.3f * Heavy) * Storm;
}

int32 AMechPawn::BoltCount() const
{
	const APulsebreakGameMode* G = GM();
	return 1 + (G ? G->Mark(TEXT("Twin")) + (G->HasResonance(TEXT("WEAPON")) ? 1 : 0) : 0);
}

float AMechPawn::DashRechargeTime() const
{
	const APulsebreakGameMode* G = GM();
	return 0.85f * FMath::Pow(0.8f, float(G ? G->Mark(TEXT("Servo")) : 0));
}

void AMechPawn::OnPhaseChanged(EPBPhase Phase)
{
	if (Phase == EPBPhase::Playing && !bPilot) SetHeroCam(false);
	if (Phase == EPBPhase::Title) SetHeroCam(true);
}

void AMechPawn::SetHeroCam(bool bOn)
{
	bHeroCam=bOn;
	bPilot=false;
	ApplyView();
}

void AMechPawn::TogglePilot()
{
	if(GM() && GM()->InRun() && !GM()->bPauseMenu) SetPilot(!bPilot);
}

void AMechPawn::SetPilot(bool Enabled)
{
	if(Enabled && !bPilot)
	{
		PilotLook=FRotator(GM() && GM()->bSky?1.:-9.,FacingYaw,0);
		PilotCam->SetWorldRotation(PilotLook);
	}
	bPilot=Enabled;
	bHeroCam=false;
	ApplyView();
}

void AMechPawn::ApplyView()
{
	for(UProceduralMeshComponent* Part:ArmorParts)
	{
		Part->SetRenderCustomDepth(!bHeroCam && !bPilot);
		Part->SetCastHiddenShadow(bPilot);
		Part->SetVisibility(!bPilot && !bDead);
	}
	PilotLock.Reset();
	if(Rifle)
	{
		Rifle->SetRenderCustomDepth(!bHeroCam && !bPilot);
		if(!bPilot) Rifle->SetRelativeScale3D(FVector(GMechScale));
	}
	GameCam->SetActive(!bHeroCam && !bPilot);
	HeroCam->SetActive(bHeroCam);
	Focus=FlightPitch=SpeedNotice=0;
	PilotCam->SetFieldOfView(87.f);
	PilotCam->SetActive(bPilot);
	Sunset->SetVisibility(bHeroCam);
	SkylightFill->SetVisibility(bHeroCam);
	UE_LOG(LogTemp,Display,TEXT("KESTREL_VIEW pilot=%d hero=%d tactical=%d"),bPilot,bHeroCam,GameCam->IsActive());
}

FRotator AMechPawn::GetViewRotation() const
{
	return bPilot?PilotCam->GetComponentRotation():bHeroCam?HeroCam->GetComponentRotation():Super::GetViewRotation();
}

void AMechPawn::Zoom(float Amount)
{
	if (bHeroCam && GM() && GM()->InRun() && !GM()->bPauseMenu)
		InspectZoom=FMath::Clamp(InspectZoom+Amount*.125f,0.f,1.f);
}

void AMechPawn::AdjustLook(int Step)
{
	if (!bPilot || !GM() || !GM()->InRun()) return;
	LookSpeed=FMath::Clamp(LookSpeed+Step,1,10);
	SpeedNotice=1.4f;
	if (!FParse::Param(FCommandLine::Get(),TEXT("PulsebreakAuto")))
		FFileHelper::SaveStringToFile(FString::FromInt(LookSpeed),*LookSettingsPath());
}

float AMechPawn::LookGain() const
{
	// Mouse axes already represent displacement. Do not multiply by frame time.
	return (.1f+.075f*LookSpeed)*(1.f-.46f*Focus);
}

void AMechPawn::MouseYaw(float Delta)
{
	if(bPilot && !UGameplayStatics::IsGamePaused(this)) PilotLook.Yaw=FRotator::NormalizeAxis(PilotLook.Yaw+Delta*LookGain());
}

void AMechPawn::MousePitch(float Delta)
{
	if(bPilot && !UGameplayStatics::IsGamePaused(this)) PilotLook.Pitch=FMath::Clamp(PilotLook.Pitch+Delta*LookGain()*.8f,-82.,74.);
}

static FVector AimPoint(const AEnemyActor* Enemy)
{
	return Enemy->GetActorLocation()+FVector(0,0,Enemy->Kind==TEXT("boss")?380.:120.);
}

AEnemyActor* AMechPawn::PilotTarget() const
{
	const APulsebreakGameMode* G=GM();
	if(!G) return nullptr;
	const FVector Eye=PilotCam->GetComponentLocation();
	const FVector Forward=PilotCam->GetForwardVector();
	AEnemyActor* Best=nullptr;
	double BestScore=-1;
	for(TActorIterator<AEnemyActor> It(GetWorld());It;++It)
	{
		if(!It->IsAlive() || It->bDropping) continue;
		const FVector To=AimPoint(*It)-Eye;
		const double Range=To.Size();
		if(Range>2800.) continue;
		const double Alignment=Forward|To.GetSafeNormal();
		// A close machine fills the sight even when its centre is below it.
		const double Close=1.-FMath::SmoothStep(220.,850.,Range);
		const double Cone=FMath::Lerp(19.,11.,double(Focus))+Close*13.;
		if(Alignment<FMath::Cos(FMath::DegreesToRadians(Cone))) continue;
		const double Rank=Alignment-Range*.000006+(PilotLock.Get()==*It ? .009 : 0.);
		if(Rank<=BestScore || G->ShotBlocked(Eye,Eye+To,22.f)) continue;
		BestScore=Rank;
		Best=*It;
	}
	return Best;
}

void AMechPawn::OnDash()
{
	APulsebreakGameMode* G = GM();
	if (bDead || !G || !G->InRun() || UGameplayStatics::IsGamePaused(this) || DashCharges <= 0) return;
	const FVector Wish = WishFromInput();
	DashDir = Wish.SizeSquared2D() > 0.04f ? Wish.GetSafeNormal2D() : FRotator(0.0f, FacingYaw, 0.0f).Vector();
	DashTime = DashDuration;
	DashCharges--;
	ArcHits.Reset();
	if(!bPilot) SnapGhost();
	GhostTimer = 0.06f;
	// Quick boost: a hard thruster burst opposite the travel direction.
	G->SpawnGlow(GetActorLocation() + FVector(0, 0, 150) - DashDir * 120.0f, PB::FXStorm(), 0.22f, 0.75f, 0.16f, 8.0f, 230.0f, FVector(2.2f, 0.8f, 0.8f), (-DashDir).Rotation());
	G->SpawnRing(GetActorLocation() + FVector(0, 0, 6), PB::FXStorm(), 50.0f, 260.0f, 0.25f, 6.0f, 0.15f, 0.05f, 0.0f);
	G->Dashes++;
	G->Sfx(TEXT("dash"), 0.5f, FMath::FRandRange(0.95f, 1.08f), 0.0f);
	// Perfect dash: a hostile shot is about to land.
	const FVector Center = GetActorLocation() + FVector(0, 0, 110.0f);
	for (APulseProjectile* Shot : G->EnemyShots)
	{
		if (!Shot || !Shot->bActive) continue;
		const FVector To = Center - Shot->GetActorLocation();
		if (To.Size() < 420.0f && FVector::DotProduct(Shot->Velocity.GetSafeNormal(), To.GetSafeNormal()) > 0.25f)
		{
			G->Perfects++;
			const float Bonus = 15.0f * (1.0f + 0.4f * G->Mark(TEXT("Capacitor")));
			PulseCharge = FMath::Min(100.0f, PulseCharge + Bonus);
			G->Announce(TEXT("PERFECT DASH"), TEXT("DASH REFUNDED"), .85f, PB::Storm(), 1);
			G->SpawnRing(FVector(Center.X, Center.Y, 8.f), PB::FXStorm(), 80.f, 380.f, .36f, 6.f, .04f, .018f, 240.f);
			G->IceFlash = .14f;
			G->SlowMo(0.55f);
			DashCharges = FMath::Min(MaxDashCharges, DashCharges + 1); // perfect = free follow-up dash
			G->Sfx(TEXT("core"), 0.7f, 1.2f, 0.0f);
			break;
		}
	}
}

void AMechPawn::DropIn()
{
	// Run intro: the Courier falls from the storm onto the deck.
	FVector L = GetActorLocation();
	L.Z = 1700.0f;
	SetActorLocation(L);
	bAirborne = true;
	VerticalVel = -1900.0f;
	bDropIntro = true;
	Motion.AirTime = 0.6f; // already falling
}

void AMechPawn::OnDashEnd()
{
	APulsebreakGameMode* G = GM();
	const FVector Me = GetActorLocation();
	if (G->HasResonance(TEXT("FRAME"))) InvulnTime = FMath::Max(InvulnTime, 0.35f);
	const int32 Shock = G->Mark(TEXT("Shock"));
	if (Shock <= 0) return;
	const float Radius = 240.0f + 30.0f * Shock;
	G->SpawnRing(FVector(Me.X, Me.Y, 10.0f), PB::Gold(), 40.0f, Radius, 0.28f, 16.0f, 0.3f, 0.04f, 3000.0f);
	G->Shake(0.12f);
	G->Sfx(TEXT("armor_impact"), 0.45f, 1.4f, 0.05f);
	for (TActorIterator<AEnemyActor> It(GetWorld()); It; ++It)
	{
		if (It->IsAlive() && FVector::Dist2D(Me, It->GetActorLocation()) < Radius + It->ContactRadius)
		{
			It->Stun(0.4f);
			It->Damage(6.0f + 8.0f * Shock, (It->GetActorLocation() - Me).GetSafeNormal2D(), false);
		}
	}
}

void AMechPawn::OnPulse()
{
	APulsebreakGameMode* G = GM();
	if (G && G->bSky && G->Phase==EPBPhase::Upgrade) { G->Bank(); return; }
	if (bDead || !G || !G->InRun() || UGameplayStatics::IsGamePaused(this)) return;
	const int32 Tier = PulseTier();
	if (Tier < 1)
	{
		G->AddFloater(GetActorLocation() + FVector(0, 0, 280), TEXT("NEED 25 CHARGE"), PB::BoneDim(), 0.8f);
		return;
	}
	PulseCharge -= Tier * 25.0f;
	LastTier = PulseTier();
	G->Pulses++;
	Motion.Cast = 1.0f;
	LastPulseClock = FPlatformTime::Seconds();
	const int32 Over = G->Mark(TEXT("Overload"));
	const int32 Eff = Tier + (G->HasResonance(TEXT("REACTOR")) ? 1 : 0);
	const float Radius = (420.0f + 160.0f * Eff) * (1.0f + 0.18f * Over);
	const float Dmg = (24.0f + 20.0f * Eff) * (1.0f + 0.2f * Over);
	const int32 KillsBefore = G->PulseKills;
	const FVector Me = GetActorLocation();
	// Storm release: cold shock rings, a white core flash; higher tiers add echoes, a light column and arcs.
	const FLinearColor Storm = PB::FXStorm();
	const FLinearColor Volt = PB::FXVolt();
	// Instant read of the blast area: a crisp full-radius ring and a filled disc that fade.
	G->SpawnRing(FVector(Me.X, Me.Y, 13.0f), Storm, Radius * 0.92f, Radius, 0.5f, 12.0f, 0.05f, 0.01f, 0.0f);
	G->SpawnRing(FVector(Me.X, Me.Y, 12.0f), Volt, 60.0f, Radius, 0.42f, 9.0f, 0.0f, 0.014f, 0.0f);
	G->SpawnRing(FVector(Me.X, Me.Y, 10.0f), Storm, 40.0f, Radius * 0.96f, 0.32f, 5.0f, 0.025f, 0.025f, 180.0f * Tier);
	G->SpawnGlow(Me + FVector(0, 0, 120.0f), Volt, 0.25f, 0.55f + 0.12f * Tier, 0.12f, 4.0f, 0.0f);
	for (int32 i = 0; i < 6 + 3 * Tier; ++i)
	{
		const float A = (i + FMath::FRand()) / (6 + 3 * Tier) * 2.0f * PI;
		const FVector Out = Me + FVector(FMath::Cos(A), FMath::Sin(A), 0.0f) * Radius * FMath::FRandRange(0.55f, 0.95f) + FVector(0, 0, 40.0f);
		G->SpawnBolt(Me + FVector(0, 0, 120.0f), Out, Storm, 8.0f, 0.15f);
	}
	if (Eff >= 3)
	{
		G->SpawnRing(FVector(Me.X, Me.Y, 14.0f), Volt, 30.0f, Radius * 1.25f, 0.65f, 14.0f, 0.0f, 0.015f, 0.0f);
		G->SpawnRing(FVector(Me.X, Me.Y, 16.0f), Storm, 20.0f, Radius * 0.7f, 0.55f, 6.0f, 0.025f, 0.025f, 0.0f);
		G->SpawnGlow(Me + FVector(0, 0, 600.0f), Storm, 1.2f, 0.4f, 0.5f, 14.0f, 0.0f, FVector(0.6f, 0.6f, 12.0f));
		for (int32 i = 0; i < 18; ++i)
		{
			const FVector V = FVector(FMath::Cos(i * 0.35f), FMath::Sin(i * 0.35f), 0.15f).GetSafeNormal() * Radius * 2.2f;
			G->SpawnGlow(Me + FVector(0, 0, 60), Storm, 0.12f, 0.05f, 0.45f, 20.0f, 0.0f, FVector(2.6f, 0.4f, 0.4f), V.Rotation(), V);
		}
		G->PulseFlash = 0.08f + 0.025f * Eff;
		// Keep the local discharge legible without triggering a second global lightning flash.
	}
	G->Shake(0.18f + 0.1f * Tier);
	G->HitStop(0.03f * Tier);
	G->Sfx(Tier >= 3 ? TEXT("pulse_resonance") : TEXT("pulse"), .58f, 1.0f, 0.0f);
	if (Eff >= 4) G->AddFloater(Me + FVector(0, 0, 330), TEXT("STORMBREAK"), PB::Volt(), 1.4f);
	G->ClearHint(TEXT("pulse"));
	int32 Arcs = 0;
	for (TActorIterator<AEnemyActor> It(GetWorld()); It; ++It)
	{
		AEnemyActor* Enemy = *It;
		const float D = FVector::Dist2D(Me, Enemy->GetActorLocation());
		if (Enemy->IsAlive() && D < Radius + Enemy->ContactRadius)
		{
			const FVector Dir = (Enemy->GetActorLocation() - Me).GetSafeNormal2D();
			if (Arcs++ < 8) G->SpawnBolt(Me + FVector(0, 0, 130.0f), Enemy->GetActorLocation() + FVector(0, 0, 110.0f), Volt, 30.0f, 0.24f);
			Enemy->Stun(0.5f + 0.25f * Tier);
			Enemy->Damage(Dmg, Dir, true);
		}
	}
	for (APulseProjectile* Shot : G->EnemyShots)
	{
		if (Shot && Shot->bActive && FVector::Dist2D(Me, Shot->GetActorLocation()) < Radius)
		{
			G->SpawnGlow(Shot->GetActorLocation(), Storm, 0.3f, 0.9f, 0.15f, 14.0f, 0.0f);
			Shot->Deactivate();
		}
	}
	const int32 Siphon = G->Mark(TEXT("Siphon"));
	const int32 PulseKilled = G->PulseKills - KillsBefore;
	if (PulseKilled >= 3) G->OnMultiKill(PulseKilled);
	if (Siphon > 0 && PulseKilled > 0)
	{
		const float Refund = 6.0f * Siphon * PulseKilled;
		PulseCharge = FMath::Min(100.0f, PulseCharge + Refund);
		LastTier = PulseTier();
		G->AddFloater(Me + FVector(0, 0, 280), FString::Printf(TEXT("SIPHON +%d"), FMath::RoundToInt(Refund)), PB::Violet(), 1.0f);
	}
}

void AMechPawn::OnJumpPressed()
{
	APulsebreakGameMode* G = GM();
	bGlideHeld = true;
	if (!bDead && !bAirborne && G && G->InRun())
	{
		bAirborne = true;
		VerticalVel = 440.f;
		G->SpawnRing(GetActorLocation()+FVector(0,0,8), PB::FXStorm(), 56, 440, .46f, 12, .21f, .02f, 5200);
		for (int i=0; i<16; ++i)
		{
			const FVector D = FRotator(0,22.5f*i,0).Vector();
			G->SpawnGlow(GetActorLocation()+D*62+FVector(0,0,9), PB::FXStorm(),
				.16f,.01f,.36f,2.2f,0,FVector(6,1,.4),D.Rotation(),D*(590+110*(i%3)));
		}
		Motion.AirTime = 0.f;
		LandingAge = 1.f;
		G->Sfx(TEXT("booster"), .53f, FMath::FRandRange(.94f,1.04f), 0.f);
		G->ClearHint(TEXT("jump"));
	}
}

void AMechPawn::OnCamToggle()
{
	if (GM() && GM()->InRun() && !GM()->bPauseMenu) SetHeroCam(!bHeroCam);
}


void AMechPawn::OnPauseGame()
{
	if (APulsebreakGameMode* G = GM()) G->TogglePause();
}

void AMechPawn::OnMusic() { if (GM()) GM()->CycleMusic(); }

void AMechPawn::OnConfirm()
{
	APulsebreakGameMode* G = GM();
	if (!G) return;
	if (G->Phase != EPBPhase::Playing || G->bPauseMenu) G->MenuConfirm();
}

void AMechPawn::OnChoice1() { if (GM()) GM()->Choose(0); }
void AMechPawn::OnChoice2() { if (GM()) GM()->Choose(1); }
void AMechPawn::OnChoice3() { if (GM()) GM()->Choose(2); }

void AMechPawn::SetAnim(UAnimSequence* Anim, bool bLoop, float Rate)
{
	if (!Anim) return;
	if (Anim != CurrentAnim)
	{
		CurrentAnim = Anim;
		Mech->PlayAnimation(Anim, bLoop);
	}
	if (UAnimSingleNodeInstance* Inst = Mech->GetSingleNodeInstance()) Inst->SetPlayRate(Rate);
}

AEnemyActor* AMechPawn::NearestEnemy(float MaxDist) const
{
	AEnemyActor* Best = nullptr;
	float BestD = MaxDist;
	for (TActorIterator<AEnemyActor> It(GetWorld()); It; ++It)
	{
		if (!It->IsAlive() || It->bDropping) continue;
		const float D = FVector::Dist2D(GetActorLocation(), It->GetActorLocation());
		if (D < BestD) { BestD = D; Best = *It; }
	}
	return Best;
}

void AMechPawn::Heal(float Amount)
{
	if (bDead) return;
	Health = FMath::Min(MaxHealth, Health + Amount);
}

void AMechPawn::TakePulseDamage(float Amount, const FVector& FromDir)
{
	APulsebreakGameMode* G = GM();
	if (bDead || InvulnTime > 0.0f || DashTime > 0.0f || !G || !G->InRun()) return;
	Health -= Amount;
	InvulnTime = 0.7f;
	{
		const FVector Local = GetActorRotation().UnrotateVector(-FromDir.GetSafeNormal2D());
		Motion.Hit = 1.0f;
		Motion.HitDir = FVector2D(Local.X, Local.Y);
	}
	Velocity += FromDir.GetSafeNormal2D() * 650.0f;
	G->OnPlayerHit(Amount);
	G->SpawnBurst(GetActorLocation() + FVector(0, 0, 130.0f), 0.6f, FLinearColor(1.0f, 0.05f, 0.08f));
	G->AddFloater(GetActorLocation() + FVector(0, 0, 260), FString::Printf(TEXT("-%d"), FMath::RoundToInt(Amount)), PB::Red(), 1.2f);
	if (Health <= 0.0f)
	{
		Health = 0.0f;
		bDead = true;
		G->SpawnBurst(GetActorLocation() + FVector(0, 0, 140.0f), 3.0f, FLinearColor(1.0f, 0.5f, 0.15f));
		Mech->SetVisibility(false, true);
		RifleRoot->SetVisibility(false, true);
		FootRing->SetVisibility(false);
		G->EndMatch(false);
	}
}

FVector AMechPawn::WishFromInput() const
{
	if (bAuto || bOrbitInput) return FVector(AutoWish.X, AutoWish.Y, 0.0f);
	const FRotator Basis(0.0f, bPilot?PilotLook.Yaw:GCamYaw, 0.0f);
	const FVector Fwd = Basis.Vector();
	const FVector Right = FRotationMatrix(Basis).GetUnitAxis(EAxis::Y);
	return (Fwd * FMath::Clamp(InputFwd, -1.0f, 1.0f) + Right * FMath::Clamp(InputRight, -1.0f, 1.0f)).GetClampedToMaxSize(1.0f);
}

void AMechPawn::AutopilotTick(float DeltaSeconds)
{
	APulsebreakGameMode* G = GM();
	if (!G) return;
	AutoDashCooldown -= DeltaSeconds;
	AEnemyActor* Target = NearestEnemy(4000.0f);
	FVector2D Wish(0.0f, 0.0f);
	const FVector Me = GetActorLocation();
	if (Target)
	{
		const FVector To = Target->GetActorLocation() - Me;
		const float D = To.Size2D();
		const FVector2D Dir(To.X / FMath::Max(D, 1.0f), To.Y / FMath::Max(D, 1.0f));
		const FVector2D Orbit(-Dir.Y, Dir.X);
		Wish = Dir * (D > 820.0f ? 1.0f : (D < 520.0f ? -0.8f : 0.0f)) + Orbit * 0.75f;
	}
	if (Me.Size2D() > 1250.0f)
	{
		Wish = FVector2D(-Me.X, -Me.Y).GetSafeNormal() * 1.3f + Wish * 0.4f;
	}
	AutoWish = Wish.GetSafeNormal();
	int32 Near = 0;
	for (TActorIterator<AEnemyActor> It(GetWorld()); It; ++It)
	{
		if (It->IsAlive() && FVector::Dist2D(Me, It->GetActorLocation()) < 650.0f) ++Near;
	}
	if ((PulseTier() >= 1 && Near >= 2) || PulseTier() >= 3) OnPulse();
	for (APulseProjectile* Shot : G->EnemyShots)
	{
		if (!Shot || !Shot->bActive || AutoDashCooldown > 0.0f) continue;
		const FVector ToMe = Me + FVector(0, 0, 110.0f) - Shot->GetActorLocation();
		if (ToMe.Size() < 420.0f && FVector::DotProduct(Shot->Velocity.GetSafeNormal(), ToMe.GetSafeNormal()) > 0.6f)
		{
			// Dash through it, toward the shot's origin, to harvest.
			AutoWish = FVector2D(-Shot->Velocity.X, -Shot->Velocity.Y).GetSafeNormal();
			OnDash();
			AutoDashCooldown = 0.35f;
			break;
		}
	}
	for (const FPBShockwave& W : G->Shockwaves)
	{
		const float D = FVector::Dist2D(Me, W.Origin);
		if (D > W.Radius && D - W.Radius < 220.0f && !bAirborne) OnJumpPressed();
	}
	if (bAirborne && VerticalVel < -100.0f) bGlideHeld = false;
}

void AMechPawn::UpdateCameras(float RealDt, bool bPlaying)
{
	APulsebreakGameMode* G = GM();
	const FVector Me = GetActorLocation();
	// Gameplay camera: smoothed focus with a little lead, clamped to the deck.
	FVector Want(Me.X + Velocity.X * 0.18f, Me.Y + Velocity.Y * 0.15f + 60.0f, 0.0f);
	float Arm = 4050.0f;
	if (G && G->bSky && !G->bBossSpawned)
	{
		Arm=4770;
		if (G->Sector.Relays.IsValidIndex(G->Relay))
		{
			const FVector Lead=(G->Objective()-Me).GetClampedToMaxSize2D(940);
			Want.X+=Lead.X*.39;
			Want.Y+=Lead.Y*.48+148;
		}
	}
	if (G && G->Boss.IsValid() && G->Boss->IsAlive())
	{
		// Boss fight: frame both fighters and pull back.
		const FVector B = G->Boss->GetActorLocation();
		Want.X = FMath::Lerp(Want.X, B.X, 0.23f);
		Want.Y = FMath::Lerp(Want.Y, B.Y, 0.19f);
		Arm = 4750.0f;
	}
	// Keep both ends of the altitude line in frame, including during a reversal.
	const float FlightHeight = InFlight() ? Me.Z : 0.f;
	const float Lift = FMath::SmoothStep(0.f, 1240.f, FlightHeight);
	Arm += Lift*890.f;
	GameArm->TargetArmLength = FMath::FInterpTo(GameArm->TargetArmLength, Arm, RealDt, 2.0f);
	Want.X = FMath::Clamp(Want.X, -1560.0, 1560.0);
	Want.Y = FMath::Clamp(Want.Y, -1780.0, 1870.0);
	CamFocus = FMath::VInterpTo(CamFocus, Want, RealDt, 5.0f);
	// Keep a dash at the boundary out of the timer and ability readouts.
	CamFocus.Y = FMath::Clamp(CamFocus.Y, Me.Y - 376.+344.*Lift, Me.Y + 524.-510.*Lift);
	GameArm->SetWorldLocation(CamFocus + FVector(0,0,FlightHeight*.77f));
	GameArm->SetWorldRotation(FRotator(GCamPitch+3.f*Lift, GCamYaw, 0.0f));
	if (bPilot)
	{
		const auto* PC=Cast<APlayerController>(GetController());
		const bool bFocus=G && G->InRun() && !G->bPauseMenu && PC && PC->IsInputKeyDown(EKeys::RightMouseButton);
		Focus=FMath::Lerp(Focus,bFocus?1.f:0.f,1.f-FMath::Exp(-14.f*RealDt));
		SpeedNotice=FMath::Max(0.f,SpeedNotice-RealDt);
		PilotCam->SetFieldOfView(FMath::Lerp(87.f,59.f,Focus));
		// A shallow look down during flight. Preserve the player's raw angles
		// through takeoff and touchdown, and leave precision aim alone.
		const float Level=1.f-FMath::SmoothStep(8.f,32.f,float(FMath::Abs(PilotLook.Pitch)));
		const float Down=13.f*FMath::SmoothStep(80.f,690.f,FlightHeight)*Level*(1.f-Focus);
		FlightPitch=FMath::Lerp(FlightPitch,Down,1.f-FMath::Exp(-7.f*RealDt));
		FRotator View=PilotLook;
		View.Pitch-=FlightPitch;
		PilotCam->SetWorldRotation(View);
	}
	const float Trauma = G ? G->Trauma : 0.0f;
	const float Sh = Trauma * Trauma;
	const double Tm = FPlatformTime::Seconds();
	GameCam->SetRelativeLocation(FVector(0.0f, FMath::PerlinNoise1D(Tm * 23.0) * 70.0f * Sh, FMath::PerlinNoise1D(Tm * 29.0 + 7.0) * 70.0f * Sh));
	GameCam->SetRelativeRotation(FRotator(0.0f, 0.0f, FMath::PerlinNoise1D(Tm * 17.0 + 3.0) * 2.0f * Sh));

	// Menus blur and cool the world behind them (depth of field + desaturation).
	const bool bBlur = G && (G->Phase == EPBPhase::Upgrade || G->Phase == EPBPhase::Results || G->bPauseMenu || G->bHowTo);
	MenuBlur = FMath::FInterpTo(MenuBlur, bBlur ? 1.0f : 0.0f, RealDt, 8.0f);
	for (UCameraComponent* Cam : {GameCam.Get(), HeroCam.Get(), PilotCam.Get()})
	{
		FPostProcessSettings& PP = Cam->PostProcessSettings;
		PP.bOverride_DepthOfFieldFocalDistance = true;
		PP.bOverride_DepthOfFieldFstop = true;
		PP.bOverride_DepthOfFieldSensorWidth = true;
		PP.DepthOfFieldFocalDistance = 60.0f;
		PP.DepthOfFieldFstop = 0.6f;
		PP.DepthOfFieldSensorWidth = 144.0f;
		PP.bOverride_ColorSaturation = true;
		PP.ColorSaturation = FVector4(0.55f, 0.55f, 0.55f, 1.0f);
		Cam->PostProcessBlendWeight = MenuBlur;
	}

	if (!bPlaying)
	{
		// Title: slow cinematic orbit, mech framed right of centre.
		TitleClock += RealDt;
		HeroArm->TargetArmLength = 1210.0f;
		HeroArm->SocketOffset = FVector(0.0f, -179.0f, 0.0f);
		HeroArm->TargetOffset = FVector(0.0f, 0.0f, 215.0f);
		HeroArm->SetWorldRotation(FRotator(2.0f + FMath::Sin(TitleClock * 0.2f) * 1.5f, FacingYaw + 205.0f + FMath::Sin(TitleClock * 0.13f) * 12.0f, 0.0f));
	}
	else
	{
		const float ZoomIn=InspectZoom;
		HeroArm->SocketOffset = FVector(0,44-48*ZoomIn,0);
		const float Height = FMath::Clamp(float(Me.Z),0.f,260.f);
		HeroArm->TargetOffset = FVector(0, 0, 219.f+109*ZoomIn-Height*.18f*(1-ZoomIn));
		// 3/4 front hero shot.
		HeroArm->TargetArmLength = 1480.f-886*ZoomIn + Height*1.36f*(1-ZoomIn);
		HeroArm->SetWorldRotation(FRotator(-7.f+18*ZoomIn, FacingYaw + 139.f-8*ZoomIn, 0.0f));
	}
}

void AMechPawn::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	APulsebreakGameMode* G = GM();
	const float RealDt = FMath::Min(float(FApp::GetDeltaTime()), 0.1f);
	const bool bPaused = UGameplayStatics::IsGamePaused(this);

	// Menu navigation (works while paused).
	if (G && (G->Phase != EPBPhase::Playing || G->bPauseMenu))
	{
		const bool bCards = G->Phase == EPBPhase::Upgrade || G->Phase == EPBPhase::Results;
		const float Nav = bCards ? InputRight : -InputFwd;
		const float Last = bCards ? LastNavRight : -LastNavFwd;
		if (FMath::Abs(Nav) > 0.5f && FMath::Abs(Last) <= 0.5f) G->MenuMove(Nav > 0.0f ? 1 : -1);
	}
	LastNavFwd = InputFwd;
	LastNavRight = InputRight;

	const bool bPlaying = G && G->Phase != EPBPhase::Title;
	if (!bPlaying && !bHeroCam) SetHeroCam(true);
	UpdateCameras(RealDt, bPlaying);
	if (bPaused) return;

	if (bAuto && G && G->InRun()) AutopilotTick(DeltaSeconds);
	InvulnTime = FMath::Max(0.0f, InvulnTime - DeltaSeconds);
	if (DashCharges < MaxDashCharges)
	{
		DashRecharge += DeltaSeconds / DashRechargeTime();
		if (DashRecharge >= 1.0f) { DashCharges++; DashRecharge = 0.0f; }
	}
	else
	{
		DashRecharge = 0.0f;
	}

	// Movement (camera-relative).
	const bool bCanMove = G && G->InRun() && !bDead;
	const FVector Wish = bCanMove ? WishFromInput() : FVector::ZeroVector;
	const float BaseSpeed = bPilot ? 770.f : 880.f;
	FVector DesiredVel = Wish * BaseSpeed * (IsGliding() ? 1.25f : 1.0f);
	if (bPilot) DesiredVel*=1.f-.42f*Focus;
	if (DashTime > 0.0f)
	{
		DashTime -= DeltaSeconds;
		if (DashTime <= 0.0f && G) OnDashEnd();
		DesiredVel = DashDir * (bPilot?2280.f:2900.f);
		TrailTimer -= DeltaSeconds;
		if (TrailTimer <= 0.0f && G)
		{
			TrailTimer = 0.025f;
			G->SpawnGlow(GetActorLocation() + FVector(0, 0, 130.0f), FLinearColor(0.35f, 0.7f, 1.0f), 1.0f, 0.4f, 0.28f, 7.0f, 0.0f, FVector(0.7f, 0.7f, 1.8f));
		}
	}
	if (bPilot && DashTime<=0.f)
	{
		const float Response=Wish.IsNearlyZero()?19.f:(InFlight()?10.f:15.f);
		Velocity=FMath::Lerp(Velocity,DesiredVel,1.f-FMath::Exp(-Response*DeltaSeconds));
	}
	else Velocity = FMath::VInterpTo(Velocity, DesiredVel, DeltaSeconds, DashTime > 0.0f ? 22.0f : (InFlight() ? 5.8f : 13.0f));
	FVector Loc = GetActorLocation() + Velocity * DeltaSeconds;
	if (bAirborne)
	{
		// A short powered stroke, then ballistic flight. Terminal glide speed
		// is approached continuously, even when the pilot opens the wings late.
		float Left = DeltaSeconds;
		while (Left > 0.f)
		{
			const float Step = FMath::Min(Left, 1.f/120.f);
			const float Before = VerticalVel;
			const float Age = Motion.AirTime + DeltaSeconds - Left;
			if (bDropIntro) VerticalVel -= 1930.f*Step;
			else if (Age < .096f)
				VerticalVel = bPilot ? FMath::Min(2330.f,VerticalVel+Step*20500.f)
					: FMath::Min(3100.f,VerticalVel+Step*29100.f);
			else if (bGlideHeld && Age >= .46f && Age < 2.4f)
			{
				const float LiftSpeed = bPilot ? 340.f-510.f*FMath::SmoothStep(.74f,1.5f,Age)
					: 560.f-830.f*FMath::SmoothStep(.74f,1.5f,Age);
				VerticalVel = LiftSpeed + (VerticalVel-LiftSpeed)*FMath::Exp(-6.f*Step);
			}
			else
			{
				VerticalVel -= 5670.f*Step;
				// Flare just before touchdown, keeping enough downward momentum to compress.
				if (Loc.Z < 225 && VerticalVel < -1150.f)
					VerticalVel = -1150.f + (VerticalVel+1150.f)*FMath::Exp(-10.f*Step);
			}
			Loc.Z += (Before + VerticalVel) * .5f * Step;
			Left -= Step;
		}
		if (Loc.Z <= 0.0f)
		{
			Loc.Z = 0.0f;
			bAirborne = false;
			LandingForce = FMath::Clamp(-VerticalVel/1930.f,.44f,1.24f);
			LandingAge = 0.f;
			if (G && !bDropIntro)
			{
				G->Sfx(TEXT("touchdown"), .67f*LandingForce, 1.17f-.21f*LandingForce, 0.f);
				G->Shake(.14f * LandingForce);
				for (int i=0; i<10; ++i)
				{
					const FVector D = FRotator(0,36*i+8.f,0).Vector();
					G->SpawnGlow(Loc + D*49 + FVector(0,0,6), FLinearColor(.58f,.71f,.86f),
						.10f, .01f, .24f, 2.2f*LandingForce, 0, FVector(6,1,.5), D.Rotation(), D*490*LandingForce);
				}
			}
			VerticalVel = 0.0f;

			if (G) G->SpawnRing(FVector(Loc.X, Loc.Y, 6.0f), FLinearColor(0.6f, 0.8f, 1.0f), 60.0f, 425.0f, 0.46f, 11.0f, 0.2f, 0.06f, 0.0f);
			if (bDropIntro && G)
			{
				// Hero landing: shock ring, sparks, a heavy thud.
				bDropIntro = false;
				G->SpawnRing(FVector(Loc.X, Loc.Y, 8.0f), PB::FXVolt(), 60.0f, 900.0f, 0.6f, 20.0f, 0.15f, 0.025f, 12000.0f);
				G->SpawnRing(FVector(Loc.X, Loc.Y, 9.0f), PB::FXStorm(), 40.0f, 520.0f, 0.4f, 10.0f, 0.4f, 0.04f, 0.0f);
				G->SpawnBurst(FVector(Loc.X, Loc.Y, 60.0f), 2.0f, PB::FXStorm());
				G->Shake(0.55f);
				G->HitStop(0.06f);
				G->Sfx(TEXT("touchdown"), .51f, FMath::FRandRange(.66f,.91f), 0.0f);
				LandingForce = 1.24f;
			}
		}
	}
	Loc.X = FMath::Clamp(Loc.X, -2120.0f, 2120.0f);
	Loc.Y = FMath::Clamp(Loc.Y, -2120.0f, 2120.0f);
	if (G && G->bSky) G->BlockGate(GetActorLocation(),Loc,70.f);
	if (Loc.Z < 240.0f) PB::ResolveObstacles(Loc, 70.0f);
	if (G && G->Boss.IsValid() && G->Boss->IsAlive() && Loc.Z < 400.0f && DashTime <= 0.0f)
	{
		// The Guardian's hull is solid: slide around it instead of standing inside it.
		const FVector B = G->Boss->GetActorLocation();
		const FVector2D D(Loc.X - B.X, Loc.Y - B.Y);
		const float Min = G->Boss->ContactRadius + 80.0f;
		if (D.Size() < Min)
		{
			const FVector2D N = D.Size() > 1.0f ? D.GetSafeNormal() : FVector2D(0.0f, -1.0f);
			Loc.X = B.X + N.X * Min;
			Loc.Y = B.Y + N.Y * Min;
		}
	}
	SetActorLocation(Loc);

	// Facing: nearest threat, else travel direction.
	AEnemyActor* Target = bPilot?PilotTarget():NearestEnemy(1900.0f);
	if (bPilot) PilotLock=Target;
	float DesiredYaw = FacingYaw;
	if (bPilot) DesiredYaw=PilotLook.Yaw;
	else if (Target && bCanMove)
	{
		const FVector D = Target->GetActorLocation() - Loc;
		DesiredYaw = FMath::RadiansToDegrees(FMath::Atan2(D.Y, D.X));
	}
	else if (Velocity.Size2D() > 60.0f)
	{
		DesiredYaw = FMath::RadiansToDegrees(FMath::Atan2(Velocity.Y, Velocity.X));
	}
	const float Turn = FMath::FindDeltaAngleDegrees(FacingYaw, DesiredYaw);
	const float Roll = FMath::Clamp(Turn/43.f,-1.f,1.f);
	Motion.Bank = FMath::FInterpTo(Motion.Bank, InFlight() ? Roll : 0.f, DeltaSeconds, 6.f);
	FacingYaw = bPilot?DesiredYaw:FMath::FixedTurn(FacingYaw, DesiredYaw, (InFlight() ? 218.f : 720.f) * DeltaSeconds);
	SetActorRotation(FRotator(0.0f, FacingYaw, 0.0f));

	// Publish motion state for the procedural animator.
	{
		const FRotator Face(0.0f, FacingYaw, 0.0f);
		const FVector LV = Face.UnrotateVector(Velocity);
		Motion.LocalVel = FVector2D(LV.X, LV.Y);
		Motion.bAiming = Target != nullptr && bCanMove;
		Motion.AimYaw = 0.0f;
		if (Target)
		{
			const FVector D = Target->GetActorLocation() - Loc;
			Motion.AimYaw = FMath::FindDeltaAngleDegrees(FacingYaw, FMath::RadiansToDegrees(FMath::Atan2(D.Y, D.X)));
		}
		Motion.DashT = DashTime > 0.0f ? 1.0f - DashTime / DashDuration : -1.0f;
		const FVector LD = Face.UnrotateVector(DashDir);
		Motion.DashDir = FVector2D(LD.X, LD.Y);
		Motion.AirTime = bAirborne ? Motion.AirTime + DeltaSeconds : 0.0f;
		Motion.bAir = bAirborne;
		if (IsGliding() && !Motion.bGlide && G && !bDropIntro)
		{
			SailVoice = UGameplayStatics::SpawnSound2D(this, G->Sounds.FindRef(TEXT("slipstream")), .34f);
			G->Sfx(TEXT("sail"), .065f, 1.19f, .32f);
		}
		if (IsGliding() && SailVoice.IsValid())
		{
			SailVoice->SetPitchMultiplier(.88f + .2f*FMath::Abs(Motion.Bank) + .08f*FMath::Min(1.f,float(Velocity.Size2D())/BaseSpeed));
		}
		if (G && InFlight() && !IsGliding() && (Motion.bGlide || (Motion.VertVel >= 0 && VerticalVel < 0)))
			G->Sfx(TEXT("brake"), .34f, .96f, .4f);
		if (!IsGliding() && SailVoice.IsValid())
		{
			SailVoice->FadeOut(.17f,0.f);
			SailVoice.Reset();
		}
		Motion.bGlide = IsGliding();
		Motion.VertVel = VerticalVel;
		Motion.Recoil = FMath::Max(0.0f, Motion.Recoil - DeltaSeconds * 9.0f);
		Motion.Cast = FMath::Max(0.0f, Motion.Cast - DeltaSeconds * 2.2f);
		Motion.Hit = FMath::Max(0.0f, Motion.Hit - DeltaSeconds * 4.0f);
		Motion.Altitude = Loc.Z;
		LandingAge += DeltaSeconds;
		const float CompressionTime = LandingAge/.076f;
		Motion.Land = CompressionTime < 7.f ? LandingForce*CompressionTime*FMath::Exp(1.f-CompressionTime) : 0.f;
		Motion.Charge = PulseCharge / 100.0f;
		// Boost-skate after holding top speed briefly; thrusters plume with boost, air and dashes.
		const bool bFast = !bAirborne && Velocity.Size2D() > 0.85f * BaseSpeed;
		BoostTimer = bFast ? BoostTimer + DeltaSeconds : 0.0f;
		BoostW = FMath::FInterpTo(BoostW, BoostTimer > 0.35f ? 1.0f : 0.0f, DeltaSeconds, 6.0f);
		Motion.Boost = BoostW;
		const float Plume = FMath::Max3(BoostW * 0.8f, bAirborne ? (IsGliding() ? .93f : FMath::Clamp(.73f+VerticalVel / 6100.f, .32f, 1.18f)) : 0.f, DashTime > 0.0f ? 1.3f : 0.0f);
		for (UMaterialInstanceDynamic* MID : PlumeMIDs)
		{
			if (MID) MID->SetScalarParameterValue(TEXT("Intensity"), Plume * (4.0f + .7f * FMath::Sin(GetWorld()->GetTimeSeconds() * 47.0f)));
		}
		for (UStaticMeshComponent* PC : Plumes) PC->SetVisibility(Plume > 0.02f);
		// Twin ankle stabilizers stay attached through banking and throttle down
		// as the boots reach the deck. Feather the ribbon across its width.
		const float Thrust = bAirborne && !bDropIntro ? FMath::Clamp(float(Loc.Z)/76.f,0.f,1.f) *
			(IsGliding() ? 1.f : FMath::Clamp(.85f+VerticalVel/5400.f,.45f,1.f)) : 0.f;
		for (int i=0; i<Stabilizers.Num(); ++i)
		{
			UStaticMeshComponent* Ribbon = Stabilizers[i];
			Ribbon->SetVisibility(Thrust > .01f);
			if (Thrust <= .01f) continue;
			const FVector Port = Mech->GetSocketLocation(i ? TEXT("ankle_r") : TEXT("ankle_l")) - FVector(0,0,15);
			const FVector Direction = (-GetActorForwardVector()*(IsGliding()?.88f:.18f) + FVector(0,0,-1)
				+ GetActorRightVector()*(i ? -.23f : .23f) - Velocity*.0008f).GetSafeNormal();
			const float Length = (480.f+26.f*FMath::Sin(Motion.AirTime*32.f+i))*Thrust;
			const APlayerCameraManager* Manager = UGameplayStatics::GetPlayerCameraManager(this,0);
			const FVector View = Manager ? Manager->GetCameraLocation()-Port : FVector::UpVector;
			Ribbon->SetWorldLocationAndRotation(Port+Direction*Length*.5, FRotationMatrix::MakeFromXZ(Direction,View).ToQuat());
			Ribbon->SetWorldScale3D(FVector(Length/100.f,1.28f,1.f));
			Updraft->SetVectorParameterValue(TEXT("Control"),FLinearColor(GetWorld()->GetTimeSeconds(),Thrust,0,0));
		}
		// Feathering exhaust follows the moving bells and shears opposite travel.
		ExhaustTimer -= DeltaSeconds;
		if (bAirborne && G && Plume > .25f && ExhaustTimer <= 0.f)
		{
			ExhaustTimer = .033f;
			for (const UStaticMeshComponent* Bell : Plumes)
			{
				const FVector Jet = -Bell->GetUpVector()*720.f - Velocity*.24f - GetActorForwardVector()*(IsGliding()?490.f:0.f);
				const FVector Tip = Bell->GetComponentLocation()+Jet*.06f;
				G->SpawnGlow(Tip, PB::FXStorm(), .19f, .02f, IsGliding() ? .32f : .18f, 14.f*Plume, 0.f,
					FVector(5.f, .65f, .65f), Jet.Rotation(), Jet);
			}
		}
		// Afterimages during a quick boost, then fade.
		if (DashTime > 0.0f && !bPilot)
		{
			GhostTimer -= DeltaSeconds;
			if (GhostTimer <= 0.0f) { SnapGhost(); GhostTimer = 0.06f; }
		}
		const int32 NA = ArmorParts.Num();
		for (int32 g = 0; g < GhostMIDs.Num(); ++g)
		{
			const bool bWas = GhostAge[g] < 0.32f;
			GhostAge[g] += DeltaSeconds;
			const float K = FMath::Clamp(1.0f - GhostAge[g] / 0.32f, 0.0f, 1.0f);
			GhostMIDs[g]->SetScalarParameterValue(TEXT("Intensity"), 0.32f * K * K);
			if (bWas && K <= 0.0f) for (int32 i = 0; i < NA; ++i) GhostParts[g * NA + i]->SetVisibility(false);
		}
		// Boost-skate sparks off both feet.
		SparkTimer -= DeltaSeconds;
		if (BoostW > 0.5f && SparkTimer <= 0.0f && G)
		{
			SparkTimer = 0.045f;
			for (const TCHAR* Foot : {TEXT("ankle_l"), TEXT("ankle_r")})
			{
				const FVector At = Mech->GetSocketLocation(Foot);
				const FVector V = (-Velocity.GetSafeNormal2D() * FMath::FRandRange(300.f, 700.f)) + FVector(FMath::FRandRange(-150.f, 150.f), FMath::FRandRange(-150.f, 150.f), FMath::FRandRange(80.f, 260.f));
				G->SpawnGlow(FVector(At.X, At.Y, 12.0f), PB::FXAmber(), 0.09f, 0.03f, FMath::FRandRange(0.18f, 0.3f), 22.0f, 0.0f, FVector(2.4f, 0.5f, 0.5f), V.Rotation(), V);
			}
		}
		// Ground streaks: the deck scorches cyan under every dash and boost.
		StreakTimer -= DeltaSeconds;
		if ((DashTime > 0.0f || BoostW > 0.5f) && StreakTimer <= 0.0f && G && !bAirborne)
		{
			StreakTimer = 0.03f;
			G->SpawnGlow(FVector(Loc.X, Loc.Y, 4.0f), PB::FXStorm(), 0.55f, 0.45f, DashTime > 0.0f ? 0.5f : 0.35f, DashTime > 0.0f ? 6.0f : 3.0f, 0.0f, FVector(3.2f, 0.55f, 0.03f), FRotator(0.0f, Velocity.Rotation().Yaw, 0.0f));
		}
		Motion.bTitle = !bPlaying;
	}
	if (bPilot)
	{
		// Use the same weapon and muzzle as the external view, stabilized
		// in the visor with a short recoil stroke.
		const double Kick=Motion.Recoil;
		const FQuat Aim=PilotCam->GetComponentQuat();
		const FVector Eye=PilotCam->GetComponentLocation();
		// Keep the muzzle short of the target, including during a point-blank dash.
		const double Scale=Target?FMath::Clamp((AimPoint(Target)-Eye).Size()/300.,.20,1.):1.;
		Rifle->SetRelativeScale3D(FVector(Scale));
		const FVector Grip=Eye+Aim.RotateVector(Scale*FVector(40.-Kick*3,40.-Focus*13,-54.+Focus*12));
		const FQuat Orientation=Aim*FRotator(2.+Kick*2.3,-96.,0).Quaternion();
		RifleRoot->SetWorldLocationAndRotation(Grip,Orientation);
	}
	else if (bRifleBound)
	{
		const FTransform W = RifleToTorso * Mech->GetSocketTransform(TEXT("torso"), RTS_World);
		RifleRoot->SetWorldLocationAndRotation(W.GetLocation(), W.GetRotation());
		RifleRoot->SetWorldLocation(Mech->GetSocketLocation(TEXT("fist_r")));
		if (!Target && bHeroCam)
			RifleRoot->AddLocalRotation(FRotator(0,0,12));
	}
	else
	{
		const FRotator Face(0.0f, FacingYaw, 0.0f);
		const FVector Fwd = Face.Vector();
		const FVector RightV = FRotationMatrix(Face).GetUnitAxis(EAxis::Y);
		RifleRoot->SetWorldLocation(Loc + (Fwd * 40.0f + RightV * 24.0f + FVector(0, 0, 102.0f)) * GMechScale);
		RifleRoot->SetWorldRotation(FRotator(0.0f, FacingYaw - 90.0f, 0.0f));
	}

	// Foot ring: ice when idle, amber once a pulse is available; blinks on i-frames.
	if (FootMID)
	{
		const bool bReady = PulseTier() >= 1;
		const float Blink = InvulnTime > 0.0f ? (FMath::Sin(InvulnTime * 40.0f) > 0.0f ? 1.0f : 0.2f) : 1.0f;
		FootMID->SetVectorParameterValue(TEXT("Color"), bReady ? PB::FXVolt() : PB::FXStorm());
		FootMID->SetScalarParameterValue(TEXT("Intensity"), (bReady ? 3.2f : 1.8f) * Blink);
		FootMID->SetScalarParameterValue(TEXT("Fill"), 0.06f);
		FootMID->SetScalarParameterValue(TEXT("Width"), 0.035f);
		FootRing->SetWorldLocation(FVector(Loc.X, Loc.Y, 5.0f));
		FootRing->SetWorldScale3D(FVector(150.0f / 46.0f, 150.0f / 46.0f, 1.0f));
		FootRing->SetVisibility(bPlaying && !bDead && !bHeroCam && !bPilot);
	}
	if (CoreLight)
	{
		const float Charge = PulseCharge / 100.0f;
		const float Flick = 1.0f + 0.06f * FMath::Sin(GetWorld()->GetRealTimeSeconds() * 31.0f) * Charge;
		CoreLight->SetIntensity((3.0f + 8.0f * Charge + (DashTime > 0.0f ? 16.0f : 0.0f)) * Flick);
		CoreLight->SetVisibility(!bDead && !bHeroCam && !bPilot);
	}

	if (!bCanMove) return;
	if (PulseTier() > LastTier)
	{
		G->Sfx(TEXT("ready"), 0.45f, 1.0f + 0.1f * PulseTier(), 0.0f);
		// The persistent charge gauge shows readiness and the release key.
	}
	LastTier = PulseTier();

	// Auto-fire carbine.
	FireTimer -= DeltaSeconds;
	if (Target && FireTimer <= 0.0f)
	{
		FireTimer = FireInterval();
		FVector AimAt = bPilot?AimPoint(Target):Target->GetActorLocation()+FVector(0,0,120);
		const float ShotSpeed=bPilot?5200.f:3000.f;
		FVector Muzzle = Rifle->GetComponentTransform().TransformPosition(FVector(0,Kestrel::BarrelLength,14));
		if(bPilot)
		{
			const FVector Eye=PilotCam->GetComponentLocation();
			// The sight can clear a railing while the low-mounted barrel cannot.
			if(G->ShotBlocked(Eye,Muzzle,22.f) || G->ShotBlocked(Muzzle,AimAt,22.f))
			{
				Muzzle=Eye+(AimAt-Eye).GetClampedToMaxSize(145.);
			}
			const double Travel=(AimAt-Muzzle).Size()/ShotSpeed;
			const FVector Lead=Target->TravelVelocity.GetClampedToMaxSize2D(420.)*Travel;
			if(!G->ShotBlocked(Muzzle,AimAt+Lead,22.f)) AimAt+=Lead;
		}
		const FVector Aim = (AimAt - Muzzle).GetSafeNormal();
		const int32 N = BoltCount();
		for (int32 i = 0; i < N; ++i)
		{
			const float Off = (float(i) - (N - 1) * 0.5f) * 5.0f;
			G->FirePlayerShot(Muzzle, Aim.RotateAngleAxis(Off, FVector::UpVector), BoltDamage(), 1.0f + 0.12f * G->Mark(TEXT("Heavy")),ShotSpeed);
		}
		const float Flash=bPilot?.34f:1.f;
		G->SpawnGlow(Muzzle, FLinearColor(0.5f, 0.8f, 1.0f), .55f*Flash, .07f, .105f, 24.f*Flash, 3200.f*Flash);
		G->SpawnGlow(Muzzle + Aim*46, PB::FXStorm(), .48f*Flash, .02f, .09f, 22.f*Flash, 0.f,
			FVector(2.8,.38,.38), Aim.Rotation());
		Motion.Recoil = 1.0f;
		G->Sfx(TEXT("lance"), .33f, FMath::FRandRange(.93f, 1.11f), .075f);
	}

	// Arc Dash: machines you dash through are electrocuted (once per dash).
	if (DashTime > 0.0f && G->Mark(TEXT("Arc")) > 0)
	{
		for (TActorIterator<AEnemyActor> It(GetWorld()); It; ++It)
		{
			AEnemyActor* E = *It;
			if (!E->IsAlive() || ArcHits.Contains(E)) continue;
			if (FVector::Dist2D(E->GetActorLocation(), Loc) < E->ContactRadius + 130.0f)
			{
				ArcHits.Add(E);
				G->SpawnBolt(Loc + FVector(0, 0, 130), E->GetActorLocation() + FVector(0, 0, 110), PB::FXVolt(), 28.0f, 0.2f);
				E->Stun(0.35f);
				E->Damage(16.0f * G->Mark(TEXT("Arc")) + 8.0f, (E->GetActorLocation() - Loc).GetSafeNormal2D(), true);
				G->Sfx(TEXT("armor_impact"), 0.4f, 1.6f, 0.04f);
			}
		}
	}
	// Hostile shots: harvest while dashing, otherwise they hurt.
	const FVector Center = Loc + FVector(0, 0, 110.0f);
	for (APulseProjectile* Shot : G->EnemyShots)
	{
		if (!Shot || !Shot->bActive) continue;
		const FVector P = Shot->GetActorLocation();
		const float D = FVector::Dist2D(P, Center);
		const bool bLevel = FMath::Abs(P.Z - Center.Z) < 150.0f;
		const int32 Mag = G->Mark(TEXT("Magnet"));
		if (DashTime > 0.0f && D < 190.0f * (1.0f + 0.35f * Mag))
		{
			Shot->Deactivate();
			const float Gain = 11.0f * (1.0f + 0.4f * G->Mark(TEXT("Capacitor"))) + 3.0f * Mag;
			PulseCharge = FMath::Min(100.0f, PulseCharge + Gain);
			LastHarvestClock = FPlatformTime::Seconds();
			G->OnHarvest(P, Gain);
		}
		else if (D < Shot->Radius + 45.0f && bLevel)
		{
			Shot->Deactivate();
			TakePulseDamage(Shot->Damage, Shot->Velocity.GetSafeNormal2D());
		}
	}
}
