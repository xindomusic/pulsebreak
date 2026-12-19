#include "PulsebreakGameMode.h"
#include "InputKeyEventArgs.h"
#include "GameFramework/PlayerController.h"
#include "MechPawn.h"
#include "PulseHUD.h"
#include "EnemyActor.h"
#include "PulseProjectile.h"
#include "OneShotFX.h"
#include "WeatherActor.h"
#include "Kismet/GameplayStatics.h"
#include "EngineUtils.h"
#include "Components/AudioComponent.h"
#include "Sound/SoundWave.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/App.h"
#include "HAL/FileManager.h"
#include "UnrealClient.h"
#include "AudioMixerBlueprintLibrary.h"

APulsebreakGameMode::APulsebreakGameMode()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bTickEvenWhenPaused = true;
	DefaultPawnClass = AMechPawn::StaticClass();
	HUDClass = APulseHUD::StaticClass();
	CheckpointTimes = {50.0f, 110.0f, 170.0f, 230.0f, 285.0f};
}

AMechPawn* APulsebreakGameMode::Player() const
{
	return Cast<AMechPawn>(UGameplayStatics::GetPlayerPawn(this, 0));
}

void APulsebreakGameMode::BeginPlay()
{
	Super::BeginPlay();
	bAuto = FParse::Param(FCommandLine::Get(), TEXT("PulsebreakAuto"));
	bSkyPilot=bAuto && FParse::Param(FCommandLine::Get(),TEXT("SkyPilot"));
	bSkyReview = bAuto && FParse::Param(FCommandLine::Get(), TEXT("SkyReview"));
	bOrbitReview = bAuto && FParse::Param(FCommandLine::Get(), TEXT("OrbitReview"));
	bMotionReview = bAuto && FParse::Param(FCommandLine::Get(), TEXT("MotionReview"));
	bAutoQuick = FParse::Param(FCommandLine::Get(), TEXT("PulsebreakQuick"));
	bSky = UGameplayStatics::HasOption(OptionsString,TEXT("Sky"));
	Seed = bAuto?1379:UGameplayStatics::GetIntOption(OptionsString,TEXT("Seed"),int32(FDateTime::Now().GetTicks() & 0x7fffffff));
	bQuick = UGameplayStatics::HasOption(OptionsString, TEXT("Quick"));
	Rng.Initialize(bAuto ? 1379 : int32(FDateTime::Now().GetTicks() % 100000));
	MatCinder = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_Cinder.M_Cinder"));
	MatGlow = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_FXGlow.M_FXGlow"));
	MatRing = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_FXRing.M_FXRing"));
	MatFlash = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_GlowWhite.M_GlowWhite"));
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	for (int32 i = 0; i < 120; ++i)
	{
		APulseProjectile* P = GetWorld()->SpawnActor<APulseProjectile>(FVector(0, 0, -500), FRotator::ZeroRotator, Params);
		P->InitMaterials(MatGlow);
		PlayerShots.Add(P);
	}
	for (int32 i = 0; i < 180; ++i)
	{
		APulseProjectile* P = GetWorld()->SpawnActor<APulseProjectile>(FVector(0, 0, -500), FRotator::ZeroRotator, Params);
		P->InitMaterials(MatGlow);
		EnemyShots.Add(P);
	}
	for (int32 i = 0; i < 140; ++i)
	{
		AOneShotFX* FX = GetWorld()->SpawnActor<AOneShotFX>(FVector(0, 0, -500), FRotator::ZeroRotator, Params);
		FX->InitMaterials(MatGlow, MatRing);
		FXPool.Add(FX);
	}
	static const TCHAR* SoundNames[] = {
		TEXT("absorb"), TEXT("armor_impact"), TEXT("boss"), TEXT("core"), TEXT("dash"), TEXT("defeat"),
		TEXT("guardian_break"), TEXT("hit"), TEXT("kill"), TEXT("kinetic_fire"), TEXT("machine_break"),
		TEXT("pulse"), TEXT("pulse_resonance"), TEXT("ready"), TEXT("shoot"), TEXT("upgrade"), TEXT("victory"),
		TEXT("warning"), TEXT("weapon_install"), TEXT("music_pressure"), TEXT("music_foundry")};
	for (const TCHAR* N : SoundNames)
	{
		const FString Path = FString::Printf(TEXT("/Game/Audio/%s.%s"), N, N);
		if (USoundBase* S = LoadObject<USoundBase>(nullptr, *Path)) Sounds.Add(FName(N), S);
	}
    // Flight score and UI17 effects. Keep the original bank as a fallback.
    if (!bAuto)
    {
        FString Saved;
        if (FFileHelper::LoadFileToString(Saved, *(FPaths::ProjectSavedDir() / TEXT("music_level.txt"))) && Saved.IsNumeric())
            MusicLevel = FMath::Clamp(FCString::Atoi(*Saved), 0, 2);
    }
    const TMap<FName, FString> GeneratedAudio = {
        {TEXT("music_pressure"), TEXT("cloud_racer")},
        {TEXT("music_foundry"), TEXT("first_light")},
        {TEXT("kinetic_fire"), TEXT("kinetic_fire")},
        {TEXT("shoot"), TEXT("kinetic_fire")},
        {TEXT("armor_impact"), TEXT("armor_impact")},
        {TEXT("hit"), TEXT("armor_impact")},
        {TEXT("machine_break"), TEXT("machine_break")},
        {TEXT("kill"), TEXT("machine_break")},
        {TEXT("pulse"), TEXT("pulse")}, {TEXT("dash"), TEXT("dash")},
        {TEXT("absorb"), TEXT("absorb")}, {TEXT("guardian_break"), TEXT("guardian_break")}
    };
    int32 GeneratedLoaded = 0;
    for (const auto& Cue : GeneratedAudio)
    {
        const TCHAR* Bank = Cue.Key.ToString().StartsWith(TEXT("music_")) ? TEXT("Flight") : TEXT("AudioUI17");
        const FString Path = FString::Printf(TEXT("/Game/%s/%s.%s"), Bank, *Cue.Value, *Cue.Value);
        if (USoundBase* Sound = LoadObject<USoundBase>(nullptr, *Path)) { Sounds.Add(Cue.Key, Sound); ++GeneratedLoaded; }
    }
    UE_LOG(LogTemp, Display, TEXT("PULSE_GENERATED_AUDIO loaded=%d expected=%d"), GeneratedLoaded, GeneratedAudio.Num());
	for (const TCHAR* Cue : {TEXT("liftoff"), TEXT("sail"), TEXT("touchdown"), TEXT("focus"), TEXT("corona"), TEXT("turbine"), TEXT("arc"), TEXT("collapse"), TEXT("rupture")})
	{
		const FString Path = FString::Printf(TEXT("/Game/Motion/%s.%s"), Cue, Cue);
		if (USoundBase* Sound = LoadObject<USoundBase>(nullptr, *Path)) Sounds.Add(FName(Cue), Sound);
	}
	int32 OrbitLoaded = 0;
	for (const TCHAR* Cue : {TEXT("booster"), TEXT("slipstream"), TEXT("brake"), TEXT("lance"),
		TEXT("spall"), TEXT("discharge"), TEXT("aftershock")})
	{
		const FString Path = FString::Printf(TEXT("/Game/Orbit/%s.%s"), Cue, Cue);
		if (USoundBase* Sound = LoadObject<USoundBase>(nullptr, *Path))
		{
			Sounds.Add(FName(Cue), Sound);
			++OrbitLoaded;
		}
	}
	UE_LOG(LogTemp, Display, TEXT("PULSE_ORBIT_AUDIO loaded=%d"), OrbitLoaded);
	int32 Cues=0;
	for (const TCHAR* Name : {TEXT("lance"), TEXT("second"), TEXT("kinetic_fire"), TEXT("spall"),
		TEXT("rupture"), TEXT("booster"), TEXT("slipstream"), TEXT("brake"), TEXT("touchdown"),
		TEXT("dash"), TEXT("focus"), TEXT("discharge"), TEXT("pulse"), TEXT("collapse"),
		TEXT("core"), TEXT("absorb"), TEXT("upgrade"), TEXT("hit"), TEXT("ready")})
	{
		const FName Key(Name);
		const bool Directional=Key==TEXT("kinetic_fire") || Key==TEXT("spall") || Key==TEXT("rupture");
		for (const TCHAR* Side : {TEXT(""),TEXT("_L"),TEXT("_R")})
		{
			if (!Directional && *Side) continue;
			const FString Id=FString(Name)+Side;
			const FString Path=FString::Printf(TEXT("/Game/SkyFX/%s.%s"),*Id,*Id);
			if (USoundBase* Wave=LoadObject<USoundBase>(nullptr,*Path))
			{
				Sounds.Add(FName(*Id),Wave);
				++Cues;
			}
		}
	}
	UE_LOG(LogTemp,Display,TEXT("SKY_FX loaded=%d"),Cues);
	int32 Tracks = 0;
	for (const TCHAR* Track : {TEXT("aphelion"),TEXT("ascendant"),TEXT("singularity")})
	{
		const FString Path=FString::Printf(TEXT("/Game/SkyMusic/%s.%s"),Track,Track);
		if (USoundBase* Wave=LoadObject<USoundBase>(nullptr,*Path))
		{
			Sounds.Add(FName(Track),Wave);
			++Tracks;
		}
	}
	UE_LOG(LogTemp,Display,TEXT("SKY_SCORE loaded=%d"),Tracks);
	Weather = GetWorld()->SpawnActor<AWeatherActor>(FVector::ZeroVector, FRotator::ZeroRotator, Params);
	FString BestText;
	if (FFileHelper::LoadFileToString(BestText, *(FPaths::ProjectSavedDir() + TEXT("pulsebreak_best.txt"))))
	{
		BestScore = FCString::Atoi(*BestText);
	}
	if (bQuick)
	{
		StartRun();
	}
	else
	{
		SetPhase(EPBPhase::Title);
		PlayMusic(TEXT("aphelion"), .56f);
	}
}

