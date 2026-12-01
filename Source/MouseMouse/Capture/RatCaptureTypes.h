#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "RatCaptureTypes.generated.h"

UENUM(BlueprintType)
enum class ERatCapturedLifeState : uint8
{
	Alive,
	Dead
};

USTRUCT(BlueprintType)
struct MOUSEMOUSE_API FRatCaptureContext
{
	GENERATED_BODY()

	FRatCaptureContext();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Capture")
	ERatCapturedLifeState LifeState = ERatCapturedLifeState::Alive;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Capture", meta = (Categories = "Capture.Method"))
	FGameplayTag CaptureMethod;

	bool IsValid() const;
};
