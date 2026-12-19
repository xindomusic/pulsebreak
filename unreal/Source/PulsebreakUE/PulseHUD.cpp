#include "PulseHUD.h"
#include "MechPawn.h"
#include "EnemyActor.h"
#include "PulsebreakGameMode.h"
#include "PulseTypes.h"
#include "Engine/Canvas.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/Font.h"
#include "Engine/Texture2D.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/Paths.h"

static const TCHAR* RomanN(int32 N)
{
	static const TCHAR* R[] = {TEXT("0"), TEXT("I"), TEXT("II"), TEXT("III"), TEXT("IV"), TEXT("V")};
	return R[FMath::Clamp(N, 0, 5)];
}

static FLinearColor WithA(FLinearColor C, float A)
{
	C.A = A;
	return C;
}

static float EaseOut(float T)
{
	T = FMath::Clamp(T, 0.0f, 1.0f);
	return 1.0f - FMath::Pow(1.0f - T, 3.0f);
}

static FString Grouped(int32 N)
{
	FString Raw = FString::FromInt(FMath::Abs(N));
	FString Out;
	for (int32 i = 0; i < Raw.Len(); ++i)
	{
		if (i > 0 && (Raw.Len() - i) % 3 == 0) Out.AppendChar(TEXT(','));
		Out.AppendChar(Raw[i]);
	}
	return N < 0 ? TEXT("-") + Out : Out;
}

static const TCHAR* RankFor(const APulsebreakGameMode* GM)
{
	const int32 S = GM->Score;
	if (!GM->bVictory) return GM->EndTime < 120.0f ? TEXT("D") : TEXT("C");
	return S >= 30000 ? TEXT("S") : (S >= 18000 ? TEXT("A") : TEXT("B"));
}

APulseHUD::APulseHUD()
{
}

// ---------------------------------------------------------------------------
// Text

UFont* APulseHUD::GetFont(EPBFace Face, float Px)
{
	const int32 Size = FMath::Max(6, FMath::RoundToInt(Px * U * 0.75f)); // px -> pt at 96 dpi
	const int32 Key = int32(Face) * 10000 + Size;
	if (TObjectPtr<UFont>* Found = Fonts.Find(Key)) return Found->Get();
	static const TCHAR* Files[] = {
		TEXT("BarlowCondensed-SemiBold.ttf"), TEXT("BarlowCondensed-Medium.ttf"),
		TEXT("IBMPlexMono-Medium.ttf"), TEXT("Barlow-Medium.ttf"), TEXT("IBMPlexMono-SemiBold.ttf")};
	UFont* F = NewObject<UFont>(this);
	F->FontCacheType = EFontCacheType::Runtime;
	F->LegacyFontSize = Size;
	const FString Path = FPaths::ProjectContentDir() / TEXT("Fonts") / Files[int32(Face)];
	F->GetMutableInternalCompositeFont().DefaultTypeface.Fonts.Add(FTypefaceEntry(TEXT("Regular"), Path, EFontHinting::Default, EFontLoadingPolicy::LazyLoad));
	Fonts.Add(Key, F);
	return F;
}

FVector2D APulseHUD::Measure(const FString& S, EPBFace Face, float Px)
{
	float W = 0, H = 0;
	GetTextSize(S, W, H, GetFont(Face, Px), 1.0f);
	return FVector2D(W / U, H / U);
}

float APulseHUD::Text(const FString& S, float X, float Y, EPBFace Face, float Px, const FLinearColor& C, int32 Align, bool bShadow, float Scale)
{
	if (C.A <= 0.004f || S.IsEmpty()) return Measure(S, Face, Px).X;
	UFont* F = GetFont(Face, Px);
	float W = 0, H = 0;
	GetTextSize(S, W, H, F, Scale);
	float PX = X * U;
	float PY = Y * U;
	if (Scale != 1.0f)
	{
		float W1 = 0, H1 = 0;
		GetTextSize(S, W1, H1, F, 1.0f);
		PY -= (H - H1) * 0.5f; // grow around the line centre
	}
	if (Align == 1) PX -= W * 0.5f;
	else if (Align == 2) PX -= W;
	if (bShadow) DrawText(S, FLinearColor(0, 0, 0, 0.6f * C.A), PX + 1.0f * U, PY + 2.0f * U, F, Scale);
	DrawText(S, C, PX, PY, F, Scale);
	return W / U;
}

float APulseHUD::MeasureTracked(const FString& S, EPBFace Face, float Px, float Track)
{
	float W = 0.0f;
	for (int32 i = 0; i < S.Len(); ++i)
	{
		W += Measure(S.Mid(i, 1), Face, Px).X + (i + 1 < S.Len() ? Track : 0.0f);
	}
	return W;
}

float APulseHUD::Tracked(const FString& S, float X, float Y, EPBFace Face, float Px, const FLinearColor& C, float Track, int32 Align, bool bShadow)
{
	const float W = MeasureTracked(S, Face, Px, Track);
	float CX = X - (Align == 1 ? W * 0.5f : (Align == 2 ? W : 0.0f));
	if (C.A <= 0.004f) return W;
	for (int32 i = 0; i < S.Len(); ++i)
	{
		const FString Ch = S.Mid(i, 1);
		const float CW = Measure(Ch, Face, Px).X;
		if (Ch != TEXT(" ")) Text(Ch, CX, Y, Face, Px, C, 0, bShadow);
		CX += CW + Track;
	}
	return W;
}

TArray<FString> APulseHUD::Wrap(const FString& S, EPBFace Face, float Px, float MaxW)
{
	TArray<FString> Words, Lines;
	S.ParseIntoArray(Words, TEXT(" "));
	FString Cur;
	for (const FString& W : Words)
	{
		const FString Try = Cur.IsEmpty() ? W : Cur + TEXT(" ") + W;
		if (Measure(Try, Face, Px).X > MaxW && !Cur.IsEmpty()) { Lines.Add(Cur); Cur = W; }
		else Cur = Try;
	}
	if (!Cur.IsEmpty()) Lines.Add(Cur);
	return Lines;
}

// ---------------------------------------------------------------------------
// SDF shapes

UMaterialInstanceDynamic* APulseHUD::Mid()
{
	if (!SdfMat) return nullptr;
	if (PoolUsed < Pool.Num()) return Pool[PoolUsed++];
	UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(SdfMat, this);
	Pool.Add(M);
	PoolUsed++;
	return M;
}

void APulseHUD::Sdf(float X, float Y, float W, float H, int32 Shape, const FLinearColor& P1, const FLinearColor& P2, const FLinearColor& Fill, const FLinearColor& Line)
{
	if (W <= 0.0f || H <= 0.0f) return;
	UMaterialInstanceDynamic* M = Mid();
	if (!M) return;
	M->SetScalarParameterValue(TEXT("Shape"), float(Shape));
	M->SetVectorParameterValue(TEXT("Size"), FLinearColor(W * U, H * U, 0.0f, 0.0f));
	M->SetVectorParameterValue(TEXT("P1"), P1);
	M->SetVectorParameterValue(TEXT("P2"), P2);
	M->SetVectorParameterValue(TEXT("FillC"), Fill);
	M->SetVectorParameterValue(TEXT("LineC"), Line);
	DrawMaterial(M, X * U, Y * U, W * U, H * U, 0.0f, 0.0f, 1.0f, 1.0f);
}

void APulseHUD::Box(float X, float Y, float W, float H, const FLinearColor& Fill, const FLinearColor& Line, float Border, float Glow, float CutTL, float CutTR, float CutBR, float CutBL)
{
	if (Fill.A <= 0.004f && (Line.A <= 0.004f || (Border <= 0.0f && Glow <= 0.0f))) return;
	const float M = Glow > 0.0f ? Glow * 3.0f : 1.5f;
	Sdf(X - M, Y - M, W + 2 * M, H + 2 * M, 0,
		FLinearColor(W * 0.5f * U, H * 0.5f * U, Border * U, Glow * U),
		FLinearColor(CutTL * U, CutTR * U, CutBR * U, CutBL * U), Fill, Line);
}

void APulseHUD::Arc(float CX, float CY, float R, float Thick, float A0, float A1, const FLinearColor& Fill, const FLinearColor& Track, int32 Segs, float Gap, float Glow)
{
	if (Fill.A <= 0.004f && Track.A <= 0.004f) return;
	const float M = R + (Glow > 0.0f ? Glow * 3.0f : 0.0f) + 2.0f;
	Sdf(CX - M, CY - M, 2 * M, 2 * M, 1,
		FLinearColor(R * U, Thick * U, A0, A1),
		FLinearColor(float(Segs), Gap * U, Glow * U, Track.A > 0.004f ? 1.0f : 0.0f), Fill, Track);
}

void APulseHUD::Disc(float CX, float CY, float R, const FLinearColor& C, float Power)
{
	if (C.A <= 0.004f) return;
	Sdf(CX - R, CY - R, 2 * R, 2 * R, 2, FLinearColor(R * U, Power, 0, 0), FLinearColor::Transparent, C, C);
}

void APulseHUD::Vignette(const FLinearColor& C, float Inner, float Outer, float Power)
{
	if (C.A <= 0.004f) return;
	Sdf(0, 0, RW, 900, 3, FLinearColor(Inner, Outer, Power, 0), FLinearColor::Transparent, C, C);
}

void APulseHUD::Grad(float X, float Y, float W, float H, const FLinearColor& C0, const FLinearColor& C1, bool bVertical, float Power)
{
	if (C0.A <= 0.004f && C1.A <= 0.004f) return;
	Sdf(X, Y, W, H, 4, FLinearColor(bVertical ? 1.0f : 0.0f, Power, 0, 0), FLinearColor::Transparent, C0, C1);
}

void APulseHUD::Diamond(float CX, float CY, float R, const FLinearColor& Fill, const FLinearColor& Line, float Border, float Glow)
{
	const float M = R + (Glow > 0.0f ? Glow * 3.0f : 0.0f) + 2.0f;
	Sdf(CX - M, CY - M, 2 * M, 2 * M, 5, FLinearColor(R * U, 0, Border * U, Glow * U), FLinearColor::Transparent, Fill, Line);
}

void APulseHUD::SLine(float X1, float Y1, float X2, float Y2, float Thick, const FLinearColor& C, float Glow)
{
	if (C.A <= 0.004f) return;
	const float Pad = Thick + (Glow > 0.0f ? Glow * 3.0f : 0.0f) + 2.0f;
	const float MinX = FMath::Min(X1, X2) - Pad, MinY = FMath::Min(Y1, Y2) - Pad;
	const float W = FMath::Abs(X2 - X1) + 2 * Pad, H = FMath::Abs(Y2 - Y1) + 2 * Pad;
	const float CX = MinX + W * 0.5f, CY = MinY + H * 0.5f;
	Sdf(MinX, MinY, W, H, 6, FLinearColor((X1 - CX) * U, (Y1 - CY) * U, (X2 - CX) * U, (Y2 - CY) * U),
		FLinearColor(Thick * U, Glow * U, 0, 0), C, C);
}

void APulseHUD::Rect(float X, float Y, float W, float H, const FLinearColor& C)
{
	if (C.A <= 0.004f) return;
	DrawRect(C, X * U, Y * U, W * U, H * U);
}