void APulsebreakGameMode::CycleMusic()
{
	MusicLevel = (MusicLevel + 2) % 3;
	if (Music) Music->SetVolumeMultiplier(MusicGain());
	if (!bAuto)
		FFileHelper::SaveStringToFile(FString::FromInt(MusicLevel), *(FPaths::ProjectSavedDir() / TEXT("music_level.txt")));
}

float APulsebreakGameMode::MusicGain() const
{
	return MusicBase * (MusicLevel == 0 ? 0.f : MusicLevel == 1 ? .35f : 1.f);
}

void APulsebreakGameMode::PlayMusic(FName Name, float Volume)
{
	if (Music) { Music->FadeOut(.65f, 0.f); Music = nullptr; }
	MusicBase = Volume;
	if (USoundWave* Wave = Cast<USoundWave>(Sounds.FindRef(Name)))
	{
		Wave->bLooping = true;
		Music = UGameplayStatics::CreateSound2D(this, Wave, MusicGain(), 1.f, 0.f, nullptr, false, true);
		if (Music)
		{
			Music->bIsUISound = true;
			Music->FadeIn(.65f,1.f,Name==TEXT("singularity")?22.5f:0.f);
		}
	}
}

void APulsebreakGameMode::SetPhase(EPBPhase NewPhase)
{
	Phase = NewPhase;
	PhaseTime = 0.0f;
	MenuIndex = 0;
	if (AMechPawn* P = Player()) P->OnPhaseChanged(NewPhase);
	UGameplayStatics::SetGamePaused(this, NewPhase == EPBPhase::Upgrade || (NewPhase == EPBPhase::Results));
}

void APulsebreakGameMode::StartRun()
{
	SetPhase(EPBPhase::Playing);
	PlayMusic(TEXT("ascendant"), .51f);
	if (bSky) { EnterSector(0); return; }
	Announce(TEXT("STEAL THE STORM"), TEXT("SKYFORGE DECK 7  ·  SURVIVE, HARVEST, BREAK THE GUARDIAN"), 3.2f, PB::Bone(), 2);
	Sfx(TEXT("ready"), 0.8f);
	SpawnTimer = 2.5f;
	if (AMechPawn* P = Player()) P->DropIn();
}

void APulsebreakGameMode::OnMultiKill(int32 Count)
{
	const int32 Bonus = FMath::RoundToInt(120.0f * Count * ComboMultiplier());
	Score += Bonus;
	Announce(FString::Printf(TEXT("STORM BREAK  x%d"), Count), FString::Printf(TEXT("+%d MULTI-KILL BONUS"), Bonus), 1.6f, PB::Volt(), 2);
	SlowMo(0.35f);
	Sfx(TEXT("pulse_resonance"), 0.5f, 1.3f, 0.2f);
}

void APulsebreakGameMode::ReloadLevel(bool bQuickStart)
{
	UGameplayStatics::SetGamePaused(this, false);
	if (AWorldSettings* WS = GetWorldSettings()) WS->SetTimeDilation(1.0f);
	UGameplayStatics::OpenLevel(this, FName(TEXT("/Game/Arena")), true, bQuickStart ? FString::Printf(TEXT("Quick=1?Seed=%d%s"),Seed,bSky?TEXT("?Sky=1"):TEXT("")) : FString());
}

void APulsebreakGameMode::TogglePause()
{
	if (Phase == EPBPhase::Title)
	{
		if (bHowTo) { bHowTo = false; return; }
		return;
	}
	if (Phase != EPBPhase::Playing || bMatchOver) return;
	bPauseMenu = !bPauseMenu;
	MenuIndex = 0;
	UGameplayStatics::SetGamePaused(this, bPauseMenu);
	Sfx(TEXT("hit"), 0.35f, 1.6f, 0.0f);
}

void APulsebreakGameMode::Back()
{
	TogglePause();
}

void APulsebreakGameMode::MenuMove(int32 Dir)
{
	int32 Count = 0;
	if (Phase == EPBPhase::Title && !bHowTo) Count = 4;
	else if (bPauseMenu) Count = 3;
	else if (Phase == EPBPhase::Upgrade) Count = Offer.Num();
	else if (Phase == EPBPhase::Results && PhaseTime > 1.2f) Count = 2;
	if (Count <= 0) return;
	MenuIndex = (MenuIndex + Dir + Count) % Count;
	Sfx(TEXT("hit"), 0.25f, 1.9f, 0.0f);
}

void APulsebreakGameMode::MenuConfirm()
{
	if (Phase == EPBPhase::Title)
	{
		if (bHowTo) { bHowTo = false; return; }
		if (PhaseTime < 0.4f) return;
		if (MenuIndex < 2) { bSky=MenuIndex==0; Sfx(TEXT("upgrade"), 0.7f); StartRun(); }
		else if (MenuIndex == 2) { bHowTo = true; Sfx(TEXT("hit"), 0.3f, 1.5f, 0.0f); }
		else { FPlatformMisc::RequestExit(false); }
		return;
	}
	if (bPauseMenu)
	{
		if (MenuIndex == 0) TogglePause();
		else if (MenuIndex == 1) ReloadLevel(true);
		else ReloadLevel(false);
		return;
	}
	if (Phase == EPBPhase::Upgrade) { Choose(MenuIndex); return; }
	if (Phase == EPBPhase::Results && PhaseTime > 1.2f)
	{
		ReloadLevel(MenuIndex == 0);
	}
}

void APulsebreakGameMode::Choose(int32 Index)
{
	if (bSky && Phase==EPBPhase::Upgrade && PhaseTime>=.35f && Offer.IsEmpty() && Index==0)
	{
		SetPhase(EPBPhase::Playing);
		EnterSector(Sector.Index+1);
		return;
	}
	if (Phase != EPBPhase::Upgrade || !Offer.IsValidIndex(Index) || PhaseTime < 0.35f) return;
	const FName Id = Offer[Index];
	const int32 NewMark = Marks.FindOrAdd(Id) + 1;
	Marks[Id] = NewMark;
	InstallOrder.AddUnique(Id);
	AMechPawn* P = Player();
	if (P && Id == TEXT("Plating")) { P->MaxHealth += 20.0f; P->Heal(20.0f); }
	if (P && Id == TEXT("Servo") && NewMark >= 2) P->MaxDashCharges = 2;
	const FPBUpgrade* U = PB::FindUpgrade(Id);
	SetPhase(EPBPhase::Playing);
	Sfx(TEXT("weapon_install"), 0.8f);
	if (U)
	{
		static const TCHAR* Roman[] = {TEXT("I"), TEXT("II"), TEXT("III")};
		if (!HasResonance(U->Family) && FamilyMarks(U->Family) >= 4)
		{
			Resonances.Add(U->Family);
			if (P && FCString::Strcmp(U->Family, TEXT("FRAME")) == 0) { P->MaxDashCharges++; P->DashCharges = P->MaxDashCharges; }
			Announce(FString::Printf(TEXT("RESONANCE  ·  %s"), PB::ResonanceName(U->Family)), FString(PB::ResonanceDesc(U->Family)).ToUpper(), 2.6f, PB::FamilyColor(U->Family), 3);
			Sfx(TEXT("pulse_resonance"), 0.8f);
			if (P) SpawnRing(P->GetActorLocation() + FVector(0, 0, 6), PB::FamilyColor(U->Family), 80.0f, 900.0f, 0.8f, 12.0f, 0.2f, 0.03f, 6000.0f);
		}
		else
		{
			Announce(FString::Printf(TEXT("%s  MK %s"), U->Name, Roman[FMath::Clamp(NewMark - 1, 0, 2)]), TEXT("INSTALLED"), 1.8f, PB::FamilyColor(U->Family), 2);
		}
	}
	if (bSky) { EnterSector(Sector.Index+1); return; }
	if (P) SpawnRing(P->GetActorLocation() + FVector(0, 0, 6), PB::Gold(), 60.0f, 520.0f, 0.6f, 10.0f, 0.4f, 0.04f, 3000.0f);
}

void APulsebreakGameMode::OpenCheckpoint()
{
	Offer.Reset();
	TArray<FName> Pool;
	for (const FPBUpgrade& U : PB::Upgrades())
	{
		if (Mark(U.Id) < 3) Pool.Add(U.Id);
	}
	// Prefer one card per family so each draft is a real choice of direction.
	for (const TCHAR* Fam : {TEXT("WEAPON"), TEXT("REACTOR"), TEXT("FRAME")})
	{
		TArray<FName> FamPool;
		for (FName Id : Pool) if (FCString::Strcmp(PB::FindUpgrade(Id)->Family, Fam) == 0) FamPool.Add(Id);
		if (FamPool.Num() > 0) Offer.Add(FamPool[Rng.RandRange(0, FamPool.Num() - 1)]);
	}
	while (Offer.Num() < 3 && Pool.Num() > Offer.Num())
	{
		const FName Id = Pool[Rng.RandRange(0, Pool.Num() - 1)];
		if (!Offer.Contains(Id)) Offer.Add(Id);
	}
	CheckpointIndex++;
	if (Offer.Num() == 0 && !bSky) return;
	SetPhase(EPBPhase::Upgrade);
	MenuIndex = Offer.Num()>1?1:0;
	Sfx(TEXT("upgrade"), 0.8f);
}

void APulsebreakGameMode::Announce(const FString& Text, const FString& Sub, float Duration, const FLinearColor& Color, int32 Priority)
{
	// One centre banner at a time: higher priority interrupts, the rest queue (max 3).
	if (AnnouncementTime > 0.3f && Priority <= BannerPriority)
	{
		if (BannerQueue.Num() < 3)
		{
			FPBBanner B;
			B.Text = Text; B.Sub = Sub; B.Color = Color; B.Duration = Duration; B.Priority = Priority;
			BannerQueue.Add(B);
		}
		return;
	}
	Announcement = Text;
	AnnouncementSub = Sub;
	AnnouncementColor = Color;
	AnnouncementTime = Duration;
	AnnouncementDuration = Duration;
	BannerPriority = Priority;
}

