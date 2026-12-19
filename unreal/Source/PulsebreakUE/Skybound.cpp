#include "PulsebreakGameMode.h"
#include "MechPawn.h"
#include "EnemyActor.h"
#include "PulseProjectile.h"
#include "OneShotFX.h"
#include "EngineUtils.h"
#include "Components/PointLightComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInterface.h"

FVector APulsebreakGameMode::Objective() const
{
	return Sector.Relays.IsValidIndex(Relay)?Sector.Relays[Relay]:FVector(0,1940,95);
}

void APulsebreakGameMode::EnterSector(int32 N)
{
	AMechPawn* P=Player();
	if (!P) return;
	for (TActorIterator<AEnemyActor> It(GetWorld()); It; ++It) It->Destroy();
	for (APulseProjectile* S:PlayerShots) S->Deactivate();
	for (APulseProjectile* S:EnemyShots) S->Deactivate();
	for (AOneShotFX* F:FXPool) if (F->bActive) F->Age=F->Duration;
	Pending.Reset(); Shockwaves.Reset(); PendingChain.Reset(); Pads.Reset(); Floaters.Reset();
	BannerQueue.Reset(); AnnouncementTime=HintTime=SlowMoTime=HitStopTime=0;
	UGameplayStatics::SetGlobalTimeDilation(this,1);
	Boss.Reset(); bBossSpawned=bExitOpen=false;
	BossClear=FirePad=-1;
	Relay=SpawnWave=PadIndex=0;
	SectorTime=0;
	SectorKills=Kills;
	Sector=FSkyRoute::Make(Seed,N);
	if (N>0 && N%3==0) PlayMusic(TEXT("ascendant"), .51f);
	Threat=FMath::Min(5,N+1);
	SpawnTimer=N==0?4.5f:2.5f;
	HazardClock=N==1?5.5f:2.5f;
	P->Velocity=FVector::ZeroVector;
	P->DashTime=0;
	P->DashCharges=P->MaxDashCharges;
	P->bGlideHeld=false;
	P->InvulnTime=2;
	P->SetActorLocation(FVector(0,-1360,0));
	P->CamFocus=FVector(0,-1300,0);
	if (P->bPilot)
	{
		P->FlightPitch=0;
		P->PilotLook=FRotator(1.,(Objective()-P->GetActorLocation()).Rotation().Yaw,0.);
	}
	P->DropIn();
	BuildStage();
	Announce(Sector.Route,N<3?TEXT("F   JUMP THROUGH RELAYS     /     HOLD TO GLIDE"):Sector.Modifier,2.5f,PB::Storm(),5);
	UE_LOG(LogTemp,Display,TEXT("SKY_ENTER sector=%d route=%s seed=%d"),N+1,*Sector.Route,Seed);
}

void APulsebreakGameMode::Bank()
{
	if (!bSky || Phase!=EPBPhase::Upgrade || PhaseTime<.4f) return;
	bBanked=true;
	SetPhase(EPBPhase::Playing);
	EndMatch(true);
	SetPhase(EPBPhase::Results);
}

void APulsebreakGameMode::BlockGate(const FVector& Old,FVector& Next,float Radius) const
{
	if (Next.Z>240 || bBossSpawned || bExitOpen) return;
	for (int I=0; I<Sector.Gates.Num(); ++I)
	{
		const FVector G=Sector.Gates[I];
		const float Gap=Sector.Gap(I,SectorTime);
		const float X=FMath::Abs(Next.X-G.X);
		if (X<Gap-Radius || X>Gap+560+Radius) continue;
		const float Side=Old.Y<G.Y?-1.f:1.f;
		if ((Next.Y-G.Y)*Side<Radius+28 && FMath::Abs(Old.Y-G.Y)<FMath::Abs(Next.Y-Old.Y)+Radius+29)
			Next.Y=G.Y+Side*(Radius+28);
	}
}

