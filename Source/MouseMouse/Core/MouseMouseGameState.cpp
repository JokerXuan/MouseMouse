// Fill out your copyright notice in the Description page of Project Settings.


#include "Core/MouseMouseGameState.h"

#include "Items/RatCard/MouseRatCardActor.h"
#include "Items/RatBody/MouseCapturedRatActor.h"
#include "MouseMouse.h"
#include "MouseMouseCharacter.h"
#include "Net/UnrealNetwork.h"
#include "Processing/MouseRatPressActor.h"
#include "Rat/RatDefinition.h"

AMouseMouseGameState::AMouseMouseGameState()
{
	// GameStateBase is replicated by the framework; keep this explicit because
	// TeamRatCodex is authoritative match state.
	bReplicates = true;
}

void AMouseMouseGameState::GetLifetimeReplicatedProps(
	TArray<FLifetimeProperty>& OutLifetimeProps
) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(
		AMouseMouseGameState,
		TeamRatCodex
	);
	DOREPLIFETIME(AMouseMouseGameState, RoundState);
	DOREPLIFETIME(AMouseMouseGameState, CollectionProgress);
	DOREPLIFETIME(AMouseMouseGameState, TeamRatCardInventory);
	DOREPLIFETIME(AMouseMouseGameState, TeamRatChips);
}

bool AMouseMouseGameState::CanCreditRatChips(const FGuid& SourceCardId, int32 Yield) const
{
	return HasAuthority() && SourceCardId.IsValid() && Yield > 0 &&
		Yield <= MAX_int32 - TeamRatChips && !ProcessedRatBodyIds.Contains(SourceCardId);
}

bool AMouseMouseGameState::TryCommitRatChips(const AMouseRatPressActor& Press, AMouseCapturedRatActor& Body,
	const FGuid& SourceCardId, int32 Yield)
{
	if (!CanCreditRatChips(SourceCardId, Yield) || Press.GetWorld() != GetWorld() || Body.GetWorld() != GetWorld() ||
		Body.BodyData.SourceCardInstanceId != SourceCardId || !Body.MarkConsumed(Press))
	{
		return false;
	}

	ProcessedRatBodyIds.Add(SourceCardId);
	TeamRatChips += Yield;
	ForceNetUpdate();
	return true;
}

void AMouseMouseGameState::OnRep_TeamRatChips()
{
	OnTeamRatChipsChanged.Broadcast(TeamRatChips);
}

bool AMouseMouseGameState::TryAddCollectedRatCard(const AMouseRatCardActor& RatCard)
{
	const FRatCardInstance& Instance = RatCard.CardInstance;
	const URatDefinition* Definition = RatCard.GetRatDefinition();
	const AMouseMouseCharacter* Holder = Cast<AMouseMouseCharacter>(RatCard.GetHolder());
	if (!HasAuthority() || !RatCard.HasAuthority() || RatCard.GetWorld() != GetWorld() || !RatCard.CanBePickedUp() ||
		RoundState.RoundId <= 0 || RatCard.CaptureRoundId != RoundState.RoundId ||
		!IsValid(Holder) || Holder->GetHeldActor() != &RatCard || !IsValid(Definition) ||
		!Instance.HasValidIdentity() || Instance.RatId != Definition->RatId ||
		Instance.SourceType != ERatCardSourceType::WildCapture)
	{
		return false;
	}

	if (TeamRatCardInventory.ContainsByPredicate([&Instance](const FRatCardInstance& Entry)
	{
		return Entry.InstanceId == Instance.InstanceId;
	}))
	{
		return false;
	}

	TeamRatCardInventory.Add(Instance);
	ForceNetUpdate();
	return true;
}

void AMouseMouseGameState::OnRep_TeamRatCardInventory()
{
	OnTeamRatCardInventoryChanged.Broadcast();
}

