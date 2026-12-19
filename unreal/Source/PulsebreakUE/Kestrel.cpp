#include "Kestrel.h"
#include "ProceduralMeshComponent.h"
#include "Materials/MaterialInterface.h"

namespace Kestrel
{
namespace
{
using V=FVector;
using Loop=TArray<V>;
const V Front(0,1,0), Up(0,0,1), Across(1,0,0);

struct FCoat
{
	FColor Pigment;
	double Light=0.;
};
// Linear pigment, gloss, then the light multiplier on powered surfaces.
const FCoat Ivory{{172,173,170,68}}, Pearl{{116,125,137,87}};
const FCoat Under{{5,7,11,115}}, Seal{{2,3,5,45}}, Glass{{2,4,7,222}};
const FCoat Navy{{11,18,32,123}}, Alloy{{44,50,59,205}}, Copper{{119,61,22,186}};
const FCoat Signal{{167,10,5,85}}, Ice{{0,146,212,60},2.96}, Arc{{83,236,255,50},8.};


struct FSection
{
	double Z,Width,Nose,Tail;
	double Sweep=0;
};

struct FForge
{
	TArray<V> Positions,Normals;
	TArray<FProcMeshTangent> Tangents;
	TArray<FColor> Paint;
	TArray<FVector2D> Local,Mask;
	TArray<int32> Indices;
	double Side=1;
	V Mirror(V P) const { P.X*=Side; return P; }

	// Wind in object space after mirroring. Keep hard edges between facets.
	void Face(FCoat M,V A,V B,V C,V Out,double Wear=0.)
	{
		A=Mirror(A); B=Mirror(B); C=Mirror(C);
		V N=((B-A)^(C-A)).GetSafeNormal();
		if(N.IsNearlyZero()) return;
		if ((N|Mirror(Out))<0) { Swap(B,C); N=-N; }
		const V Axis=(N^(FMath::Abs(N.Z)>.84?Front:Up)).GetSafeNormal();
		const int32 Start=Positions.Num();
		for (const V& P:{A,B,C})
		{
			Positions.Add(P);
			Normals.Add(N);
			Tangents.Emplace(Axis,false);
			Paint.Add(M.Pigment);
			Local.Emplace((P|Axis)+27.5,(P|(N^Axis))+33.);
			Mask.Emplace(M.Light,Wear);
		}
		Indices.Append({Start,Start+2,Start+1});
	}

	void Band(FCoat M,const Loop& A,const Loop& B,V Center,double Wear=0.)
	{
		for(int I=0;I<A.Num();++I)
		{
			const int J=(I+1)%A.Num();
			const V N=(A[I]+A[J]+B[I]+B[J])*.25-Center;
			Face(M,A[I],A[J],B[J],N,Wear);
			Face(M,A[I],B[J],B[I],N,Wear);
		}
	}

	V Mid(const Loop& L)
	{
		V C(0);
		for(V P:L) C+=P;
		return C/L.Num();
	}
	void Cap(FCoat M,const Loop& L,V Dir)
	{
		const V C=Mid(L);
		for(int J=0;J<L.Num();++J) Face(M,C,L[J],L[(J+1)%L.Num()],Dir);
	}

	// Raised, individually chamfered armor panels with a dark rear gasket.
	void Plate(FCoat M,V Out,const Loop& Shape,double Depth=1.1,double Lip=.45)
	{
		Out.Normalize();
		const V Center=Mid(Shape);
		Loop Outer,Inner,Back;
		for(V P:Shape)
		{
			Outer.Add(P-Out*Lip);
			Inner.Add(P+(Center-P).GetSafeNormal()*FMath::Min(Lip,(Center-P).Size()*.24));
			Back.Add(P-Out*(Lip+Depth));
		}
		Cap(M,Inner,Out);
		Band(M,Outer,Inner,Center-Out*(Depth+Lip),1.);
		Band(M.Light?M:Under,Back,Outer,Center-Out*(Depth*.5+Lip));
		Cap(Under,Back,-Out);
	}
	void Stripe(FCoat M,V A,V B,V Out,double W,double EndW=-1.)
	{
		const V D=((B-A)^Out).GetSafeNormal()*.5;
		Plate(M,Out,{A+D*W,B+D*(EndW<0?W:EndW),B-D*(EndW<0?W:EndW),A-D*W},.23,.07);
	}

