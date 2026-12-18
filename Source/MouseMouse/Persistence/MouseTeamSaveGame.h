#pragma once

#include "GameFramework/SaveGame.h"
#include "Items/RatCard/RatCardInstance.h"
#include "MouseTeamSaveGame.generated.h"

UCLASS()
class MOUSEMOUSE_API UMouseTeamSaveGame : public USaveGame
{
	GENERATED_BODY()

public:
	static constexpr int32 CurrentVersion = 1;

	UPROPERTY(SaveGame)
	int32 SaveVersion = 0;

	UPROPERTY(SaveGame)
	TArray<FRatCardInstance> RatCards;

	UPROPERTY(SaveGame)
	int32 TeamRatChips = 0;

	/** Optional tagged property. Existing version 1 saves default to locked. */
	UPROPERTY(SaveGame)
	bool bBelchBlowerUnlocked = false;

	/** Optional in v1. The round's physical supply and availability are never saved. */
	UPROPERTY(SaveGame)
	bool bLaunchPadUnlocked = false;

	UPROPERTY(SaveGame)
	TMap<FName, int32> FormalCodexCounts;

	bool Validate(FString& OutError) const;
	bool WriteToSlot(const FString& Slot);
	static FString GetSlotPath(const FString& Slot);
	static UMouseTeamSaveGame* ReadFromSlot(const FString& Slot, FString& OutError);
};
