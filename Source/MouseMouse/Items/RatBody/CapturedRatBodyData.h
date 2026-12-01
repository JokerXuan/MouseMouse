#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "CapturedRatBodyData.generated.h"

USTRUCT(BlueprintType)
struct MOUSEMOUSE_API FCapturedRatBodyData
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Rat Body")
	FGuid SourceCardInstanceId;

	UPROPERTY(BlueprintReadOnly, Category = "Rat Body")
	FName RatId;

	UPROPERTY(BlueprintReadOnly, Category = "Rat Body")
	int32 VariationSeed = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Rat Body")
	FGameplayTag CaptureMethod;

	UPROPERTY(BlueprintReadOnly, Category = "Rat Body")
	float BodyMassKg = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Rat Body")
	FGameplayTagContainer TraitTags;

	bool IsValid() const
	{
		return SourceCardInstanceId.IsValid() && !RatId.IsNone() &&
			CaptureMethod.IsValid() && FMath::IsFinite(BodyMassKg) && BodyMassKg > 0.0f;
	}
};