// ---------------------------------------------------------------------------
// Widgets

float APulseHUD::KeyCap(float X, float Y, const FString& Key, float Px, bool bLit)
{
	const FVector2D Sz = Measure(Key, EPBFace::MonoBold, Px);
	const float W = FMath::Max(Sz.X + 14.0f, Px + 12.0f);
	const float H = Px + 11.0f;
	const FLinearColor Edge = bLit ? PB::Storm() : WithA(PB::Bone(), 0.55f);
	Box(X, Y, W, H, bLit ? WithA(PB::Storm(), 0.18f) : PB::Ink(0.7f), Edge, 1.0f, bLit ? 5.0f : 0.0f, 0, 0, 4, 0);
	Text(Key, X + W * 0.5f, Y + (H - Sz.Y) * 0.5f, EPBFace::MonoBold, Px, bLit ? PB::Volt() : PB::Bone(), 1, false);
	return W;
}

void APulseHUD::Legend(float X, float Y, const TArray<TPair<FString, FString>>& Items, int32 Align)
{
	float Total = 0.0f;
	for (const TPair<FString, FString>& It : Items)
	{
		const float KW = FMath::Max(Measure(It.Key, EPBFace::MonoBold, 13).X + 14.0f, 23.0f);
		Total += KW + 8.0f + MeasureTracked(It.Value, EPBFace::Mono, 13, 2.0f) + 26.0f;
	}
	float CX = Align == 1 ? X - Total * 0.5f : (Align == 2 ? X - Total : X);
	for (const TPair<FString, FString>& It : Items)
	{
		CX += KeyCap(CX, Y, It.Key, 13) + 8.0f;
		CX += Tracked(It.Value, CX, Y + 4.0f, EPBFace::Mono, 13, PB::Mist(), 2.0f) + 26.0f;
	}
}

void APulseHUD::Scrim(float Strength, bool bLeft)
{
	Rect(0, 0, RW, 900, PB::Ink(0.42f * Strength));
	if (bLeft) Grad(0, 0, RW * 0.62f, 900, PB::Ink(0.9f * Strength), PB::Ink(0.0f), false, 0.8f);
	Vignette(PB::Ink(0.85f * Strength), 0.35f, 1.35f, 1.4f);
}

void APulseHUD::Icon(FName Id, float CX, float CY, float S, const FLinearColor& C)
{
	const float H = S * 0.5f;
	const float T = FMath::Max(1.6f, S * 0.075f);
	auto L = [&](float X1, float Y1, float X2, float Y2, float K = 1.0f)
	{
		SLine(CX + X1 * H, CY + Y1 * H, CX + X2 * H, CY + Y2 * H, T * K, C);
	};
	if (Id == TEXT("Rapid"))
	{
		for (int32 i = 0; i < 3; ++i)
		{
			const float X = -0.75f + i * 0.5f;
			L(X, -0.5f, X + 0.42f, 0.0f);
			L(X + 0.42f, 0.0f, X, 0.5f);
		}
	}
	else if (Id == TEXT("Twin"))
	{
		for (int32 i = -1; i <= 1; ++i) L(-0.7f, 0.0f, 0.75f, i * 0.6f);
		Diamond(CX - H * 0.7f, CY, H * 0.16f, C);
	}
	else if (Id == TEXT("Heavy"))
	{
		Box(CX - H * 0.65f, CY - H * 0.3f, H * 0.95f, H * 0.6f, C, FLinearColor::Transparent, 0, 0, 0, H * 0.2f, H * 0.2f, 0);
		L(0.42f, -0.3f, 0.78f, 0.0f);
		L(0.78f, 0.0f, 0.42f, 0.3f);
	}
	else if (Id == TEXT("Capacitor"))
	{
		L(0.18f, -0.8f, -0.32f, 0.05f);
		L(-0.32f, 0.05f, 0.32f, -0.05f);
		L(0.32f, -0.05f, -0.18f, 0.8f);
	}
	else if (Id == TEXT("Overload"))
	{
		Arc(CX, CY, H * 0.3f, T, 0, 1, C);
		Arc(CX, CY, H * 0.58f, T * 0.85f, 0, 1, WithA(C, C.A * 0.8f));
		Arc(CX, CY, H * 0.85f, T * 0.7f, 0, 1, WithA(C, C.A * 0.5f), FLinearColor::Transparent, 8, T * 1.6f);
	}
	else if (Id == TEXT("Chain"))
	{
		Arc(CX - H * 0.42f, CY + H * 0.24f, H * 0.3f, T, 0, 1, C);
		Arc(CX + H * 0.42f, CY + H * 0.24f, H * 0.3f, T, 0, 1, C);
		Arc(CX, CY - H * 0.42f, H * 0.3f, T, 0, 1, C);
	}
	else if (Id == TEXT("Plating"))
	{
		for (int32 i = 0; i < 6; ++i)
		{
			const float A0 = PI / 6.0f + i * PI / 3.0f, A1 = PI / 6.0f + (i + 1) * PI / 3.0f;
			L(FMath::Cos(A0) * 0.75f, FMath::Sin(A0) * 0.75f, FMath::Cos(A1) * 0.75f, FMath::Sin(A1) * 0.75f);
		}
		Diamond(CX, CY, H * 0.28f, C);
	}
	else if (Id == TEXT("Servo"))
	{
		L(-0.15f, 0.0f, 0.75f, 0.0f);
		L(0.4f, -0.35f, 0.75f, 0.0f);
		L(0.4f, 0.35f, 0.75f, 0.0f);
		for (int32 i = -1; i <= 1; ++i) SLine(CX - H * 0.85f, CY + i * H * 0.3f, CX - H * 0.4f, CY + i * H * 0.3f, T * 0.8f, WithA(C, C.A * 0.6f));
	}
	else if (Id == TEXT("Pierce"))
	{
		L(-0.85f, 0.0f, 0.85f, 0.0f);
		L(0.5f, -0.32f, 0.85f, 0.0f);
		L(0.5f, 0.32f, 0.85f, 0.0f);
		SLine(CX - H * 0.35f, CY - H * 0.6f, CX - H * 0.35f, CY + H * 0.6f, T * 0.9f, WithA(C, C.A * 0.6f));
		SLine(CX + H * 0.1f, CY - H * 0.6f, CX + H * 0.1f, CY + H * 0.6f, T * 0.9f, WithA(C, C.A * 0.6f));
	}
	else if (Id == TEXT("Siphon"))
	{
		Arc(CX, CY, H * 0.8f, T, 0, 1, C);
		for (int32 i = 0; i < 4; ++i)
		{
			const float A = PI * 0.5f * i + PI * 0.25f;
			L(FMath::Cos(A) * 0.68f, FMath::Sin(A) * 0.68f, FMath::Cos(A) * 0.22f, FMath::Sin(A) * 0.22f);
		}
	}
	else if (Id == TEXT("Shock"))
	{
		L(-0.9f, 0.45f, 0.05f, -0.05f);
		Arc(CX + H * 0.32f, CY - H * 0.22f, H * 0.46f, T, 0, 1, C);
		Arc(CX + H * 0.32f, CY - H * 0.22f, H * 0.2f, T, 0, 1, C);
	}
	else if (Id == TEXT("Ricochet"))
	{
		L(-0.8f, 0.6f, 0.0f, -0.4f);
		L(0.0f, -0.4f, 0.8f, 0.3f);
		L(0.8f, 0.3f, 0.45f, 0.32f);
		L(0.8f, 0.3f, 0.74f, -0.04f);
		Diamond(CX, CY - H * 0.4f, H * 0.16f, C);
	}
	else if (Id == TEXT("Arc"))
	{
		L(-0.85f, 0.35f, 0.6f, 0.35f);
		L(0.35f, 0.05f, 0.75f, 0.35f);
		L(-0.3f, -0.7f, 0.05f, -0.15f);
		L(0.05f, -0.15f, -0.15f, -0.05f);
		L(-0.15f, -0.05f, 0.2f, 0.45f);
	}
	else if (Id == TEXT("Magnet"))
	{
		Arc(CX, CY + H * 0.1f, H * 0.62f, T * 1.6f, 0.75f, 1.0f, C);
		Arc(CX, CY + H * 0.1f, H * 0.62f, T * 1.6f, 0.0f, 0.25f, C);
		L(-0.62f, 0.1f, -0.62f, 0.7f, 1.6f);
		L(0.62f, 0.1f, 0.62f, 0.7f, 1.6f);
		Diamond(CX, CY - H * 0.15f, H * 0.14f, C);
	}
	else if (Id == TEXT("Overcharge"))
	{
		L(-0.85f, 0.0f, 0.55f, 0.0f, 1.8f);
		L(0.3f, -0.32f, 0.75f, 0.0f);
		L(0.3f, 0.32f, 0.75f, 0.0f);
		Arc(CX - H * 0.35f, CY, H * 0.42f, T, 0.0f, 1.0f, WithA(C, C.A * 0.6f), FLinearColor::Transparent, 6, T * 1.4f);
	}
	else if (Id == TEXT("Life"))
	{
		L(0.0f, -0.62f, 0.0f, 0.62f, 2.2f);
		L(-0.62f, 0.0f, 0.62f, 0.0f, 2.2f);
	}
}

void APulseHUD::RoleIcon(FName Kind, float CX, float CY, float S, const FLinearColor& C)
{
	const float H = S * 0.5f;
	if (Kind == TEXT("gunner"))
	{
		Arc(CX, CY, H * 0.7f, 2.0f, 0, 1, C);
		Diamond(CX, CY, H * 0.18f, C);
	}
	else if (Kind == TEXT("charger"))
	{
		for (int32 i = 0; i < 2; ++i)
		{
			const float X = CX - H * 0.6f + i * H * 0.7f;
			SLine(X, CY - H * 0.7f, X + H * 0.5f, CY, 2.2f, C);
			SLine(X + H * 0.5f, CY, X, CY + H * 0.7f, 2.2f, C);
		}
	}
	else if (Kind == TEXT("bruiser"))
	{
		SLine(CX - H * 0.75f, CY - H * 0.6f, CX + H * 0.75f, CY - H * 0.6f, 2.2f, C);
		SLine(CX - H * 0.75f, CY - H * 0.6f, CX, CY + H * 0.8f, 2.2f, C);
		SLine(CX + H * 0.75f, CY - H * 0.6f, CX, CY + H * 0.8f, 2.2f, C);
	}
	else
	{
		Diamond(CX, CY, H * 0.5f, C);
	}
}

// ---------------------------------------------------------------------------

