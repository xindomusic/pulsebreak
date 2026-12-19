#pragma once

#include "CoreMinimal.h"

// Shared Pulsebreak definitions: run phases, upgrade catalogue, palette.
enum class EPBPhase : uint8
{
	Title,
	Playing,
	Upgrade,
	Results,
};

// Per-frame motion state the pawn publishes for the procedural animator.
struct FPBMotion
{
	FVector2D LocalVel = FVector2D::ZeroVector; // cm/s in the facing frame (X fwd, Y right)
	float AimYaw = 0.0f;   // target bearing relative to facing (deg, + = right)
	bool bAiming = false;
	float DashT = -1.0f;   // 0..1 through a dash, < 0 when not dashing
	FVector2D DashDir = FVector2D(1.0f, 0.0f); // local
	bool bAir = false;
	bool bGlide = false;
	float Altitude = 0.f;
	float VertVel = 0.0f;
	float AirTime = 0.0f;
	float Bank = 0.f;
	float Recoil = 0.0f;   // 1 on shot, decays
	float Cast = 0.0f;     // 1 on pulse, decays over ~0.5 s
	float Hit = 0.0f;
	FVector2D HitDir = FVector2D(1.0f, 0.0f);
	float Land = 0.0f;
	float Charge = 0.0f;
	float Boost = 0.0f;    // 0..1 boost-skate weight
	bool bTitle = false;
};

struct FPBUpgrade
{
	FName Id;
	const TCHAR* Name;
	const TCHAR* Family; // WEAPON / REACTOR / FRAME
	const TCHAR* Desc;
};

namespace PB
{
	inline const TArray<FPBUpgrade>& Upgrades()
	{
		static const TArray<FPBUpgrade> List = {
			{TEXT("Rapid"), TEXT("RAPID CYCLER"), TEXT("WEAPON"), TEXT("Carbine fires 18% faster per mark.")},
			{TEXT("Twin"), TEXT("SPLIT BARREL"), TEXT("WEAPON"), TEXT("+1 bolt per mark in a tight fan.")},
			{TEXT("Heavy"), TEXT("HEAVY SLUGS"), TEXT("WEAPON"), TEXT("+30% bolt damage per mark.")},
			{TEXT("Capacitor"), TEXT("STORM CAPACITOR"), TEXT("REACTOR"), TEXT("Harvested shots give +40% charge.")},
			{TEXT("Overload"), TEXT("OVERLOAD COIL"), TEXT("REACTOR"), TEXT("Pulse radius +18%, damage +20%.")},
			{TEXT("Chain"), TEXT("CHAIN REACTION"), TEXT("REACTOR"), TEXT("Kills detonate, hitting nearby machines.")},
			{TEXT("Plating"), TEXT("CERAMIC PLATING"), TEXT("FRAME"), TEXT("+20 max hull and repair 20 now.")},
			{TEXT("Servo"), TEXT("SERVO THRUSTERS"), TEXT("FRAME"), TEXT("Dash recharges 20% faster. Mk2: 2 charges.")},
			{TEXT("Life"), TEXT("LIFE CIRCUIT"), TEXT("FRAME"), TEXT("Repair 2 hull per kill per mark.")},
			{TEXT("Pierce"), TEXT("PIERCER ROUNDS"), TEXT("WEAPON"), TEXT("Bolts punch through +1 machine per mark.")},
			{TEXT("Siphon"), TEXT("STORM SIPHON"), TEXT("REACTOR"), TEXT("Every pulse kill refunds 6 charge per mark. Chain your blasts.")},
			{TEXT("Shock"), TEXT("SHOCK DASH"), TEXT("FRAME"), TEXT("Dashes end in a stunning shockwave. Dash INTO the crowd.")},
			{TEXT("Ricochet"), TEXT("STORM RICOCHET"), TEXT("REACTOR"), TEXT("Every harvested shot is fired back as a seeking storm bolt.")},
			{TEXT("Arc"), TEXT("ARC DASH"), TEXT("FRAME"), TEXT("Dashing through machines electrocutes them. Dash is now a weapon.")},
			{TEXT("Magnet"), TEXT("STORM MAGNET"), TEXT("REACTOR"), TEXT("Harvest reach +35% per mark and every stolen shot gives +3 charge.")},
			{TEXT("Overcharge"), TEXT("OVERCHARGED BORE"), TEXT("WEAPON"), TEXT("While charge is at tier III+, bolts deal +40% per mark. Hold your storm.")},
		};
		return List;
	}

	inline const FPBUpgrade* FindUpgrade(FName Id)
	{
		for (const FPBUpgrade& U : Upgrades())
		{
			if (U.Id == Id) return &U;
		}
		return nullptr;
	}

