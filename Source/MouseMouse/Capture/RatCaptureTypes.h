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

UENUM(BlueprintType)
enum class ERatDefeatMethod : uint8
{
	None,
	Fall,
	WallImpact,
	HighFall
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

	UPROPERTY(BlueprintReadOnly, Category = "Capture")
	ERatDefeatMethod DefeatMethod = ERatDefeatMethod::None;

	UPROPERTY(BlueprintReadOnly, Category = "Capture")
	int32 RewardMultiplier = 1;

	static FRatCaptureContext BubbleCatch();
	static FRatCaptureContext BubbleImpact(ERatDefeatMethod Method, int32 Multiplier);
	static FRatCaptureContext WindImpact(ERatDefeatMethod Method, int32 Multiplier);
	static FRatCaptureContext LaunchPadImpact(ERatDefeatMethod Method, int32 Multiplier);

	/** Only used between an impact and creation of the body's short-lived visual. */
	UPROPERTY(Transient)
	bool bHadBubble = false;

	bool HasBubbleResidue() const;
	bool IsValid() const;
};