void APulseHUD::DrawHUD()
{
	Super::DrawHUD();
	if (!Canvas) return;
	PoolUsed = 0;
	if (!SdfMat) SdfMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_UISDF.M_UISDF"));
	APulsebreakGameMode* GM = Cast<APulsebreakGameMode>(UGameplayStatics::GetGameMode(this));
	AMechPawn* P = Cast<AMechPawn>(GetOwningPawn());
	if (!GM) return;
	U = Canvas->ClipY / 900.0f;
	RW = Canvas->ClipX / U;
	Clock = GetWorld()->GetRealTimeSeconds();
	const float Dt = FMath::Clamp(Clock - LastClock, 0.0f, 0.1f);
	LastClock = Clock;
	ScorePop = FMath::Max(0.0f, ScorePop - Dt * 4.0f);
	ComboPop = FMath::Max(0.0f, ComboPop - Dt * 5.0f);
	if (GM->Score > LastScore) ScorePop = 1.0f;
	LastScore = GM->Score;
	if (GM->Combo > LastCombo) ComboPop = 1.0f;
	LastCombo = GM->Combo;
	if (P) HullGhost = FMath::Max(P->Health / P->MaxHealth, HullGhost - Dt * 0.35f);

	if (GM->Phase == EPBPhase::Title)
	{
		if (GM->bHowTo) DrawHowTo(GM);
		else DrawTitle(GM);
		return;
	}
	if (GM->Phase == EPBPhase::Results)
	{
		DrawResults(GM);
		return;
	}
	if (P && P->bHeroCam && GM->Phase == EPBPhase::Playing && !GM->bPauseMenu)
	{
		// Showcase camera: cinematic bars and a single caption.
		Rect(0, 0, RW, 78, PB::Ink(0.96f));
		Rect(0, 822, RW, 78, PB::Ink(0.96f));
		Diamond(48, 861, 5, PB::Storm());
		Tracked(TEXT("KESTREL  /  FLIGHT FRAME"), 62, 853, EPBFace::Mono, 12, PB::Bone(), 3);
		Legend(RW - 48, 849, {{TEXT("WHEEL"), TEXT("ZOOM")}, {TEXT("V"), TEXT("PILOT")}, {TEXT("C"), TEXT("TACTICAL")}}, 2);
		return;
	}
	if (GM->bPauseMenu) { DrawPause(GM); return; }
	if (GM->Phase == EPBPhase::Upgrade) { DrawUpgrade(GM); return; }
	if (P) DrawWorld(GM, P);
	if (P && GM->Phase == EPBPhase::Playing && !GM->bPauseMenu) DrawPlayerRing(GM, P);
	if (P && GM->Phase == EPBPhase::Playing && !GM->bPauseMenu)
	{
		DrawCombat(GM, P);
		DrawAbilities(GM, P);
		if(P->bPilot)
			Legend(RW*.5f,861,{{TEXT("RMB"),TEXT("FOCUS")},{TEXT("[ ]"),TEXT("LOOK SPEED")},{TEXT("V"),TEXT("TACTICAL")}},1);
		else Legend(RW*.5f,861,{{TEXT("V"),TEXT("FIRST PERSON")},{TEXT("C"),TEXT("MECH VIEW")}},1);
		if(P->bPilot)
		{
			const float CX=RW*.5f;
			for(int I=0;I<4;++I)
			{
				const float A=I*.25f;
				Arc(CX,450,21-9*P->Focus,2.25f,A+.038f,A+.212f,PB::Storm());
			}
			Disc(CX,450,2.8,PB::Bone(),1);
			if(const auto* Locked=P->PilotLock.Get(); Locked && Locked->IsAlive())
			{
				const FVector At=Locked->GetActorLocation();
				const FVector S=Project(At+FVector(0,0,Locked->Kind==TEXT("boss")?380.:120.));
				const float Range=FVector::Dist2D(At,P->GetActorLocation())*.01f;
				const float Radius=FMath::Clamp(Locked->ContactRadius*9.f/FMath::Max(1.f,Range),32.f,120.f);
				const float X=S.X/U,Y=S.Y/U;
				for(int Sign:{-1,1})
				{
					const float Edge=X+Sign*Radius;
					SLine(Edge,Y-11,Edge,Y+11,2.3f,PB::Gold());
					for(int D:{-1,1}) SLine(Edge,Y+D*11,Edge-Sign*6,Y+D*11,2.3f,PB::Gold());
				}
				Text(FString::Printf(TEXT("%.1f M"),Range),X+Radius+10,Y-9,EPBFace::MonoBold,16,PB::Gold());
			}
			if(P->SpeedNotice>0)
				Text(FString::Printf(TEXT("LOOK SPEED   %d / 10"),P->LookSpeed),CX,540,EPBFace::MonoBold,18,PB::Bone(),1);
			for (int Sign:{-1,1})
			{
				const float Edge=CX+Sign*198;
				for(int I=-4;I<=4;++I)
					SLine(Edge,450+I*19,Edge+Sign*(I==0?21:9),450+I*19,1.4,WithA(PB::Storm(),I==0?.95f:.43f));
			}
			Text(FString::Printf(TEXT("%.1f M"),P->GetActorLocation().Z*.01),CX-230,440,EPBFace::MonoBold,15,PB::Bone(),2);
			Text(FString::Printf(TEXT("%03d°"),FMath::RoundToInt(FMath::Fmod(450.-P->PilotLook.Yaw,360.))%360),CX+230,440,EPBFace::MonoBold,15,PB::Bone());
		}
	}
	if (P && GM->Phase == EPBPhase::Playing && !GM->bPauseMenu) DrawHint(GM, P);

	// Screen feedback.
	if (GM->LightningFlash > 0.02f) Rect(0, 0, RW, 900, WithA(PB::Volt(), 0.05f * GM->LightningFlash));
	if (P && P->Health < P->MaxHealth * 0.3f && !P->bDead)
	{
		Vignette(WithA(PB::Crimson(), 0.42f + 0.22f * FMath::Sin(Clock * 6.0f)), 0.55f, 1.25f, 1.6f);
	}
	if (GM->DamageFlash > 0.0f) Vignette(WithA(PB::Crimson(), 0.85f * GM->DamageFlash), 0.45f, 1.2f, 1.4f);
	if (GM->IceFlash > 0.0f) Vignette(WithA(PB::Storm(), 0.7f * GM->IceFlash), 0.4f, 1.2f, 1.3f);
	if (GM->PulseFlash > 0.0f)
	{
		Rect(0, 0, RW, 900, WithA(PB::Volt(), GM->PulseFlash * 0.1f));
		Vignette(WithA(PB::Storm(), 0.9f * GM->PulseFlash), 0.3f, 1.2f, 1.2f);
	}
	if (GM->Phase == EPBPhase::Playing && !GM->bPauseMenu) DrawAnnouncement(GM);
}

// ---------------------------------------------------------------------------
// Title / How to play

void APulseHUD::Backdrop(bool bGuardian)
{
	if (!Portrait) Portrait = LoadObject<UTexture2D>(nullptr, TEXT("/Game/Flight/Kestrel.Kestrel"));
	if (!Modules) Modules = LoadObject<UTexture2D>(nullptr, TEXT("/Game/Flight/Modules.Modules"));
	UTexture2D* Art = bGuardian ? Modules.Get() : Portrait.Get();
	if (!Art) return;
	// Cover different displays by cropping in texture space, preserving the focal point.
	const float W = Art->GetSizeX(), H = Art->GetSizeY();
	const float Region = bGuardian ? .48f : 1.f;
	const float Start = bGuardian ? .51f : 0.f;
	const float SpanX = Region * FMath::Min(1.f, (RW * H) / (900.f * W));
	const float SpanY = Region * FMath::Min(1.f, (900.f * W) / (RW * H));
	DrawTexture(Art, 0, 0, RW * U, 900 * U, Start + (Region - SpanX) * .55f,
		Start + (Region - SpanY) * .28f, SpanX, SpanY);
}

void APulseHUD::DrawTitle(APulsebreakGameMode* GM)
{
	Backdrop();
	const float In = EaseOut(GM->PhaseTime / .55f);
	const float X = 88 - 32 * (1 - In);
	Grad(0, 0, RW * .61f, 900, PB::Ink(.88f), PB::Ink(0), false);
	Grad(0, 620, RW, 280, PB::Ink(0), PB::Ink(.86f), true);
	const FLinearColor Ice = PB::Storm();
	for (int i = 0; i < 3; ++i)
		SLine(X + i*9, 154, X + i*9 + 9, 137, 4.f, Ice);
	Tracked(TEXT("SKYFORGE HEIST"), X + 46, 136, EPBFace::MonoBold, 16, Ice, 4);
	const float Px = FMath::Min(142.f, RW * .1f);
	const float W = Text(TEXT("PULSE"), X - 4, 163, EPBFace::Cond, Px, WithA(PB::Bone(), In));
	Text(TEXT("BREAK"), X + W, 163, EPBFace::Cond, Px, WithA(Ice, In));
	Text(TEXT("Steal the storm. Break the machine."), X, 331, EPBFace::Body, 23, PB::Bone());
	static const TCHAR* Items[] = {TEXT("BEGIN SKYBOUND"), TEXT("CLASSIC ARENA"), TEXT("HOW TO PLAY"), TEXT("QUIT")};
	for (int i = 0; i < 4; ++i)
	{
		const bool Selected = i == GM->MenuIndex;
		const float Y = 402 + i * 68;
		if (Selected)
		{
			Box(X, Y, 355, 60, Ice, FLinearColor::Transparent, 0, 0, 0, 0, 18, 0);
			SLine(X+311,Y+21,X+320,Y+30,3,PB::Ink());
			SLine(X+320,Y+30,X+311,Y+39,3,PB::Ink());
		}
		const FLinearColor Color = Selected ? PB::Ink() : PB::Bone();
		Tracked(FString::Printf(TEXT("%02d"), i+1), X+22, Y+21, EPBFace::MonoBold, 14, Selected ? Color : Ice, 1);
		Text(Items[i], X+66, Y+8, EPBFace::Cond, 35, Color, 0, false);
	}
	Text(GM->MenuIndex==0?TEXT("Fly through relays. Clear sectors. Bank your run or keep going."):GM->MenuIndex==1?TEXT("Survive five minutes, then defeat the Guardian."):GM->MenuIndex==2?TEXT("Review movement, harvesting and pulse controls."):TEXT("Exit Pulsebreak."), X, 690, EPBFace::Body, 18, PB::Bone());
	Tracked(TEXT("PERSONAL BEST"), X, 767, EPBFace::MonoBold, 13, PB::Mist(), 2);
	Text(GM->BestScore > 0 ? Grouped(GM->BestScore) : FString(TEXT("—")), X+155, 753, EPBFace::Cond, 32, PB::Gold());
	Legend(X, 828, {{TEXT("W/S"), TEXT("SELECT")}, {TEXT("ENTER"), TEXT("CONFIRM")}, {TEXT("M"), GM->MusicLabel()}});
	Tracked(TEXT("COURIER MK-9   /   KESTREL"), RW-58, 831, EPBFace::MonoBold, 13, PB::Bone(), 3, 2);
}

