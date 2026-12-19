#pragma once
#include "CoreMinimal.h"

// Centimetres, north = +Y. Keep layout randomness isolated from combat and FX.
struct FSkyRoute
{
	int32 Index=0, Goal=0, GlideMask=0, Mods=0;
	FString Route, Modifier;
	TArray<FVector> Relays, Gates;
	static const TCHAR* Name(int32 I)
	{
		static const TCHAR* Names[]={TEXT("SKYPORT"),TEXT("SOLAR FOUNDRY"),TEXT("TEMPEST CORE")};
		return Names[I%3];
	}
	bool Guardian() const { return Index%3==2; }
	bool NeedsGlide(int32 I) const { return (GlideMask & (1<<I))!=0; }
	bool Accept(int32 I, FVector At, bool Flying, bool Gliding) const
	{
		return Relays.IsValidIndex(I) && Flying && At.Z>=325 && (!NeedsGlide(I) || Gliding)
			&& FVector::DistSquared2D(At,Relays[I])<FMath::Square(300.f);
	}
	float Gap(int32 I,float T) const
	{
		const float Bias=(Mods&1)?.7f:.45f;
		return 590.f*FMath::Clamp(Bias+.8f*FMath::Sin(T*(.75f+.14f*(Index%3))+((Mods&2)?0:I*PI)),0.f,1.f);
	}
	static FSkyRoute Make(int32 Seed,int32 N)
	{
		FSkyRoute R;
		R.Index=N;
		R.Goal=R.Guardian()?0:(N==0?4:N==1?8:FMath::Min(14,N+4));
		static const TCHAR* Names[]={TEXT("FIRST FLIGHT"),TEXT("FOUNDRY CROSSING"),TEXT("GUARDIAN APPROACH"),
			TEXT("SWITCHBACK"),TEXT("OUTER CIRCUIT"),TEXT("CENTER WEAVE"),TEXT("CROSS CURRENT"),
			TEXT("TWIN SPURS"),TEXT("DIRECT APPROACH"),TEXT("NORTH RIDGE"),TEXT("PINBALL"),TEXT("LOW SLALOM")};
		static const int X[][3]={{0,-7,5},{-7,6,-5},{6,-6,0},{-6,6,-5},{7,6,-5},{0,-6,0},{-5,0,6},{6,-6,5},{-2,2,-2},{-7,7,0},{7,-7,7},{-3,3,-3}};
		static const TCHAR* Mod[]={TEXT("LONG WINDOWS"),TEXT("SYNC GATES"),TEXT("SURGE"),TEXT("SHOCK PAIRS"),TEXT("FLIGHT CIRCUIT")};
		FRandomStream Cycle(Seed), Layout(Seed ^ (uint32(N)*2654435761u));
		const int Path=N<3?N:3+(Cycle.RandRange(0,8)+(N%9)*4)%9;
		R.Route=Names[Path];
		if (N>=3)
		{
			int M=(Cycle.RandRange(0,4)+(N%5)*2)%5;
			R.Mods=1<<M;
			R.Modifier=Mod[M];
			if (N>=7) { M=(M+2)%5; R.Mods|=1<<M; R.Modifier+=FString(TEXT(" + "))+Mod[M]; }
		}
		const int Count=N>=6 && Layout.RandRange(0,2)==0?4:3;
		const float Mirror=N>=3 && Layout.RandRange(0,1)?-1.f:1.f;
		for(int I=0; I<Count; ++I)
		{
			float Lateral=I==3?-X[Path][0]*.7f:X[Path][I];
			if(N>=3) Lateral+=Layout.FRandRange(-.85f,.85f);
			R.Relays.Add(FVector(-Lateral*Mirror*160, -630+I*(Count==3?875:602),580));
		}
		R.GlideMask=N==1?2:N<3?0:(R.Mods&16)?5:1<<Layout.RandRange(0,Count-1);
		const int Doors=N==0?1:N<3?2:Layout.RandRange(1,3);
		for(int I=0; I<Doors; ++I)
		{
			const float Mid=N<3?(N==0?0:I==0?420:-420):Layout.FRandRange(-390,390);
			R.Gates.Add(FVector(Mid, N==0?590:I==0?-195:I==1?705:-1100,0));
		}
		return R;
	}
};