	void Hull(FCoat M,const TArray<FSection>& Profile)
	{
		Loop Last;
		for(const auto& K:Profile)
		{
			const double W=K.Width,Y=K.Nose,T=K.Tail,Z=K.Z,D=Y-T;
			Loop Ring;
			for(double S:{1.,-1.})
			{
				for(int I=0;I<6;++I)
				{
					const double X[]={0,.54,.90,1,.86,.46};
					const double U[]={1,.923,.76,.48,.14,.0};
					int J=S>0?I:6-I;
					if(J==6) Ring.Add({0,T,Z+K.Sweep});
					else Ring.Add({W*S*X[J],T+D*U[J],Z+(1-U[J])*K.Sweep});
				}
			}
			if(Last.IsEmpty()) Cap(M,Ring,-Up);
			else Band(M,Last,Ring,(Mid(Last)+Mid(Ring))*.5);
			Last=MoveTemp(Ring);
		}
		Cap(M,Last,Up);
	}

	void Lathe(FCoat M,V A,V B,double R,double EndR=-1.,int N=12)
	{
		const V Axis=(B-A).GetSafeNormal();
		V U,W;
		Axis.FindBestAxisVectors(U,W);
		Loop First,Last;
		for(int I=0;I<N;++I)
		{
			const double T=2*PI*I/N;
			const V D=FMath::Cos(T)*U+FMath::Sin(T)*W;
			First.Add(A+R*D);
			Last.Add(B+(EndR<0?R:EndR)*D);
		}
		Band(M,First,Last,(A+B)*.5);
		Cap(M,First,-Axis); Cap(M,Last,Axis);
	}

	void Joint(V C,V Axis,double R)
	{
		auto Disc=[&](FCoat M,double Start,double Height,double Size,int N=16)
		{
			Lathe(M,C+Axis*R*Start,C+Axis*R*(Start+Height),Size*R,-1,N);
		};
		Disc(Seal,-1.4,1.4,1.);
		Disc(Alloy,0,.15,.94);
		Disc(Under,.15,.12,.8);
		Disc(Copper,.27,.04,.64);
		Disc(Glass,.31,.05,.55);
		Disc(Alloy,.36,.08,.38,8);
		Disc(Seal,.44,.02,.2,6);
	}

	void Cable(V A,V B,V C,double R)
	{
		V P=A;
		for(int I=1;I<=10;++I)
		{
			double T=I*.1;
			V Q=A*(1-T)*(1-T)+2*T*(1-T)*B+C*T*T;
			Lathe(I==2||I==9?Copper:Seal,P,Q,R,-1,7);
			P=Q;
		}
	}