void APulseHUD::DrawHowTo(APulsebreakGameMode* GM)
{
	const float In = EaseOut(GM->PhaseTime / 0.3f);
	Scrim(1.0f, false);
	Rect(0, 0, RW, 900, PB::Ink(0.45f));
	const float CW = FMath::Min(360.f, (RW - 112) / 3), CH = 310, Gap = 28;
	const float X0 = (RW - (3 * CW + 2 * Gap)) * 0.5f;
	Tracked(TEXT("FIELD MANUAL"), X0, 104, EPBFace::Mono, 12, PB::Storm(), 4.0f);
	Text(TEXT("HOW TO PLAY"), X0 - 2, 118, EPBFace::Cond, 58, PB::Bone());
	Text(TEXT("Your carbine fires on its own. You move, steal the enemy's fire, and choose when to strike."), X0, 186, EPBFace::Body, 18, PB::Mist(), 0, false);

	struct FCard { const TCHAR* Title; const TCHAR* Body; };
	static const FCard Cards[] = {
		{TEXT("DASH THROUGH FIRE"), TEXT("Press Space to dash through orange shots. Time it just before impact for a perfect dash.")},
		{TEXT("HARVEST THE STORM"), TEXT("Absorb shots to fill your reactor. Each full segment adds one pulse tier.")},
		{TEXT("RELEASE A PULSE"), TEXT("Press E to clear shots and break armor. More charge makes a larger blast.")},
	};
	for (int32 i = 0; i < 3; ++i)
	{
		const float K = EaseOut((GM->PhaseTime - 0.05f - i * 0.07f) / 0.3f);
		const float X = X0 + i * (CW + Gap), Y = 236 + (1.0f - K) * 30.0f;
		Box(X, Y, CW, CH, PB::Steel(0.92f * K), WithA(PB::Slate(), K), 1.0f, 0, 18, 0, 18, 0);
		Tracked(FString::Printf(TEXT("%02d"), i + 1), X + 22, Y + 20, EPBFace::Mono, 12, WithA(PB::Storm(), K), 2.0f);
		Text(Cards[i].Title, X + 56, Y + 12, EPBFace::Cond, 28, WithA(PB::Bone(), K), 0, false);
		// Diagram plate.
		const float DX = X + 22, DY = Y + 58, DW = CW - 44, DH = 132;
		Box(DX, DY, DW, DH, PB::Ink(0.75f * K), WithA(PB::Slate(), 0.5f * K), 1.0f);
		const float CY = DY + DH * 0.5f;
		const float Anim = FMath::Fmod(Clock * 0.6f, 1.0f);
		if (i == 0)
		{
			for (int32 s = 0; s < 4; ++s) Disc(DX + 150 + s * 34, CY - 20 + s * 4, 9, WithA(PB::Amber(), K), 1.2f);
			for (int32 s = 0; s < 4; ++s) Diamond(DX + 150 + s * 34, CY - 20 + s * 4, 3, WithA(PB::Volt(), K));
			const float PX = DX + 44 + Anim * (DW - 90);
			SLine(DX + 44, CY, PX, CY, 3, WithA(PB::Storm(), 0.6f * K), 4);
			Diamond(PX, CY, 10, WithA(PB::Storm(), K), PB::Volt(), 1.5f, 6);
			Tracked(TEXT("SPACE"), DX + 12, DY + DH - 22, EPBFace::Mono, 10, WithA(PB::Mist(), K), 2.0f);
		}
		else if (i == 1)
		{
			const float PX = DX + DW * 0.5f;
			const float Fill = FMath::Fmod(Clock * 0.35f, 1.0f);
			for (int32 s = 0; s < 4; ++s)
			{
				const float A0 = 0.02f + s * 0.25f, A1 = A0 + 0.21f;
				Arc(PX, CY, 46, 6, A0, A1, WithA(PB::Slate(), 0.6f * K));
				const float F = FMath::Clamp(Fill * 4.0f - s, 0.0f, 1.0f);
				if (F > 0.0f) Arc(PX, CY, 46, 6, A0, A0 + (A1 - A0) * F, WithA(PB::Storm(), K), FLinearColor::Transparent, 0, 0, F >= 1.0f ? 5.0f : 0.0f);
			}
			Diamond(PX, CY, 12, WithA(PB::Storm(), K), PB::Volt(), 1.5f, 5);
			const float SX = FMath::Lerp(DX + 20.0f, PX - 30.0f, Anim);
			Disc(SX, CY - 30 + Anim * 26, 9, WithA(PB::Amber(), K * (1.0f - Anim)), 1.2f);
		}
		else
		{
			const float PX = DX + DW * 0.5f;
			for (int32 r = 0; r < 3; ++r)
			{
				const float RR = 16.0f + FMath::Fmod(Anim + r / 3.0f, 1.0f) * 56.0f;
				Arc(PX, CY, RR, 3, 0, 1, WithA(PB::Storm(), K * (1.0f - (RR - 16.0f) / 56.0f)));
			}
			Diamond(PX, CY, 10, WithA(PB::Volt(), K), PB::Storm(), 1.5f, 6);
			for (int32 e = 0; e < 3; ++e)
			{
				const float A = e * 2.1f + 0.4f;
				RoleIcon(TEXT("gunner"), PX + FMath::Cos(A) * 70, CY + FMath::Sin(A) * 44, 18, WithA(PB::Amber(), K));
			}
		}
		const TArray<FString> L = Wrap(Cards[i].Body, EPBFace::Body, 18, CW - 44);
		for (int32 j = 0; j < FMath::Min(L.Num(), 4); ++j) Text(L[j], X + 22, Y + 204 + j * 23, EPBFace::Body, 18, WithA(PB::Bone(), 0.88f * K), 0, false);
	}
	// Controls strip.
	const float SY = 572, SW = 3 * CW + 2 * Gap;
	Box(X0, SY, SW, 96, PB::Steel(0.85f * In), WithA(PB::Slate(), In), 1.0f, 0, 0, 0, 14, 0);
	Tracked(TEXT("CONTROLS"), X0 + 22, SY + 16, EPBFace::Mono, 11, PB::Storm(), 3.0f);
	struct FKey { const TCHAR* Key; const TCHAR* Label; };
	static const FKey Keys[] = {{TEXT("WASD"), TEXT("MOVE")}, {TEXT("SPACE"), TEXT("DASH")}, {TEXT("E"), TEXT("PULSE")},
		{TEXT("F"), TEXT("JUMP · HOLD GLIDE")}, {TEXT("1 2 3"), TEXT("UPGRADE")}, {TEXT("ESC"), TEXT("PAUSE")}};
	float KX = X0 + 22;
	for (const FKey& K : Keys)
	{
		KX += KeyCap(KX, SY + 46, K.Key, 13) + 10;
		KX += Tracked(K.Label, KX, SY + 51, EPBFace::Mono, 12, PB::Bone(), 2.0f) + 30;
	}
	Legend(X0,700,{{TEXT("V"),TEXT("FIRST PERSON")},{TEXT("MOUSE"),TEXT("LOOK")},{TEXT("C"),TEXT("MECH VIEW")},{TEXT("WHEEL"),TEXT("ZOOM")}});
	Legend(X0 + SW, 700, {{TEXT("ENTER"), TEXT("BACK")}}, 2);
}

// ---------------------------------------------------------------------------
// World overlays

void APulseHUD::DrawWorld(APulsebreakGameMode* GM, AMechPawn* P)
{
	if (P->bHeroCam) return;
	const float Now = GetWorld()->GetTimeSeconds();
	const float SW = Canvas->ClipX, SH = Canvas->ClipY;
	for (TActorIterator<AEnemyActor> It(GetWorld()); It; ++It)
	{
		AEnemyActor* E = *It;
		if (!E->IsAlive() || E->bDropping) continue;
		const FVector Top = E->GetActorLocation() + FVector(0, 0, E->ContactRadius * 2.4f + 60.0f);
		const FVector S = Project(Top);
		const bool bOn = S.Z > 0.0f && S.X > 30 && S.X < SW - 30 && S.Y > 30 && S.Y < SH - 30;
		const bool bBoss = E->Kind == TEXT("boss");
		if (bOn && !bBoss)
		{
			const float X = S.X / U, Y = S.Y / U;
			const bool bShowBar = Now - E->LastDamagedTime < 2.5f || E->bElite || E->Kind == TEXT("bruiser");
			if (bShowBar)
			{
				const float W = E->Kind == TEXT("bruiser") || E->bElite ? 84.0f : 54.0f;
				Box(X - W * 0.5f - 1, Y - 1, W + 2, 7, PB::Ink(0.8f), FLinearColor::Transparent, 0, 0, 0, 0, 3, 0);
				Box(X - W * 0.5f, Y, W * E->HealthFrac(), 5, E->bElite ? PB::Gold() : PB::RoleColor(E->Kind), FLinearColor::Transparent, 0, 0, 0, 0, 2, 0);
			}
			if (E->bElite) Diamond(X, Y - 12, 6, PB::Gold(), PB::Gold(), 0, 4);
			if (E->ArmorBreakTime > 0.0f) Tracked(TEXT("ARMOR BROKEN"), X, Y + 10, EPBFace::MonoBold, 10, PB::Gold(), 1.5f, 1, true);
		}
		if (!bOn)
		{
			// Off-screen threat: glowing edge chevron.
			const FVector Base = Project(E->GetActorLocation());
			FVector2D Dir(Base.X - SW * 0.5f, Base.Y - SH * 0.5f);
			if (Base.Z <= 0.0f)
			{
				Dir = -Dir;
				if(P->bPilot) Dir=FVector2D(FMath::FindDeltaAngleDegrees(P->PilotLook.Yaw,(E->GetActorLocation()-P->GetActorLocation()).Rotation().Yaw)>0?1.:-1.,.28);
			}
			Dir.Normalize();
			const float M = 36.0f * U;
			const float Kx = Dir.X != 0 ? ((Dir.X > 0 ? SW - M : M) - SW * 0.5f) / Dir.X : 1e9f;
			const float Ky = Dir.Y != 0 ? ((Dir.Y > 0 ? SH - M : M) - SH * 0.5f) / Dir.Y : 1e9f;
			const float K = FMath::Min(FMath::Abs(Kx), FMath::Abs(Ky));
			const FVector2D Pt = FVector2D(SW * 0.5f + Dir.X * K, SH * 0.5f + Dir.Y * K) / U;
			const FVector2D Perp(-Dir.Y, Dir.X);
			const float L = bBoss ? 18.0f : 11.0f;
			const FLinearColor C = bBoss ? PB::Crimson() : (E->bElite ? PB::Gold() : PB::RoleColor(E->Kind));
			const FVector2D Tip = Pt + Dir * L * 0.7f;
			const FVector2D B1 = Pt - Dir * L * 0.4f + Perp * L * 0.75f;
			const FVector2D B2 = Pt - Dir * L * 0.4f - Perp * L * 0.75f;
			SLine(Tip.X, Tip.Y, B1.X, B1.Y, bBoss ? 4.0f : 3.0f, C, 3.0f);
			SLine(Tip.X, Tip.Y, B2.X, B2.Y, bBoss ? 4.0f : 3.0f, C, 3.0f);
		}
	}
	const FVector PlayerScreen = Project(P->GetActorLocation() + FVector(0,0,180));
	bool bChargeShown = false;
	for (const FPBFloater& F : GM->Floaters)
	{
		const FVector S = Project(F.World);
		if (S.Z <= 0.0f) continue;
		const float K = F.Age / F.Life;
		const float A = K < 0.6f ? 1.0f : 1.0f - (K - 0.6f) / 0.4f;
		const float Pop = F.Age < 0.12f ? 1.0f + (0.12f - F.Age) * 3.0f : 1.0f;
		if (F.Text.EndsWith(TEXT(" CHARGE")))
		{
			if (!bChargeShown)
				Text(F.Text, RW-121, 763-12*K, EPBFace::Cond, 22, WithA(PB::Storm(), A), 1);
			bChargeShown = true;
			continue;
		}
		float Y = S.Y / U;
		if (Y < 116 || Y > 770) continue;
		if (FMath::Abs(S.X - PlayerScreen.X) < 100*U && FMath::Abs(S.Y - PlayerScreen.Y) < 112*U)
		{
			if (F.Size < 1.f) continue;
			Y = FMath::Max(120.f, float(PlayerScreen.Y/U) - 140.f - 24*K);
		}
		Text(F.Text, S.X / U, Y, EPBFace::Cond, 20.f * F.Size, WithA(F.Color, A), 1, true, Pop);
	}
}

