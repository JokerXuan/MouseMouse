// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameStateBase.h"
#include "Items/RatCard/RatCardInstance.h"
#include "MouseMouseGameState.generated.h"

class APlayerState;
class AMouseRatCardActor;
class AMouseCapturedRatActor;
class AMouseRatPressActor;
class AMouseMouseGameMode;
class URatDefinition;
class UMouseTeamSaveGame;

/** Objective-driven round phases; results are terminal for this world. */
UENUM(BlueprintType)
enum class ERoundPhase : uint8
{
	Waiting,
	InProgress,
	Succeeded,
	Failed
};

/** Persistent round snapshot. RoundId is zero before the first start, then one. */
USTRUCT(BlueprintType)
struct MOUSEMOUSE_API FMouseRoundState
{
	GENERATED_BODY()

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Round")
	ERoundPhase Phase = ERoundPhase::Waiting;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Round")
	int32 RoundId = 0;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(
	FOnMouseRoundStateChanged,
	const FMouseRoundState&, PreviousState,
	const FMouseRoundState&, NewState
);

/** Persistent objective snapshot; RoundId zero means no round has started. */
USTRUCT(BlueprintType)
struct MOUSEMOUSE_API FMouseRatCollectionProgress
{
	GENERATED_BODY()

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Round|Collection")
	int32 RoundId = 0;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Round|Collection")
	int32 RequiredCount = 0;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Round|Collection")
	int32 CollectedCount = 0;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
	FOnMouseCollectionProgressChanged,
	const FMouseRatCollectionProgress&, NewProgress
);

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnTeamRatCardInventoryChanged);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnTeamRatChipsChanged, int32, NewBalance);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnTeamBlowerUpgradeChanged);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnTeamLaunchPadChanged);

USTRUCT()
struct FMouseTeamEconomy
{
	GENERATED_BODY()

	UPROPERTY()
	int32 RatChips = 0;

	UPROPERTY()
	bool bBelchBlowerUnlocked = false;

	UPROPERTY()
	bool bBelchBlowerAvailable = false;

	UPROPERTY()
	bool bLaunchPadUnlocked = false;

	UPROPERTY()
	bool bLaunchPadAvailable = false;
};

/** One team-wide capture record for a rat definition. */
USTRUCT(BlueprintType)
struct MOUSEMOUSE_API FRatCodexEntry
{
	GENERATED_BODY()

	/** Immutable rat identity shared by all cards of this type. */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Rat Codex")
	TObjectPtr<URatDefinition> RatDefinition = nullptr;

	/** Formal history plus test card discoveries made in this world. */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Rat Codex")
	int32 CapturedCount = 0;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Rat Codex")
	int32 FormalCapturedCount = 0;
};

/**
 * Replicated match-wide state for the mouse team.
 */
UCLASS()
class MOUSEMOUSE_API AMouseMouseGameState : public AGameStateBase
{
	GENERATED_BODY()
	
public:
	AMouseMouseGameState();

	/** Read-only snapshot on server or client, including the state for late joiners. */
	UFUNCTION(BlueprintPure, Category = "Round")
	FMouseRoundState GetRoundState() const
	{
		return RoundState;
	}

	/**
	 * Local notification on the server and receiving clients. Bind future HUDs here
	 * and also read GetRoundState() when binding, since replication may arrive first.
	 * Replication delivers current state; it may coalesce intermediate transitions.
	 */
	UPROPERTY(BlueprintAssignable, Category = "Round")
	FOnMouseRoundStateChanged OnRoundStateChanged;

	/** Bind this AND read the snapshot immediately, including for late joiners. */
	UPROPERTY(BlueprintAssignable, Category = "Round|Collection")
	FOnMouseCollectionProgressChanged OnCollectionProgressChanged;

	UFUNCTION(BlueprintPure, Category = "Round|Collection")
	FMouseRatCollectionProgress GetCollectionProgress() const
	{
		return CollectionProgress;
	}

	UFUNCTION(BlueprintPure, Category = "Round|Collection")
	int32 GetRequiredRatCardCount() const { return CollectionProgress.RequiredCount; }

	UFUNCTION(BlueprintPure, Category = "Round|Collection")
	int32 GetCollectedRatCardCount() const { return CollectionProgress.CollectedCount; }

	UFUNCTION(BlueprintPure, Category = "Round")
	bool IsRoundSucceeded() const { return RoundState.Phase == ERoundPhase::Succeeded; }

	UFUNCTION(BlueprintPure, Category = "Rat Card|Inventory")
	const TArray<FRatCardInstance>& GetTeamRatCardInventory() const { return TeamRatCardInventory; }

	/** Local to each receiving world. Read the current snapshot when binding as well. */
	UPROPERTY(BlueprintAssignable, Category = "Rat Card|Inventory")
	FOnTeamRatCardInventoryChanged OnTeamRatCardInventoryChanged;