void APulsebreakGameMode::SkyTick(float Dt)
{
	AMechPawn* P=Player();
	if (!P) return;
	const FVector At=P->GetActorLocation();
	SectorTime+=Dt;
	if (Sector.Accept(Relay,At,P->InFlight(),P->IsGliding()))
	{
		SpawnRing(Objective(),PB::FXStorm(),195,480,.46f,14.f,.1f,.025f,3300.f);
		++Relay; ++TotalRelays;
		P->Heal(8);
		P->PulseCharge=FMath::Min(100.f,P->PulseCharge+18);
		Score+=300;
		Sfx(TEXT("core"),.56f,Relay==1?1.f:Relay==2?1.12246f:1.33484f,0);
		UE_LOG(LogTemp,Display,TEXT("SKY_RELAY sector=%d relay=%d glide=%d"),Sector.Index+1,Relay,P->IsGliding());
	}
	const bool Done=Relay>=Sector.Relays.Num();
	if (Done && Sector.Guardian() && !bBossSpawned)
	{
		bBossSpawned=true;
		Pending.Reset();
		QueueSpawn(TEXT("boss"),FVector(0,At.Y>0?-800:800,0),1.8f);
		Announce(TEXT("REACTOR GUARDIAN"),TEXT("BREAK THE LAST LOCK"),2,PB::Crimson(),6);
		Sfx(TEXT("boss"),.8f);
	}
	if (BossClear>=0)
	{
		BossClear+=FApp::GetDeltaTime();
		if (BossClear>1.85f) { BossClear=-1; OpenCheckpoint(); return; }
	}
	if (Done && !Sector.Guardian() && Kills-SectorKills>=Sector.Goal)
	{
		if (!bExitOpen)
		{
			// End the combat tutorial when the gate opens. Give the exit
			// a separate latch sound from the upgrade fanfare.
			HintTime=0;
			Sfx(TEXT("ready"),.61f,.74f);
			Pending.Reset();
		}
		bExitOpen=true;
		if (At.Y>1810 && FMath::Abs(At.X)<360) { OpenCheckpoint(); return; }
	}
	UpdateStage();
	if (bExitOpen || bBossSpawned || bSkyReview) return;
	if ((SpawnTimer-=Dt)<=0 && AliveEnemies()<FMath::Min(18,10+Sector.Index))
	{
		static const TCHAR* Order[]={TEXT("gunner"),TEXT("charger"),TEXT("gunner"),TEXT("bruiser"),TEXT("splitter"),TEXT("charger")};
		int K=Sector.Index==0 && SpawnWave<3?0:(SpawnWave+Sector.Index)%6;
		QueueSpawn(Order[K],PickSpawnPoint(1000,1800),1.1f,Sector.Index>=4 && Rng.FRand()<.17f);
		SpawnTimer=FMath::Max(1.65f,3.5f-.2f*Sector.Index)*((Sector.Mods&4)?.83f:1.f);
		++SpawnWave;
	}
	if (Sector.Index==0 || Relay==0) return;
	if ((HazardClock-=Dt)<=0)
	{
		const float Y=PadIndex%2?480.f:-510.f;
		Pads={FVector(PadIndex%3?840:-840,Y,7)};
		if (Sector.Index%3==2 || (Sector.Mods&8)) Pads.Add(FVector(-Pads[0].X,Y,7));
		for (FVector Pad:Pads) SpawnRing(Pad,PB::Crimson(),310,310,1.55f,5,.14f,.026f,800,true);
		FirePad=1.55f;
		HazardClock=FMath::Max(4.8f,7.f-.14f*Sector.Index);
		++PadIndex;
	}
	else if (FirePad>=0 && (FirePad-=Dt)<=0)
	{
		FirePad=-1;
		for (FVector Pad:Pads)
		{
			SpawnRing(Pad,PB::FXAmber(),80,310,.3f,8,.36f,.04f,3700);
			if (FVector::Dist2D(At,Pad)<310 && At.Z<150) P->TakePulseDamage(11,(At-Pad).GetSafeNormal2D());
		}
		Sfx(TEXT("armor_impact"),.36f,.65f);
	}
}