void APulseHUD::DrawPlayerRing(APulsebreakGameMode* GM, AMechPawn* P)
{
	if (P->bDead || P->bHeroCam || P->bPilot) return;
	const FVector S = Project(P->GetActorLocation() + FVector(0, 0, 10.0f));
	if (S.Z <= 0.0f) return;
	const float CX = S.X / U, CY = S.Y / U - 6.0f;
	if (P->InFlight() && P->Altitude() > 100.f)
	{
		const FVector Ground = Project(P->GetActorLocation()-FVector(0,0,P->Altitude()-5));
		const float GX = Ground.X/U, GY = Ground.Y/U;
		const float Fade = FMath::SmoothStep(100.f,620.f,P->Altitude());
		const FLinearColor Ice = WithA(PB::Storm(),.92f*Fade);
		Disc(GX,GY,78,PB::Ink(.8f*Fade));
		for (float Y = GY-12; Y > CY+66; Y -= 17)
		{
			const float X = FMath::Lerp(GX,CX,(GY-Y)/(GY-CY));
			SLine(X,Y,X,Y-8,2,WithA(Ice,.6f*Fade));
		}
		SLine(GX-7,GY,GX+7,GY,2,Ice);
		SLine(GX,GY-7,GX,GY+7,2,Ice);
		const float FlagY = (CY+GY)*.5f;
		SLine(GX+14,FlagY,GX+44,FlagY,1.5f,Ice);
		Box(GX+44,FlagY-15,87,30,PB::Ink(.82f*Fade));
		SLine(GX+44,FlagY-15,GX+44,FlagY+15,3,Ice);
		Text(FString::Printf(TEXT("%.1f M"),P->Altitude()*.01f),GX+55,FlagY-11,EPBFace::MonoBold,17,Ice);
		return;
	}
	const float R = 74.0f;
	const int32 Tier = P->PulseTier();
	// Four charge segments in an arc under the Courier (bottom = 0.5 turn).
	const float A0 = 0.315f, Span = 0.37f, Seg = Span / 4.0f, G = 0.008f;
	for (int32 i = 0; i < 4; ++i)
	{
		const float S0 = A0 + i * Seg + G, S1 = A0 + (i + 1) * Seg - G;
		const float F = FMath::Clamp((P->PulseCharge - i * 25.0f) / 25.0f, 0.0f, 1.0f);
		Arc(CX, CY, R, 5.0f, S0, S1, PB::Ink(0.55f));
		Arc(CX, CY, R - 1.0f, 3.0f, S0, S1, WithA(PB::Slate(), 0.75f));
		if (F > 0.0f)
		{
			const bool bFull = F >= 1.0f;
			const float Glow = bFull ? 0.85f + 0.15f * FMath::Sin(Clock * 7.0f + i) : 0.65f;
			Arc(CX, CY, R, 5.0f, S0, S0 + (S1 - S0) * F, WithA(bFull ? PB::Storm() : PB::Storm(), Glow), FLinearColor::Transparent, 0, 0, bFull ? 5.0f : 0.0f);
		}
	}
	// Small heading wedge remains visible even when the machine is behind cover.
	const FVector Tip = Project(P->GetActorLocation() + P->Mech->GetRightVector() * 180.f);
	FVector2D Heading(Tip.X - S.X, Tip.Y - S.Y);
	Heading.Normalize();
	const FVector2D Side(-Heading.Y, Heading.X);
	const FVector2D Point = FVector2D(CX, CY) + Heading * (R + 15);
	for (int Sign : {-1,1})
	{
		const FVector2D End = Point - Heading * 11 + Side * Sign * 8;
		SLine(End.X, End.Y, Point.X, Point.Y, 5, PB::Ink(.9f));
		SLine(End.X, End.Y, Point.X, Point.Y, 2.5f, Tier ? PB::Storm() : PB::Bone());
	}
}

// ---------------------------------------------------------------------------
// Combat HUD

