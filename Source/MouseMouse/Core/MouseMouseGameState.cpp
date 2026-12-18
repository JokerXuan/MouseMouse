// Fill out your copyright notice in the Description page of Project Settings.


#include "Core/MouseMouseGameState.h"

#include "AssetRegistry/AssetRegistryModule.h"
#include "Items/RatCard/MouseRatCardActor.h"
#include "Items/RatBody/MouseCapturedRatActor.h"
#include "MouseMouse.h"
#include "MouseMouseCharacter.h"
#include "Net/UnrealNetwork.h"
#include "Persistence/MouseTeamSaveGame.h"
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
	DOREPLIFETIME(AMouseMouseGameState, TeamEconomy);
}

bool AMouseMouseGameState::CanCreditRatChips(const FGuid& SourceCardId, int32 Yield) const
{
	return HasAuthority() && SourceCardId.IsValid() && Yield > 0 &&
		Yield <= MAX_int32 - TeamEconomy.RatChips && !ProcessedRatBodyIds.Contains(SourceCardId);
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
	TeamEconomy.RatChips += Yield;
	ForceNetUpdate();
	return true;
}

void AMouseMouseGameState::NotifyTeamRatChips()
{
	OnTeamRatChipsChanged.Broadcast(TeamEconomy.RatChips);
}

void AMouseMouseGameState::OnRep_TeamEconomy(const FMouseTeamEconomy& Previous)
{
	if (Previous.RatChips != TeamEconomy.RatChips)
	{
		NotifyTeamRatChips();
	}
	if (Previous.bBelchBlowerUnlocked != TeamEconomy.bBelchBlowerUnlocked ||
		Previous.bBelchBlowerAvailable != TeamEconomy.bBelchBlowerAvailable)
	{
		OnTeamBlowerUpgradeChanged.Broadcast();
	}
	if (Previous.bLaunchPadUnlocked != TeamEconomy.bLaunchPadUnlocked ||
		Previous.bLaunchPadAvailable != TeamEconomy.bLaunchPadAvailable)
	{
		OnTeamLaunchPadChanged.Broadcast();
	}
}

void AMouseMouseGameState::ApplySavedPurchase(const UMouseTeamSaveGame& Save)
{
	const FMouseTeamEconomy Previous = TeamEconomy;
	TeamEconomy.RatChips = Save.TeamRatChips;
	TeamEconomy.bBelchBlowerUnlocked = Save.bBelchBlowerUnlocked;
	TeamEconomy.bLaunchPadUnlocked = Save.bLaunchPadUnlocked;
	ForceNetUpdate();
	OnRep_TeamEconomy(Previous);
}

void AMouseMouseGameState::ExportTeamAssets(UMouseTeamSaveGame& Save) const
{
	Save.SaveVersion = UMouseTeamSaveGame::CurrentVersion;
	Save.RatCards = TeamRatCardInventory;
	Save.TeamRatChips = TeamEconomy.RatChips;
	Save.bBelchBlowerUnlocked = TeamEconomy.bBelchBlowerUnlocked;
	Save.bLaunchPadUnlocked = TeamEconomy.bLaunchPadUnlocked;
	Save.FormalCodexCounts.Reset();
	for (const FRatCodexEntry& Entry : TeamRatCodex)
	{
		if (Entry.FormalCapturedCount > 0 && IsValid(Entry.RatDefinition))
		{
			int32& Count = Save.FormalCodexCounts.FindOrAdd(Entry.RatDefinition->RatId);
			Count += FMath::Min(Entry.FormalCapturedCount, MAX_int32 - Count);
		}
	}
}

bool AMouseMouseGameState::RestoreTeamAssets(const UMouseTeamSaveGame& Save, FString& OutError)
{
	if (!HasAuthority() || !Save.Validate(OutError))
	{
		return false;
	}

	TSet<FName> RequiredIds;
	for (const auto& Entry : Save.FormalCodexCounts)
	{
		RequiredIds.Add(Entry.Key);
	}
	for (const FRatCardInstance& Card : Save.RatCards)
	{
		RequiredIds.Add(Card.RatId);
	}

	TMap<FName, URatDefinition*> Definitions;
	if (!RequiredIds.IsEmpty())
	{
		IAssetRegistry& Registry = FAssetRegistryModule::GetRegistry();
		const FString RatFolder = TEXT("/Game/MouseGame/Data/Rats");
		Registry.ScanPathsSynchronous({RatFolder});
		FARFilter Filter;
		Filter.PackagePaths.Add(FName(*RatFolder));
		Filter.ClassPaths.Add(URatDefinition::StaticClass()->GetClassPathName());
		Filter.bRecursivePaths = true;
		Filter.bRecursiveClasses = true;
		TArray<FAssetData> Assets;
		Registry.GetAssets(Filter, Assets);
		for (const FAssetData& Asset : Assets)
		{
			URatDefinition* Definition = Cast<URatDefinition>(Asset.GetAsset());
			if (!Definition || !RequiredIds.Contains(Definition->RatId))
			{
				continue;
			}
			if (Definitions.Contains(Definition->RatId))
			{
				OutError = FString::Printf(TEXT("Ambiguous RatId %s under %s"), *Definition->RatId.ToString(), *RatFolder);
				return false;
			}
			Definitions.Add(Definition->RatId, Definition);
		}
		for (FName Id : RequiredIds)
		{
			if (!Definitions.Contains(Id))
			{
				OutError = FString::Printf(TEXT("Unknown RatId %s under %s"), *Id.ToString(), *RatFolder);
				return false;
			}
		}
	}

	TArray<FRatCodexEntry> RestoredCodex;
	for (const auto& Entry : Save.FormalCodexCounts)
	{
		FRatCodexEntry& Restored = RestoredCodex.AddDefaulted_GetRef();
		Restored.RatDefinition = Definitions.FindChecked(Entry.Key);
		Restored.CapturedCount = Entry.Value;
		Restored.FormalCapturedCount = Entry.Value;
	}

	TeamRatCardInventory = Save.RatCards;
	TeamRatCodex = MoveTemp(RestoredCodex);
	const FMouseTeamEconomy Previous = TeamEconomy;
	TeamEconomy.RatChips = Save.TeamRatChips;
	TeamEconomy.bBelchBlowerUnlocked = Save.bBelchBlowerUnlocked;
	TeamEconomy.bBelchBlowerAvailable = Save.bBelchBlowerUnlocked;
	TeamEconomy.bLaunchPadUnlocked = Save.bLaunchPadUnlocked;
	TeamEconomy.bLaunchPadAvailable = Save.bLaunchPadUnlocked;
	ForceNetUpdate();
	OnRep_TeamRatCardInventory();
	OnRep_TeamEconomy(Previous);
	return true;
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
	bool& bOutFirstDiscovery,
	bool bFormalCapture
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

		Entry.CapturedCount += Entry.CapturedCount < MAX_int32 ? 1 : 0;
		Entry.FormalCapturedCount += bFormalCapture && Entry.FormalCapturedCount < MAX_int32 ? 1 : 0;
		OutCapturedCount = Entry.CapturedCount;
		ForceNetUpdate();

		return true;
	}

	FRatCodexEntry& NewEntry = TeamRatCodex.AddDefaulted_GetRef();
	NewEntry.RatDefinition = CapturedRatDefinition;
	NewEntry.CapturedCount = 1;
	NewEntry.FormalCapturedCount = bFormalCapture ? 1 : 0;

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
