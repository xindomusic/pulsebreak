#include "MachineShop.h"
#include "ProceduralMeshComponent.h"
#include "Materials/MaterialInterface.h"

namespace MachineShop
{
enum EFinish { White, Navy, Steel, Gold, Red, Cool, Hot };

struct FSurface
{
	TArray<FVector> V,N;
	TArray<int32> Index;
	TArray<FColor> Colors;
	TArray<FProcMeshTangent> T;
	void Face(FVector A,FVector B,FVector C,FVector D,bool Triangle=false)
	{
		const FVector X=(B-A).GetSafeNormal();
		const FVector Normal=(X^(C-A)).GetSafeNormal();
		const int I=V.Num();
		V.Append({A,B,C});
		Index.Append({I,I+2,I+1});
		if(!Triangle) { V.Add(D); Index.Append({I,I+3,I+2}); }
		for(int J=I;J<V.Num();++J)
		{
			N.Add(Normal);
			T.Emplace(X,false);
			Colors.Emplace(J==I?187:240,219,0,255);
		}
	}
};

// Sweep a clipped profile through four stations to cut the top and bottom
// bevels. Plates, bell housings and pins share one draw section per finish.
struct FAssembly
{
	TMap<EFinish,FSurface> Surfaces;
	void Shell(EFinish Finish,FVector Center,FVector Size,FRotator Rot=FRotator::ZeroRotator,
		double Taper=1.,int Sides=0,FVector Shear=FVector::ZeroVector)
	{
		FSurface& S=Surfaces.FindOrAdd(Finish);
		const FVector Outline[]={{1,.64,0},{.64,1,0},{-.64,1,0},{-1,.64,0},
			{-1,-.64,0},{-.64,-1,0},{.64,-1,0},{1,-.64,0}};
		const FQuat Spin=Rot.Quaternion();
		const double Rim=FMath::Min(Size.GetMin()*.13,Size.Z*.22);
		auto Point=[&](int I,int J)
		{
			const double A=I*2*PI/FMath::Max(Sides,1);
			const FVector P=Sides?FVector(FMath::Cos(A),FMath::Sin(A),0):Outline[I%8];
			const double Z=(J>=2?.5:-.5)*Size.Z+(J==1?Rim:J==2?-Rim:0.);
			const double T=Z/Size.Z+.5;
			const double Inset=J==0||J==3?Rim*.65:0.;
			const FVector Cross=(Size*.5-FVector(Inset))*P*FMath::Lerp(1.,Taper,T);
			return Center+Spin.RotateVector(Cross+FVector(0,0,Z)+Shear*T);
		};
		for(int I=0;I<(Sides?Sides:8);++I)
		{
			for(int J=0;J<3;++J)
				S.Face(Point(I,J),Point(I+1,J),Point(I+1,J+1),Point(I,J+1));
			S.Face(Center+Spin.RotateVector(FVector(0,0,Size.Z*.5)+Shear),Point(I,3),Point(I+1,3),Center,true);
			S.Face(Center+Spin.RotateVector(FVector(0,0,-Size.Z*.5)),Point(I+1,0),Point(I,0),Center,true);
		}
	}

	void Hub(FVector C,double R,EFinish Light,FRotator Rot=FRotator::ZeroRotator)
	{
		auto Disc=[&](EFinish M,double Radius,double Height,double Z)
		{
			Shell(M,C+Rot.RotateVector({0,0,Z*R}),FVector(2*Radius,2*Radius,Height)*R,Rot,1,16);
		};
		Disc(Steel,1,.57,0);
		Disc(Gold,.87,.11,.31);
		Disc(Navy,.78,.15,.41);
		Disc(Light,.55,.08,.50);
		Disc(Steel,.34,.12,.59);
		for(int J=0;J<8;++J)
		{
			const FRotator Blade(0,45*J,0);
			auto P=Blade.RotateVector({.69,0,.51})*R;
			Shell(Steel,C+Rot.RotateVector(P),FVector(.31,.12,.12)*R,
				(Rot.Quaternion()*FRotator(0,45*J+27,0).Quaternion()).Rotator());
		}
	}