void APulseHUD::DrawCombat(APulsebreakGameMode* GM, AMechPawn* P)
{
	// Soft corner shading so type always reads over the deck.
	Disc(0, 0, 560, PB::Ink(0.62f), 1.3f);
	Disc(RW, 0, 560, PB::Ink(0.62f), 1.3f);
	Grad(0, 0, RW, 110, PB::Ink(0.35f), PB::Ink(0.0f), true);

	// --- Hull (top-left)
	{
		const float X = 40, Y = 30;
		const float Frac = FMath::Clamp(P->Health / P->MaxHealth, 0.0f, 1.0f);
		const bool bLow = Frac < 0.3f;
		const FLinearColor HC = bLow ? PB::Crimson() : PB::Bone();
		Tracked(TEXT("HULL"), X, Y, EPBFace::Mono, 11, PB::Mist(), 3.0f);
		Text(FString::FromInt(FMath::RoundToInt(P->Health)), X - 2, Y + 12, EPBFace::Cond, 46, HC);
		const float BX = X + 92, BY = Y + 32, BW = 268, BH = 12;
		const int32 N = FMath::Max(5, FMath::RoundToInt(P->MaxHealth / 10.0f));
		const float Gap = 3.0f, SWd = (BW - Gap * (N - 1)) / N;
		for (int32 i = 0; i < N; ++i)
		{
			const float SX = BX + i * (SWd + Gap);
			const float F = FMath::Clamp(Frac * N - i, 0.0f, 1.0f);
			const float GF = FMath::Clamp(HullGhost * N - i, 0.0f, 1.0f);
			Box(SX, BY, SWd, BH, WithA(PB::Slate(), 0.55f), FLinearColor::Transparent, 0, 0, 0, 5, 0, 5);
			if (GF > F) Box(SX, BY, SWd * GF, BH, WithA(PB::Crimson(), 0.85f), FLinearColor::Transparent, 0, 0, 0, 5, 0, 5);
			if (F > 0.0f) Box(SX, BY, SWd * F, BH, bLow ? WithA(PB::Crimson(), 0.75f + 0.25f * FMath::Sin(Clock * 8.0f)) : HC, FLinearColor::Transparent, 0, 0, 0, 5, 0, 5);
		}
		Tracked(TEXT("THREAT"), BX, BY + 22, EPBFace::Mono, 10, PB::Mist(), 3.0f);
		for (int32 i = 0; i < 6; ++i)
		{
			const bool bOn = i < GM->Threat;
			Diamond(BX + 74 + i * 15, BY + 29, 4.5f, bOn ? PB::Amber() : FLinearColor::Transparent, bOn ? PB::Amber() : WithA(PB::Mist(), 0.5f), 1.2f, bOn ? 3.0f : 0.0f);
		}
	}

	// --- Run clock / Guardian bar (top-centre)
	const bool bBoss = GM->Boss.IsValid() && GM->Boss->IsAlive();
	if (bBoss)
	{
		AEnemyActor* B = GM->Boss.Get();
		const float W = FMath::Min(560.f, RW-840.f), X = (RW - W) * 0.5f, Y = 26;
		const bool bP2 = B->BossPhase == 2;
		Diamond(X + 6, Y + 13, 6, PB::Crimson(), PB::Crimson(), 0, 5);
		Text(TEXT("REACTOR GUARDIAN"), X + 20, Y, EPBFace::Cond, 28, PB::Bone());
		Tracked(bP2 ? TEXT("PHASE II  ·  OVERDRIVE") : TEXT("PHASE I"), X + W, Y + 9, EPBFace::MonoBold, 11, bP2 ? PB::Crimson() : PB::Amber(), 3.0f, 2);
		const float BY = Y + 38;
		Box(X, BY, W, 14, PB::Ink(0.85f), WithA(PB::Slate(), 0.9f), 1.0f, 0, 8, 0, 8, 0);
		Box(X + 3, BY + 3, (W - 6) * GM->BossGhost, 8, WithA(PB::Bone(), 0.8f), FLinearColor::Transparent, 0, 0, 5, 0, 5, 0);
		const float Pulse = bP2 ? 0.8f + 0.2f * FMath::Sin(Clock * 9.0f) : 1.0f;
		Box(X + 3, BY + 3, (W - 6) * B->HealthFrac(), 8, WithA(PB::Crimson(), Pulse), PB::Crimson(), 0, bP2 ? 6.0f : 3.0f, 5, 0, 5, 0);
		for (int32 t = 1; t < 10; ++t) Rect(X + W * t / 10.0f, BY + 3, 1, 8, PB::Ink(0.55f));
		Diamond(X + W * 0.55f, BY + 7, 6, PB::Ink(0.9f), PB::Bone(), 1.5f);
		Tracked(FString::Printf(TEXT("SECTOR TIME  %d:%02d"), int32(GM->Elapsed) / 60, int32(GM->Elapsed) % 60), RW * 0.5f, BY + 24, EPBFace::Mono, 10, PB::Mist(), 3.0f, 1);
	}
	else if (GM->bSky && !GM->bMatchOver)
	{
		const FSkyRoute& R=GM->Sector;
		const bool Live=R.Relays.IsValidIndex(GM->Relay);
		const FLinearColor C=GM->bExitOpen?PB::Gold():PB::Storm();
		const float Mid=RW*.5f;
		Box(Mid-208,12,416,75,PB::Ink(.85f),PB::Slate(),1,0,14,0,14,0);
		Tracked(FString::Printf(TEXT("SECTOR %02d    /    %s"),R.Index+1,GM->AnnouncementTime>0 && Live?*R.Route:FSkyRoute::Name(R.Index)),Mid,22,EPBFace::MonoBold,14,C,2.6f,1);
		const FString Task=Live?FString::Printf(TEXT("%s    ·    RELAY  %d / %d"),R.NeedsGlide(GM->Relay)?TEXT("HOLD F  /  GLIDE"):TEXT("F  /  JUMP"),GM->Relay+1,R.Relays.Num()):
			GM->bExitOpen?TEXT("F   /   FLY TO NORTH GATE"):R.Guardian()?(GM->BossClear>=0?TEXT("GUARDIAN DOWN"):TEXT("GUARDIAN LOCK")):
			FString::Printf(TEXT("CLEAR MACHINES    %d / %d"),GM->Kills-GM->SectorKills,R.Goal);
		Text(Task,Mid,41,EPBFace::Cond,27,PB::Bone(),1);
		if (Live || GM->bExitOpen)
		{
			const FVector Goal=GM->Objective();
			FVector S=Project(Goal);
			if(P->bPilot && S.Z<=0)
			{
				const double Delta=FMath::FindDeltaAngleDegrees(P->PilotLook.Yaw,(Goal-P->GetActorLocation()).Rotation().Yaw);
				S=FVector((Delta>0?RW+80:-80)*U,450*U,1);
			}
			const FVector Ground=Project(FVector(Goal.X,Goal.Y,5));
			const float X=FMath::Clamp(float(S.X)/U,94.f,RW-110);
			const float Y=FMath::Clamp(float(S.Y)/U,180.f,731.f);
			const int Dist=FMath::RoundToInt(FVector::Dist2D(Goal,P->GetActorLocation())*.01);
			if (Live && Dist>3 && Ground.Z>0 && !P->bPilot)
			{
				SLine(Ground.X/U,Ground.Y/U,S.X/U,S.Y/U,1.5,WithA(C,.46f));
				Diamond(Ground.X/U,Ground.Y/U,9,PB::Ink(.8f),C,1.6,3);
			}
			float TagY=Live?FMath::Max(161.f,Y-112):Y-44;
			if(P->bPilot)
			{
				// Keep directions away from the sight and make an off-screen turn explicit.
				if (FMath::Abs(X-Mid)<120 && FMath::Abs(TagY-450)<74) TagY=352;
				if (S.X/U<0 || S.X/U>RW)
				{
					const float Sign=S.X/U<0 ? -1.f : 1.f;
					for(int Side:{-1,1}) SLine(X+Sign*93,TagY,X+Sign*83,TagY+Side*9,3,C);
				}
			}
			Box(X-80,TagY-17,160,34,PB::Ink(.9f),C,1.2,0,8,0,8,0);
			Text(FString::Printf(TEXT("%s   %d M"),Live?(R.NeedsGlide(GM->Relay)?TEXT("GLIDE"):TEXT("RELAY")):TEXT("EXIT"),Dist),X,TagY-11,EPBFace::MonoBold,17,C,1);
			if (Dist>3 && (!P->bPilot || (S.X>=0 && S.X<=Canvas->ClipX)))
			{
				FVector2D D=FVector2D(S.X/U-X,S.Y/U-TagY).GetSafeNormal();
				FVector2D N(-D.Y,D.X);
				for (int Sign:{-1,1}) SLine(X+D.X*25,TagY+D.Y*25,X+D.X*16+Sign*N.X*9,TagY+D.Y*16+Sign*N.Y*9,3,C);
			}
		}
	}
	else if (!GM->bMatchOver)
	{
		const float Remaining = FMath::Max(0.0f, GM->BossTime - GM->Elapsed);
		Tracked(TEXT("GUARDIAN IN"), RW * 0.5f, 24, EPBFace::Mono, 11, PB::Mist(), 3.0f, 1);
		Text(FString::Printf(TEXT("%d:%02d"), int32(Remaining) / 60, int32(Remaining) % 60), RW * 0.5f, 36, EPBFace::Cond, 42, Remaining < 30.0f ? PB::Crimson() : PB::Bone(), 1);
		const int32 N = GM->CheckpointTimes.Num();
		for (int32 i = 0; i < N; ++i)
		{
			const float PX = RW * 0.5f - (N - 1) * 11.0f + i * 22.0f;
			const bool bDone = i < GM->CheckpointIndex;
			const bool bNext = i == GM->CheckpointIndex;
			if (bDone) Diamond(PX, 95, 5, PB::Gold(), PB::Gold(), 0, 3);
			else Diamond(PX, 95, 5, FLinearColor::Transparent, bNext ? WithA(PB::Gold(), 0.6f + 0.4f * FMath::Sin(Clock * 5.0f)) : WithA(PB::Slate(), 0.9f), 1.3f);
		}
	}

	// --- Score + combo (top-right)
	{
		Tracked(TEXT("SCORE"), RW - 40, 30, EPBFace::Mono, 11, PB::Mist(), 3.0f, 2);
		Text(Grouped(GM->Score), RW - 40, 42, EPBFace::Cond, 44, PB::Bone(), 2, true, 1.0f + 0.06f * ScorePop);
		if (GM->Combo > 1)
		{
			const float CX = RW - 74, CY = 140, R = 32;
			const float Frac = FMath::Clamp(GM->ComboTimer / APulsebreakGameMode::ComboWindow, 0.0f, 1.0f);
			Disc(CX, CY, 58, PB::Ink(0.55f), 1.2f);
			Arc(CX, CY, R, 4.0f, 0.0f, Frac, PB::Gold(), WithA(PB::Slate(), 0.6f), 0, 0, 4.0f);
			Text(FString::Printf(TEXT("x%d"), GM->Combo), CX, CY - 17, EPBFace::Cond, 30, PB::Bone(), 1, true, 1.0f + 0.25f * ComboPop);
			Tracked(TEXT("COMBO"), CX - R - 14, CY - 18, EPBFace::Mono, 10, PB::Gold(), 3.0f, 2);
			Text(FString::Printf(TEXT("+%d%%"), FMath::RoundToInt((GM->ComboMultiplier() - 1.0f) * 100.0f)), CX - R - 14, CY - 4, EPBFace::Cond, 26, PB::Gold(), 2);
		}
	}

	// --- Loadout (bottom-left), only once something is installed.
	if (GM->InstallOrder.Num() > 0)
	{
		const float X = 40, Y = 900 - 98;
		Disc(0, 900, 420, PB::Ink(0.6f), 1.3f);
		Tracked(FString::Printf(TEXT("LOADOUT  ·  CARBINE %s"), RomanN(GM->WeaponRank)), X, Y, EPBFace::Mono, 10, PB::Mist(), 3.0f);
		float CX = X;
		int32 Slot = 0;
		for (FName Id : GM->InstallOrder)
		{
			const FPBUpgrade* Up = PB::FindUpgrade(Id);
			if (!Up) continue;
			const FLinearColor FC = PB::FamilyColor(Up->Family);
			if (Slot++ >= 8) break;
			Box(CX, Y + 18, 38, 38, PB::Ink(0.72f), WithA(FC, 0.55f), 1.0f, 0, 7, 0, 7, 0);
			Icon(Id, CX + 19, Y + 35, 20, FC);
			for (int32 m = 0; m < 3; ++m) Diamond(CX + 9 + m * 10, Y + 64, 2.8f, m < GM->Mark(Id) ? FC : WithA(PB::Slate(), 0.9f));
			CX += 44;
		}
		CX = X;
		for (const FString& Fam : GM->Resonances)
		{
			const FLinearColor FC = PB::FamilyColor(*Fam);
			const FString Nm = PB::ResonanceName(*Fam);
			const float TW = MeasureTracked(Nm, EPBFace::MonoBold, 10, 2.0f) + 18;
			Box(CX + 4, Y - 28, TW, 20, FC, FC, 0, 5, 0, 0, 6, 0);
			Tracked(Nm, CX + 13, Y - 24, EPBFace::MonoBold, 10, PB::Ink(1.0f), 2.0f, 0, false);
			CX += TW + 12;
		}
	}
}

void APulseHUD::DrawAbilities(APulsebreakGameMode* GM, AMechPawn* P)
{
	// Keep the approach from below open. One strip per action, no central panel.
	const float X = RW - 440, Y = 805;
	const int32 Tier = P->PulseTier();
	Grad(X - 82, 753, 522, 147, PB::Ink(0), PB::Ink(.9f), true);
	auto Action = [this,Y](float Left, const FString& Key, const FString& Label, bool Lit)
	{
		const float KW = KeyCap(Left, Y, Key, 13, Lit);
		Text(Label, Left + KW + 10, Y - 2, EPBFace::Cond, 22, Lit ? PB::Bone() : PB::Mist());
	};
	Action(X, TEXT("SPACE"), TEXT("DASH"), P->DashCharges > 0);
	Action(X+147, TEXT("F"), P->IsGliding() ? TEXT("GLIDE") : P->InFlight() ? (P->Rising() ? TEXT("LIFT") : TEXT("FALL")) : TEXT("JUMP"), !P->IsAirborne());
	Action(X+253, TEXT("E"), Tier ? FString::Printf(TEXT("PULSE  %s"), RomanN(Tier)) : FString(TEXT("PULSE")), Tier > 0);
	auto Meter = [this,Y](float Left, float Width, int Segments, float Units)
	{
		const float Step = (Width+4) / Segments;
		for (int i=0; i<Segments; ++i)
		{
			const float K = FMath::Clamp(Units-i,0.f,1.f);
			Box(Left+i*Step,Y+38,Step-4,8,PB::Slate(),FLinearColor::Transparent,0,0,0,3,0,3);
			if (K>0) Box(Left+i*Step,Y+38,(Step-4)*K,8,K>=1 ? PB::Storm() : PB::Mist(),FLinearColor::Transparent,0,0,0,3,0,3);
		}
	};
	Meter(X,116,FMath::Max(1,P->MaxDashCharges),P->DashCharges+P->DashRecharge);
	Meter(X+147,77,1,P->IsAirborne() ? 0.f : 1.f);
	Meter(X+253,145,4,P->PulseCharge/25.f);
	Tracked(FString::FromInt(FMath::RoundToInt(P->PulseCharge)), X+398,Y+5,EPBFace::MonoBold,14,PB::Bone(),1,2);
}

void APulseHUD::DrawHint(APulsebreakGameMode* GM, AMechPawn* P)
{
	if (GM->HintTime <= 0.0f || GM->Hint.IsEmpty() || P->bHeroCam) return;
	const FVector S = Project(P->GetActorLocation());
	if (!P->bPilot && S.Z <= 0.0f) return;
	const float A = FMath::Clamp(GM->HintTime * 2.0f, 0.0f, 1.0f) * EaseOut(GM->HintAge / 0.3f);
	const FVector2D Tz = Measure(GM->Hint, EPBFace::CondMed, 22);
	const float KW = FMath::Max(Measure(GM->HintKey, EPBFace::MonoBold, 12).X + 14.0f, 24.0f);
	const float W = Tz.X + KW + 40, H = 40;
	const float X = RW * .5f - W * .5f;
	const float Y = 805;
	Box(X, Y, W, H, PB::Ink(0.82f * A), WithA(PB::Storm(), 0.8f * A), 1.0f, 6.0f * A, 10, 0, 10, 0);
	KeyCap(X + 14, Y + 8, GM->HintKey, 12, true);
	Text(GM->Hint, X + KW + 26, Y + 7, EPBFace::CondMed, 22, WithA(PB::Bone(), A), 0, false);
}

