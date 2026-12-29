// Copyright Epic Games, Inc. All Rights Reserved.

#include "MouseMouseGameMode.h"
#include "Player/MouseAppearance.h"
#include "Algo/AnyOf.h"
#include "Core/MouseBlowerUpgradeStation.h"
#include "Core/MouseMouseGameState.h"
#include "Core/MouseRoundExit.h"
#include "EngineUtils.h"
#include "Engine/TargetPoint.h"
#include "Items/Tools/MouseLaunchPad.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "MouseMouse.h"
#include "Items/RatCard/MouseRatCardActor.h"
#include "MouseMouseCharacter.h"
#include "Persistence/MouseTeamSaveGame.h"
#include "Processing/MouseRatPressActor.h"
#include "Rat/RatDefinition.h"
#include "TimerManager.h"

namespace
{
constexpr TCHAR DefaultTeamSlot[] = TEXT("MouseMouse_Team");
}

#if WITH_DEV_AUTOMATION_TESTS
FString AMouseMouseGameMode::AutomationTeamSaveSlot;
#endif

#if !UE_BUILD_SHIPPING
namespace
{
FAutoConsoleCommandWithWorld DumpTeamSaveCommand(
	TEXT("MouseMouse.DumpTeamSave"),
	TEXT("Print the current team assets and the host's saved snapshot without writing."),
	FConsoleCommandWithWorldDelegate::CreateStatic(&AMouseMouseGameMode::DumpTeamSave));

void LogTeamSnapshot(const TCHAR* Label, const UMouseTeamSaveGame& Save)
{
	UE_LOG(LogMouseMouse, Display, TEXT("TeamSave %s version=%d cards=%d chips=%d belchUnlocked=%d launchPadUnlocked=%d"),
		Label, Save.SaveVersion, Save.RatCards.Num(), Save.TeamRatChips, Save.bBelchBlowerUnlocked, Save.bLaunchPadUnlocked);
	for (const FRatCardInstance& Card : Save.RatCards)
	{
		UE_LOG(LogMouseMouse, Display, TEXT("TeamSave %s card guid=%s rat=%s seed=%d"),
			Label, *Card.InstanceId.ToString(EGuidFormats::DigitsWithHyphens), *Card.RatId.ToString(), Card.VariationSeed);
	}
	TArray<FName> RatIds;
	Save.FormalCodexCounts.GetKeys(RatIds);
	RatIds.Sort(FNameLexicalLess());
	for (FName RatId : RatIds)
	{
		UE_LOG(LogMouseMouse, Display, TEXT("TeamSave %s codex rat=%s formal=%d"),
			Label, *RatId.ToString(), Save.FormalCodexCounts.FindChecked(RatId));
	}
}
}
#endif

AMouseMouseGameMode::AMouseMouseGameMode()
{
	GameStateClass = AMouseMouseGameState::StaticClass();
	PlayerStateClass = AMouseCrewPlayerState::StaticClass();
}

void AMouseMouseGameMode::InitGameState()
{
	Super::InitGameState();

	AMouseMouseGameState* State = GetGameState<AMouseMouseGameState>();
	if (!HasAuthority() || GetNetMode() == NM_DedicatedServer || !IsValid(State) || LoadedTeamSaveState.Get() == State)
	{
		return;
	}
	LoadedTeamSaveState = State;
	bTeamSaveWritable = false;
	TeamSaveSlot = DefaultTeamSlot;
	if (GIsAutomationTesting)
	{
#if WITH_DEV_AUTOMATION_TESTS
		TeamSaveSlot = AutomationTeamSaveSlot;
#else
		TeamSaveSlot.Reset();
#endif
		if (TeamSaveSlot.IsEmpty())
		{
			return;
		}
	}
#if !UE_BUILD_SHIPPING
	else
	{
		FString OverrideSlot;
		if (FParse::Value(FCommandLine::Get(), TEXT("MouseTeamSaveSlot="), OverrideSlot))
		{
			TeamSaveSlot = MoveTemp(OverrideSlot);
		}
	}
#endif

	if (TeamSaveSlot.IsEmpty() || TeamSaveSlot.Len() > 80 ||
		Algo::AnyOf(TeamSaveSlot, [](TCHAR Character)
		{
			return !FChar::IsAlnum(Character) && Character != TEXT('_') && Character != TEXT('-');
		}))
	{
		UE_LOG(LogMouseMouse, Warning, TEXT("Team save slot name is invalid. Autosave disabled for this world."));
		TeamSaveSlot.Reset();
		return;
	}

	if (!UGameplayStatics::DoesSaveGameExist(TeamSaveSlot, 0))
	{
		bTeamSaveWritable = true;
		UE_LOG(LogMouseMouse, Display, TEXT("Team save '%s' has no file. Starting with empty team assets."), *TeamSaveSlot);
		return;
	}

	FString Error;
	const UMouseTeamSaveGame* Save = UMouseTeamSaveGame::ReadFromSlot(TeamSaveSlot, Error);
	if (!Save || !State->RestoreTeamAssets(*Save, Error))
	{
		UE_LOG(LogMouseMouse, Warning, TEXT("Team save '%s' rejected: %s. Original file retained; autosave disabled for this world."),
			*TeamSaveSlot, *Error);
		return;
	}

	bTeamSaveWritable = true;
	UE_LOG(LogMouseMouse, Display, TEXT("Team save '%s' restored: cards=%d codex=%d chips=%d belchUnlocked=%d launchPadUnlocked=%d"),
		*TeamSaveSlot, Save->RatCards.Num(), Save->FormalCodexCounts.Num(), Save->TeamRatChips, Save->bBelchBlowerUnlocked, Save->bLaunchPadUnlocked);
}

