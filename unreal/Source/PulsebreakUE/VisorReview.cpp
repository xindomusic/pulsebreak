#include "PulsebreakGameMode.h"
#include "MechPawn.h"
#include "EnemyActor.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "Camera/CameraComponent.h"
#include "EngineUtils.h"

// -PulsebreakAuto -SkyReview -VisorReview. Exercise the real input stack,
// then repeat the same sight line at two distances and fly the first relay.
void APulsebreakGameMode::VisorReviewTick(AMechPawn* P,float T)
{
	P->bOrbitInput=false;
	APlayerController* PC=GetWorld()->GetFirstPlayerController();
	auto Key=[PC](FKey K,bool Down)
	{
		PC->InputKey(FInputKeyEventArgs::CreateSimulated(K,Down?IE_Pressed:IE_Released,Down?1.f:0.f));
	};
	auto Tap=[&](FKey K){ Key(K,true); Key(K,false); };
	auto Pan=[PC]()
	{
		PC->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::MouseX,IE_Axis,-336.f,1));
		PC->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::MouseY,IE_Axis,-184.f,1));
	};
	auto Record=[&](const TCHAR* SampleName)
	{
		float Damage=0.f;
		for(TActorIterator<AEnemyActor> It(GetWorld());It;++It) Damage+=It->MaxHealth-It->Health;
		UE_LOG(LogTemp,Display,TEXT("VISOR_TEST %s speed=%d yaw=%.1f pitch=%.1f fov=%.1f y=%.1f z=%.1f lock=%d damage=%.1f relays=%d"),
			SampleName,P->LookSpeed,P->PilotLook.Yaw,P->PilotCam->GetComponentRotation().Pitch,P->PilotCam->FieldOfView,
			P->GetActorLocation().Y,P->GetActorLocation().Z,P->PilotTarget()!=nullptr,Damage,Relay);
		Shot(SampleName);
	};
	if(AutoOnce(TEXT("start"),T>1.f)) MenuConfirm();
	if(AutoOnce(TEXT("view"),T>1.6f)) Tap(EKeys::V);
	if(AutoOnce(TEXT("normal"),T>2.f)) Record(TEXT("normal"));
	if(AutoOnce(TEXT("pan"),T>2.3f)) Pan();
	if(AutoOnce(TEXT("free"),T>2.8f)) { Record(TEXT("free")); Tap(EKeys::LeftBracket); }
	if(AutoOnce(TEXT("slower"),T>3.1f)) { Record(TEXT("slower")); Tap(EKeys::RightBracket); Key(EKeys::RightMouseButton,true); }
	if(AutoOnce(TEXT("precision"),T>3.6f)) Pan();
	if(AutoOnce(TEXT("focused"),T>4.f)) { Record(TEXT("focused")); Key(EKeys::RightMouseButton,false); }
	if(AutoOnce(TEXT("setup"),T>4.3f))
	{
		P->SetActorLocation(FVector(0,-1830,0));
		P->PilotLook=FRotator(-5.,90.,0.);
		if(AEnemyActor* E=SpawnEnemyNow(TEXT("gunner"),FVector(0,420,0),false,false))
		{
			E->Health=E->MaxHealth=500;
			E->Stun(6.f);
		}
	}
	if(AutoOnce(TEXT("far"),T>5.5f)) { Record(TEXT("far")); Key(EKeys::RightMouseButton,true); }
	if(AutoOnce(TEXT("aim"),T>6.2f)) { Record(TEXT("aim")); Key(EKeys::RightMouseButton,false); }
	if(AutoOnce(TEXT("approach"),T>6.6f)) P->SetActorLocation(FVector(0,-130,0));
	if(AutoOnce(TEXT("near"),T>7.4f)) Record(TEXT("near"));
	if(AutoOnce(TEXT("clear"),T>7.8f))
	{
		for(TActorIterator<AEnemyActor> It(GetWorld());It;++It) It->Destroy();
		P->SetActorLocation(FVector(0,-1360,0));
		Key(EKeys::W,true);
		Key(EKeys::F,true);
	}
	if(AutoOnce(TEXT("inair"),T>8.4f)) Record(TEXT("inair"));
	if(AutoOnce(TEXT("brake"),T>8.65f)) { Key(EKeys::W,false); Key(EKeys::F,false); }
	if(AutoOnce(TEXT("peak"),T>9.f)) Record(TEXT("peak"));
	if(AutoOnce(TEXT("land"),T>10.5f)) Record(TEXT("land"));
	if(AutoOnce(TEXT("screen"),T>10.9f))
	{
		P->SetActorLocation(FVector(-1000,-1600,0));
		P->PilotLook=FRotator(-5.,90.,0.);
		if(AEnemyActor* E=SpawnEnemyNow(TEXT("gunner"),FVector(-1000,200,0),false,false)) E->Stun(4.f);
	}
	if(AutoOnce(TEXT("cover"),T>11.6f)) Record(TEXT("cover"));
	if(AutoOnce(TEXT("turn"),T>11.9f))
	{
		P->SetActorLocation(FVector(0,-1600,0));
		P->PilotLook=FRotator(-5.,90.,0.);
	}
	if(AutoOnce(TEXT("side"),T>12.5f)) Record(TEXT("side"));
	if(T>13.f) FPlatformMisc::RequestExit(false);
}
