#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "PulseHUD.generated.h"

class APulsebreakGameMode;
class AMechPawn;
class UFont;
class UMaterialInterface;
class UMaterialInstanceDynamic;

enum class EPBFace : uint8 { Cond, CondMed, Mono, Body, MonoBold };

// STORMWALL HUD. Canvas text (Barlow Condensed / IBM Plex Mono / Barlow) plus
// anti-aliased signed-distance shapes from M_UISDF (cut-corner panels, arcs,
// diamonds, capsule lines, gradients, vignettes) drawn through a per-frame
// pool of material instances. Draws every screen: title, how to play, combat
// HUD, world overlays, upgrade draft, pause and results.
UCLASS()
class PULSEBREAKUE_API APulseHUD : public AHUD
{
	GENERATED_BODY()

public:
	APulseHUD();
	virtual void DrawHUD() override;

private:
	UPROPERTY() TObjectPtr<UTexture2D> Portrait;
	UPROPERTY() TObjectPtr<UTexture2D> Modules;
	void Backdrop(bool bGuardian = false);
	UPROPERTY() TMap<int32, TObjectPtr<UFont>> Fonts;
	UPROPERTY() TObjectPtr<UMaterialInterface> SdfMat;
	UPROPERTY() TArray<TObjectPtr<UMaterialInstanceDynamic>> Pool;
	int32 PoolUsed = 0;
	float U = 1.0f;     // pixels per reference unit (reference height = 900)
	float RW = 1440.0f; // reference width
	float Clock = 0.0f; // real seconds
	int32 LastScore = 0;
	float ScorePop = 0.0f;
	int32 LastCombo = 0;
	float ComboPop = 0.0f;
	float HullGhost = 1.0f;
	float LastClock = 0.0f;

	// ---- text
	UFont* GetFont(EPBFace Face, float Px);
	float Text(const FString& S, float X, float Y, EPBFace Face, float Px, const FLinearColor& C, int32 Align = 0, bool bShadow = true, float Scale = 1.0f);
	float Tracked(const FString& S, float X, float Y, EPBFace Face, float Px, const FLinearColor& C, float Track, int32 Align = 0, bool bShadow = true);
	FVector2D Measure(const FString& S, EPBFace Face, float Px);
	float MeasureTracked(const FString& S, EPBFace Face, float Px, float Track);
	TArray<FString> Wrap(const FString& S, EPBFace Face, float Px, float MaxW);

	// ---- SDF shapes (reference units)
	UMaterialInstanceDynamic* Mid();
	void Sdf(float X, float Y, float W, float H, int32 Shape, const FLinearColor& P1, const FLinearColor& P2, const FLinearColor& Fill, const FLinearColor& Line);
	void Box(float X, float Y, float W, float H, const FLinearColor& Fill, const FLinearColor& Line = FLinearColor::Transparent, float Border = 0.0f, float Glow = 0.0f, float CutTL = 0.0f, float CutTR = 0.0f, float CutBR = 0.0f, float CutBL = 0.0f);
	void Arc(float CX, float CY, float R, float Thick, float A0, float A1, const FLinearColor& Fill, const FLinearColor& Track = FLinearColor::Transparent, int32 Segs = 0, float Gap = 0.0f, float Glow = 0.0f);
	void Disc(float CX, float CY, float R, const FLinearColor& C, float Power = 1.5f);
	void Vignette(const FLinearColor& C, float Inner, float Outer, float Power = 1.6f);
	void Grad(float X, float Y, float W, float H, const FLinearColor& C0, const FLinearColor& C1, bool bVertical, float Power = 1.0f);
	void Diamond(float CX, float CY, float R, const FLinearColor& Fill, const FLinearColor& Line = FLinearColor::Transparent, float Border = 0.0f, float Glow = 0.0f);
	void SLine(float X1, float Y1, float X2, float Y2, float Thick, const FLinearColor& C, float Glow = 0.0f);
	void Rect(float X, float Y, float W, float H, const FLinearColor& C);

	// ---- widgets
	float KeyCap(float X, float Y, const FString& Key, float Px = 12.0f, bool bLit = false);
	void Icon(FName Id, float CX, float CY, float Size, const FLinearColor& C);
	void RoleIcon(FName Kind, float CX, float CY, float Size, const FLinearColor& C);
	void Legend(float X, float Y, const TArray<TPair<FString, FString>>& Items, int32 Align = 0);
	void Scrim(float Strength, bool bLeft);

	// ---- screens
	void DrawTitle(APulsebreakGameMode* GM);
	void DrawHowTo(APulsebreakGameMode* GM);
	void DrawWorld(APulsebreakGameMode* GM, AMechPawn* P);
	void DrawPlayerRing(APulsebreakGameMode* GM, AMechPawn* P);
	void DrawCombat(APulsebreakGameMode* GM, AMechPawn* P);
	void DrawAbilities(APulsebreakGameMode* GM, AMechPawn* P);
	void DrawAnnouncement(APulsebreakGameMode* GM);
	void DrawHint(APulsebreakGameMode* GM, AMechPawn* P);
	void DrawUpgrade(APulsebreakGameMode* GM);
	void DrawPause(APulsebreakGameMode* GM);
	void DrawResults(APulsebreakGameMode* GM);
};
