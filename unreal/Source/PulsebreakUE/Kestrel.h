#pragma once

#include "CoreMinimal.h"
class UProceduralMeshComponent;
class USceneComponent;
class UMaterialInterface;

namespace Kestrel
{
	// All geometry is authored in centimetres in the joint's bind frame.
	UProceduralMeshComponent* Fabricate(USceneComponent* Parent, FName Joint, const FTransform& Frame,
		UMaterialInterface* Finish);
	constexpr double BarrelLength=127.;
}
