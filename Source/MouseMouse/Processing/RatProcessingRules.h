#pragma once

#include "Capture/RatCaptureTypes.h"
#include "Engine/DataAsset.h"
#include "Items/RatBody/CapturedRatBodyData.h"
#include "RatProcessingRules.generated.h"

UCLASS(BlueprintType)
class MOUSEMOUSE_API URatProcessingRules : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rat Processing", meta = (ClampMin = "1"))
	int32 FixedChipYield = 1;

	UFUNCTION(BlueprintPure, Category = "Rat Processing")
	int32 CalculateRatChipYield(const FCapturedRatBodyData& Body, ERatCapturedLifeState AcceptedLifeState) const;
};