bool AMouseMouseGameMode::SaveTeamAssets()
{
	const AMouseMouseGameState* State = GetGameState<AMouseMouseGameState>();
	if (!HasAuthority() || !bTeamSaveWritable || !IsValid(State))
	{
		return false;
	}

	UMouseTeamSaveGame* Snapshot = NewObject<UMouseTeamSaveGame>();
	State->ExportTeamAssets(*Snapshot);
	return WriteTeamAssets(*Snapshot);
}

bool AMouseMouseGameMode::WriteTeamAssets(UMouseTeamSaveGame& Snapshot)
{
	if (!HasAuthority() || !bTeamSaveWritable || !LoadedTeamSaveState.IsValid() || LoadedTeamSaveState.Get() != GetGameState<AMouseMouseGameState>())
	{
		return false;
	}

	FString Error;
	if (!Snapshot.Validate(Error))
	{
		UE_LOG(LogMouseMouse, Warning, TEXT("Team save '%s' skipped: %s"), *TeamSaveSlot, *Error);
		return false;
	}
	if (!Snapshot.WriteToSlot(TeamSaveSlot))
	{
		UE_LOG(LogMouseMouse, Warning, TEXT("Team save '%s' could not be written."), *TeamSaveSlot);
		return false;
	}

	UE_LOG(LogMouseMouse, Display, TEXT("Team save '%s' written: cards=%d codex=%d chips=%d belchUnlocked=%d launchPadUnlocked=%d"),
		*TeamSaveSlot, Snapshot.RatCards.Num(), Snapshot.FormalCodexCounts.Num(), Snapshot.TeamRatChips, Snapshot.bBelchBlowerUnlocked, Snapshot.bLaunchPadUnlocked);
	return true;
}

EMouseBlowerPurchaseResult AMouseMouseGameMode::TryBuyTeamUpgrade(const AMouseBlowerUpgradeStation& Station,
	const AMouseMouseCharacter& Buyer)
{
	AMouseMouseGameState* State = GetGameState<AMouseMouseGameState>();
	const APlayerController* Controller = Cast<APlayerController>(Buyer.GetController());
	if (!HasAuthority() || !IsValid(State) || !Controller || Controller->GetPawn() != &Buyer ||
		Buyer.GetWorld() != GetWorld() || Station.GetWorld() != GetWorld() ||
		!State->IsRoundSucceeded() || bNextRoundRequested || !GetWorld()->NextURL.IsEmpty() || GetWorld()->IsInSeamlessTravel())
	{
		return EMouseBlowerPurchaseResult::Unavailable;
	}
	const bool bPad = Station.SellsLaunchPad();
	if (bPad ? State->HasLaunchPadUnlock() : State->HasBelchBlowerUnlock())
	{
		return EMouseBlowerPurchaseResult::Purchased;
	}

	const int32 Price = Station.GetUpgradePrice();
	if (State->GetTeamRatChips() < Price)
	{
		return EMouseBlowerPurchaseResult::InsufficientChips;
	}

	UMouseTeamSaveGame* Snapshot = NewObject<UMouseTeamSaveGame>();
	State->ExportTeamAssets(*Snapshot);
	Snapshot->TeamRatChips -= Price;
	if (bPad)
	{
		Snapshot->bLaunchPadUnlocked = true;
	}
	else
	{
		Snapshot->bBelchBlowerUnlocked = true;
	}
	// Complete the synchronous save before publishing either half of the purchase.
	if (!WriteTeamAssets(*Snapshot))
	{
		return EMouseBlowerPurchaseResult::SaveFailed;
	}

	State->ApplySavedPurchase(*Snapshot);
	UE_LOG(LogMouseMouse, Display, TEXT("Team purchased %s for %d chips (balance %d)"),
		bPad ? TEXT("launch pad") : TEXT("belch blower"), Price, Snapshot->TeamRatChips);
	return EMouseBlowerPurchaseResult::Purchased;
}