void APulsebreakGameMode::BuildStage()
{
	if (Stage) Stage->Destroy();
	Doors.Reset(); Beacon.Reset(); ExitLights.Reset();
	Stage=GetWorld()->SpawnActor<AActor>();
	auto* Root=NewObject<USceneComponent>(Stage);
	Stage->SetRootComponent(Root);
	Root->RegisterComponent();
	UStaticMesh* Cube=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube"));
	auto Bar=[&](FVector Location,FVector Size,const TCHAR* Finish,float Angle=0.f)
	{
		auto* Part=NewObject<UStaticMeshComponent>(Stage);
		Part->SetupAttachment(Root);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetStaticMesh(Cube);
		Part->SetMaterial(0,LoadObject<UMaterialInterface>(nullptr,*FString::Printf(TEXT("/Game/Materials/M_%s.M_%s"),Finish,Finish)));
		Part->SetRelativeLocationAndRotation(Location,FRotator(0,Angle,0));
		Part->SetRelativeScale3D(Size/100);
		Part->RegisterComponent();
		return Part;
	};
	const int Style=Sector.Index%3;
	const TCHAR* Decks[]={TEXT("Skyport"),TEXT("Solar"),TEXT("Tempest")};
	const TCHAR* Trim=Style==1?TEXT("GlowAmber"):TEXT("GlowIce");
	Bar({0,0,-1},{4455,4455,3},Decks[Style])->SetCastShadow(false);
	Bar({0,0,-940},{23800,23800,30},TEXT("OrbitVista"))->SetCastShadow(false);
	const FLinearColor Colors[]={{.04f,.55f,1.f},{1.f,.12f,.009f},{.47f,.06f,1.f}};
	for (int S:{-1,1})
	{
		auto* Fill=NewObject<UPointLightComponent>(Stage);
		Fill->SetupAttachment(Root);
		Fill->SetRelativeLocation({880.*S,Style==1?-920.*S:0.,480.});
		Fill->SetLightColor(Colors[Style]);
		Fill->SetIntensityUnits(ELightUnits::Candelas);
		Fill->SetIntensity(540);
		Fill->SetAttenuationRadius(1680);
		Fill->SetCastShadows(false);
		Fill->RegisterComponent();
		for (int I=-2;I<=2;++I)
		{
			const float X=2770*S, Y=I*1020;
			const float H=Style==1?850:460;
			Bar({X,Y,-740},{460,540,H},TEXT("Gunmetal"),Style*22);
			Bar({X,Y,-742+H*.5},{365,455,16},Trim,Style*22);
			Bar({X,Y,-710+H*.5},{339,429,63},TEXT("DarkMetal"),Style*22);
			for (int J=-2;J<=2;++J)
				Bar({X,Y+J*64.,-650+H*.5},{240,25,74},TEXT("Brass"),Style*10);
		}
	}
	for (int I=0; I<Sector.Gates.Num(); ++I)
		for (int S:{-1,1})
		{
			auto* Panel=Bar(FVector::ZeroVector,FVector(560,55,205),TEXT("Gunmetal"));
			Doors.Add(Panel);
			for(int J=-2;J<=2;++J)
			{
				auto* Shield=Bar(FVector::ZeroVector,{97,70,165},J==2*S?TEXT("Brass"):TEXT("DarkMetal"));
				Shield->AttachToComponent(Panel,FAttachmentTransformRules::KeepWorldTransform);
				Shield->SetWorldLocation({106.*J,0,-12});
				auto* Tooth=Bar(FVector::ZeroVector,{66,48,11},J==2*S?Trim:TEXT("Brass"));
				Tooth->AttachToComponent(Panel,FAttachmentTransformRules::KeepWorldTransform);
				Tooth->SetWorldLocation({106.*J,0,106});
			}
			for (int J:{-1,1})
			{
				auto* Stripe=Bar(FVector::ZeroVector,FVector(545,12,16),Trim);
				Stripe->AttachToComponent(Panel,FAttachmentTransformRules::KeepWorldTransform);
				Stripe->SetWorldLocation(FVector(0,28*J,84));
			}
		}
	for (int S:{-1,1})
	{
		Bar(FVector(395*S,1940,180),FVector(94,130,360),TEXT("Gunmetal"));
		ExitLights.Add(Bar(FVector(345*S,1940,182),FVector(18,142,369),TEXT("GlowIce")));
	}
	for(int I=0;I<32;++I)
	{
		const float A=I*11.25f;
		Beacon.Add(Bar(FVector::ZeroVector,FVector(I%8==0?48.:15.,37,19),I%8==0?TEXT("GlowAmber"):TEXT("GlowIce"),A));
		Beacon.Last()->SetCastShadow(false);
	}
	UpdateStage();
}