int32 APulsebreakGameMode::FamilyMarks(const TCHAR* Family) const
{
	int32 N = 0;
	for (const TPair<FName, int32>& M : Marks)
	{
		const FPBUpgrade* U = PB::FindUpgrade(M.Key);
		if (U && FCString::Strcmp(U->Family, Family) == 0) N += M.Value;
	}
	return N;
}

void APulsebreakGameMode::AddDamageNumber(AActor* Owner, const FVector& At, float Amount, const FLinearColor& Color, float Size)
{
	// Merge hits on the same target inside a short window into one rising number.
	for (FPBFloater& F : Floaters)
	{
		const bool bSame = Owner ? F.Owner.Get() == Owner
			: (!F.Owner.IsValid() && F.Value > 0.0f && F.Age < 0.6f && FVector::Dist2D(F.World, At) < 500.0f && F.Color.Equals(Color));
		if (bSame && F.Age < 0.6f)
		{
			F.Value += Amount;
			F.Text = FString::FromInt(FMath::RoundToInt(F.Value));
			F.Age = 0.0f;
			F.Size = FMath::Min(1.6f, FMath::Max(F.Size, Size) + 0.04f);
			F.World = At;
			return;
		}
	}
	AddFloater(At, FString::FromInt(FMath::RoundToInt(Amount)), Color, Size);
	Floaters.Last().Owner = Owner;
	Floaters.Last().Value = Amount;
	Floaters.Last().World = At;
}

void APulsebreakGameMode::ShowHint(FName Key, const FString& KeyCap, const FString& Text, float Duration)
{
	// Onboarding prompts stay up until the player performs the action (ClearHint) or time runs out.
	if (HintsShown.Contains(Key)) return;
	HintsShown.Add(Key);
	HintId = Key;
	HintKey = KeyCap;
	Hint = Text;
	HintTime = Duration;
	HintAge = 0.0f;
}

void APulsebreakGameMode::ClearHint(FName Key)
{
	HintsShown.Add(Key);
	if (HintId == Key && HintTime > 0.35f) HintTime = 0.35f;
}

void APulsebreakGameMode::SpawnBolt(const FVector& From, const FVector& To, const FLinearColor& Color, float Width, float Duration)
{
	// Jagged lightning arc built from stretched glow segments.
	const FVector D = To - From;
	const float Len = D.Size();
	if (Len < 1.0f) return;
	const int32 Segs = FMath::Clamp(int32(Len / 140.0f), 2, 7);
	const FVector Side = FVector::CrossProduct(D.GetSafeNormal(), FVector::UpVector).GetSafeNormal();
	FVector P = From;
	for (int32 i = 0; i < Segs; ++i)
	{
		const float K = float(i + 1) / Segs;
		FVector N = From + D * K;
		if (i < Segs - 1) N += Side * FMath::FRandRange(-0.18f, 0.18f) * Len / Segs * 1.6f + FVector(0, 0, FMath::FRandRange(-30.f, 30.f));
		const FVector S = N - P;
		SpawnGlow((P + N) * 0.5f, Color, Width / 100.0f, Width / 160.0f, Duration, 30.0f, 0.0f, FVector(S.Size() / Width, 1.0f, 1.0f), S.Rotation());
		P = N;
	}
}

void APulsebreakGameMode::AddFloater(const FVector& At, const FString& Text, const FLinearColor& Color, float Size)
{
	if (Floaters.Num() > 40) Floaters.RemoveAt(0);
	FPBFloater F;
	F.World = At + FVector(FMath::FRandRange(-30.f, 30.f), FMath::FRandRange(-30.f, 30.f), 0);
	// Stack new text above any fresh text at the same spot instead of on top of it.
	for (int32 Pass = 0; Pass < 4; ++Pass)
	{
		bool bClash = false;
		for (const FPBFloater& O : Floaters)
		{
			if (O.Age < 0.5f && FVector::Dist2D(O.World, F.World) < 160.0f && FMath::Abs(O.World.Z - F.World.Z) < 90.0f) { bClash = true; break; }
		}
		if (!bClash) break;
		F.World.Z += 95.0f;
	}
	F.Text = Text;
	F.Color = Color;
	F.Size = Size;
	Floaters.Add(F);
}

void APulsebreakGameMode::SfxAt(FVector Position,FName Name,float Volume,float Pitch,float MinGap)
{
	if (const AMechPawn* P=Player())
	{
		const FVector Delta=Position-P->GetActorLocation();
		const double Right=Delta | P->GetViewRotation().RotateVector(FVector::RightVector);
		const double Side=(P->bHeroCam || P->bPilot)?Right:-Delta.X;
		if (FMath::Abs(Side)>260.)
		{
			const FName Pan(*(Name.ToString()+(Side>0?TEXT("_R"):TEXT("_L"))));
			if (Sounds.Contains(Pan)) Name=Pan;
		}
		Volume*=FMath::GetMappedRangeValueClamped(FVector2D(420,2550),FVector2D(1,.42),Delta.Size());
	}
	Sfx(Name,Volume,Pitch,MinGap);
}

void APulsebreakGameMode::Sfx(FName Name, float Volume, float Pitch, float MinGap)
{
	if (Name==TEXT("pulse_resonance")) Name=TEXT("pulse");
	if (Name==TEXT("weapon_install")) Name=TEXT("ready");
	if (Name==TEXT("armor_impact")) Name=TEXT("spall");
	if (Name==TEXT("boss")) { Name=TEXT("discharge"); Volume*=.6f; }
	if (Name==TEXT("warning")) { Name=TEXT("ready"); Volume*=.65f; }
	if (Name==TEXT("upgrade")) Volume*=.77f;
	USoundBase* S = Sounds.FindRef(Name);
	if (!S) return;
	const double Now = FPlatformTime::Seconds();
	if (double* Last = LastSfx.Find(Name))
	{
		if (Now - *Last < MinGap) return;
		if (Now - *Last < .24 && (Name == TEXT("hit") || Name == TEXT("lance") || Name == TEXT("spall"))) Volume *= .66f;
	}
	LastSfx.Add(Name, Now);
	if (Name==TEXT("lance") && (++Barrel%3)==0 && Sounds.Contains(TEXT("second")))
		S=Sounds.FindRef(TEXT("second"));
	UGameplayStatics::PlaySound2D(this, S, Volume, Pitch);
}

APulseProjectile* APulsebreakGameMode::GetPooledShot(TArray<TObjectPtr<APulseProjectile>>& Pool)
{
	for (APulseProjectile* Shot : Pool)
	{
		if (Shot && !Shot->bActive) return Shot;
	}
	return nullptr;
}

AOneShotFX* APulsebreakGameMode::GetPooledFX()
{
	for (AOneShotFX* FX : FXPool)
	{
		if (FX && !FX->bActive) return FX;
	}
	// Steal the oldest-looking one (highest age ratio) so big moments never drop.
	AOneShotFX* Best = nullptr;
	float BestP = -1.0f;
	for (AOneShotFX* FX : FXPool)
	{
		const float P = FX->Age / FMath::Max(FX->Duration, 0.01f);
		if (P > BestP) { BestP = P; Best = FX; }
	}
	return Best;
}

void APulsebreakGameMode::FirePlayerShot(const FVector& Origin, const FVector& Dir, float Damage, float Size, float Speed)
{
	if (APulseProjectile* Shot = GetPooledShot(PlayerShots))
	{
		const AMechPawn* P=Player();
		Shot->Launch(Origin, Dir, Speed, Damage, false, Size, P && P->bPilot ? .43f : 1.f);
		Shot->Pierce = Mark(TEXT("Pierce"));
	}
}

void APulsebreakGameMode::FireEnemyShot(const FVector& Origin, const FVector& Dir, float Speed, float Size)
{
	EnemyShotsFired++;
	if (APulseProjectile* Shot = GetPooledShot(EnemyShots))
	{
		FVector Flat = Dir;
		Flat.Z = 0.0f;
		Shot->Launch(FVector(Origin.X, Origin.Y, 120.0f), Flat, Speed, 9.0f, true, Size);
		SpawnGlow(FVector(Origin.X, Origin.Y, 120.0f), FLinearColor(1.0f, 0.35f, 0.05f), 0.3f, 1.1f, 0.14f, 14.0f, 1500.0f);
	}
}

void APulsebreakGameMode::SpawnGlow(const FVector& At, const FLinearColor& Color, float StartScale, float EndScale, float Duration, float Intensity, float Light, const FVector& Stretch, const FRotator& Rot, const FVector& Drift)
{
	if (AOneShotFX* FX = GetPooledFX())
	{
		FX->PlayGlow(At, Color, StartScale, EndScale, Duration, Intensity, Light, Stretch, Rot);
		FX->Drift = Drift;
	}
}

void APulsebreakGameMode::SpawnRing(const FVector& At, const FLinearColor& Color, float StartRadius, float EndRadius, float Duration, float Intensity, float Fill, float Width, float Light, bool bHold)
{
	if (AOneShotFX* FX = GetPooledFX())
	{
		// Ring material radius is 0.46 of the 100 cm plane: scale = radius / 46.
		FX->PlayRing(At, Color, StartRadius / 46.0f, EndRadius / 46.0f, Duration, Intensity, Fill, Width, Light, bHold);
	}
}