bool AMouseMouseGameMode::RequestNextRound(APlayerController& Requester, AMouseRoundExit& Exit)
{
	const AMouseMouseGameState* State = GetGameState<AMouseMouseGameState>();
	if (!HasAuthority() || !Requester.IsLocalController() || Requester.GetWorld() != GetWorld() ||
		Exit.GetWorld() != GetWorld() || !IsValid(State) || !State->IsRoundSucceeded() || bNextRoundRequested ||
		!GetWorld()->NextURL.IsEmpty() || GetWorld()->IsInSeamlessTravel())
	{
		return false;
	}

	bNextRoundRequested = true;
	PendingRoundExit = &Exit;
	Exit.SetStatus(EMouseRoundExitStatus::WaitingForPress);
	// Let this frame's accepted interactions finish before taking the snapshot.
	NextRoundTimer = GetWorldTimerManager().SetTimerForNextTick(this, &ThisClass::ContinueNextRound);
	return true;
}

void AMouseMouseGameMode::ContinueNextRound()
{
	for (TActorIterator<AMouseRatPressActor> It(GetWorld()); It; ++It)
	{
		if (It->GetPressState().bProcessing)
		{
			GetWorldTimerManager().SetTimer(NextRoundTimer, this, &ThisClass::ContinueNextRound, 0.1f);
			return;
		}
	}

	AMouseRoundExit* Exit = PendingRoundExit.Get();
	const FString Map = UWorld::RemovePIEPrefix(GetWorld()->GetOutermost()->GetName());
	if (SaveTeamAssets())
	{
		if (Exit)
		{
			Exit->SetStatus(EMouseRoundExitStatus::Travelling);
		}
		if (GetWorld()->ServerTravel(Map + TEXT("?NoSeamlessTravel")))
		{
			UE_LOG(LogMouseMouse, Display, TEXT("Next round requested after press settlement: %s"), *Map);
			return;
		}
	}

	bNextRoundRequested = false;
	PendingRoundExit.Reset();
	for (TActorIterator<AMouseRatPressActor> It(GetWorld()); It; ++It)
	{
		It->QueueIntakeScan();
	}
	if (Exit)
	{
		Exit->SetStatus(EMouseRoundExitStatus::Failed);
	}
}

#if !UE_BUILD_SHIPPING
void AMouseMouseGameMode::DumpTeamSave(UWorld* World)
{
	const AMouseMouseGameState* State = World ? World->GetGameState<AMouseMouseGameState>() : nullptr;
	if (!State)
	{
		UE_LOG(LogMouseMouse, Display, TEXT("TeamSave: run this command in a playing world."));
		return;
	}

	const AMouseMouseGameMode* Mode = World->GetAuthGameMode<AMouseMouseGameMode>();
	UE_LOG(LogMouseMouse, Display, TEXT("TeamSave slot=%s progress=%d/%d"),
		Mode ? *Mode->TeamSaveSlot : TEXT("<server replica>"),
		State->GetCollectedRatCardCount(), State->GetRequiredRatCardCount());
	UMouseTeamSaveGame* Snapshot = NewObject<UMouseTeamSaveGame>();
	State->ExportTeamAssets(*Snapshot);
	LogTeamSnapshot(TEXT("live"), *Snapshot);

	if (Mode && !Mode->TeamSaveSlot.IsEmpty())
	{
		const FString Path = UMouseTeamSaveGame::GetSlotPath(Mode->TeamSaveSlot);
		UE_LOG(LogMouseMouse, Display, TEXT("TeamSave file=%s autosave=%s"), *Path,
			Mode->bTeamSaveWritable ? TEXT("enabled") : TEXT("blocked"));
		if (!UGameplayStatics::DoesSaveGameExist(Mode->TeamSaveSlot, 0))
		{
			UE_LOG(LogMouseMouse, Display, TEXT("TeamSave disk: no file."));
			return;
		}

		FString Error;
		const UMouseTeamSaveGame* Disk = UMouseTeamSaveGame::ReadFromSlot(Mode->TeamSaveSlot, Error);
		if (Disk && Disk->Validate(Error))
		{
			LogTeamSnapshot(TEXT("disk"), *Disk);
		}
		else
		{
			UE_LOG(LogMouseMouse, Display, TEXT("TeamSave disk: %s"), *Error);
		}
	}
}
#endif

void AMouseMouseGameMode::StartPlay()
{
	Super::StartPlay();

	// Exactly one shared pickup in a licensed world. Login and respawn never issue equipment.
	const auto* State = GetGameState<AMouseMouseGameState>();
	if (HasAuthority() && State && State->IsLaunchPadAvailable())
	{
		for (TActorIterator<AMouseBlowerUpgradeStation> It(GetWorld()); It; ++It)
		{
			if (It->SellsLaunchPad() && IsValid(It->SupplyPoint) && It->SupplyClass)
			{
				const ATargetPoint* Point = It->SupplyPoint;
				FActorSpawnParameters Params;
				Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
				Params.TransformScaleMethod = ESpawnActorScaleMethod::MultiplyWithRoot;
				auto* Pad = GetWorld()->SpawnActor<AMouseLaunchPad>(It->SupplyClass, Point->GetActorLocation(),
					Point->GetActorRotation(), Params);
				UE_LOG(LogMouseMouse, Display, TEXT("Launch pad supply %s at %s"), *GetNameSafe(Pad), *Point->GetActorLocation().ToCompactString());
				break;
			}
		}
	}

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