void APulseHUD::DrawAnnouncement(APulsebreakGameMode* GM)
{
	if (GM->AnnouncementTime <= 0.0f || GM->Phase == EPBPhase::Results) return;
	const float Age = GM->AnnouncementDuration - GM->AnnouncementTime;
	const float In = EaseOut(Age / 0.22f);
	const float Out = FMath::Clamp(GM->AnnouncementTime / 0.35f, 0.0f, 1.0f);
	const float A = In * Out;
	const FLinearColor C = GM->AnnouncementColor;
	if (GM->bSky && GM->Sector.Relays.IsValidIndex(GM->Relay)) return;
	if (GM->BannerPriority <= 2)
	{
		// Minor news: compact ticker under the clock.
		const float Y = 120.0f;
		const FVector2D Sm = Measure(GM->Announcement, EPBFace::Cond, 26);
		const float W = Sm.X + 52;
		const float X = RW * 0.5f - W * 0.5f;
		Box(X, Y, W, 38, PB::Ink(0.75f * A), WithA(C, 0.5f * A), 1.0f, 0, 8, 0, 8, 0);
		Diamond(X + 18, Y + 19, 4.5f, WithA(C, A), WithA(C, A), 0, 3);
		Text(GM->Announcement, X + 32, Y + 4, EPBFace::Cond, 26, WithA(C, A), 0, false);
		if (!GM->AnnouncementSub.IsEmpty()) Tracked(GM->AnnouncementSub, RW * 0.5f, Y + 46, EPBFace::Mono, 10, WithA(PB::Bone(), 0.8f * A), 2.0f, 1, true);
		return;
	}
	const float Y = 124.0f;
	const float Scale = 1.0f + (1.0f - In) * 0.18f;
	const FVector2D Sz = Measure(GM->Announcement, EPBFace::Cond, 66);
	Grad(RW * 0.5f - 520, Y - 14, 520, 130, PB::Ink(0.0f), PB::Ink(0.55f * A), false, 1.0f);
	Grad(RW * 0.5f, Y - 14, 520, 130, PB::Ink(0.55f * A), PB::Ink(0.0f), false, 1.0f);
	const float Half = Sz.X * 0.5f + 34.0f;
	const float LW = 120.0f * In;
	Box(RW * 0.5f - Half - LW, Y + 38, LW, 2, WithA(C, A), WithA(C, A), 0, 3);
	Box(RW * 0.5f + Half, Y + 38, LW, 2, WithA(C, A), WithA(C, A), 0, 3);
	Diamond(RW * 0.5f - Half - LW - 8, Y + 39, 4, WithA(C, A));
	Diamond(RW * 0.5f + Half + LW + 8, Y + 39, 4, WithA(C, A));
	Text(GM->Announcement, RW * 0.5f, Y, EPBFace::Cond, 66, WithA(C, A), 1, true, Scale);
	if (!GM->AnnouncementSub.IsEmpty()) Tracked(GM->AnnouncementSub, RW * 0.5f, Y + 84, EPBFace::Mono, 13, WithA(PB::Bone(), 0.9f * A), 3.0f, 1, true);
}

// ---------------------------------------------------------------------------
// Upgrade draft

void APulseHUD::DrawUpgrade(APulsebreakGameMode* GM)
{
	const float In = EaseOut(GM->PhaseTime / 0.35f);
	Scrim(In, false);
	Tracked(GM->bSky?FString::Printf(TEXT("SECTOR %02d   /   %s CLEARED"),GM->Sector.Index+1,FSkyRoute::Name(GM->Sector.Index)):FString::Printf(TEXT("CHECKPOINT %d / %d  ·  REACTOR BAY OPEN"), GM->CheckpointIndex, GM->CheckpointTimes.Num()), RW * 0.5f, 110, EPBFace::Mono, 12, WithA(PB::Gold(), In), 4.0f, 1);
	Text(GM->bSky?FString::Printf(TEXT("NEXT   /   %s"),FSkyRoute::Name(GM->Sector.Index+1)):FString(TEXT("CHOOSE AN UPGRADE")), RW * 0.5f, 126, EPBFace::Cond, 56, WithA(PB::Bone(), In), 1);
	const int32 N = GM->Offer.Num();
	const float CW = FMath::Min(370.f, (RW - 120) / 3), CH = 506, Gap = 24;
	const float X0 = (RW - (N * CW + (N - 1) * Gap)) * 0.5f;
	for (int32 i = 0; i < N; ++i)
	{
		const FPBUpgrade* Up = PB::FindUpgrade(GM->Offer[i]);
		if (!Up) continue;
		const bool bSel = GM->MenuIndex == i;
		const float K = EaseOut((GM->PhaseTime - 0.06f * i) / 0.35f);
		const float X = X0 + i * (CW + Gap);
		const float Y = 216 + (1.0f - K) * 50.0f - (bSel ? 14.0f : 0.0f);
		const FLinearColor FC = PB::FamilyColor(Up->Family);
		const float Dim = bSel ? 1.0f : 0.78f;
		if (bSel) Box(X - 3, Y - 3, CW + 6, CH + 6, FLinearColor::Transparent, WithA(FC, K), 2.0f, 14.0f, 23, 0, 23, 0);
		Box(X, Y, CW, CH, PB::Steel(0.96f * K), WithA(FC, (bSel ? 0.0f : 0.3f) * K), 1.0f, 0, 20, 0, 20, 0);
		// The atlas establishes the family. The inset glyph identifies the exact part.
		const int Family = FCString::Strcmp(Up->Family, TEXT("WEAPON")) == 0 ? 0 :
			FCString::Strcmp(Up->Family, TEXT("REACTOR")) == 0 ? 1 : 2;
		if (!Modules) Modules = LoadObject<UTexture2D>(nullptr, TEXT("/Game/Flight/Modules.Modules"));
		if (Modules)
			DrawTexture(Modules, (X+8)*U, (Y+44)*U, (CW-16)*U, 146*U,
				.012f + (Family % 2)*.5f, .094f + (Family / 2)*.5f, .476f, .30f,
				FLinearColor(Dim, Dim, Dim, K));
		Grad(X+8, Y+118, CW-16, 72, PB::Ink(0), PB::Steel(K), true);
		KeyCap(X + 18, Y + 10, FString::FromInt(i + 1), 14, bSel);
		Tracked(Up->Family, X + CW - 18, Y + 13, EPBFace::MonoBold, 14, WithA(FC, K), 3.0f, 2);
		Box(X+20, Y+148, 52, 52, PB::Ink(K), WithA(FC,K), 1, 0, 9,0,9,0);
		Icon(Up->Id, X+46, Y+174, 33, WithA(FC,K));
		const float FontSize = FMath::Min(34.f, float(34 * (CW-44) / Measure(Up->Name,EPBFace::Cond,34).X));
		Text(Up->Name, X + 22, Y + 205, EPBFace::Cond, FontSize, WithA(PB::Bone(), K), 0, false);
		const int32 Next = GM->Mark(Up->Id) + 1;
		for (int32 m = 0; m < 3; ++m) Diamond(X + 30 + m * 16, Y + 260, 4.5f, m < Next ? WithA(FC, K) : FLinearColor::Transparent, m < Next ? WithA(FC, K) : WithA(PB::Slate(), K), 1.2f);
		Tracked(FString::Printf(TEXT("MK %s"), RomanN(Next)), X + 30 + 3 * 16 + 4, Y + 252, EPBFace::MonoBold, 13, WithA(FC, K), 2.0f);
		float DPx = 18.0f;
		TArray<FString> L = Wrap(Up->Desc, EPBFace::Body, DPx, CW - 48);
		while (L.Num() > 3 && DPx > 14.0f) { DPx -= 1.0f; L = Wrap(Up->Desc, EPBFace::Body, DPx, CW - 48); }
		for (int32 j = 0; j < FMath::Min(L.Num(), 4); ++j) Text(L[j], X + 24, Y + 283 + j * (DPx + 6), EPBFace::Body, DPx, WithA(PB::Bone(), 0.92f * K), 0, false);
		// Resonance meter.
		{
			const int32 Have = GM->FamilyMarks(Up->Family);
			const bool bDone = GM->HasResonance(Up->Family);
			const float RY = Y + 362;
			Rect(X + 24, RY, CW - 48, 1, WithA(PB::Slate(), K));
			Tracked(FString::Printf(TEXT("%s  %d/4"), PB::ResonanceName(Up->Family), FMath::Min(Have,4)), X + 24, RY + 12, EPBFace::MonoBold, 14, WithA(FC, K), 1.f);
			for (int32 d = 0; d < 4; ++d)
			{
				const bool bHave = d < Have;
				const bool bThis = bSel && !bDone && d == Have;
				const float DA = bThis ? 0.75f + 0.25f * FMath::Sin(Clock * 6.0f) : 1.0f;
				Diamond(X + CW - 30 - (3 - d) * 14, RY + 18, 4.0f, (bHave || bDone) ? WithA(FC, K) : FLinearColor::Transparent, WithA(bHave || bThis || bDone ? FC : PB::Mist(), DA * K), 1.2f);
			}
			{
				const TArray<FString> RL = Wrap(PB::ResonanceDesc(Up->Family), EPBFace::Body, 16, CW - 48);
				for (int32 j = 0; j < FMath::Min(RL.Num(), 2); ++j) Text(RL[j], X + 24, RY + 37 + j * 20, EPBFace::Body, 16, WithA(PB::Mist(), K), 0, false);
			}
		}
		if (bSel)
		{
			Box(X, Y + CH - 46, CW, 46, WithA(FC, K), FLinearColor::Transparent, 0, 0, 0, 0, 20, 0);
			Tracked(TEXT("INSTALL"), X + CW * 0.5f, Y + CH - 34, EPBFace::MonoBold, 14, PB::Ink(K), 5.0f, 1, false);
		}
	}
	if (GM->bSky)
	{
		if (N==0) Text(TEXT("ALL SYSTEMS MAXED"),RW*.5f,410,EPBFace::Cond,42,PB::Bone(),1);
		Box(RW*.5f-385,758,770,56,PB::Ink(.94f));
		Text(N?TEXT("1  2  3    INSTALL & CONTINUE         /         E    BANK SCORE & EXIT"):TEXT("ENTER    CONTINUE         /         E    BANK SCORE & EXIT"),RW*.5f,773,EPBFace::Cond,24,PB::Bone(),1);
		return;
	}
	Box(RW*.5f-297,762,594,48,PB::Ink(.88f));
	Legend(RW * 0.5f, 774, {{TEXT("1 2 3"), TEXT("INSTALL")}, {TEXT("A/D"), TEXT("BROWSE")}, {TEXT("ENTER"), TEXT("CONFIRM")}}, 1);
}

// ---------------------------------------------------------------------------
// Pause / Results

