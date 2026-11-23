// Copyright Epic Games, Inc. All Rights Reserved.

#include "MouseMouseGameMode.h"
#include "Core/MouseMouseGameState.h"
#include "MouseMouse.h"
#include "Items/RatCard/MouseRatCardActor.h"
#include "MouseMouseCharacter.h"
#include "Rat/RatDefinition.h"

AMouseMouseGameMode::AMouseMouseGameMode()
{
	GameStateClass = AMouseMouseGameState::StaticClass();
}

void AMouseMouseGameMode::StartPlay()
{
	Super::StartPlay();

	if (HasAuthority() && bAutoStartRound)
	{
		StartRound();
	}
}

bool AMouseMouseGameMode::StartRound()
{
	if (!HasAuthority())
	{
		return false;
	}

	AMouseMouseGameState* MouseGameState = GetGameState<AMouseMouseGameState>();
	if (!IsValid(MouseGameState))
	{
		UE_LOG(LogMouseMouse, Error, TEXT("StartRound requires AMouseMouseGameState."));
		return false;
	}

	if (MouseGameState->GetRoundState().Phase != ERoundPhase::Waiting)
	{
		return false;
	}

	CollectedRatCards.Reset();
	return MouseGameState->TryTransitionRoundPhase(
		ERoundPhase::InProgress, FMath::Max(1, RequiredRatCards)
	);
}

bool AMouseMouseGameMode::TryRegisterCollectedRatCard(AMouseRatCardActor* RatCard)
{
	if (!HasAuthority() || !IsValid(RatCard) || !RatCard->HasAuthority() ||
		RatCard->GetWorld() != GetWorld() || !IsValid(RatCard->GetRatDefinition()) ||
		!RatCard->bHasRegisteredCapture)
	{
		return false;
	}

	AMouseMouseGameState* MouseGameState = GetGameState<AMouseMouseGameState>();
	if (!IsValid(MouseGameState))
	{
		return false;
	}

	const FMouseRoundState Round = MouseGameState->GetRoundState();
	const FMouseRatCollectionProgress Progress = MouseGameState->GetCollectionProgress();
	const AMouseMouseCharacter* Holder = Cast<AMouseMouseCharacter>(RatCard->GetHolder());
	const TWeakObjectPtr<AMouseRatCardActor> CardKey(RatCard);
	if (Round.Phase != ERoundPhase::InProgress || Round.RoundId <= 0 ||
		RatCard->CaptureRoundId != Round.RoundId || Progress.RoundId != Round.RoundId ||
		Progress.RequiredCount <= 0 || Progress.CollectedCount >= Progress.RequiredCount ||
		!IsValid(Holder) || Holder->GetHeldActor() != RatCard ||
		CollectedRatCards.Contains(CardKey))
	{
		return false;
	}

	// Seal the identity before the progress delegate can invoke other gameplay.
	CollectedRatCards.Add(CardKey);
	if (!MouseGameState->IncrementCollectedRatCount())
	{
		CollectedRatCards.Remove(CardKey);
		return false;
	}

	if (MouseGameState->GetCollectedRatCardCount() >= Progress.RequiredCount)
	{
		FinishRound(true);
	}
	// Resolve the terminal result before local progress callbacks can request
	// another result. Both replicated snapshots are already committed here.
	MouseGameState->OnRep_CollectionProgress();
	return true;
}

bool AMouseMouseGameMode::FinishRound(bool bSucceeded)
{
	if (!HasAuthority())
	{
		return false;
	}

	AMouseMouseGameState* MouseGameState = GetGameState<AMouseMouseGameState>();
	if (!IsValid(MouseGameState))
	{
		UE_LOG(LogMouseMouse, Error, TEXT("FinishRound requires AMouseMouseGameState."));
		return false;
	}

	return MouseGameState->TryTransitionRoundPhase(
		bSucceeded ? ERoundPhase::Succeeded : ERoundPhase::Failed
	);
}
