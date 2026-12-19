#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimInstanceProxy.h"
#include "PulseTypes.h"
#include "PBAnimInstance.generated.h"

// Procedural full-body animation for the Courier's 21-joint rig. Every bone is
// driven from gameplay state each frame (no clips): speed- and direction-aware
// gait (run, backpedal, strafe), lean and bank into motion, upper-body aim
// twist, recoil, barrel-roll dash, powered jump, glide, landing squash,
// pulse slam, hit flinch and an idle stance. Rotations are authored in the
// character frame (X forward, Y right, Z up) and conjugated into each bone's
// bind frame, so they are independent of how the FBX oriented the bones.
USTRUCT()
struct FPBAnimProxy : public FAnimInstanceProxy
{
	GENERATED_BODY()

	FPBAnimProxy() {}
	FPBAnimProxy(UAnimInstance* Instance) : FAnimInstanceProxy(Instance) {}

	virtual void PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds) override;
	virtual bool Evaluate(FPoseContext& Output) override;

private:
	FPBMotion M;
	float Time = 0.0f;
	float Phase = 0.0f;
	float Spd = 0.0f;
	FVector2D Dir = FVector2D(1.0f, 0.0f);
	FVector2D Lean = FVector2D::ZeroVector;
	FVector2D LeanVel = FVector2D::ZeroVector;
	FVector2D Sway = FVector2D::ZeroVector;
	FVector2D SwayVel = FVector2D::ZeroVector;
	FVector2D PrevVel = FVector2D::ZeroVector;
	float BoostW = 0.0f;
	float Aim = 0.0f;
	float GlideW = 0.0f;
	float AirW = 0.0f;
	float SupportW = 0.0f;
};

UCLASS(Transient)
class PULSEBREAKUE_API UPBAnimInstance : public UAnimInstance
{
	GENERATED_BODY()

protected:
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override { return new FPBAnimProxy(this); }
	virtual void DestroyAnimInstanceProxy(FAnimInstanceProxy* InProxy) override { delete InProxy; }
};