void APulseHUD::DrawPause(APulsebreakGameMode* GM)
{
	Backdrop(true);
	Rect(0, 0, RW, 900, PB::Ink(.48f));
	Grad(0, 0, RW * .68f, 900, PB::Ink(1), PB::Ink(.08f), false);
	Grad(RW - 510, 0, 510, 900, PB::Ink(0), PB::Ink(.96f), false);
	Box(RW-448, 168, 394, FMath::Max(182.f, 96.f + GM->InstallOrder.Num()*50), PB::Ink(.85f), PB::Slate(), 1, 0, 14,0,14,0);
	const float X = 96;
	Tracked(TEXT("RUN SUSPENDED"), X, 190, EPBFace::Mono, 12, PB::Storm(), 4.0f);
	Text(TEXT("PAUSED"), X - 4, 204, EPBFace::Cond, 96, PB::Bone());
	struct FStat { const TCHAR* L; FString V; };
	const TArray<FStat> Stats = {
		{TEXT("SECTOR TIME"), FString::Printf(TEXT("%d:%02d"), int32(GM->Elapsed) / 60, int32(GM->Elapsed) % 60)},
		{TEXT("SCORE"), Grouped(GM->Score)},
		{TEXT("MACHINES"), FString::FromInt(GM->Kills)},
		{TEXT("THREAT"), FString::Printf(TEXT("%02d"), GM->Threat)},
	};
	for (int32 i = 0; i < Stats.Num(); ++i)
	{
		const float SX = X + i * 150;
		Tracked(Stats[i].L, SX, 330, EPBFace::Mono, 13, PB::Mist(), 2.0f);
		Text(Stats[i].V, SX, 344, EPBFace::Cond, 30, PB::Bone(), 0, false);
	}
	Rect(X, 396, 560, 1, WithA(PB::Slate(), 0.9f));
	static const TCHAR* Items[] = {TEXT("RESUME"), TEXT("RESTART RUN"), TEXT("QUIT TO TITLE")};
	for (int32 i = 0; i < 3; ++i)
	{
		const float Y = 430.0f + i * 62.0f;
		const bool bSel = GM->MenuIndex == i;
		if (bSel)
		{
			Grad(X - 26, Y - 6, 470, 56, WithA(PB::Storm(), 0.2f), WithA(PB::Storm(), 0.0f), false, 1.0f);
			Box(X - 26, Y - 6, 3, 56, PB::Storm(), PB::Storm(), 0, 5);
		}
		Tracked(FString::Printf(TEXT("%02d"), i + 1), X, Y + 14, EPBFace::Mono, 12, bSel ? PB::Storm() : PB::Slate(), 1.0f);
		Text(Items[i], X + 40, Y, EPBFace::Cond, 36, bSel ? PB::Bone() : WithA(PB::Mist(), 0.75f), 0, bSel);
	}
	if(const AMechPawn* P=GM->Player(); P && P->bPilot)
		Text(FString::Printf(TEXT("[   SLOWER     LOOK SPEED  %d / 10     FASTER   ]"),P->LookSpeed),X,648,EPBFace::MonoBold,17,PB::Storm());
	// Loadout column.
	const float LX = RW - 420;
	Tracked(TEXT("LOADOUT"), LX, 200, EPBFace::Mono, 12, PB::Storm(), 4.0f);
	Rect(LX, 222, 340, 1, WithA(PB::Slate(), 0.9f));
	if (GM->InstallOrder.Num() == 0) Text(TEXT("No upgrades installed yet."), LX, 236, EPBFace::Body, 16, PB::Mist(), 0, false);
	int32 Row = 0;
	for (FName Id : GM->InstallOrder)
	{
		const FPBUpgrade* Up = PB::FindUpgrade(Id);
		if (!Up) continue;
		const FLinearColor FC = PB::FamilyColor(Up->Family);
		const float RY = 236 + Row * 50;
		Box(LX, RY, 38, 38, PB::Ink(0.7f), WithA(FC, 0.6f), 1.0f, 0, 7, 0, 7, 0);
		Icon(Id, LX + 19, RY + 19, 20, FC);
		Text(Up->Name, LX + 52, RY + 2, EPBFace::Cond, 22, PB::Bone(), 0, false);
		Tracked(FString::Printf(TEXT("MK %s  ·  %s"), RomanN(GM->Mark(Id)), Up->Family), LX + 53, RY + 26, EPBFace::Mono, 12, FC, 2.0f);
		Row++;
	}
	Legend(X, 846, {{TEXT("W/S"), TEXT("SELECT")}, {TEXT("ENTER"), TEXT("CONFIRM")}, {TEXT("ESC"), TEXT("RESUME")}, {TEXT("M"), GM->MusicLabel()}});
}

void APulseHUD::DrawResults(APulsebreakGameMode* GM)
{
	const float T = GM->PhaseTime;
	const float In = EaseOut(T / 0.5f);
	Backdrop(!GM->bVictory);
	Grad(0, 0, RW, 900, PB::Ink(1), PB::Ink(.26f), false, 1.6f);
	Grad(0, 500, RW, 400, PB::Ink(0), PB::Ink(.85f), true);
	const FLinearColor Head = GM->bVictory ? PB::Gold() : PB::Crimson();
	const float X = 96;
	Tracked(GM->bSky?FString::Printf(TEXT("SECTOR %02d   /   %s   /   %d RELAYS"),GM->Sector.Index+1,FSkyRoute::Name(GM->Sector.Index),GM->TotalRelays):GM->bVictory ? TEXT("SKYFORGE DECK 7  ·  GUARDIAN BROKEN") : TEXT("SKYFORGE DECK 7  ·  SIGNAL LOST"), X, 104, EPBFace::Mono, 12, WithA(Head, In), 4.0f);
	Text(GM->bBanked?TEXT("RUN BANKED"):GM->bVictory ? TEXT("SECTOR CLEARED") : TEXT("COURIER DOWN"), X - 4, 118, EPBFace::Cond, 100, WithA(Head, In));
	Text(GM->bBanked?TEXT("Cargo secured. Launch again to replay this route."):GM->bVictory ? TEXT("The Reactor Guardian is broken. The storm is yours.") : TEXT("Hull integrity lost. The foundry keeps its storm."), X, 232, EPBFace::Body, 20, WithA(PB::Mist(), In), 0, false);

	const float CountK = EaseOut((T - 0.3f) / 1.1f);
	Tracked(TEXT("FINAL SCORE"), X, 288, EPBFace::Mono, 11, PB::Mist(), 3.0f);
	const float SW = Text(Grouped(FMath::RoundToInt(GM->Score * CountK)), X - 3, 300, EPBFace::Cond, 84, PB::Bone());
	if (GM->bNewBest && CountK >= 1.0f)
	{
		const float BA = EaseOut((T - 1.4f) / 0.25f);
		Box(X + SW + 20, 330, 132, 34, WithA(PB::Gold(), BA), PB::Gold(), 0, 8.0f * BA, 8, 0, 8, 0);
		Tracked(TEXT("NEW BEST"), X + SW + 86, 339, EPBFace::MonoBold, 13, PB::Ink(BA), 3.0f, 1, false);
	}
	else
	{
		Tracked(FString::Printf(TEXT("BEST  %s"), *Grouped(GM->BestScore)), X + SW + 22, 344, EPBFace::Mono, 12, PB::Mist(), 2.0f);
	}

	struct FStat { const TCHAR* Label; FString Value; };
	const TArray<FStat> Stats = {
		{TEXT("SECTOR TIME"), FString::Printf(TEXT("%d:%02d"), int32(GM->EndTime) / 60, int32(GM->EndTime) % 60)},
		{TEXT("MACHINES BROKEN"), FString::FromInt(GM->Kills)},
		{TEXT("MAX COMBO"), FString::Printf(TEXT("x%d"), GM->MaxCombo)},
		{TEXT("SHOTS HARVESTED"), FString::FromInt(GM->Harvested)},
		{TEXT("PERFECT DASHES"), FString::FromInt(GM->Perfects)},
		{TEXT("PULSES RELEASED"), FString::FromInt(GM->Pulses)},
		{TEXT("HULL DAMAGE TAKEN"), FString::FromInt(FMath::RoundToInt(GM->DamageTaken))},
		{TEXT("CARBINE RANK"), RomanN(GM->WeaponRank)},
	};
	for (int32 i = 0; i < Stats.Num(); ++i)
	{
		const float K = EaseOut((T - 0.45f - i * 0.06f) / 0.3f);
		const int32 Col = i / 4, Row = i % 4;
		const float SX = X + Col * 330, SY = 410 + Row * 44;
		Rect(SX, SY + 34, 300 * K, 1, WithA(PB::Slate(), 0.9f));
		Tracked(Stats[i].Label, SX, SY + 12, EPBFace::Mono, 13, WithA(PB::Mist(), K), 2.0f);
		Text(Stats[i].Value, SX + 300, SY + 2, EPBFace::Cond, 28, WithA(PB::Bone(), K), 2, false);
	}
	// Loadout row.
	{
		float LX = X;
		Tracked(TEXT("LOADOUT"), LX, 606, EPBFace::Mono, 11, PB::Mist(), 3.0f);
		LX += 96;
		for (FName Id : GM->InstallOrder)
		{
			const FPBUpgrade* Up = PB::FindUpgrade(Id);
			if (!Up) continue;
			const FLinearColor FC = PB::FamilyColor(Up->Family);
			Box(LX, 594, 38, 38, PB::Ink(0.7f), WithA(FC, 0.6f), 1.0f, 0, 7, 0, 7, 0);
			Icon(Id, LX + 19, 613, 20, FC);
			LX += 44;
		}
		if (GM->InstallOrder.Num() == 0) Text(TEXT("—"), LX, 600, EPBFace::Cond, 24, PB::Mist(), 0, false);
	}
	if (T > 1.2f)
	{
		const float BK = EaseOut((T - 1.2f) / 0.3f);
		static const TCHAR* Items[] = {TEXT("RUN IT AGAIN"), TEXT("RETURN TO TITLE")};
		for (int32 i = 0; i < 2; ++i)
		{
			const float IX = X + i * 300, IY = 666 + (1.0f - BK) * 16.0f;
			const bool bSel = GM->MenuIndex == i;
			Box(IX, IY, 280, 58, bSel ? WithA(PB::Storm(), BK) : PB::Steel(0.9f * BK), WithA(bSel ? PB::Storm() : PB::Slate(), BK), 1.0f, bSel ? 8.0f : 0.0f, 12, 0, 12, 0);
			Text(Items[i], IX + 140, IY + 11, EPBFace::Cond, 30, bSel ? PB::Ink(BK) : WithA(PB::Bone(), BK), 1, false);
		}
		Legend(X, 846, {{TEXT("A/D"), TEXT("SELECT")}, {TEXT("ENTER"), TEXT("CONFIRM")}});
	}

	// Rank stamp.
	{
		const float RX = RW - 264, RY = 542;
		const float RK = EaseOut((T - 1.0f) / 0.3f);
		Box(RX-56,340,112,34,PB::Ink(.9f));
		Tracked(TEXT("RANK"), RX, 347, EPBFace::Mono, 15, WithA(PB::Mist(), In), 5.0f, 1);
		Diamond(RX, RY, 150, PB::Ink(0.6f * In), WithA(PB::Slate(), In), 1.5f);
		if (RK > 0.0f)
		{
			const float Sc = 1.0f + (1.0f - RK) * 0.5f;
			Diamond(RX, RY, 138 * Sc, FLinearColor::Transparent, WithA(Head, RK), 3.0f, 18.0f);
			Disc(RX, RY, 220, WithA(Head, 0.14f * RK), 1.8f);
			Text(RankFor(GM), RX, RY - 112, EPBFace::Cond, 210, WithA(Head, RK), 1, true, Sc);
		}
		const int32 S = GM->Score;
		FString Next;
		if (GM->bVictory && S < 18000) Next = FString::Printf(TEXT("A RANK AT %s"), *Grouped(18000));
		else if (GM->bVictory && S < 30000) Next = FString::Printf(TEXT("S RANK AT %s"), *Grouped(30000));
		else if (!GM->bVictory) Next = TEXT("BREAK THE GUARDIAN FOR B+");
		else Next = TEXT("TOP RANK");
		Tracked(Next, RX, RY + 176, EPBFace::Mono, 11, WithA(PB::Mist(), RK), 2.0f, 1);
	}
}
