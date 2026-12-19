#include "PBAnimInstance.h"
#include "MechPawn.h"
#include "Animation/AnimNodeBase.h"

namespace
{
	// The rig's component frame: forward = +Y, the Courier's right = -X, up = +Z
	// (verified from the bind pose: the reactor pack sits at -Y). Rotation axes
	// are derived with UE's own math so signs are right regardless of handedness:
	// +Lean tips Up toward Forward, +Yaw turns Forward toward Right, +Bank tips Up toward Right.
	const FVector GFwd(0.0f, 1.0f, 0.0f);
	const FVector GRight(-1.0f, 0.0f, 0.0f);
	const FVector& AxLean() { static const FVector A = FQuat::FindBetweenNormals(FVector::UpVector, GFwd).GetRotationAxis(); return A; }
	const FVector& AxYaw() { static const FVector A = FQuat::FindBetweenNormals(GFwd, GRight).GetRotationAxis(); return A; }
	const FVector& AxBank() { static const FVector A = FQuat::FindBetweenNormals(FVector::UpVector, GRight).GetRotationAxis(); return A; }

	FQuat Q(float LeanDeg, float YawDeg = 0.0f, float BankDeg = 0.0f)
	{
		return FQuat(AxYaw(), FMath::DegreesToRadians(YawDeg)) * FQuat(AxLean(), FMath::DegreesToRadians(LeanDeg)) * FQuat(AxBank(), FMath::DegreesToRadians(BankDeg));
	}

	float Ease(float T) { T = FMath::Clamp(T, 0.0f, 1.0f); return T * T * (3.0f - 2.0f * T); }
	float EaseOut(float T) { T = FMath::Clamp(T, 0.0f, 1.0f); return 1.0f - (1.0f - T) * (1.0f - T); }

	struct FPoseBone
	{
		FQuat Rot = FQuat::Identity;
		FVector Off = FVector::ZeroVector;
	};

	// Critically-damped-ish spring toward a target (used for lean and secondary motion).
	void Spring(FVector2D& X, FVector2D& V, const FVector2D& Target, float Stiff, float Damp, float Dt)
	{
		const FVector2D A = (Target - X) * Stiff - V * Damp;
		V += A * Dt;
		X += V * Dt;
	}
}

void FPBAnimProxy::PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds)
{
	FAnimInstanceProxy::PreUpdate(InAnimInstance, DeltaSeconds);
	const float Dt = FMath::Clamp(DeltaSeconds, 0.0001f, 0.05f);
	Time += Dt;
	if (const AMechPawn* P = Cast<AMechPawn>(InAnimInstance->GetOwningActor())) M = P->Motion;
	const float Base = 880.0f;
	const FVector2D V = M.LocalVel / Base;
	const float TargetSpd = M.bAir ? 0.0f : FMath::Min(V.Size(), 1.4f);
	Spd = FMath::FInterpTo(Spd, TargetSpd, Dt, 10.0f);
	if (V.Size() > 0.08f) Dir = FMath::Vector2DInterpTo(Dir, V.GetSafeNormal(), Dt, 12.0f);
	// Lean is driven by acceleration (overshoots and settles) plus a little by speed.
	const FVector2D Acc = (M.LocalVel - PrevVel) / Dt;
	PrevVel = M.LocalVel;
	const FVector2D AccN(FMath::Clamp(Acc.X / 5000.0f, -1.2f, 1.2f), FMath::Clamp(Acc.Y / 5000.0f, -1.2f, 1.2f));
	Spring(Lean, LeanVel, AccN + V * 0.45f, 90.0f, 11.0f, Dt);
	Spring(Sway, SwayVel, -AccN, 55.0f, 6.0f, Dt); // secondary: wings, fin, head lag
	Aim = FMath::FInterpTo(Aim, FMath::Clamp(M.AimYaw, -60.0f, 60.0f), Dt, 10.0f);
	GlideW = FMath::FInterpTo(GlideW, M.bGlide ? 1.0f : 0.0f, Dt, 6.0f);
	AirW = FMath::FInterpTo(AirW, M.bAir ? 1.0f : 0.0f, Dt, 12.0f);
	SupportW = FMath::FInterpTo(SupportW, M.bAiming ? 1.0f : 0.0f, Dt, 6.0f);
	BoostW = FMath::FInterpTo(BoostW, M.Boost, Dt, 8.0f);
	// Stride phase from distance travelled: ~4.5 m per full gait cycle, so feet plant.
	const float Ground = M.bAir ? 0.0f : M.LocalVel.Size() * (1.0f - BoostW);
	Phase = FMath::Fmod(Phase + Dt * 2.0f * PI * (Ground / 450.0f + 0.12f), 2.0f * PI * 1000.0f);
}

