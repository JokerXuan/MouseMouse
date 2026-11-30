#pragma once

#include "CoreMinimal.h"
#include "RatCardInstance.generated.h"

UENUM(BlueprintType)
enum class ERatCardSourceType : uint8
{
	WildCapture = 0,
	Breeding = 1
};

/** One card's identity and lineage, stored independently of its world representation. */
USTRUCT(BlueprintType)
struct MOUSEMOUSE_API FRatCardInstance
{
	GENERATED_BODY()

	/** Unique identifier for this card. */
	UPROPERTY(BlueprintReadOnly, SaveGame, Category = "Rat Card|Identity")
	FGuid InstanceId;

	/** Species key matching URatDefinition::RatId. */
	UPROPERTY(BlueprintReadOnly, SaveGame, Category = "Rat Card|Identity")
	FName RatId = NAME_None;

	/** Seed available for deterministic variation of this card. */
	UPROPERTY(BlueprintReadOnly, SaveGame, Category = "Rat Card|Identity")
	int32 VariationSeed = 0;

	UPROPERTY(BlueprintReadOnly, SaveGame, Category = "Rat Card|Lineage")
	ERatCardSourceType SourceType = ERatCardSourceType::WildCapture;

	/** First parent's card instance ID. Empty for a wild capture. */
	UPROPERTY(BlueprintReadOnly, SaveGame, Category = "Rat Card|Lineage")
	FGuid ParentAId;

	/** Second parent's card instance ID. Empty for a wild capture. */
	UPROPERTY(BlueprintReadOnly, SaveGame, Category = "Rat Card|Lineage")
	FGuid ParentBId;

	/** Wild captures start at generation zero. */
	UPROPERTY(BlueprintReadOnly, SaveGame, Category = "Rat Card|Lineage")
	int32 Generation = 0;

	bool HasValidIdentity() const
	{
		return InstanceId.IsValid() && !RatId.IsNone();
	}
};
