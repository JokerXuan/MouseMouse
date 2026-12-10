// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "MouseMouseGameMode.generated.h"

class AMouseRatCardActor;
class AMouseRatPressActor;
class AMouseMouseGameState;
class AMouseMouseCharacter;
class AMouseBlowerUpgradeStation;
class AMouseRoundExit;
class UMouseTeamSaveGame;
enum class EMouseBlowerPurchaseResult : uint8;

/**
 * Server-authoritative control of an objective-driven round.
 */
UCLASS(abstract)
class MOUSEMOUSE_API AMouseMouseGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AMouseMouseGameMode();

	virtual void InitGameState() override;
	virtual void StartPlay() override;

#if WITH_DEV_AUTOMATION_TESTS
	/** Explicit scoped opt-in for tests. Regular automation never uses a player's slot. */
	static FString AutomationTeamSaveSlot;
#endif

#if !UE_BUILD_SHIPPING
	static void DumpTeamSave(UWorld* World);
#endif

	/** Starts only from Waiting. Returns false on a rejected or repeated call. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Round")
	bool StartRound();

	/** Ends only an InProgress round. The first result is final for this world. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Round")
	bool FinishRound(bool bSucceeded);

protected:
	/** Starts after world BeginPlay. Objectives must explicitly finish the round. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Round")
	bool bAutoStartRound = true;

	/** Team objective, snapshotted at StartRound; repeated rat types are allowed. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Round|Collection",
		meta = (ClampMin = "1", UIMin = "1"))
	int32 RequiredRatCards = 3;

private:
	friend class AMouseRatCardActor;
	friend class AMouseRatPressActor;
	friend class AMouseRoundExit;
	friend class AMouseBlowerUpgradeStation;

	bool SaveTeamAssets();
	bool WriteTeamAssets(UMouseTeamSaveGame& Snapshot);
	EMouseBlowerPurchaseResult TryBuyBlowerUpgrade(const AMouseBlowerUpgradeStation& Station,
		const AMouseMouseCharacter& Buyer);
	bool RequestNextRound(APlayerController& Requester, AMouseRoundExit& Exit);
	void ContinueNextRound();

	TWeakObjectPtr<AMouseRoundExit> PendingRoundExit;
	FTimerHandle NextRoundTimer;
	bool bNextRoundRequested = false;
	TWeakObjectPtr<AMouseMouseGameState> LoadedTeamSaveState;
	FString TeamSaveSlot;
	bool bTeamSaveWritable = false;

	/** Called only by a card after its first authoritative player/codex pickup. */
	bool TryRegisterCollectedRatCard(AMouseRatCardActor* RatCard);

	/** Server round-local actor identities; weak keys do not keep cards alive. */
	TSet<TWeakObjectPtr<AMouseRatCardActor>> CollectedRatCards;
};



