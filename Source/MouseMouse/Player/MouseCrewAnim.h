#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "MouseCrewAnim.generated.h"

// Native pose graph on the D skeleton. The existing FP camera rig is independent.
UCLASS(Transient)
class UMouseCrewAnim : public UAnimInstance
{
	GENERATED_BODY()
protected:
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;
	virtual void DestroyAnimInstanceProxy(FAnimInstanceProxy* Proxy) override;
};
