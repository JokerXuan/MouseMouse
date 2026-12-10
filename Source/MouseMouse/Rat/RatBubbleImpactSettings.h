#pragma once

#include "Capture/RatCaptureTypes.h"
#include "RatBubbleImpactSettings.generated.h"

struct FRatBubbleImpact
{
	float Damage = 0.0f;
	ERatDefeatMethod Method = ERatDefeatMethod::None;
	int32 RewardMultiplier = 1;
};

USTRUCT(BlueprintType)
struct MOUSEMOUSE_API FRatBubbleImpactSettings
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Wall", meta = (ClampMin = "0"))
	float MinWallSpeed = 350.0f;

	UPROPERTY(EditAnywhere, Category = "Wall", meta = (ClampMin = "0"))
	float WallDamagePerSpeed = 0.19f;

	UPROPERTY(EditAnywhere, Category = "Floor", meta = (ClampMin = "0"))
	float MinLandingSpeed = 480.0f;

	UPROPERTY(EditAnywhere, Category = "Floor", meta = (ClampMin = "0"))
	float MinLandingHeight = 55.0f;

	UPROPERTY(EditAnywhere, Category = "Floor", meta = (ClampMin = "0"))
	float FallDamagePerSpeed = 0.09f;

	UPROPERTY(EditAnywhere, Category = "Floor", meta = (ClampMin = "0"))
	float FallDamagePerHeight = 0.15f;

	UPROPERTY(EditAnywhere, Category = "Floor", meta = (ClampMin = "0"))
	float HighFallHeight = 330.0f;

	UPROPERTY(EditAnywhere, Category = "Damage", meta = (ClampMin = "0"))
	float MaximumDamage = 140.0f;

	FRatBubbleImpact Evaluate(const FVector& IncomingVelocity, const FVector& SurfaceNormal,
		bool bLanding, float FallHeight) const;
};