void APulsebreakGameMode::SpawnBurst(const FVector& At, float Scale, const FLinearColor& Color)
{
	const bool Cold = Color.B > Color.R;
	const bool Finale = Scale >= 3.f;
	const float Radius = FMath::Sqrt(Scale);
	const FVector Center = At + FVector(0,0,Finale ? 343 : 46);
	const FLinearColor Hot = Cold ? FLinearColor(.36f,.79f,1.f) : FLinearColor(1.f,.41f,.068f);
	const FVector Flash = Center + FVector(0,-52,95)*Radius;
	SpawnGlow(Flash,Hot,1.38f*Scale,.4f*Scale,.18f,5.f,5200.f*Scale);
	SpawnGlow(Flash,Hot,.81f*Scale,1.22f*Scale,.166f,4.f,0,FVector(6,.11,.13));
	// Carry the pressure front across the deck and let the light outlive the flash.
	const FVector Deck(At.X,At.Y,9);
	SpawnRing(Deck, Color,57*Scale,315*Scale,.51f,2.1f,.085f,.006f,0);
	SpawnGlow(Deck+FVector(0,0,155),Hot,.22f,.04f,.58f,.5f,28500.f*Scale);
	for (int i=0; i<(Finale ? 20 : 9); ++i)
	{
		const FVector D = FRotator(0,i*137.51f,0).Vector();
		const FVector V = D * FMath::FRandRange(390.f,920.f)*Radius;
		SpawnGlow(Deck+D*74.f*Radius,Hot,.27f*Radius,.01f,.51f,3.f,0,
			FVector(6,.6,.13),D.Rotation(),V);
	}
	const int Count = Finale ? 12 : 6;
	for (int i=0; i<Count && MatCinder; ++i)
	{
		const FVector D = FRotator(0, i*137.51f, 0).Vector();
		const FVector Start = Center + D*(i ? 52.f*Scale : 0.f) + FVector(0,-35,48+20*(i%3))*Radius;
		const FVector Drift = D*FMath::FRandRange(105.f,230.f)*Radius + FVector(0,0,FMath::FRandRange(84.f,215.f));
		if (AOneShotFX* FX = GetPooledFX())
			FX->Cloud(MatCinder, Start, Drift, (i ? FMath::FRandRange(2.1f,3.4f) : 4.25f)*Scale*(Finale ? .66f : 1.f),
				FMath::FRandRange(.59f,.94f)*(Finale ? 1.23f : 1.f), Cold);
	}
	const int Sparks = Finale ? 44 : FMath::RoundToInt(16*Radius);
	for (int i=0; i<Sparks; ++i)
	{
		const FVector D = FRotator(FMath::FRandRange(-24.f,64.f), i*137.51f, 0).Vector();
		const FVector V = D*FMath::FRandRange(480.f,1650.f)*Radius;
		if (AOneShotFX* FX = GetPooledFX())
		{
			FX->PlayGlow(Center + D*56*Scale, Hot, .15f*Radius, .022f, FMath::FRandRange(.42f,.92f),
				10.f,0,FVector(i%3==0?8:3,.48,.48),D.Rotation());
			FX->bBallistic = true;
			FX->Drift = V;
		}
	}
}

void APulsebreakGameMode::SpawnShockwave(const FVector& Origin, float MaxRadius, float Speed, float Damage)
{
	FPBShockwave W;
	W.Origin = FVector(Origin.X, Origin.Y, 0.0f);
	W.MaxRadius = MaxRadius;
	W.Speed = Speed;
	W.Damage = Damage;
	Shockwaves.Add(W);
	SpawnRing(FVector(Origin.X, Origin.Y, 10.0f), FLinearColor(1.0f, 0.25f, 0.04f), 30.0f, MaxRadius, MaxRadius / Speed, 16.0f, 0.0f, 0.018f, 4000.0f);
	Shake(0.25f);
	Sfx(TEXT("armor_impact"), 0.6f, 0.7f);
}

void APulsebreakGameMode::QueueSpawn(FName Kind, const FVector& Pos, float Delay, bool bElite)
{
	FPBPendingSpawn S;
	S.Kind = Kind;
	S.Pos = Pos;
	S.Delay = Delay;
	S.bElite = bElite;
	Pending.Add(S);
	const float R = Kind == TEXT("boss") ? 420.0f : (Kind == TEXT("bruiser") ? 220.0f : 150.0f);
	const FLinearColor C = bElite ? PB::Gold() : PB::RoleColor(Kind);
	// Crisp landing ring + a closing ring that reads as a countdown.
	const bool bSmall = Kind == TEXT("mite");
	SpawnRing(FVector(Pos.X, Pos.Y, 9.0f), C, R, R, Delay, bSmall ? 3.0f : 7.0f, 0.0f, 0.022f, 0.0f, true);
	if (AOneShotFX* FX = bSmall ? nullptr : GetPooledFX())
	{
		FX->PlayRing(FVector(Pos.X, Pos.Y, 10.0f), C, R * 2.6f / 46.0f, R / 46.0f, Delay, 5.0f, 0.0f, 0.012f, 0.0f, false);
		FX->bLinear = true;
	}
	SpawnGlow(Pos + FVector(0, 0, 600.0f), C, 0.2f, 0.16f, Delay, 6.0f, 0.0f, FVector(0.5f, 0.5f, 14.0f));
}

AEnemyActor* APulsebreakGameMode::SpawnEnemyNow(FName Kind, const FVector& Pos, bool bElite, bool bDrop)
{
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AEnemyActor* Enemy = GetWorld()->SpawnActor<AEnemyActor>(Pos, FRotator::ZeroRotator, Params);
	if (Enemy)
	{
		Enemy->Init(Kind, Pos, bElite, bDrop);
		if (Kind == TEXT("boss"))
		{
			Boss=Enemy;
			PlayMusic(TEXT("singularity"), .53f);
		}
	}
	return Enemy;
}

int32 APulsebreakGameMode::AliveEnemies() const
{
	int32 Count = 0;
	for (TActorIterator<AEnemyActor> It(GetWorld()); It; ++It)
	{
		if (It->IsAlive()) ++Count;
	}
	return Count + Pending.Num();
}

FVector APulsebreakGameMode::PickSpawnPoint(float MinDist, float MaxDist)
{
	const AMechPawn* P = Player();
	const FVector Center = P ? P->GetActorLocation() : FVector::ZeroVector;
	FVector Best(0, 1200, 0);
	for (int32 Try = 0; Try < 24; ++Try)
	{
		const float A = Rng.FRandRange(0.0f, 2.0f * PI);
		const float D = Rng.FRandRange(MinDist, MaxDist);
		const FVector C(Center.X + FMath::Cos(A) * D, Center.Y + FMath::Sin(A) * D, 0.0f);
		FVector Clear = C;
		if (FMath::Abs(C.X) < 1950.0f && FMath::Abs(C.Y) < 1950.0f && !PB::ResolveObstacles(Clear, 260.0f))
		{
			return C;
		}
		Best = FVector(FMath::Clamp(C.X, -1950.0f, 1950.0f), FMath::Clamp(C.Y, -1950.0f, 1950.0f), 0.0f);
	}
	return Best;
}

void APulsebreakGameMode::SpawnGroup(const TArray<FName>& Kinds, float Spread, float Delay)
{
	const FVector C = PickSpawnPoint(750.0f, 1200.0f);
	for (int32 i = 0; i < Kinds.Num(); ++i)
	{
		const float A = (float(i) / FMath::Max(1, Kinds.Num())) * 2.0f * PI + Rng.FRandRange(0.f, 0.6f);
		FVector Pos = C + FVector(FMath::Cos(A), FMath::Sin(A), 0) * (Kinds.Num() > 1 ? Spread : 0.0f);
		Pos.X = FMath::Clamp(Pos.X, -2000.0f, 2000.0f);
		Pos.Y = FMath::Clamp(Pos.Y, -2000.0f, 2000.0f);
		const bool bElite = Threat >= 4 && Kinds[i] != TEXT("mite") && Rng.FRand() < 0.18f;
		QueueSpawn(Kinds[i], Pos, Delay + i * 0.12f, bElite);
	}
	Sfx(TEXT("warning"), 0.35f, 1.0f, 0.5f);
}