	UFUNCTION(BlueprintPure, Category = "Rat Chips")
	int32 GetTeamRatChips() const { return TeamEconomy.RatChips; }

	UPROPERTY(BlueprintAssignable, Category = "Rat Chips")
	FOnTeamRatChipsChanged OnTeamRatChipsChanged;

	UFUNCTION(BlueprintPure, Category = "Blower|Upgrade")
	bool HasBelchBlowerUnlock() const { return TeamEconomy.bBelchBlowerUnlocked; }

	UFUNCTION(BlueprintPure, Category = "Blower|Upgrade")
	bool IsBelchBlowerAvailable() const { return TeamEconomy.bBelchBlowerAvailable; }

	UPROPERTY(BlueprintAssignable, Category = "Blower|Upgrade")
	FOnTeamBlowerUpgradeChanged OnTeamBlowerUpgradeChanged;

	UFUNCTION(BlueprintPure, Category = "Launch Pad")
	bool HasLaunchPadUnlock() const { return TeamEconomy.bLaunchPadUnlocked; }

	UFUNCTION(BlueprintPure, Category = "Launch Pad")
	bool IsLaunchPadAvailable() const { return TeamEconomy.bLaunchPadAvailable; }

	UPROPERTY(BlueprintAssignable, Category = "Launch Pad")
	FOnTeamLaunchPadChanged OnTeamLaunchPadChanged;

	/** Persistent, team-shared codex. Late joiners receive this through replication. */
	UPROPERTY(Replicated, VisibleInstanceOnly, BlueprintReadOnly, Category = "Rat Codex")
	TArray<FRatCodexEntry> TeamRatCodex;

	/**
	 * Server-only codex mutation for the first player pickup of a RatCard.
	 * Returns false when the supplied definition is invalid or this is not the
	 * authoritative GameState. On success, the out values describe this capture.
	 */
	bool RegisterCapturedRat(
		URatDefinition* CapturedRatDefinition,
		int32& OutCapturedCount,
		bool& bOutFirstDiscovery,
		bool bFormalCapture = false
	);

	/**
	 * Transient presentation event for players currently connected to the match.
	 * It deliberately is not retained, unlike TeamRatCodex.
	 */
	UFUNCTION(NetMulticast, Reliable)
	void MulticastRatCaptureRegistered(
		URatDefinition* CapturedRatDefinition,
		APlayerState* CapturingPlayerState,
		int32 CapturedCount,
		bool bFirstDiscovery
	);

	virtual void GetLifetimeReplicatedProps(
		TArray<FLifetimeProperty>& OutLifetimeProps
	) const override;

	/** Blueprint presentation hook; no concrete UI is owned by GameState. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Rat Codex|Broadcast")
	void BP_OnRatCaptureRegistered(
		URatDefinition* CapturedRatDefinition,
		APlayerState* CapturingPlayerState,
		int32 CapturedCount,
		bool bFirstDiscovery
	);

private:
	friend class AMouseMouseGameMode;
	friend class AMouseRatCardActor;
	friend class AMouseRatPressActor;

	void ExportTeamAssets(UMouseTeamSaveGame& Save) const;
	bool RestoreTeamAssets(const UMouseTeamSaveGame& Save, FString& OutError);

	bool CanCreditRatChips(const FGuid& SourceCardId, int32 Yield) const;
	bool TryCommitRatChips(const AMouseRatPressActor& Press, AMouseCapturedRatActor& Body, const FGuid& SourceCardId, int32 Yield);
	void ApplySavedPurchase(const UMouseTeamSaveGame& Save);

	void NotifyTeamRatChips();

	UFUNCTION()
	void OnRep_TeamEconomy(const FMouseTeamEconomy& Previous);

	UPROPERTY(ReplicatedUsing = OnRep_TeamEconomy)
	FMouseTeamEconomy TeamEconomy;

	TSet<FGuid> ProcessedRatBodyIds;

	/** Commit a unique formal capture. The pickup path publishes after objective settlement. */
	bool TryAddCollectedRatCard(const AMouseRatCardActor& RatCard);

	UFUNCTION()
	void OnRep_TeamRatCardInventory();

	UPROPERTY(ReplicatedUsing = OnRep_TeamRatCardInventory)
	TArray<FRatCardInstance> TeamRatCardInventory;

	/** Only GameMode can request a transition; no client setter or RPC is exposed. */
	bool TryTransitionRoundPhase(ERoundPhase NewPhase, int32 RequiredRatCards = 0);

	/** GameMode commits, resolves victory, then explicitly notifies local listeners. */
	bool IncrementCollectedRatCount();

	UFUNCTION()
	void OnRep_CollectionProgress();

	UPROPERTY(ReplicatedUsing = OnRep_CollectionProgress)
	FMouseRatCollectionProgress CollectionProgress;

	UFUNCTION()
	void OnRep_RoundState(FMouseRoundState PreviousState);

	UPROPERTY(ReplicatedUsing = OnRep_RoundState)
	FMouseRoundState RoundState;
};