bool AMouseMouseGameState::TryTransitionRoundPhase(ERoundPhase NewPhase, int32 RequiredRatCards)
{
	if (!HasAuthority())
	{
		return false;
	}

	const bool bStarting = RoundState.Phase == ERoundPhase::Waiting &&
		NewPhase == ERoundPhase::InProgress;
	const bool bFinishing = RoundState.Phase == ERoundPhase::InProgress &&
		(NewPhase == ERoundPhase::Succeeded || NewPhase == ERoundPhase::Failed);
	if (!bStarting && !bFinishing)
	{
		return false;
	}
	if (bStarting && RequiredRatCards <= 0)
	{
		return false;
	}

	const FMouseRoundState PreviousState = RoundState;
	RoundState.Phase = NewPhase;
	if (bStarting)
	{
		++RoundState.RoundId;
		// Commit both snapshots before any local listener can run gameplay.
		CollectionProgress.RoundId = RoundState.RoundId;
		CollectionProgress.RequiredCount = RequiredRatCards;
		CollectionProgress.CollectedCount = 0;
	}

	ForceNetUpdate();
	// RepNotify is not invoked automatically for authoritative C++ assignments.
	OnRep_RoundState(PreviousState);
	if (bStarting)
	{
		OnRep_CollectionProgress();
	}
	return true;
}

bool AMouseMouseGameState::IncrementCollectedRatCount()
{
	if (!HasAuthority() || RoundState.Phase != ERoundPhase::InProgress ||
		CollectionProgress.RoundId != RoundState.RoundId ||
		CollectionProgress.RequiredCount <= 0 ||
		CollectionProgress.CollectedCount >= CollectionProgress.RequiredCount)
	{
		return false;
	}

	++CollectionProgress.CollectedCount;
	ForceNetUpdate();
	return true;
}

void AMouseMouseGameState::OnRep_CollectionProgress()
{
	// A value snapshot also protects callback arguments from reentrant listeners.
	const FMouseRatCollectionProgress NewProgress = CollectionProgress;
	UE_LOG(LogMouseMouse, Log, TEXT("Round %d collection: %d/%d (%s)."),
		NewProgress.RoundId, NewProgress.CollectedCount, NewProgress.RequiredCount,
		HasAuthority() ? TEXT("Server") : TEXT("Client"));
	OnCollectionProgressChanged.Broadcast(NewProgress);
}

void AMouseMouseGameState::OnRep_RoundState(FMouseRoundState PreviousState)
{
	// Snapshot the new state so a server listener can safely finish during the callback.
	const FMouseRoundState NewState = RoundState;
	UE_LOG(LogMouseMouse, Log, TEXT("Round %d: %s -> %s (%s)."),
		NewState.RoundId,
		*UEnum::GetValueAsString(PreviousState.Phase),
		*UEnum::GetValueAsString(NewState.Phase),
		HasAuthority() ? TEXT("Server") : TEXT("Client"));
	OnRoundStateChanged.Broadcast(PreviousState, NewState);
}

bool AMouseMouseGameState::RegisterCapturedRat(
	URatDefinition* CapturedRatDefinition,
	int32& OutCapturedCount,
	bool& bOutFirstDiscovery
)
{
	OutCapturedCount = 0;
	bOutFirstDiscovery = false;

	if (!HasAuthority() ||
		!IsValid(CapturedRatDefinition))
	{
		return false;
	}

	for (FRatCodexEntry& Entry : TeamRatCodex)
	{
		if (Entry.RatDefinition != CapturedRatDefinition)
		{
			continue;
		}

		++Entry.CapturedCount;
		OutCapturedCount = Entry.CapturedCount;
		ForceNetUpdate();

		return true;
	}

	FRatCodexEntry& NewEntry = TeamRatCodex.AddDefaulted_GetRef();
	NewEntry.RatDefinition = CapturedRatDefinition;
	NewEntry.CapturedCount = 1;

	OutCapturedCount = NewEntry.CapturedCount;
	bOutFirstDiscovery = true;
	ForceNetUpdate();

	return true;
}

void AMouseMouseGameState::MulticastRatCaptureRegistered_Implementation(
	URatDefinition* CapturedRatDefinition,
	APlayerState* CapturingPlayerState,
	int32 CapturedCount,
	bool bFirstDiscovery
)
{
	BP_OnRatCaptureRegistered(
		CapturedRatDefinition,
		CapturingPlayerState,
		CapturedCount,
		bFirstDiscovery
	);
}
