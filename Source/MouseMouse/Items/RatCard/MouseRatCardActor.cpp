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

	DOREPLIFETIME_CONDITION(AMouseRatCardActor, CardInstance, COND_InitialOnly);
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

bool AMouseRatCardActor::InitializeWildCapture(URatDefinition* Definition, int32 InRoundId)
{
	if (!HasAuthority() || HasActorBegunPlay() || bHasRegisteredCapture ||
		CaptureRoundId != INDEX_NONE || InRoundId <= 0 ||
		!IsValid(Definition) || Definition->RatId.IsNone())
	{
		return false;
	}

	RatDefinition = Definition;
	CaptureRoundId = InRoundId;
	CardInstance.InstanceId = FGuid::NewGuid();
	CardInstance.RatId = Definition->RatId;
	CardInstance.SourceType = ERatCardSourceType::WildCapture;
	CardInstance.VariationSeed = static_cast<int32>(GetTypeHash(CardInstance.InstanceId) & MAX_int32);
	return true;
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

	if (!CanBePickedUp() || bHasRegisteredCapture ||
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

	// Unstamped test cards keep their P1 codex behavior. A stamped capture must
	// enter the inventory before it contributes to the codex or goal.
	const bool bHasCaptureSource = CaptureRoundId != INDEX_NONE;
	if (bHasCaptureSource && !MouseGameState->TryAddCollectedRatCard(*this))
	{
		return;
	}

	int32 CapturedCount = 0;
	bool bFirstDiscovery = false;

	if (!MouseGameState->RegisterCapturedRat(
		RatDefinition,
		CapturedCount,
		bFirstDiscovery,
		bHasCaptureSource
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
		if (bHasCaptureSource)
		{
			MouseGameMode->SaveTeamAssets();
		}
		MouseGameMode->TryRegisterCollectedRatCard(this);
	}

	if (bHasCaptureSource)
	{
		MouseGameState->OnRep_TeamRatCardInventory();
	}

	MouseGameState->MulticastRatCaptureRegistered(
		RatDefinition,
		CapturingCharacter->GetPlayerState(),
		CapturedCount,
		bFirstDiscovery
	);
}
