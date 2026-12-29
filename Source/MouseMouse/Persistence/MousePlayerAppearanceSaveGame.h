#pragma once

#include "GameFramework/SaveGame.h"
#include "Player/MouseAppearance.h"
#include "MousePlayerAppearanceSaveGame.generated.h"

/** One local player's cosmetics. No team progress, asset references or network identities. */
UCLASS()
class UMousePlayerAppearanceSaveGame : public USaveGame
{
	GENERATED_BODY()
public:
	UPROPERTY(SaveGame)
	int32 Version = 1;

	UPROPERTY(SaveGame)
	FMouseCharacterAppearance Look;

	static FString SlotFor(const UWorld& World);
	static bool Read(const FString& Slot, const UMouseWardrobe& Book, FMouseCharacterAppearance& Out);
	static bool Write(const FString& Slot, const UMouseWardrobe& Book, const FMouseCharacterAppearance& In);
};