void APulsebreakGameMode::DirectorTick(float Dt)
{
	Threat = FMath::Clamp(1 + int32(Elapsed / 60.0f), 1, 6);

	// Scripted beats: each teaches or escalates one thing.
	struct FBeat { float T; int32 Id; };
	static const FBeat Beats[] = {{3.0f, 0}, {14.0f, 1}, {40.0f, 2}, {75.0f, 3}, {125.0f, 4}, {195.0f, 5}, {250.0f, 6}};
	for (const FBeat& B : Beats)
	{
		if (Elapsed < B.T || BeatsFired.Contains(B.Id)) continue;
		BeatsFired.Add(B.Id);
		switch (B.Id)
		{
		case 0: SpawnGroup({TEXT("gunner"), TEXT("gunner")}, 260.0f, 1.0f); break;
		case 1: SpawnGroup({TEXT("mite"), TEXT("mite"), TEXT("mite"), TEXT("gunner")}, 240.0f, 1.0f); break;
		case 2: SpawnGroup({TEXT("charger"), TEXT("charger")}, 300.0f, 1.0f);
			Announce(TEXT("CHARGERS"), TEXT("WATCH THE RED LANE  ·  SIDESTEP, THEN PUNISH"), 2.4f, PB::Signal(), 3); break;
		case 3: SpawnGroup({TEXT("splitter"), TEXT("gunner"), TEXT("gunner")}, 280.0f, 1.0f); break;
		case 4: SpawnGroup({TEXT("bruiser")}, 0.0f, 1.2f);
			Announce(TEXT("BRUISER"), TEXT("ARMORED FRONT  ·  FLANK IT OR PULSE TO BREAK THE PLATE"), 2.6f, PB::Signal(), 3); break;
		case 5: SpawnGroup({TEXT("mite"), TEXT("mite"), TEXT("mite"), TEXT("mite"), TEXT("mite"), TEXT("mite"), TEXT("splitter")}, 300.0f, 1.0f);
			Announce(TEXT("SWARM"), TEXT("PULSE CLEARS CROWDS"), 2.0f, PB::Signal(), 3); break;
		case 6: SpawnGroup({TEXT("bruiser"), TEXT("charger"), TEXT("charger"), TEXT("gunner")}, 340.0f, 1.0f); break;
		}
	}

	if (!bBossSpawned && Elapsed >= BossTime)
	{
		bBossSpawned = true;
		QueueSpawn(TEXT("boss"), FVector(0, 900.0f, 0), 2.2f);
		Announce(TEXT("REACTOR GUARDIAN"), TEXT("THE STORM'S HEART  ·  BREAK IT TO CLEAR THE SECTOR"), 3.5f, PB::Red(), 5);
		Sfx(TEXT("boss"), 0.9f);
		Shake(0.4f);
	}

	// Wave sweep: clearing the deck pays out and buys a breath.
	{
		const int32 Alive = AliveEnemies();
		if (Alive > 0) { bWaveLive = true; WaveCalm = 0.0f; }
		else if (bWaveLive && !bBossSpawned && Elapsed > 6.0f)
		{
			WaveCalm += Dt;
			if (WaveCalm > 0.25f)
			{
				bWaveLive = false;
				const int32 Bonus = 200 * Threat;
				Score += Bonus;
				if (AMechPawn* P = Player()) { P->Heal(5.0f); SpawnRing(P->GetActorLocation() + FVector(0, 0, 6), PB::FXStorm(), 60.0f, 700.0f, 0.6f, 8.0f, 0.2f, 0.03f, 3000.0f); }
				Announce(TEXT("DECK SWEPT"), FString::Printf(TEXT("+%d  ·  HULL +5"), Bonus), 1.6f, PB::Storm(), 2);
				Sfx(TEXT("upgrade"), 0.45f, 1.2f, 0.3f);
				SpawnTimer = FMath::Min(SpawnTimer, 1.4f);
			}
		}
	}
	SpawnTimer -= Dt;
	const float Ramp = FMath::Clamp(Elapsed / BossTime, 0.0f, 1.0f);
	const int32 Cap = bBossSpawned ? 6 : FMath::RoundToInt(FMath::Lerp(7.0f, 20.0f, Ramp));
	if (SpawnTimer > 0.0f || AliveEnemies() >= Cap) return;
	SpawnTimer = (bBossSpawned ? 5.0f : FMath::Lerp(3.2f, 1.5f, Ramp)) * Rng.FRandRange(0.85f, 1.2f);
	if (bBossSpawned)
	{
		SpawnGroup({TEXT("mite"), TEXT("mite")}, 200.0f, 1.0f);
		return;
	}
	TArray<TArray<FName>> Groups = {{TEXT("gunner")}, {TEXT("gunner"), TEXT("mite"), TEXT("mite")}};
	if (Threat >= 2) { Groups.Add({TEXT("charger")}); Groups.Add({TEXT("gunner"), TEXT("charger")}); }
	if (Threat >= 2) Groups.Add({TEXT("splitter")});
	if (Threat >= 3) { Groups.Add({TEXT("bruiser")}); Groups.Add({TEXT("gunner"), TEXT("gunner"), TEXT("gunner")}); }
	if (Threat >= 4) { Groups.Add({TEXT("charger"), TEXT("charger"), TEXT("mite"), TEXT("mite")}); Groups.Add({TEXT("bruiser"), TEXT("gunner")}); }
	SpawnGroup(Groups[Rng.RandRange(0, Groups.Num() - 1)], 260.0f, 1.0f);
	// Late game: pincer waves arrive from two sides at once.
	if (Threat >= 4 && Rng.FRand() < 0.4f)
	{
		SpawnGroup(Groups[Rng.RandRange(0, Groups.Num() - 1)], 260.0f, 1.4f);
		Announce(TEXT("PINCER"), TEXT("TWO FRONTS"), 1.2f, PB::Amber(), 1);
	}
}

// Test the whole segment, including the space between the visor and barrel.
// Clip to deck-cover height before testing the footprint of each pillar.
bool APulsebreakGameMode::ShotBlocked(const FVector& Start,const FVector& End,float Radius) const
{
	if (FMath::Min(Start.Z,End.Z)>260. && Radius<54) return false;
	FVector A=Start,B=End;
	if (FMath::Min(A.Z,B.Z)<=260.)
	{
		if (A.Z>260.) A=FMath::Lerp(A,B,(260.-A.Z)/(B.Z-A.Z));
		if (B.Z>260.) B=FMath::Lerp(B,A,(260.-B.Z)/(A.Z-B.Z));
		A.Z=B.Z=0;
		for (const PB::FObstacle& O : PB::Obstacles())
		{
			const FVector Center(O.X,O.Y,0);
			const FVector Half(O.HalfX,O.HalfY,1);
			if (O.bRound ? FMath::PointDistToSegmentSquared(Center,A,B)<O.HalfX*O.HalfX
				: FMath::LineBoxIntersection(FBox(Center-Half,Center+Half),A,B,B-A)) return true;
		}
	}
	if (!bSky || bBossSpawned || bExitOpen) return false;
	for (int I=0; I<Sector.Gates.Num(); ++I)
	{
		const float D=Sector.Gap(I,SectorTime)+280;
		const FVector Extent=FVector(280,28,103)+Radius;
		for (int Sign:{-1,1})
		{
			const FVector Center=Sector.Gates[I]+FVector(Sign*D,0,103);
			if (FMath::LineBoxIntersection(FBox(Center-Extent,Center+Extent),Start,End,End-Start)) return true;
		}
	}
	return false;
}

void APulsebreakGameMode::PlayerShotsTick()
{
	auto Blocked=[this](const APulseProjectile* Shot)
	{
		return ShotBlocked(Shot->PreviousPosition,Shot->GetActorLocation(),Shot->Radius);
	};
	for (APulseProjectile* Shot : EnemyShots)
	{
		if (Shot && Shot->bActive && Blocked(Shot))
		{
			SpawnGlow(Shot->GetActorLocation(), FLinearColor(1.0f, 0.4f, 0.1f), 0.3f, 1.0f, 0.15f, 14.0f, 1200.0f);
			Shot->Deactivate();
		}
	}
	for (APulseProjectile* Shot : PlayerShots)
	{
		if (!Shot || !Shot->bActive) continue;
		const FVector P = Shot->GetActorLocation();
		if (Blocked(Shot))
		{
			SpawnGlow(P, FLinearColor(0.5f, 0.8f, 1.0f), 0.2f, 0.6f, 0.1f, 12.0f, 0.0f);
			Shot->Deactivate();
			continue;
		}
		for (TActorIterator<AEnemyActor> It(GetWorld()); It; ++It)
		{
			AEnemyActor* Enemy = *It;
			if (!Enemy->IsAlive() || Enemy->bDropping) continue;
			const FVector E = Enemy->GetActorLocation();
			const float R = Enemy->ContactRadius + Shot->Radius;
			// Check the swept shot against the hull, including its height. A diving
			// shot must reach the target before we show contact and apply damage.
			const float HalfHeight = Enemy->Kind == TEXT("boss") ? 410.f : 125.f;
			const FVector Hull = E + FVector(0,0,HalfHeight);
			const FVector Hit = FMath::ClosestPointOnSegment(Hull, Shot->PreviousPosition, P);
			if (FVector::DistSquared2D(Hit, E) < R * R && FMath::Abs(Hit.Z-Hull.Z) < HalfHeight+Shot->Radius)
			{
				if (Shot->HitActors.Contains(TWeakObjectPtr<AActor>(Enemy))) continue;
				Enemy->Damage(Shot->Damage, Shot->Velocity.GetSafeNormal2D(), false);
				const FVector Back = -Shot->Velocity.GetSafeNormal();
				const FVector Strike = Hit + Back*36;
				const AMechPawn* Pilot=Player();
				const float Flash=Pilot && Pilot->bPilot ? .32f : 1.f;
				SpawnGlow(Strike, PB::FXStorm(), .64f*Flash, 1.25f*Flash, .14f, 22.f*Flash, 7200.f*Flash);
				for (int i=0; i<5; ++i)
				{
					const FVector V = (Back*.65f + FMath::VRand() + FVector::UpVector*.5f)*820.f;
					SpawnGlow(Strike, PB::FXStorm(), .19f*Flash, .01f, .23f, 32.f, 0,
						FVector(5,.62,.62), V.Rotation(), V);
				}
				Shot->HitActors.Add(TWeakObjectPtr<AActor>(Enemy));
				if (Shot->Pierce > 0) { Shot->Pierce--; continue; }
				Shot->Deactivate();
				break;
			}
		}
	}
}

void APulsebreakGameMode::ShockwavesTick(float Dt)
{
	AMechPawn* P = Player();
	for (int32 i = Shockwaves.Num() - 1; i >= 0; --i)
	{
		FPBShockwave& W = Shockwaves[i];
		W.Radius += W.Speed * Dt;
		if (P && !P->bDead && !W.bHitPlayer)
		{
			const float D = FVector::Dist2D(P->GetActorLocation(), W.Origin);
			if (FMath::Abs(D - W.Radius) < 70.0f)
			{
				if (P->Altitude() > 70.0f)
				{
					if (!HintsShown.Contains(TEXT("jumpok")))
					{
						HintsShown.Add(TEXT("jumpok"));
						AddFloater(P->GetActorLocation() + FVector(0, 0, 260), TEXT("SHOCKWAVE DODGED"), PB::Storm(), 1.1f);
					}
				}
				else
				{
					W.bHitPlayer = true;
					P->TakePulseDamage(W.Damage, (P->GetActorLocation() - W.Origin).GetSafeNormal2D());
				}
			}
		}
		if (W.Radius >= W.MaxRadius) Shockwaves.RemoveAt(i);
	}
}

