// Fill out your copyright notice in the Description page of Project Settings.

#include "Items/RatCard/MouseRatCardActor.h"

#include "Core/MouseMouseGameState.h"
#include "Engine/World.h"
#include "GameFramework/PlayerState.h"
#include "MouseMouseCharacter.h"
#include "MouseMouseGameMode.h"
#include "Net/UnrealNetwork.h"
#include "Rat/RatDefinition.h"


AMouseRatCardActor::AMouseRatCardActor()
{
	// AMousePickupActor supplies replication, movement replication, collision,
	// physics, holder handling, and player interaction for a dropped card.
}

void AMouseRatCardActor::GetLifetimeReplicatedProps(
	TArray<FLifetimeProperty>& OutLifetimeProps
) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(
		AMouseRatCardActor,
		RatDefinition
	);

	DOREPLIFETIME(
		AMouseRatCardActor,
		bHasRegisteredCapture
	);
}

void AMouseRatCardActor::SetRatDefinition(
	URatDefinition* NewRatDefinition
)
{
	if (!HasAuthority() ||
		bHasRegisteredCapture || CaptureRoundId != INDEX_NONE ||
		RatDefinition == NewRatDefinition)
	{
		return;
	}

	RatDefinition = NewRatDefinition;
	ForceNetUpdate();
}

void AMouseRatCardActor::InitializeCaptureSource(int32 InRoundId)
{
	if (HasAuthority() && !HasActorBegunPlay() && !bHasRegisteredCapture &&
		CaptureRoundId == INDEX_NONE && InRoundId > 0 && IsValid(RatDefinition))
	{
		CaptureRoundId = InRoundId;
	}
}

void AMouseRatCardActor::OnHolderChanged(
	ACharacter* OldHolder,
	ACharacter* NewHolder
)
{
	if (!HasAuthority())
	{
		return;
	}

	Super::OnHolderChanged(OldHolder, NewHolder);

	AMouseMouseCharacter* CapturingCharacter =
		Cast<AMouseMouseCharacter>(NewHolder);

	if (bHasRegisteredCapture ||
		!IsValid(CapturingCharacter) ||
		!IsValid(RatDefinition))
	{
		return;
	}

	UWorld* World = GetWorld();

	if (!World)
	{
		return;
	}

	AMouseMouseGameState* MouseGameState =
		World->GetGameState<AMouseMouseGameState>();

	if (!IsValid(MouseGameState))
	{
		return;
	}

	int32 CapturedCount = 0;
	bool bFirstDiscovery = false;

	if (!MouseGameState->RegisterCapturedRat(
		RatDefinition,
		CapturedCount,
		bFirstDiscovery
	))
	{
		return;
	}

	// Mark the physical card before notifying clients so future drops, pickups,
	// and handoffs cannot register this capture again.
	bHasRegisteredCapture = true;
	ForceNetUpdate();

	// Codex discovery and objective eligibility are deliberately independent:
	// preplaced cards still discover a rat type but carry no valid round stamp.
	if (AMouseMouseGameMode* MouseGameMode = World->GetAuthGameMode<AMouseMouseGameMode>())
	{
		MouseGameMode->TryRegisterCollectedRatCard(this);
	}

	MouseGameState->MulticastRatCaptureRegistered(
		RatDefinition,
		CapturingCharacter->GetPlayerState(),
		CapturedCount,
		bFirstDiscovery
	);
}