	void Helmet();
	void Breastplate();
	void Pauldron();
	void Arm();
	void Limbs(FName JointName);
	void Pack(FName JointName);
	void Carbine();
};

void FForge::Helmet()
{
	// A continuous smoked face shield tapers down to a beak. Its top edge
	// climbs toward the rear of the skull under the separate porcelain cowl.
	Hull(Glass,{{-5,2,16,10,6},{3,10,18.6,-8,7},{11,14,20,-15,7},{17,13,19,-14,6}});
	Hull(Ivory,{{11,14.3,21.7,-17,11},{14,14.8,21,-17,10},{17,15.1,20,-16,9},
		{20,14.6,18,-16,8},{23,13,16,-15,6},{26,11,13,-14,5},{28,9,9,-13,3},{30,4,1,-9,1}});
	Lathe(Glass,{0,12,5},{0,8,12},5.6,6.5);
	for(double S:{1.,-1.})
	{
		Side=S;
		const V Diag(.86,.52,0);
		// Faceted, inset light slit with a brighter optical aperture.
		Plate(Glass,Front,{{0,21,8},{4,20.5,12},{13,14.9,16},{11,16.4,9},{6,19.6,6}},.83,.1);
		Plate(Ice,Front,{{1.4,20.98,8.33},{7.9,19.45,11.2},{12.8,15,14.4},{8.9,18.8,10.1},{6,19.8,9.4}},.32,.045);
		Stripe(Arc,{5.1,20.2,9.74},{8.9,18.92,10.93},Front,.4,.94);
		Plate(Pearl,Diag,{{1,16.1,-4.5},{6,17,3.1},{12,11,9},{14,4,11},{12,3,5},{8,9,1}});
		Plate(Ivory,Diag,{{9,10,3},{12,12,9.4},{15,3,17},{16,-6,19},{14,-3,10},{12,2,6}});
		Stripe(Copper,{7,12,.9},{11,7,4},Diag,.72);
		Stripe(Under,{14.35,2,15},{14.35,-4,20},Across,.34);
		Stripe(Under,{14.4,-4,20},{13,-13,20},Across,.3);
		Stripe(Under,{13,11,19},{9,6,27},Diag,.32);
		Stripe(Copper,{14,6,15},{14.5,3,16},Diag,.38);
		Joint({11,-6,11},Across,5.4);
		Plate(Ivory,Across,{{14,3,14},{14,0,21},{13,-12,24},{10,-21,23},{12,-14,17},{15,-4,14}});
		// Two rearward blade antennae with exposed splines between shells.
		Plate(Under,Across,{{13,-2,19},{11,-20,21},{12,-36,31},{14,-12,25}});
		Plate(Ivory,Across,{{15,-4,20},{15,-11,25},{12,-36,31.5},{13,-24,25.1}},1.5);
		Plate(Pearl,Up,{{9,-5,27},{5,-18,31},{6,-40,38},{11,-22,30}});
		Stripe(Alloy,{15.4,-13,23},{14,-26,27},Across,1,.3);
		Plate(Ivory,Diag+Up,{{.1,22.2,11.2},{6,21.6,15},{12,17,18},{12,10,24},{5,5,29.6},{.28,4,30.1}},1.3,.25);
		Plate(Pearl,Diag+Up,{{9,17,20},{12,14,20.7},{14.3,6,23},{12.5,-6,27.6},{8,0,29.4}},.6,.18);
		Stripe(Navy,{12.8,12,21},{14.3,6,23},Diag+Up,.35);
		Stripe(Under,{.4,22.9,11.7},{8,20.8,15.7},Front,.47,.28);
		Stripe(Alloy,{2,16.4,23.9},{5,7.1,29.55},Front+Up,.27);
		Lathe(Copper,{13.8,1,13.2},{15.7,1,13.2},.77,-1,6);
	}
}

void FForge::Breastplate()
{
	Hull(Under,{{42,12,14,-11},{48,12,11,-10},{54,10,8,-8}});
	Lathe(Alloy,{0,0,39},{0,0,67},8,6.4);
	for(int I=0;I<5;++I) Lathe(Under,{0,0,48.+I*3},{0,0,49.+I*3},8);
	Hull(Under,{{-7,15,10,-12},{7,17,14,-14},{27,25,20,-17},{43,29,16,-17},{51,18,9,-11}});
	for(double S:{1.,-1.})
	{
		Side=S;
		Cable({12,9,43},{8,10,57},{6,3,65},1.32);
		Cable({16,7,43},{10,5,58},{8,-2,64},1.05);
		Cable({18,4,45},{15,-3,55},{9,0,64},1.56);
		Lathe(Alloy,{14,2,53},{12,1,59},1.5);
		Lathe(Copper,{9,7,53},{8.4,6.1,56},1.62);
		Lathe(Alloy,{15,0,42},{34,0,46},9,7);
		Joint({23,10,32},Front,7);
		const V D(.5,1,0);
		for(int I=0;I<3;++I)
		{
			const double Z=I*6.;
			Plate(I==2?Pearl:Navy,D,{{2,16.+I,1+Z},{15,11,6+Z},{21,3,14+Z},{15,15,12+Z},{3,19,9+Z}});
			Stripe(Alloy,{4,17.5+I,3.+Z},{14,12.6,7.+Z},D,.6);
		}
		Plate(Navy,D,{{.5,20,5},{14,17,13},{24,11,29},{20,17,38},{7,24,33},{.4,23,16}});
		Plate(Ivory,D,{{.5,24,9},{8,26,15},{12,27,26},{25,18,36},{29,10,48},{13,21,44},{9,28,36},{.6,26,16}},2.3,.75);
		Plate(Pearl,Up+Front,{{10,25,39},{25,17,42},{32,4,50},{18,-6,55},{8,5,49}});
		Plate(Pearl,Front+Up,{{3,22,45},{10,19,50},{22,14,50},{19,18,46},{10,24,43}},.9);
		Plate(Ivory,Up,{{9,11,47},{13,-5,56},{26,-12,54},{31,3,51},{23,16,46}},2);
		Plate(Under,D,{{13,26,36},{15,24,37},{17,24,36},{15,25,35}},.37,.12);
		Stripe(Copper,{14,26.5,36},{16,25,36},D,.62);
		Stripe(Navy,{8,26.4,18},{17,23.4,32},D,.45,.8);
		Stripe(Copper,{11,25.7,28},{13,24.8,30},D,1.8);
		for(int I=0;I<4;++I)
			Stripe(Seal,{13.+I*2.4,21.-I*.7,44},{15.+I*2.4,15.-I*.7,47.5},Front+Up,1.05);
	}
	Side=1;
	for(int I=0;I<5;++I)
	{
		const double W=12.-I*1.96,Y=25.+I*.92;
		const FCoat Metal[]={Alloy,Navy,Glass,Copper,Ice};
		Plate(Metal[I],Front,{{-W,Y,31+W*.7},{0,Y,31-W*1.4},{W,Y,31+W*.7}},1.,.24);
	}
	Stripe(Arc,{-3.8,30,33.8},{2.8,30,33.8},Front,.92,.23);
}

void FForge::Arm()
{
	// Clamshell over a separate actuator. The red paint follows the same
	// compound curve as the underlying panel.
	Lathe(Under,{-9,0,1},{22,0,1},12,14);
	Joint({19,0,1},Across,12);
	Lathe(Alloy,{1,0,0},{2,1,-38},8,6);
	Lathe(Navy,{1,0,-7},{2,1,-26},11,9);
	for(int I=0;I<3;++I)
	{
		const double Z=-10.-I*5;
		Lathe(Under,{3,0,Z},{3,0,Z-1.7},11.);
	}
	Cable({8,3,2},{17,7,-13},{8,5,-34},1.7);
	Plate(Pearl,Across,{{10,12,-4},{16,1,2},{16,-9,-11},{14,-7,-34},{10,1,-22}});
	Plate(Navy,Front,{{1,13,0},{13,10,-5},{12,9,-23},{1,11,-31},{-6,10,-16}});
}

void FForge::Pauldron()
{
	Plate(Navy,Front,{{-8,11,14},{9,17,15},{22,13,9},{30,7,4},{16,16,-10},{5,17,-12}},2.5);
	Plate(Pearl,Front+Up,{{-6,10,11},{3,19,15},{15,15,18},{9,23,8},{3,24,-1}},1.);
	Plate(Ivory,Front,{{-2,17,13},{3,20,14},{8,23,8},{7,25,-8},{0,22,2}},.8);
	Plate(Pearl,Across+Front,{{7,16,-10},{24,13,-4},{35,7,-8},{39,3,-26},{21,12,-16}},1.6);
	Plate(Ivory,Across,{{20,4,-13},{33,-1,2},{32,-15,-1},{24,-28,-27},{20,-13,-19}});
	for(int J=0;J<3;++J)
	{
		const V P(31+4*J,7-3*J,8+J);
		Lathe(Under,P,P+Front*1.3,.87);
		Lathe(Alloy,P+Front*1.3,P+Front*1.55,.53,-1,6);
	}
	Stripe(Seal,{25,12.7,-12},{30,10.3,-14},Front,1.3);
	Stripe(Copper,{26,13.2,-12.4},{29,11.5,-13.6},Front,.52);
	// Gently crowned splines from the pointed front corner to the trailing edge.
	const V Nose(6,27,-17), Crest(28,6,24), Tip(50,-11,8);
	auto Skin=[&](double T,double L)
	{
		const V P=FMath::Lerp(FMath::Lerp(Nose,Crest,T),FMath::Lerp(Crest,Tip,T),T);
		return P+V(-9*L,-31*L,6*L-13*L*L)+V(-7,3,7)*FMath::Sin(T*PI);
	};
	for(int I=0;I<9;++I)
	{
		const double U=I/9., W=(I+1)/9.;
		const FCoat Coating=I==3?Signal:Ivory;
		const V Out=(Skin(W,0)-Skin(U,0))^(Skin(U,0)-Skin(U,1));
		Plate(Coating,Out,{Skin(U,0),Skin(W,0),Skin(W,.59),Skin(U,.59)},2.6,.23);
		Plate(I==3?Signal:Pearl,Out,{Skin(U,.6),Skin(W,.6),Skin(W,1),Skin(U,1)},1.8,.22);
	}
	Stripe(Alloy,{27,15,9},{32,10,10},Front,.46);
	Plate(Ivory,Front,{{5,27,-17},{12,23,5},{20,18,17},{32,10,18},{48,-8,9},{30,11,7},{14,22,-9}},2.);
	Plate(Signal,Front,{{6,27.6,-16},{15,22.9,4},{23,17.7,16},{28,14.4,17},{16,22.6,-1}},.6,.18);
	Stripe(Under,{22,19,6},{27,15.1,7},Front,.31);
	Stripe(Under,{27,15.1,7},{28,14,9},Front,.3);
	Stripe(Copper,{21,20,5},{23,18.7,6},Front,.62);
	Stripe(Navy,{28,15,10.5},{31,12,15.},Front,1.);
	Stripe(Navy,{30,13.55,10.5},{33,10.6,15.},Front,.58);
	for(int I=0;I<3;++I)
		Lathe(Alloy,{12.+5*I,20.-3*I,5.+4*I},{12.+5*I,23.-3*I,5.+4*I},.63,-1,6);
}

void FForge::Limbs(FName JointName)
{
	const FString Name=JointName.ToString();
	if(Name.StartsWith(TEXT("fist")))
	{
		Lathe(Under,{0,0,5},{0,0,-8},7,6,8);
		Plate(Navy,Across,{{7,-7,4},{8,4,6},{8,6,-6},{5,-6,-9}});
		for(int I=0;I<4;++I)
		{
			const double Z=2-I*3.;
			Lathe(Alloy,{3,3,Z},{0,8,Z},1.85,1.48,7);
			Lathe(Under,{0,8,Z},{-5,4,Z},1.55,1.32,7);
		}
		Lathe(Under,{-3,-3,3},{-7,5,0},2.8,1.8);
		return;
	}
	if(Name.StartsWith(TEXT("ankle")))
	{
		Hull(Under,{{-14,10,25,-15},{-11,11,24,-15},{-5,9,20,-12},{5,7,4,-7}});
		Plate(Ivory,Up+Front,{{-9,20,-6},{-8,3,5},{6,4,6},{10,19,-5},{5,23,-7},{-5,23,-7}});
		Plate(Navy,Front,{{-10,23,-6},{0,27,-8},{10,23,-6},{8,24,-13},{-8,24,-13}});
		Joint({8,0,0},Across,5);
		return;
	}
	const bool Leg=Name.StartsWith(TEXT("knee"));
	const bool Hip=Name.StartsWith(TEXT("hip"));
	const double L=Leg?58:Hip?54:40;
	Joint({7,0,0},Across,Hip?8:9);
	Lathe(Under,{0,0,1},{0,0,-L},8,5.6);
	Lathe(Alloy,{3,-6,-4},{3,-6,-L+4},3);
	Lathe(Copper,{3,-6,-L*.73},{3,-6,-L*.68},3.6);
	Cable({-4,-5,-2},{-8,-15,-L*.34},{-5,-3,-L+3},1.35);
	Hull(Navy,{{-L+5,7,8,-10},{-L*.54,9,10,-10},{-11,9,9,-12}});
	const V D(.69,1,0);
	Plate(Ivory,D,{{1,16,-L+3},{12,10,-L+12},{13,9,-12},{5,15,-6},{-7,15,-14},{-7,14,-L+11}},1.8);
	Plate(Pearl,Across,{{10,6,-L+7},{14,5,-L*.51},{11,-6,-9},{9,-14,-24},{11,-7,-L+6}});
	Stripe(Navy,{-6,15.35,-L+12},{1,16.5,-L+5},Front,.45);
	Stripe(Alloy,{1,16.5,-L+5},{9,13,-L+14},Front,.44);
	for(int I=0;I<3;++I)
		Stripe(Navy,{-5,15.35,-16.-2*I},{-.6,15.8,-14.-2*I},Front,.75);
	Stripe(Under,{3,16.3,-10},{3,16.6,-L+8},Front,.64);
	Stripe(Signal,{5,16,-15},{12,11.6,-20},D,2.);
	for(int I=0;I<4;++I)
		Stripe(Alloy,{13,-6,-18.-I*3},{13,2,-21.-I*3},Across,1.);
	if(Leg)
	{
		Plate(Navy,Front,{{-9,10,5},{2,17,11},{11,11,5},{9,16,-9},{0,21,-15},{-6,16,-6}});
		Plate(Ivory,Front,{{-6,13,4},{1,18,8},{7,15,4},{1,22,-10}});
		Stripe(Ice,{13.2,4,-24},{12.3,1,-50},Across,.96,.42);
		Plate(Navy,Across,{{9,-8,-19},{9,-23,-42},{9,-18,-55},{10,-10,-49}});
	}
}

void FForge::Pack(FName JointName)
{
	if(JointName==TEXT("reactor"))
	{
		Hull(Navy,{{-24,13,10,-9},{-12,21,13,-13},{15,22,11,-13},{27,16,8,-9}});
		Joint({0,-12,1},-Front,12);
		Lathe(Ice,{0,-17,1},{0,-18,1},3.4);
		for(double S:{1.,-1.})
		{
			Side=S;
			Lathe(Alloy,{7,0,0},{29,-9,10},7,5);
			Lathe(Alloy,{11,0,-7},{19,-6,-28},7);
			Plate(Pearl,-Front,{{7,-12,25},{22,-13,19},{19,-15,-12},{12,-15,-24},{12,-16,6}});
			Stripe(Ice,{14,-16,12},{16,-16,-11},-Front,1.6);
		}
	}
	else if(JointName.ToString().StartsWith(TEXT("wing")))
	{
		Joint({0,-4,0},-Front,8);
		Plate(Under,-Front,{{-3,-6,-6},{4,-3,15},{56,-31,44},{33,-23,17},{11,-14,-6}},4.);
		Plate(Ivory,Front+Up,{{-5,2,2},{11,-1,20},{63,-33,52},{43,-18,29},{15,0,1}},3.);
		Plate(Pearl,-Front+Up,{{-4,-10,2},{8,-11,19},{64,-34,52},{42,-28,27},{14,-18,-2}},3.);
		Plate(Navy,-Front,{{7,-12,-6},{26,-21,16},{58,-42,25},{33,-31,3},{16,-22,-8}},3.);
		Stripe(Alloy,{5,-14,6},{57,-33,46},-Front,2.7,.28);
		Stripe(Ice,{17,-21,8},{46,-35,19},-Front,1.5,.38);
		Stripe(Ice,{14,-2,8},{46,-21,32},Front,1.1,.33);
	}
	else
	{
		Lathe(Alloy,{0,0,10},{0,0,-8},10,9);
		Lathe(Navy,{0,0,6},{0,0,-4},11.5,11);
		Lathe(Copper,{0,0,-6},{0,0,-8},10);
		Lathe(Under,{0,0,-8},{0,0,-19},8,12);
		Lathe(Ice,{0,0,-19},{0,0,-19.5},8);
		Lathe(Arc,{0,0,-19.5},{0,0,-20},4);
		for(int I=0;I<10;++I)
		{
			const V N=FRotator(0,I*36,0).Vector();
			Stripe(Alloy,N*8.5-Up*8,N*12.-Up*19,N,3.,5.);
		}
	}
}

void FForge::Carbine()
{
	Lathe(Under,{0,0,-10},{0,0,13},5,5,8);
	Lathe(Navy,{0,-26,14},{0,51,14},10,12,8);
	Lathe(Alloy,{0,38,14},{0,BarrelLength,14},4.5,3.1);
	Lathe(Under,{0,108,14},{0,126,14},5,4.6,8);
	Lathe(Ice,{0,116,14},{0,118,14},5.1);
	Lathe(Seal,{0,126,14},{0,127,14},3);
	Lathe(Under,{0,30,9},{0,25,-13},6,5,6);
	for(double S:{1.,-1.})
	{
		Side=S;
		Plate(Under,Across,{{6,-30,4},{6,-34,18},{9,12,27},{8,51,19},{8,53,6},{9,34,1},{9,-12,10}});
		Plate(Pearl,Across,{{10,-3,17},{10,8,25},{10,37,22},{10,26,12},{10,1,13}});
		Plate(Navy,Across,{{9,34,2},{9,36,20},{7,96,22},{7,86,9},{7,60,3}},5.);
		Plate(Alloy,Up,{{0,39,25},{6,40,24},{6,94,24},{0,103,21}},3.,.36);
		for(int I=0;I<7;++I)
		{
			const double Y=48+I*6.;
			Lathe(Under,{1,Y,24.7},{6,Y,24.4},1.55,1.15,6);
		}
		Stripe(Copper,{6,42,25},{6,44,25},Up,3.5);
		Stripe(Alloy,{8,41,21},{6,97,24},Up,5.);
		Stripe(Ice,{10,43,14},{7.7,90,17},Across,1.1,.51);
		for(int I=0;I<5;++I)
		{
			const double Y=I*5.;
			Stripe(Seal,{10.6,4+Y,15},{10.6,8+Y,21},Across,2.5);
			Stripe(Ice,{9.6,41+Y,6},{9.6,43+Y,11},Across,1.1);
		}
		Stripe(Copper,{8,28,23},{8,31,22},Across,2.);
	}
	Side=1;
	for(int I=0;I<9;++I)
		Lathe(Alloy,{-4,5.+I*4,25},{4,5.+I*4,25},1.27,-1,6);
	Lathe(Under,{0,-9,26},{0,11,26},4.5,-1,8);
	Lathe(Ice,{0,-10,26},{0,-9,26},2.6);
}
}

UProceduralMeshComponent* Fabricate(USceneComponent* Parent,FName Joint,const FTransform& Frame,UMaterialInterface* Finish)
{
	FForge F;
	const FString Name=Joint.ToString();
	F.Side=Name.EndsWith(TEXT("_l"))?-1.:1.;
	if(Joint==TEXT("carbine")) F.Carbine();
	else if(Joint==TEXT("head")) F.Helmet();
	else if(Joint==TEXT("torso"))
	{
		F.Breastplate();
		for(double Sign:{-1.,1.})
		{
			F.Side=Sign;
			const int Start=F.Positions.Num();
			F.Pauldron();
			for(int I=Start;I<F.Positions.Num();++I) F.Positions[I]+=V(30*Sign,0,46);
		}
	}
	else if(Name.StartsWith(TEXT("shoulder"))) F.Arm();
	else if(Joint==TEXT("body"))
	{
		F.Hull(Navy,{{114,13,11,-10},{124,21,16,-14},{137,19,15,-13}});
		for(double S:{-1.,1.})
		{
			F.Side=S;
			F.Plate(Ivory,Front,{{2,19,125},{18,15,131},{25,13,104},{10,17,110}});
			F.Plate(Pearl,Across,{{21,11,130},{19,-13,132},{28,-15,103},{25,11,109}});
			F.Stripe(Under,{7,19,118},{19,16,121},Front,1.);
		}
	}
	else if(Joint==TEXT("reactor")||Name.StartsWith(TEXT("thruster"))||Name.StartsWith(TEXT("wing"))) F.Pack(Joint);
	else F.Limbs(Joint);
	auto* Mesh=NewObject<UProceduralMeshComponent>(Parent->GetOwner());
	Mesh->SetupAttachment(Parent,Joint==TEXT("carbine")?NAME_None:Joint);
	Mesh->SetRelativeTransform(Frame);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCanEverAffectNavigation(false);
	Mesh->CreateMeshSection(0,F.Positions,F.Indices,F.Normals,F.Local,F.Mask,{},{},F.Paint,F.Tangents,false);
	Mesh->SetMaterial(0,Finish);
	Mesh->SetRenderCustomDepth(true);
	Parent->GetOwner()->AddInstanceComponent(Mesh);
	Mesh->RegisterComponent();
	return Mesh;
}
}
