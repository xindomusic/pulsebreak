#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Engine/World.h"
#include "PulsebreakGameMode.h"
#include "PulseProjectile.h"
#include "EnemyActor.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPulsebreakRegressionTest, "Pulsebreak.Regression.PiercingAndCaptureSave",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FPulsebreakRegressionTest::RunTest(const FString& Parameters)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    APulsebreakGameMode* GM = World->SpawnActor<APulsebreakGameMode>();
    AEnemyActor* A = World->SpawnActor<AEnemyActor>();
    AEnemyActor* B = World->SpawnActor<AEnemyActor>();
    APulseProjectile* Shot = World->SpawnActor<APulseProjectile>();
    A->Health = B->Health = 100.0f;
    A->bDropping = B->bDropping = false;
    Shot->Launch(FVector::ZeroVector, FVector::ForwardVector, 3000.0f, 10.0f, false);
    Shot->Pierce = 2;
    GM->PlayerShots.Add(Shot);
    GM->PlayerShotsTick();
    GM->PlayerShotsTick();
    TestEqual(TEXT("Overlapping A is hit once"), A->Health, 90.0f);
    TestEqual(TEXT("Overlapping B is hit once"), B->Health, 90.0f);
    TestTrue(TEXT("Remaining penetration survives repeated overlaps"), Shot->bActive);
    Shot->Deactivate();
    Shot->Launch(FVector::ZeroVector, FVector::ForwardVector, 3000.0f, 10.0f, false);
    Shot->Pierce = 2;
    GM->PlayerShotsTick();
    TestEqual(TEXT("Pool reuse clears hit history"), A->Health, 80.0f);

    Shot->Deactivate();
    Shot->Launch(FVector(0,0,850), FVector::DownVector, 3000.0f, 10.0f, false);
    Shot->Pierce = 2;
    GM->PlayerShotsTick();
    TestEqual(TEXT("A diving bolt still above the hull cannot hit"), A->Health, 80.0f);
    Shot->SetActorLocation(FVector(0,0,120));
    GM->PlayerShotsTick();
    TestEqual(TEXT("A diving bolt strikes at hull height"), A->Health, 70.0f);

    Shot->Deactivate();
    Shot->Launch(FVector(-300,0,120), FVector::ForwardVector, 3000.0f, 10.0f, false);
    Shot->Pierce = 2;
    Shot->SetActorLocation(FVector(300,0,120));
    GM->PlayerShotsTick();
    GM->PlayerShotsTick();
    TestEqual(TEXT("Crossing the hull between frames hits exactly once"), A->Health, 60.0f);

    const FString SavePath = FPaths::ProjectSavedDir() + TEXT("pulsebreak_best.txt");
    FString Before, After;
    const bool ExistedBefore = FFileHelper::LoadFileToString(Before, *SavePath);
    GM->bAuto = true;
    GM->BestScore = 7;
    GM->Score = 900000;
    GM->EndMatch(true);
    GM->SaveBest();
    TestEqual(TEXT("Capture cannot replace in-memory personal best"), GM->BestScore, 7);
    TestFalse(TEXT("Capture cannot claim a new record"), GM->bNewBest);
    TestEqual(TEXT("Capture cannot create a save"), FFileHelper::LoadFileToString(After, *SavePath), ExistedBefore);
    TestEqual(TEXT("Capture cannot modify existing save bytes"), After, Before);
    World->DestroyWorld(false);
    return true;
}
#endif

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSkyRouteTest,"Pulsebreak.Regression.SkyRoutes",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSkyRouteTest::RunTest(const FString& Parameters)
{
	for (int Seed : {1,1379,45667})
	{
		for(int N=0; N<250; ++N)
		{
			const auto R=FSkyRoute::Make(Seed,N);
			TestTrue(TEXT("Seeded layout"),R.Relays==FSkyRoute::Make(Seed,N).Relays);
			TestEqual(TEXT("Guardian every third sector"),R.Guardian(),N%3==2);
			TestTrue(TEXT("Bounded layout"),R.Gates.Num()<=3 && R.Relays.Num()>=3 && R.Relays.Num()<=4);
			if(N>=7) TestTrue(TEXT("Stacked modifiers"),(R.Mods&(R.Mods-1))!=0);
			for(int I=0; I<R.Relays.Num(); ++I)
			{
				const auto At=R.Relays[I];
				TestTrue(TEXT("Within flight limits"),FMath::Max(FMath::Abs(At.X),FMath::Abs(At.Y))<1700.);
				TestFalse(TEXT("Ground cannot capture"),R.Accept(I,At,false,false));
				TestFalse(TEXT("Low flight cannot capture"),R.Accept(I,FVector(At.X,At.Y,10),true,true));
				TestEqual(TEXT("Wing requirement"),R.Accept(I,At,true,false),!R.NeedsGlide(I));
				TestTrue(TEXT("Glide can capture"),R.Accept(I,At,true,true));
			}
		}
	}
	return true;
}
#endif