void APulsebreakGameMode::UpdateStage()
{
	for(int I=0; I<Doors.Num(); ++I)
	{
		const float Gap=Sector.Gap(I/2,SectorTime);
		Doors[I]->SetWorldLocation(Sector.Gates[I/2]+FVector((Gap+280)*(I%2?1:-1),0,102));
		Doors[I]->SetVisibility(!bBossSpawned && !bExitOpen,true);
	}
	for(UStaticMeshComponent* Light:ExitLights) Light->SetVisibility(bExitOpen);
	for(int I=0; I<Beacon.Num(); ++I)
	{
		const bool Live=Sector.Relays.IsValidIndex(Relay);
		Beacon[I]->SetVisibility(Live);
		if (Live)
		{
			const float A=I*11.25f+SectorTime*24;
			Beacon[I]->SetWorldLocationAndRotation(Objective()+FRotator(0,A,0).Vector()*205+FVector(0,0,24*FMath::Sin(SectorTime*3)),FRotator(0,A,0));
		}
	}
}

// Drive the real traversal, enemy, checkpoint and extraction paths. No skips
// or forced damage. Test assistance is logged separately from normal healing.
void APulsebreakGameMode::SkyPilotTick(float Dt)
{
	AutoClock+=Dt;
	AMechPawn* P=Player();
	if (!P) return;
	P->bAuto=false;
	P->bOrbitInput=true;
	P->AutoWish=FVector2D::ZeroVector;
	if (AutoOnce(TEXT("launch"),AutoClock>1)) MenuConfirm();
	if (Phase==EPBPhase::Upgrade && PhaseTime>.8f)
	{
		if (Sector.Index>=3) Bank();
		else Choose(0);
	}
	if (Phase==EPBPhase::Results || AutoClock>240)
	{
		UE_LOG(LogTemp,Display,TEXT("SKY_TEST sectors=%d relays=%d kills=%d upgrades=%d banked=%d assists=%d"),
			Sector.Index+1,TotalRelays,Kills,CheckpointIndex,bBanked,AssistHeals);
		FPlatformMisc::RequestExit(false);
		return;
	}
	if (!InRun()) return;
	if (P->Health<28) { P->Heal(50); ++AssistHeals; }
	if (Sector.Relays.IsValidIndex(Relay) || bExitOpen)
	{
		const FVector To=Objective()-P->GetActorLocation();
		FVector Dir=To.GetSafeNormal2D();
		if (To.Size2D()>80) P->AutoWish=FVector2D(Dir.X,Dir.Y);
		if (!P->IsAirborne()) P->OnJumpPressed();
		if (P->Motion.AirTime>1.42f) P->OnJumpReleased();
	}
	else
	{
		P->OnJumpReleased();
		P->AutopilotTick(Dt);
	}
}