void APulsebreakGameMode::OnHarvest(const FVector& At, float Charge)
{
	if (const int32 Ric = Mark(TEXT("Ricochet")))
	{
		// Fire the stolen shot back at the nearest machine as a heavy storm bolt.
		AEnemyActor* Best = nullptr;
		float BestD = 2200.0f;
		for (TActorIterator<AEnemyActor> It(GetWorld()); It; ++It)
		{
			const float D = FVector::Dist2D(At, It->GetActorLocation());
			if (It->IsAlive() && D < BestD) { BestD = D; Best = *It; }
		}
		if (Best)
		{
			const FVector Dir = (Best->GetActorLocation() + FVector(0, 0, 110) - At).GetSafeNormal();
			FirePlayerShot(At, Dir, 14.0f + 10.0f * Ric, 1.8f);
			SpawnGlow(At, FLinearColor(1.0f, 0.5f, 0.1f), 0.3f, 1.0f, 0.12f, 16.0f, 1500.0f);
		}
	}
	Harvested++;
	Combo++;
	MaxCombo = FMath::Max(MaxCombo, Combo);
	ComboTimer = ComboWindow;
	AddDamageNumber(nullptr, At + FVector(0, 0, 60), Charge, PB::Storm(), 0.9f);
	for (FPBFloater& F : Floaters)
	{
		if (!F.Owner.IsValid() && F.Value > 0.0f && F.Color.Equals(PB::Storm())) F.Text = FString::Printf(TEXT("+%d CHARGE"), FMath::RoundToInt(F.Value));
	}
	// The stolen shot turns cold: amber flash, then a storm streak into the Courier.
	SpawnGlow(At, PB::FXAmber(), 0.16f, 0.45f, 0.1f, 6.0f, 0.0f);
	SpawnGlow(At, PB::FXStorm(), 0.3f, 0.85f, 0.2f, 8.0f, 420.0f);
	if (AMechPawn* P = Player())
	{
		SpawnBolt(At, P->GetActorLocation() + FVector(0, 0, 130), PB::FXStorm(), 10.0f, 0.14f);
	}
	ClearHint(TEXT("harvest"));
	Sfx(TEXT("absorb"), 0.55f, FMath::FRandRange(0.95f, 1.15f), 0.03f);
}

void APulsebreakGameMode::OnEnemyKilled(AEnemyActor* Enemy)
{
	static const TMap<FName, int32> Scores = {
		{TEXT("gunner"), 100}, {TEXT("charger"), 140}, {TEXT("bruiser"), 300},
		{TEXT("splitter"), 160}, {TEXT("mite"), 40}, {TEXT("boss"), 5000},
	};
	Kills++;
	Combo++;
	MaxCombo = FMath::Max(MaxCombo, Combo);
	ComboTimer = ComboWindow;
	const bool bStorm = Enemy->bLastHitPulse;
	if (bStorm) PulseKills++;
	const int32 Gain = FMath::RoundToInt(Scores.FindRef(Enemy->Kind) * (Enemy->bElite ? 2.0f : 1.0f) * (bStorm ? 1.5f : 1.0f) * ComboMultiplier());
	Score += Gain;
	const FVector At = Enemy->GetActorLocation() + FVector(0, 0, 120.0f);
	const bool bBig = Enemy->Kind == TEXT("bruiser") || Enemy->Kind == TEXT("boss") || Enemy->bElite;
	if (bBig || Floaters.Num() < 6) AddFloater(At + FVector(0, 0, 80), (bStorm && bBig) ? FString::Printf(TEXT("+%d STORM"), Gain) : FString::Printf(TEXT("+%d"), Gain), PB::Gold(), bBig ? 1.15f : 0.75f);
	SpawnBurst(At, Enemy->Kind == TEXT("boss") ? 4.0f : (bBig ? 1.8f : (Enemy->Kind == TEXT("mite") ? 0.7f : 1.1f)), bStorm ? PB::FXStorm() : FLinearColor(1.0f, 0.42f, 0.08f));
	Shake(bBig ? 0.35f : 0.12f);
	HitStop(bBig ? 0.09f : 0.035f);
	if (Enemy->Kind != TEXT("boss"))
	{
		SfxAt(At,TEXT("rupture"),bBig ? .62f : .46f, FMath::FRandRange(.87f,1.14f),.065f);
		Sfx(TEXT("machine_break"),bBig ? .13f : .065f,FMath::FRandRange(.82f,1.04f),.15f);
	}

	if (AMechPawn* P = Player())
	{
		if (bBig && FVector::Dist2D(At,P->GetActorLocation()) < 1350.f)
		{
			// Cosmetic recoil only. The destruction wave never deals damage.
			const FVector Away = P->GetActorRotation().UnrotateVector((P->GetActorLocation()-At).GetSafeNormal2D());
			P->Motion.HitDir = FVector2D(Away.X,Away.Y);
			P->Motion.Hit = 1.f;
		}
		if (Mark(TEXT("Life")) > 0) P->Heal(2.0f * Mark(TEXT("Life")));
		P->PulseCharge = FMath::Min(100.0f, P->PulseCharge + 1.5f);
	}
	if (Mark(TEXT("Chain")) > 0)
	{
		PendingChain.Add(TPair<FVector, float>(Enemy->GetActorLocation(), 14.0f + 10.0f * Mark(TEXT("Chain"))));
	}
	if (Enemy->Kind == TEXT("splitter"))
	{
		for (int32 i = 0; i < 3; ++i)
		{
			const float A = i * 2.0f * PI / 3.0f;
			SpawnEnemyNow(TEXT("mite"), Enemy->GetActorLocation() + FVector(FMath::Cos(A), FMath::Sin(A), 0) * 140.0f, false, false);
		}
	}
	// Weapon rank from kills.
	static const int32 RankKills[] = {0, 12, 30, 60, 100};
	int32 NewRank = 1;
	for (int32 r = 0; r < 5; ++r) if (Kills >= RankKills[r]) NewRank = r + 1;
	if (NewRank > WeaponRank)
	{
		WeaponRank = NewRank;
		static const TCHAR* Roman[] = {TEXT("I"), TEXT("II"), TEXT("III"), TEXT("IV"), TEXT("V")};
		Announce(FString::Printf(TEXT("CARBINE RANK %s"), Roman[WeaponRank - 1]), TEXT("FIRE RATE AND DAMAGE UP"), 1.6f, PB::Ice(), 1);
		Sfx(TEXT("weapon_install"), 0.6f);
	}
	if (Enemy->Kind == TEXT("boss"))
	{
		Sfx(TEXT("collapse"), .73f);
		Sfx(TEXT("aftershock"), .19f);
		SlowMo(1.6f);
		if (bSky) { PlayMusic(TEXT("aphelion"), .38f); BossClear=0.f; HintTime=0; if (Player()) Player()->InvulnTime=3; } else EndMatch(true);
	}
}

void APulsebreakGameMode::OnPlayerHit(float Amount)
{
	DamageTaken += Amount;
	DamageFlash = 1.0f;
	Combo = Combo / 2;
	Shake(0.35f);
	HitStop(0.05f);
	Sfx(TEXT("armor_impact"), 0.8f);
}

void APulsebreakGameMode::EndMatch(bool bWin)
{
	if (bMatchOver) return;
	bMatchOver = true;
	HintTime = 0.f;
	bVictory = bWin;
	EndTime = Elapsed;
	if (!bAuto && Score > BestScore) { BestScore = Score; bNewBest = true; SaveBest(); }
	BannerQueue.Reset();
	Announce(bWin ? TEXT("SECTOR CLEARED") : TEXT("COURIER DOWN"), bWin ? TEXT("THE GUARDIAN IS BROKEN") : TEXT("HULL INTEGRITY LOST"), 2.4f, bWin ? PB::Gold() : PB::Red(), 9);
	if (!bWin) Sfx(TEXT("defeat"), .83f);
	SlowMo(1.4f);
	if (bWin) PlayMusic(TEXT("aphelion"), .34f);
	MusicBase = bWin ? .34f : .22f;
	if (Music) Music->SetVolumeMultiplier(MusicGain());
}

void APulsebreakGameMode::SaveBest()
{
	if (bAuto) return;
	FFileHelper::SaveStringToFile(FString::FromInt(BestScore), *(FPaths::ProjectSavedDir() + TEXT("pulsebreak_best.txt")));
}

void APulsebreakGameMode::DebugSkipTo(float T)
{
	Elapsed = T;
	for (int32 i = 0; i < CheckpointTimes.Num(); ++i)
	{
		if (CheckpointTimes[i] < T - 2.0f) CheckpointIndex = FMath::Max(CheckpointIndex, i + 1);
	}
}

void APulsebreakGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const float RealDt = FMath::Min(float(FApp::GetDeltaTime()), 0.1f);
	PhaseTime += RealDt;
	if (bSkyPilot) SkyPilotTick(RealDt);
	else if (bSkyReview) SkyReviewTick(RealDt);
	else if (bMotionReview) MotionReviewTick(RealDt);
	else if (bAuto) AutoTick(RealDt);

	// Leave room for thrust and the Guardian warning. Keep the user's gain
	// independent so an off or low setting survives the transition to results.
	if (Music && Phase != EPBPhase::Title)
	{
		float Target = .51f;
		if (bMatchOver) Target = bVictory ? .44f : .22f;
		else if (Phase==EPBPhase::Upgrade || BossClear>=0) Target=.45f;
		else if (Boss.IsValid() && Boss->bBeam) Target = .51f;
		else if (Boss.IsValid()) Target = .58f;
		else if (const AMechPawn* Pilot = Player(); Pilot && Pilot->InFlight()) Target = .45f;
		if (MusicBase != Target)
		{
			MusicBase = FMath::FInterpTo(MusicBase, Target, RealDt, Target < MusicBase ? 9.f : 2.f);
			if (FMath::IsNearlyEqual(MusicBase, Target, .001f)) MusicBase = Target;
			Music->SetVolumeMultiplier(MusicGain());
		}
	}

	// Time control: hit-stop beats slow-mo; both run on real time.
	if (AWorldSettings* WS = GetWorldSettings())
	{
		float Dil = 1.0f;
		if (HitStopTime > 0.0f) { HitStopTime -= RealDt; Dil = 0.05f; }
		else if (SlowMoTime > 0.0f) { SlowMoTime -= RealDt; Dil = 0.3f; }
		WS->SetTimeDilation(Dil);
	}
	Trauma = FMath::Max(0.0f, Trauma - RealDt * 1.6f);
	DamageFlash = FMath::Max(0.0f, DamageFlash - RealDt * 2.2f);
	PulseFlash = FMath::Max(0.0f, PulseFlash - RealDt * 3.0f);
	IceFlash = FMath::Max(0.0f, IceFlash - RealDt * 2.5f);
	if (Boss.IsValid()) BossGhost = FMath::Max(Boss->HealthFrac(), BossGhost - RealDt * 0.12f); else BossGhost = 1.0f;
	if (AnnouncementTime > 0.0f) AnnouncementTime -= RealDt;
	if (AnnouncementTime <= 0.0f && BannerQueue.Num() > 0)
	{
		const FPBBanner B = BannerQueue[0];
		BannerQueue.RemoveAt(0);
		BannerPriority = 0;
		Announce(B.Text, B.Sub, B.Duration, B.Color, B.Priority);
	}
	if (HintTime > 0.0f && !UGameplayStatics::IsGamePaused(this)) { HintTime -= RealDt; HintAge += RealDt; }
	LightningFlash = Weather ? Weather->Flash : 0.0f;
	for (int32 i = Floaters.Num() - 1; i >= 0; --i)
	{
		Floaters[i].Age += RealDt;
		Floaters[i].World.Z += 120.0f * RealDt;
		if (Floaters[i].Age > Floaters[i].Life) Floaters.RemoveAt(i);
	}

	if (Phase == EPBPhase::Playing && bMatchOver && PhaseTime > 0.0f)
	{
		// Let the finale breathe in slow motion, then show results.
		if (bVictory && ResultsHold < 1.24f && ResultsHold + RealDt >= 1.24f)
			Sfx(TEXT("victory"), .39f);
		ResultsHold += RealDt;
		if (ResultsHold > 2.2f) SetPhase(EPBPhase::Results);
	}
	if (UGameplayStatics::IsGamePaused(this) || Phase != EPBPhase::Playing) return;

	if (!bMatchOver)
	{
		Elapsed += DeltaSeconds;
		if (ComboTimer > 0.0f)
		{
			ComboTimer -= DeltaSeconds;
			if (ComboTimer <= 0.0f) Combo = 0;
		}
		if (bSky) { SkyTick(DeltaSeconds); if (!InRun()) return; }
		else if (CheckpointTimes.IsValidIndex(CheckpointIndex) && Elapsed >= CheckpointTimes[CheckpointIndex])
		{
			OpenCheckpoint();
			return;
		}
		if (!bSky && !bMotionReview && !bSkyReview) DirectorTick(DeltaSeconds);
	}
	for (int32 i = Pending.Num() - 1; i >= 0; --i)
	{
		Pending[i].Delay -= DeltaSeconds;
		if (Pending[i].Delay <= 0.0f)
		{
			const FPBPendingSpawn S = Pending[i];
			Pending.RemoveAt(i);
			if (!bMatchOver) SpawnEnemyNow(S.Kind, S.Pos, S.bElite, true);
		}
	}
	if (PendingChain.Num() > 0)
	{
		TArray<TPair<FVector, float>> Chain = MoveTemp(PendingChain);
		PendingChain.Reset();
		for (const TPair<FVector, float>& C : Chain)
		{
			SpawnRing(C.Key + FVector(0, 0, 8), PB::FXStorm(), 40.0f, 300.0f, 0.3f, 12.0f, 0.5f, 0.06f, 2500.0f);
			for (TActorIterator<AEnemyActor> It(GetWorld()); It; ++It)
			{
				if (It->IsAlive() && FVector::Dist2D(It->GetActorLocation(), C.Key) < 300.0f)
				{
					It->Damage(C.Value, (It->GetActorLocation() - C.Key).GetSafeNormal2D(), true);
				}
			}
		}
	}
	PlayerShotsTick();
	ShockwavesTick(DeltaSeconds);
	// Ambient embers drifting off the foundry deck around the courier.
	EmberTimer -= DeltaSeconds;
	if (EmberTimer <= 0.0f)
	{
		EmberTimer = 0.14f;
		if (AMechPawn* P = Player())
		{
			const FVector At = P->GetActorLocation() + FVector(Rng.FRandRange(-1700.f, 1700.f), Rng.FRandRange(-1200.f, 1300.f), Rng.FRandRange(10.f, 120.f));
			const FVector Drift(Rng.FRandRange(40.f, 110.f), Rng.FRandRange(-20.f, 40.f), Rng.FRandRange(70.f, 140.f));
			SpawnGlow(At, FLinearColor(1.0f, 0.42f, 0.08f), 0.06f, 0.03f, Rng.FRandRange(1.8f, 2.8f), 22.0f, 0.0f, FVector(1.0f), FRotator::ZeroRotator, Drift);
		}
	}
}

// ---------------------------------------------------------------------------
// Capture timeline for -PulsebreakAuto: drives every screen of the game and
// saves numbered screenshots plus a telemetry line.

bool APulsebreakGameMode::AutoOnce(FName Key, bool bCond)
{
	if (!bCond || AutoDone.Contains(Key)) return false;
	AutoDone.Add(Key);
	return true;
}

void APulsebreakGameMode::Shot(const FString& Name)
{
	FString Dir = FPaths::ProjectSavedDir() + TEXT("Shots/");
	FParse::Value(FCommandLine::Get(), TEXT("PulsebreakShotDir="), Dir);
	if (!Dir.EndsWith(TEXT("/"))) Dir += TEXT("/");
	IFileManager::Get().MakeDirectory(*Dir, true);
	FScreenshotRequest::RequestScreenshot(Dir + Name + TEXT(".png"), false, false);
	UE_LOG(LogTemp, Display, TEXT("PULSE_SHOT %s t=%.1f elapsed=%.1f"), *Name, AutoClock, Elapsed);
}

void APulsebreakGameMode::AutoTick(float RealDt)
{
	AutoClock += RealDt;
	if (RealDt > 0.0f) { FpsAccum += 1.0 / RealDt; FpsFrames++; }
	AMechPawn* P = Player();
	const float T = AutoClock;
	if (P && P->Health < 30.0f && Phase == EPBPhase::Playing && !bMatchOver) { P->Health = 70.0f; AssistHeals++; }

	if (AutoOnce(TEXT("title"), T > 3.0f)) Shot(TEXT("01_title"));
	if (AutoOnce(TEXT("howto"), T > 3.6f)) { MenuIndex = 2; MenuConfirm(); }
	if (AutoOnce(TEXT("howtoshot"), T > 4.4f)) Shot(TEXT("02_howto"));
	if (AutoOnce(TEXT("start"), T > 5.2f)) { bHowTo = false; MenuIndex = 1; PhaseTime = 1.0f; MenuConfirm(); }
	if (AutoOnce(TEXT("early"), T > 13.0f)) Shot(TEXT("03_combat_early"));
	if (bAutoQuick && AutoOnce(TEXT("qhero"), T > 10.6f && P)) P->SetHeroCam(true);
	if (bAutoQuick && AutoOnce(TEXT("qheroshot"), T > 11.6f)) Shot(TEXT("02b_hero_motion"));
	if (bAutoQuick && AutoOnce(TEXT("qheroback"), T > 12.0f && P)) P->SetHeroCam(false);
	if (bAutoQuick && AutoOnce(TEXT("quickexit"), T > 14.0f)) { FPlatformMisc::RequestExit(false); return; }
	if (AutoOnce(TEXT("harvest"), T > 14.0f && P && P->LastHarvestClock > 0.0 && FPlatformTime::Seconds() - P->LastHarvestClock < 0.05)) Shot(TEXT("04_harvest"));
	if (AutoOnce(TEXT("pulse"), T > 14.0f && P && P->LastPulseClock > 0.0 && FPlatformTime::Seconds() - P->LastPulseClock > 0.08)) Shot(TEXT("05_pulse"));
	if (AutoOnce(TEXT("skip1"), T > 26.0f)) DebugSkipTo(48.0f);
	if (AutoOnce(TEXT("upgrade"), Phase == EPBPhase::Upgrade && PhaseTime > 0.9f)) Shot(TEXT("06_upgrade"));
	if (AutoOnce(TEXT("choose"), Phase == EPBPhase::Upgrade && PhaseTime > 1.6f)) Choose(MenuIndex);
	if (AutoOnce(TEXT("skip2"), T > 33.0f && Phase == EPBPhase::Playing))
	{
		DebugSkipTo(196.0f);
		for (FName Id : {FName(TEXT("Twin")), FName(TEXT("Rapid")), FName(TEXT("Pierce")), FName(TEXT("Heavy")), FName(TEXT("Shock")), FName(TEXT("Ricochet"))}) { Marks.FindOrAdd(Id)++; InstallOrder.AddUnique(Id); }
		if (FamilyMarks(TEXT("WEAPON")) >= 4) Resonances.AddUnique(TEXT("WEAPON"));
		Kills = FMath::Max(Kills, 31);
		WeaponRank = 3;
		Score += 9000;
	}
	if (AutoOnce(TEXT("late"), T > 43.0f)) Shot(TEXT("07_combat_late"));
	if (AutoOnce(TEXT("pause"), T > 45.0f && Phase == EPBPhase::Playing)) TogglePause();
	if (AutoOnce(TEXT("pauseshot"), T > 45.8f)) Shot(TEXT("08_pause"));
	if (AutoOnce(TEXT("unpause"), T > 46.5f && bPauseMenu)) TogglePause();
	if (AutoOnce(TEXT("hero"), T > 47.0f && P)) P->SetHeroCam(true);
	if (AutoOnce(TEXT("heroshot"), T > 48.6f)) Shot(TEXT("09_hero"));
	if (AutoOnce(TEXT("heroback"), T > 49.5f && P)) P->SetHeroCam(false);
	if (AutoOnce(TEXT("skip3"), T > 50.0f)) DebugSkipTo(BossTime - 0.5f);
	if (AutoOnce(TEXT("boss"), T > 60.0f)) Shot(TEXT("10_boss"));
	if (AutoOnce(TEXT("bossphase2"), T > 63.0f && Boss.IsValid())) Boss->Damage(Boss->Health - Boss->MaxHealth * 0.5f, FVector::ForwardVector, true);
	if (AutoOnce(TEXT("boss2shot"), T > 66.4f)) Shot(TEXT("11_boss_phase2"));
	if (AutoOnce(TEXT("kill"), T > 71.0f && Boss.IsValid())) Boss->Damage(Boss->Health + 1.0f, FVector::ForwardVector, true);
	if (AutoOnce(TEXT("results"), Phase == EPBPhase::Results && PhaseTime > 2.5f)) Shot(TEXT("12_results"));
	if (AutoOnce(TEXT("done"), (Phase == EPBPhase::Results && PhaseTime > 3.5f) || T > 110.0f))
	{
		UE_LOG(LogTemp, Display, TEXT("PULSE_STATS kills=%d harvested=%d pulses=%d perfect=%d dmgTaken=%.0f maxCombo=%d score=%d upgrades=%d assistHeals=%d avgFps=%.1f victory=%d enemyShots=%d dashes=%d"),
			Kills, Harvested, Pulses, Perfects, DamageTaken, MaxCombo, Score, InstallOrder.Num(), AssistHeals,
			FpsFrames > 0 ? FpsAccum / FpsFrames : 0.0, bVictory ? 1 : 0, EnemyShotsFired, Dashes);
		FPlatformMisc::RequestExit(false);
	}
}