bool FPBAnimProxy::Evaluate(FPoseContext& Output)
{
	Output.ResetToRefPose();
	const FBoneContainer& BC = Output.Pose.GetBoneContainer();
	const FReferenceSkeleton& Ref = BC.GetReferenceSkeleton();
	const TArray<FTransform>& RefLocal = Ref.GetRefBonePose();
	const int32 NB = Ref.GetNum();
	TArray<FTransform> CS;
	CS.SetNum(NB);
	for (int32 i = 0; i < NB; ++i)
	{
		const int32 Par = Ref.GetParentIndex(i);
		CS[i] = Par >= 0 ? RefLocal[i] * CS[Par] : RefLocal[i];
	}

	TMap<FName, FPoseBone> Pose;
	// Poses are authored for a left/right pair as if "_l" were the Courier's left; the
	// rig is mirrored, so lateral bones get the sagittal mirror of the rotation.
	auto Set = [&Pose](const TCHAR* Bone, FQuat R, const FVector& Off = FVector::ZeroVector)
	{
		const FString Name(Bone);
		if (Name.EndsWith(TEXT("_l")) || Name.EndsWith(TEXT("_r"))) R = FQuat(R.X, -R.Y, -R.Z, R.W);
		FPoseBone& B = Pose.FindOrAdd(FName(Bone));
		B.Rot = R * B.Rot;
		B.Off += Off;
	};

	const float S = FMath::Sin(Phase);
	const float C = FMath::Cos(Phase);
	const float Run = FMath::Clamp(Spd, 0.0f, 1.0f) * (1.0f - AirW) * (1.0f - BoostW);
	const float Walk = FMath::Clamp(Spd * 2.5f, 0.0f, 1.0f) * (1.0f - AirW) * (1.0f - BoostW);
	const float Idle = 1.0f - FMath::Clamp(Spd * 3.0f, 0.0f, 1.0f);
	const float Br = FMath::Sin(Time * 1.6f);
	const float DF = Dir.X, DS = Dir.Y; // stride direction relative to facing (fwd, right)

	// ---- Locomotion: planted gait with hip drop and pelvis counter-twist.
	{
		const float Hip = (16.0f * Walk + 24.0f * Run);
		Set(TEXT("hip_l"), Q(-Hip * S * DF, 0.0f, -16.0f * Run * S * DS));
		Set(TEXT("hip_r"), Q(Hip * S * DF, 0.0f, 16.0f * Run * S * DS));
		Set(TEXT("knee_l"), Q(6.0f + FMath::Max(0.0f, -52.0f * FMath::Sin(Phase - 0.7f)) * Walk));
		Set(TEXT("knee_r"), Q(4.0f + FMath::Max(0.0f, -52.0f * FMath::Sin(Phase + PI - 0.7f)) * Walk));
		Set(TEXT("ankle_l"), Q(-16.0f * FMath::Sin(Phase - 0.4f) * Walk - 4.0f));
		Set(TEXT("ankle_r"), Q(-16.0f * FMath::Sin(Phase + PI - 0.4f) * Walk - 4.0f));
		// Weight: the pelvis drops on each footfall and twists against the stride.
		const float Drop = -6.0f * FMath::Abs(C) * Walk - 1.5f * Idle * (1.0f + Br);
		Set(TEXT("body"), Q(14.0f * Lean.X + 3.0f * Run, 6.0f * S * Run * DF, 12.0f * Lean.Y), FVector(0.0f, 0.0f, Drop));
		Set(TEXT("torso"), Q(4.0f * Run + 1.2f * Br * Idle, -10.0f * S * Run * DF, -4.0f * Lean.Y));
		Set(TEXT("head"), Q(-6.0f * Run - 0.8f * Br * Idle - 3.0f * Sway.X, 4.0f * S * Run, 3.0f * Sway.Y));
		const float Free = 1.0f - SupportW;
		Set(TEXT("shoulder_l"), Q(Free * (4.0f + 26.0f * S * Walk) + SupportW * -44.0f, SupportW * 24.0f, -7.0f));
		Set(TEXT("elbow_l"), Q(Free * (-18.0f - 16.0f * Run) + SupportW * -50.0f));
		Set(TEXT("shoulder_r"), Q(-20.0f - 3.0f * Run, 0.0f, 7.0f));
		// Relax the carbine below the breastplate, then bring it up to fire.
		Set(TEXT("elbow_r"), Q(-18.0f-42.0f*SupportW));
	}

	// ---- Boost-skate (AC-style): planted skating stance, leaning hard into speed.
	if (BoostW > 0.01f)
	{
		const float B = BoostW;
		Set(TEXT("body"), Q(16.0f * B + 6.0f * Lean.X, 0.0f, 14.0f * Lean.Y * B), FVector(0.0f, 0.0f, -10.0f * B));
		Set(TEXT("hip_l"), Q(-26.0f * B, 0.0f, -6.0f * B));
		Set(TEXT("hip_r"), Q(18.0f * B, 0.0f, -6.0f * B));
		Set(TEXT("knee_l"), Q(30.0f * B));
		Set(TEXT("knee_r"), Q(46.0f * B));
		Set(TEXT("ankle_l"), Q(-8.0f * B));
		Set(TEXT("ankle_r"), Q(-24.0f * B));
		Set(TEXT("torso"), Q(-6.0f * B));
		Set(TEXT("shoulder_l"), Q(18.0f * B * (1.0f - SupportW), 0.0f, -10.0f * B));
	}

	// ---- Aim twist + recoil (upper body)
	{
		Set(TEXT("torso"), Q(-6.0f * M.Recoil, Aim * 0.55f));
		Set(TEXT("head"), Q(0.0f, Aim * 0.3f));
		Set(TEXT("shoulder_r"), Q(8.0f * M.Recoil));
		Set(TEXT("elbow_r"), Q(12.0f * M.Recoil));
	}

	// ---- Reactor wings and thrusters (with secondary lag)
	{
		const float Flare = 4.0f + 30.0f * GlideW + 8.0f * M.Charge + 10.0f * BoostW + 3.0f * Run;
		Set(TEXT("wing_l"), Q(-6.0f * Sway.X, 2.0f * Br + 5.0f * Sway.Y, -Flare));
		Set(TEXT("wing_r"), Q(-6.0f * Sway.X, -2.0f * Br + 5.0f * Sway.Y, Flare));
		Set(TEXT("thruster_l"), Q(-14.0f * Run - 30.0f * AirW - 40.0f * BoostW));
		Set(TEXT("thruster_r"), Q(-14.0f * Run - 30.0f * AirW - 40.0f * BoostW));
	}

	// Powered launch: compress the suspension, extend the trailing leg,
	// let the lead knee rise through the apex and reach for the deck on descent.
	if (AirW > .001f)
	{
		const float Push = (1.f-Ease(M.AirTime/.164f)) * (M.bAir ? 1.f : 0.f);
		const float Reach = M.VertVel < 0 ? Ease(M.Altitude/365.f) : 1.f;
		const float Flight = AirW * Reach;
		const float Tuck = Flight * Ease((M.AirTime-.09f)/.26f);
		const float Float = Tuck * GlideW;
		const float Fall = Ease((260.f-M.VertVel)/850.f)*Flight;
		const float Bank = Flight*M.Bank;
		const float ReachLeg = 18.f*Fall + 30.f*Float + Bank*14.f;
		const float Forward = 8.f*Push + 5.f*Flight + 41.f*Float-7.f*Fall;
		Set(TEXT("body"), Q(Forward, -10.f*Tuck, -6.f*Tuck+42.f*Bank), FVector(0,0,-16.f*Push));
		Set(TEXT("head"), Q(-.85f*Forward, 10.f*Tuck));
		Set(TEXT("torso"), Q(-4.f*Flight, 6.f*Tuck));
		Set(TEXT("hip_l"), Q(-40.f*Push-65.f*Tuck+ReachLeg,0,10.f*Tuck+8.f*Float));
		Set(TEXT("hip_r"), Q(-38.f*Push+14.f*Flight-26.f*Fall-5.f*Float-10.f*Bank,0,-9.f*Flight));
		Set(TEXT("knee_l"), Q(60.f*Push+73.f*Tuck-16.f*Fall-33.f*Float));
		Set(TEXT("knee_r"), Q(60.f*Push+43.f*Tuck-15.f*Fall-24.f*Float));
		Set(TEXT("ankle_l"), Q(-29.f*Push+8.f*Tuck));
		Set(TEXT("ankle_r"), Q(-29.f*Push-23.f*Tuck));
		Set(TEXT("shoulder_l"), Q(22.f*Flight-13.f*Float, 0, 35.f*Flight+17.f*Float));
		Set(TEXT("elbow_l"), Q(-36.f*Flight+17.f*Float));
		Set(TEXT("shoulder_r"), Q(-11.f*Flight,0,-10.f*Tuck-26.f*Float));
		Set(TEXT("wing_l"), Q(-14.f*Flight+21.f*Float,0,-25.f*Tuck-12.f*Bank));
		Set(TEXT("wing_r"), Q(-14.f*Flight+21.f*Float,0,25.f*Tuck-12.f*Bank));
	}

	// ---- Quick-boost dash: body snaps into the travel direction, low and tucked.
	if (M.DashT >= 0.0f)
	{
		const float T = M.DashT;
		const float W = T < 0.15f ? EaseOut(T / 0.15f) : 1.0f - Ease((T - 0.15f) / 0.85f) * 0.7f;
		const float F = M.DashDir.X, R = M.DashDir.Y;
		Set(TEXT("body"), Q(26.0f * W * F, 0.0f, 22.0f * W * R), FVector(0.0f, 0.0f, -14.0f * W));
		Set(TEXT("torso"), Q(10.0f * W * FMath::Abs(F)));
		Set(TEXT("hip_l"), Q(-30.0f * W));
		Set(TEXT("hip_r"), Q(10.0f * W));
		Set(TEXT("knee_l"), Q(40.0f * W));
		Set(TEXT("knee_r"), Q(56.0f * W));
		Set(TEXT("shoulder_l"), Q(26.0f * W, 0.0f, -16.0f * W));
		Set(TEXT("wing_l"), Q(-14.0f * W, 0.0f, -22.0f * W));
		Set(TEXT("wing_r"), Q(-14.0f * W, 0.0f, 22.0f * W));
	}

	// ---- Landing squash
	if (M.Land > 0.0f)
	{
		const float L = FMath::Min(M.Land, 1.0f);
		Set(TEXT("body"), Q(13.0f * L), FVector(0.0f, 0.0f, -21.0f * M.Land));
		Set(TEXT("hip_l"), Q(-42.f * L));
		Set(TEXT("hip_r"), Q(-37.f * L));
		Set(TEXT("knee_l"), Q(64.f * L));
		Set(TEXT("knee_r"), Q(58.f * L));
		Set(TEXT("ankle_l"), Q(-32.f*L));
		Set(TEXT("ankle_r"), Q(-31.f*L));
		Set(TEXT("torso"), Q(16.f*L));
		Set(TEXT("head"), Q(-23.f*L));
		Set(TEXT("shoulder_l"), Q(13.f*L, 0, 18.f*L));
	}

	// ---- Pulse slam: crouch, then both arms thrown wide.
	if (M.Cast > 0.0f)
	{
		const float K = M.Cast;
		const float Wind = FMath::Clamp((K - 0.75f) / 0.25f, 0.0f, 1.0f);
		const float Open = EaseOut(FMath::Clamp((1.0f - K) / 0.25f, 0.0f, 1.0f)) * FMath::Min(1.0f, K * 2.5f);
		Set(TEXT("body"), Q(10.0f * Wind - 6.0f * Open), FVector(0.0f, 0.0f, -18.0f * (Wind + 0.5f * Open)));
		Set(TEXT("torso"), Q(14.0f * Wind - 12.0f * Open));
		Set(TEXT("head"), Q(-10.0f * Open));
		Set(TEXT("knee_l"), Q(30.0f * (Wind + Open)));
		Set(TEXT("knee_r"), Q(30.0f * (Wind + Open)));
		Set(TEXT("hip_l"), Q(-16.0f * (Wind + Open), 0.0f, -10.0f * Open));
		Set(TEXT("hip_r"), Q(-16.0f * (Wind + Open), 0.0f, -10.0f * Open));
		Set(TEXT("shoulder_l"), Q(-30.0f * Open, 0.0f, -70.0f * Open));
		Set(TEXT("elbow_l"), Q(40.0f * Open));
		Set(TEXT("wing_l"), Q(0.0f, 0.0f, -40.0f * Open));
		Set(TEXT("wing_r"), Q(0.0f, 0.0f, 40.0f * Open));
	}

	// ---- Hit flinch away from the impact.
	if (M.Hit > 0.0f)
	{
		Set(TEXT("torso"), Q(-14.0f * M.Hit * M.HitDir.X, 0.0f, -12.0f * M.Hit * M.HitDir.Y));
		Set(TEXT("head"), Q(-10.0f * M.Hit * M.HitDir.X));
	}

	// Wide, asymmetric ready pose. Counter-rotate ankles to keep the soles level.
	const float Brace = Idle * (1.f - AirW) * (1.f - BoostW);
	Set(TEXT("hip_l"), Q(-17.f * Brace, -8.f * Brace, 10.f * Brace));
	Set(TEXT("hip_r"), Q(-2.f * Brace, 11.f * Brace, -12.f * Brace));
	Set(TEXT("knee_l"), Q(14.f * Brace));
	Set(TEXT("knee_r"), Q(10.f * Brace));
	Set(TEXT("ankle_l"), Q(1.f * Brace, 0, -10.f * Brace));
	Set(TEXT("ankle_r"), Q(-8.f * Brace, 0, 12.f * Brace));
	Set(TEXT("body"), Q(0, -7.f * Brace), FVector(0,0,-5.f * Brace));
	Set(TEXT("torso"), Q(6.f * Brace, 7.f * Brace));
	Set(TEXT("head"), Q(-4.f * Brace));
	// Title stance
	if (M.bTitle)
	{
		Set(TEXT("shoulder_l"), Q(8.f, 0.f, 20.f));
		Set(TEXT("elbow_l"), Q(-12.f));
		Set(TEXT("head"), Q(-3.0f, 18.0f * FMath::Sin(Time * 0.35f)));
		Set(TEXT("body"), Q(0.0f, 0.0f, 2.5f));
		Set(TEXT("hip_l"), Q(-4.0f, 0.0f, 2.0f));
		Set(TEXT("hip_r"), Q(3.0f, 0.0f, -2.0f));
		Set(TEXT("knee_l"), Q(4.0f));
	}

	// Apply: rotate in the character frame around each joint, expressed in the parent's bind frame.
	for (const TPair<FName, FPoseBone>& It : Pose)
	{
		const int32 MeshIdx = Ref.FindBoneIndex(It.Key);
		if (MeshIdx == INDEX_NONE) continue;
		const FCompactPoseBoneIndex CI = BC.MakeCompactPoseIndex(FMeshPoseBoneIndex(MeshIdx));
		if (CI == INDEX_NONE) continue;
		const int32 Par = Ref.GetParentIndex(MeshIdx);
		const FQuat PR = Par >= 0 ? CS[Par].GetRotation() : FQuat::Identity;
		const FVector PS = Par >= 0 ? CS[Par].GetScale3D() : FVector(1.0f);
		FTransform& T = Output.Pose[CI];
		T.SetRotation((PR.Inverse() * It.Value.Rot * PR * T.GetRotation()).GetNormalized());
		if (!It.Value.Off.IsNearlyZero())
		{
			const FVector LocalOff = PR.Inverse().RotateVector(It.Value.Off);
			T.AddToTranslation(FVector(LocalOff.X / FMath::Max(PS.X, 0.001f), LocalOff.Y / FMath::Max(PS.Y, 0.001f), LocalOff.Z / FMath::Max(PS.Z, 0.001f)));
		}
	}
	return true;
}