	USceneComponent* Mount(USceneComponent* Parent,FVector Offset={0,0,0})
	{
		if(!Surfaces.Num()) return nullptr;
		auto* Mesh=NewObject<UProceduralMeshComponent>(Parent->GetOwner());
		Mesh->SetupAttachment(Parent);
		Mesh->SetRelativeLocation(Offset);
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->SetCanEverAffectNavigation(false);
		int Slot=0;
		const TCHAR* Names[]={TEXT("armor"),TEXT("plate"),TEXT("metal"),TEXT("gold"),TEXT("signal"),TEXT("GlowIce"),TEXT("GlowOrange")};
		for(auto& Pair:Surfaces)
		{
			const auto& S=Pair.Value;
			const TCHAR* Name=Names[Pair.Key];
			const FString Path=Pair.Key>=Cool?FString::Printf(TEXT("/Game/Materials/M_%s.M_%s"),Name,Name):FString::Printf(TEXT("/Game/HeroKit2/M_Hero_%s.M_Hero_%s"),Name,Name);
			Mesh->CreateMeshSection(Slot,S.V,S.Index,S.N,{},S.Colors,S.T,false);
			Mesh->SetMaterial(Slot++,LoadObject<UMaterialInterface>(nullptr,*Path));
		}
		Parent->GetOwner()->AddInstanceComponent(Mesh);
		Mesh->RegisterComponent();
		return Mesh;
	}
};


USceneComponent* Weapon(USceneComponent* Chassis,FName Class)
{
	// Local dimensions before the actor applies elite and class scaling.
	FAssembly A,Moving;
	const bool Boss=Class==TEXT("boss");
	const bool Heavy=Class==TEXT("bruiser");
	const bool Scout=Class==TEXT("mite");
	const bool Split=Class==TEXT("splitter");
	const bool Ram=Class==TEXT("charger");
	const double H=Boss?216.:Heavy?111.:Scout?46.:Ram?90.:Split?89.:107.;
	for(double S:{-1.,1.})
	{
		if(Boss)
		{
			A.Shell(Steel,{157*S,-41,174},{52,127,66},{0,-14*S,0},.83);
			A.Shell(Red,{157*S,-41,202},{46,118,25},{0,-14*S,0},.81);
			for(int I=-2;I<=2;++I)
				A.Shell(I==2?Hot:Steel,{158*S,-41.+I*18.,216},{35,12,6},{0,-14*S,0});
			A.Hub({150*S,65,202},34,Hot);
		}
		else if(Heavy)
		{
			A.Shell(Steel,{45*S,-44,60},{65,44,106},{0,18*S,0},.91);
			for(int I=0;I<3;++I)
				A.Shell(I==1?Gold:Red,{45*S,-63,28.+I*30},{58,15,25},{0,18*S,0});
			A.Hub({47*S,-43,115},19,Hot);
		}
		else if(Ram || Scout)
		{
			const double D=Scout?.52:1.;
			A.Shell(Steel,FVector(S*42,-8,55)*D,FVector(28,32,52)*D,{0,0,-62},.14,0,{17*S*D,0,0});
			A.Shell(Red,FVector(S*42,-8,63)*D,FVector(25,21,46)*D,{0,0,-62},.18,0,{17*S*D,0,0});
			A.Shell(Hot,FVector(S*47,-6,74)*D,FVector(3,6,31)*D,{0,0,-62},.24,0,{10*S*D,0,0});
		}
		else if(!Split)
		{
			A.Shell(Steel,{44*S,0,89},{25,86,24},{0,0,0},.78);
			for(int I=0;I<3;++I) A.Shell(I==2?Gold:Red,{44*S,26.-I*19,100},{24,13,7});
			A.Shell(Steel,{44*S,-56,89},{14,14,43},{0,0,-90},.8,12);
			A.Shell(Hot,{44*S,-78,89},{9,9,5},{0,0,-90},1,10);
		}
	}
	const double R=Boss?63.:Heavy?34.:Scout?13.:Split?48.:24.;
	if(Boss || Split)
	{
		for(int I=0;I<(Boss?12:5);++I)
		{
			const double Yaw=360.*I/(Boss?12:5);
			const FVector Tip=FRotator(0,Yaw,0).Vector()*R*(Boss?1.54:1.15);
			Moving.Shell(Navy,Tip*.76-FVector(0,0,.05*R),FVector(1.02,.16,.16)*R,{0,Yaw,0});
			Moving.Shell(Boss?Steel:Red,Tip,FVector(.85,.34,.32)*R,{0,Yaw+25,0},.72);
			Moving.Shell(Hot,Tip+FVector(0,0,.165*R),FVector(.63,.08,.06)*R,{0,Yaw+25,0});
		}
	}
	Moving.Hub({0,0,0},R,Hot);
	A.Mount(Chassis);
	return Moving.Mount(Chassis,{0,Boss?-73.:8.,H+R*.64});
}
}