	// Solid cover on the deck (shared with Content/Python/setup_assets.py).
	struct FObstacle { float X, Y, HalfX, HalfY; bool bRound; };
	inline const TArray<FObstacle>& Obstacles()
	{
		static const TArray<FObstacle> List = {
			{-1000.0f, 700.0f, 120.0f, 120.0f, true}, {1000.0f, 700.0f, 120.0f, 120.0f, true},
			{-1000.0f, -700.0f, 120.0f, 120.0f, true}, {1000.0f, -700.0f, 120.0f, 120.0f, true},
			{-1650.0f, 0.0f, 60.0f, 260.0f, false}, {1650.0f, 0.0f, 60.0f, 260.0f, false},
			{0.0f, 1500.0f, 260.0f, 60.0f, false},
		};
		return List;
	}
	// Push a circle (XY) out of every obstacle. Returns true if it touched one.
	inline bool ResolveObstacles(FVector& Loc, float Radius)
	{
		bool bHit = false;
		for (const FObstacle& O : Obstacles())
		{
			if (O.bRound)
			{
				const FVector2D D(Loc.X - O.X, Loc.Y - O.Y);
				const float Min = O.HalfX + Radius;
				const float L = D.Size();
				if (L < Min)
				{
					const FVector2D N = L > 1.0f ? D / L : FVector2D(1, 0);
					Loc.X = O.X + N.X * Min;
					Loc.Y = O.Y + N.Y * Min;
					bHit = true;
				}
			}
			else
			{
				const float CX = FMath::Clamp(Loc.X, O.X - O.HalfX, O.X + O.HalfX);
				const float CY = FMath::Clamp(Loc.Y, O.Y - O.HalfY, O.Y + O.HalfY);
				const FVector2D D(Loc.X - CX, Loc.Y - CY);
				const float L = D.Size();
				if (L < Radius)
				{
					FVector2D N = L > 1.0f ? D / L : FVector2D(Loc.X < O.X ? -1.0f : 1.0f, 0.0f);
					Loc.X = CX + N.X * Radius;
					Loc.Y = CY + N.Y * Radius;
					bHit = true;
				}
			}
		}
		return bHit;
	}
	// Does a point (shot) sit inside any obstacle?
	inline bool PointBlocked(const FVector& P)
	{
		if (P.Z > 260.0f) return false;
		for (const FObstacle& O : Obstacles())
		{
			if (O.bRound ? FVector2D::Distance(FVector2D(P.X, P.Y), FVector2D(O.X, O.Y)) < O.HalfX
				: (FMath::Abs(P.X - O.X) < O.HalfX && FMath::Abs(P.Y - O.Y) < O.HalfY)) return true;
		}
		return false;
	}

	// Family resonance: 4 marks inside one family unlocks a once-per-run bonus.
	inline const TCHAR* ResonanceName(const TCHAR* Family)
	{
		if (FCString::Strcmp(Family, TEXT("WEAPON")) == 0) return TEXT("OVERCLOCK");
		if (FCString::Strcmp(Family, TEXT("REACTOR")) == 0) return TEXT("STORM HEART");
		return TEXT("AEGIS FRAME");
	}
	inline const TCHAR* ResonanceDesc(const TCHAR* Family)
	{
		if (FCString::Strcmp(Family, TEXT("WEAPON")) == 0) return TEXT("+1 bolt, +15% fire rate");
		if (FCString::Strcmp(Family, TEXT("REACTOR")) == 0) return TEXT("Every pulse fires one tier higher");
		return TEXT("+1 dash charge, dashes leave a brief shield");
	}

	// STORMWALL palette (sRGB authored, converted to linear for Canvas).
	// Friend is cold (storm cyan / white), foe is hot (amber / crimson).
	inline FLinearColor Bone() { return FLinearColor(FColor(238, 242, 245)); }
	inline FLinearColor BoneDim() { return FLinearColor(FColor(170, 182, 194)); }
	inline FLinearColor Mist() { return FLinearColor(FColor(170, 182, 194)); }
	inline FLinearColor Storm() { return FLinearColor(FColor(92, 225, 255)); }
	inline FLinearColor Volt() { return FLinearColor(FColor(230, 251, 255)); }
	inline FLinearColor Amber() { return FLinearColor(FColor(255, 138, 31)); }
	inline FLinearColor Crimson() { return FLinearColor(FColor(255, 45, 74)); }
	inline FLinearColor Violet() { return FLinearColor(FColor(169, 139, 255)); }
	inline FLinearColor Signal() { return Amber(); }
	inline FLinearColor Gold() { return FLinearColor(FColor(255, 194, 74)); }
	inline FLinearColor Ice() { return Storm(); }
	inline FLinearColor Red() { return Crimson(); }
	inline FLinearColor Slate() { return FLinearColor(FColor(52, 64, 78)); }
	inline FLinearColor Steel(float A = 1.0f) { FLinearColor C(FColor(26, 33, 41)); C.A = A; return C; }
	inline FLinearColor Ink(float A = 0.78f) { FLinearColor C(FColor(7, 9, 13)); C.A = A; return C; }
	// Additive-FX friendly linear colours (HDR emissive, not for UI).
	inline FLinearColor FXStorm() { return FLinearColor(0.25f, 0.75f, 1.0f); }
	inline FLinearColor FXVolt() { return FLinearColor(0.75f, 0.92f, 1.0f); }
	inline FLinearColor FXAmber() { return FLinearColor(1.0f, 0.42f, 0.06f); }
	inline FLinearColor RoleColor(FName Kind)
	{
		if (Kind == TEXT("charger")) return Crimson();
		if (Kind == TEXT("bruiser")) return FLinearColor(FColor(255, 176, 46));
		if (Kind == TEXT("splitter") || Kind == TEXT("mite")) return FLinearColor(FColor(255, 79, 160));
		if (Kind == TEXT("boss")) return Crimson();
		return Amber(); // gunner
	}
	inline FLinearColor FamilyColor(const TCHAR* Family)
	{
		if (FCString::Strcmp(Family, TEXT("WEAPON")) == 0) return Gold();
		if (FCString::Strcmp(Family, TEXT("REACTOR")) == 0) return Violet();
		return Storm();
	}
}