// -PulsebreakAuto -MotionReview. Drive ordinary input, combat and cameras,
// replacing the random encounter schedule with a repeatable test scene.
void APulsebreakGameMode::MotionReviewTick(float Dt)
{
	AMechPawn* P = Player();
	if (!P) return;
	P->bAuto = false;
	AutoClock += Dt;
	const float T = AutoClock;
	if (AutoOnce(TEXT("start"), T >= 1)) StartRun();
	if (bOrbitReview)
	{
		// Keep the normal gameplay camera. Cross the deck under thrust.
		P->bOrbitInput = true;
		P->AutoWish = T < 5.72f ? FVector2D::ZeroVector :
			T < 6.28f ? FVector2D(.82f,.40f) : T < 6.84f ? FVector2D(.25f,.72f) :
			T < 7.32f ? FVector2D(-.88f,.0f) : FVector2D::ZeroVector;
	}
	else if (AutoOnce(TEXT("hero"), T >= 3)) P->SetHeroCam(true);
	if (AutoOnce(TEXT("record"), T >= 3.5f)) UAudioMixerBlueprintLibrary::StartRecordingOutput(this, 13.f);
	if (AutoOnce(TEXT("tap"), T >= 4.f)) P->OnJumpPressed();
	if (AutoOnce(TEXT("release"), T >= 4.1f)) P->OnJumpReleased();
	if (AutoOnce(TEXT("hold"), T >= 5.6f)) P->OnJumpPressed();
	if (AutoOnce(TEXT("drop"), T >= (bOrbitReview ? 7.14f : 6.85f))) P->OnJumpReleased();
	if (AutoOnce(TEXT("tactical"), T >= 7.7f)) P->SetHeroCam(false);
	if (AutoOnce(TEXT("walker"), T >= 8.1f))
	{
		if (AEnemyActor* E = SpawnEnemyNow(TEXT("gunner"), P->GetActorLocation() + FVector(-555,205,0), false, false))
			E->Health = E->MaxHealth = 500;
	}
	if (AutoOnce(TEXT("burst"), T >= 9.f))
		for (TActorIterator<AEnemyActor> It(GetWorld()); It; ++It)
			if (It->IsAlive()) It->Damage(1000.f, FVector::ForwardVector, false);
	if (AutoOnce(TEXT("boss"), T >= 9.85f))
	{
		if (AEnemyActor* B = SpawnEnemyNow(TEXT("boss"), P->GetActorLocation() + FVector(790,65,0), false, false))
		{
			B->BossPhase = 2;
			B->Strafe = 1;
			B->PatternIndex = 0;
			B->PatternTimer = .35f;
		}
	}
	if (AutoOnce(TEXT("break"), T >= 13.15f && Boss.IsValid()))
		Boss->Damage(Boss->Health * 2.f + 1.f, FVector::ForwardVector, false);
	if (ReviewFrame < 138 && T >= 3.5f + ReviewFrame / 12.f)
	{
		Shot(FString::Printf(TEXT("f%03d"), ReviewFrame++));
		UE_LOG(LogTemp, Display, TEXT("MOTION t=%.4f z=%.1f v=%.1f glide=%d"), T, P->GetActorLocation().Z, P->VerticalVel, P->IsGliding());
	}
	if (AutoOnce(TEXT("finish"), T >= 15.f))
	{
		FString Dir;
		FParse::Value(FCommandLine::Get(), TEXT("PulsebreakShotDir="), Dir);
		UAudioMixerBlueprintLibrary::StopRecordingOutput(this, EAudioRecordingExportType::WavFile, TEXT("mix"), Dir);
	}
	if (T >= 16.5f) FPlatformMisc::RequestExit(false);
}

// Fixed review route. Stage positions, encounters and damage only for automated capture.
void APulsebreakGameMode::SkyReviewTick(float Dt)
{
	AMechPawn* P = Player();
	if (!P) return;
	P->bAuto = false;
	P->bOrbitInput = true;
	AutoClock += Dt;
	const float T = AutoClock;
	if (FParse::Param(FCommandLine::Get(),TEXT("VisorReview"))) return VisorReviewTick(P,T);
	if (AutoOnce(TEXT("record"), T>.6f)) UAudioMixerBlueprintLibrary::StartRecordingOutput(this, 29);
	if (AutoOnce(TEXT("start"), T>2.f)) MenuConfirm();
	if (FParse::Param(FCommandLine::Get(),TEXT("KestrelReview")))
	{
		// Route the actual keys through the controller, including a stray R.
		APlayerController* PC=GetWorld()->GetFirstPlayerController();
		auto Tap=[PC](FKey Key)
		{
			PC->InputKey(FInputKeyEventArgs::CreateSimulated(Key,IE_Pressed,1.f));
			PC->InputKey(FInputKeyEventArgs::CreateSimulated(Key,IE_Released,0.f));
		};
		if (AutoOnce(TEXT("stray"),T>2.6f)) Tap(EKeys::R);
		if (AutoOnce(TEXT("close"),T>3.1f)) Tap(EKeys::C);
		if (AutoOnce(TEXT("zoom"),T>4.13f))
			PC->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::MouseWheelAxis,IE_Axis,8.f,1));
		if (AutoOnce(TEXT("portrait"),T>4.95f)) Shot(TEXT("portrait"));
		if (AutoOnce(TEXT("pilotcam"),T>5.12f)) Tap(EKeys::V);
		if (AutoOnce(TEXT("pansight"),T>6.91f))
		{
			PC->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::MouseX,IE_Axis,-336.f,1));
			PC->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::MouseY,IE_Axis,-184.f,1));
		}
		if (AutoOnce(TEXT("checklook"),T>7.55f))
			UE_LOG(LogTemp,Display,TEXT("KESTREL_INPUT pilot=%d zoom=%.2f yaw=%.1f pitch=%.1f"),P->bPilot,P->InspectZoom,P->PilotLook.Yaw,P->PilotLook.Pitch);
		if (AutoOnce(TEXT("return"),T>8.05f)) Tap(EKeys::V);
	}
	else
	{
		if (AutoOnce(TEXT("close"), T>3.1f)) P->SetHeroCam(true);
		if (AutoOnce(TEXT("wide"), T>4.3f)) P->SetHeroCam(false);
	}
	if (AutoOnce(TEXT("lift"), T>5.7f)) { P->SetActorLocation(FVector(0,-630,0)); P->OnJumpPressed(); }
	if (AutoOnce(TEXT("drop"), T>6.55f)) P->OnJumpReleased();
	if (AutoOnce(TEXT("squad"), T>6.8f))
	{
		SpawnEnemyNow(TEXT("gunner"), FVector(-680,-210,0),false,false);
		SpawnEnemyNow(TEXT("charger"), FVector(690,-120,0),false,false);
	}
	if (AutoOnce(TEXT("dash"), T>7.85f)) P->OnDash();
	if (AutoOnce(TEXT("burst"), T>8.35f)) { P->PulseCharge=100; P->OnPulse(); }
	if (AutoOnce(TEXT("exit"), T>8.85f))
	{
		Relay=Sector.Relays.Num();
		Kills=FMath::Max(Kills,Sector.Goal);
		P->SetActorLocation(FVector(0,1500,0));
	}
	if (AutoOnce(TEXT("cross"), T>9.27f)) P->SetActorLocation(FVector(0,1920,0));

	if (AutoOnce(TEXT("choose"), T>10.7f)) Choose(0);
	if (AutoOnce(TEXT("fly"), T>12.45f))
	{
		Relay=1;
		P->SetActorLocation(FVector(-960,245,0));
		P->OnJumpPressed();
	}
	if (AutoOnce(TEXT("release"), T>13.62f)) P->OnJumpReleased();
	if (AutoOnce(TEXT("third"), T>14.45f)) EnterSector(2);
	if (AutoOnce(TEXT("guardian"), T>16.f))
	{
		Relay=Sector.Relays.Num();
		bBossSpawned=true;
		if (AEnemyActor* B=SpawnEnemyNow(TEXT("boss"),P->GetActorLocation()+FVector(840,235,0),false,false))
		{
			B->BossPhase=2;
			B->Strafe=1;
			B->PatternIndex=0;
			B->PatternTimer=.35f;
		}
	}
	if (AutoOnce(TEXT("finish"), T>19.95f && Boss.IsValid()))
		Boss->Damage(100000.f,FVector::ForwardVector,false);
	if (AutoOnce(TEXT("next"), T>23.35f)) Choose(0);
	const float Times[]={1.55f,3.99f,5.52f,6.38f,7.57f,8.53f,9.23f,10.35f,12.32f,13.45f,15.8f,16.93f,18.82f,20.24f,22.97f,25.47f};
	if (ReviewFrame<UE_ARRAY_COUNT(Times) && T>=Times[ReviewFrame]) Shot(FString::Printf(TEXT("s%02d"),ReviewFrame++));
	if (AutoOnce(TEXT("endrec"), T>25.8f))
	{
		FString Dir;
		FParse::Value(FCommandLine::Get(), TEXT("PulsebreakShotDir="), Dir);
		UAudioMixerBlueprintLibrary::StopRecordingOutput(this,EAudioRecordingExportType::WavFile,TEXT("mix"),Dir);
	}
	if (T>27.4f) FPlatformMisc::RequestExit(false);
}
