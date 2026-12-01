#include "UI/MouseRoundHUD.h"

#include "Components/ProgressBar.h"
#include "Components/TextBlock.h"
#include "Engine/World.h"
#include "UI/MouseRoundResult.h"

#define LOCTEXT_NAMESPACE "MouseRoundHUD"

void UMouseRoundHUD::NativeConstruct()
{
	Super::NativeConstruct();

	if (UWorld* World = GetWorld())
	{
		GameStateSetHandle = World->GameStateSetEvent.AddUObject(this, &ThisClass::BindGameState);
		BindGameState(World->GetGameState());
	}
}

void UMouseRoundHUD::NativeDestruct()
{
	if (UWorld* World = GetWorld())
	{
		World->GameStateSetEvent.Remove(GameStateSetHandle);
	}
	GameStateSetHandle.Reset();
	UnbindGameState();
	RefreshResult(ERoundPhase::Waiting, FText::GetEmpty());

	Super::NativeDestruct();
}

void UMouseRoundHUD::BindGameState(AGameStateBase* GameState)
{
	UnbindGameState();

	if (AMouseMouseGameState* MouseGameState = Cast<AMouseMouseGameState>(GameState))
	{
		BoundGameState = MouseGameState;
		MouseGameState->OnCollectionProgressChanged.AddUniqueDynamic(this, &ThisClass::HandleCollectionProgressChanged);
		MouseGameState->OnRoundStateChanged.AddUniqueDynamic(this, &ThisClass::HandleRoundStateChanged);
		MouseGameState->OnTeamRatChipsChanged.AddUniqueDynamic(this, &ThisClass::HandleTeamRatChipsChanged);
	}

	RefreshFromGameState();
	RefreshTeamRatChips(BoundGameState.IsValid() ? BoundGameState->GetTeamRatChips() : 0);
}

void UMouseRoundHUD::UnbindGameState()
{
	if (AMouseMouseGameState* GameState = BoundGameState.Get())
	{
		GameState->OnCollectionProgressChanged.RemoveDynamic(this, &ThisClass::HandleCollectionProgressChanged);
		GameState->OnRoundStateChanged.RemoveDynamic(this, &ThisClass::HandleRoundStateChanged);
		GameState->OnTeamRatChipsChanged.RemoveDynamic(this, &ThisClass::HandleTeamRatChipsChanged);
	}
	BoundGameState.Reset();
}

void UMouseRoundHUD::HandleCollectionProgressChanged(const FMouseRatCollectionProgress& NewProgress)
{
	RefreshFromGameState();
}

void UMouseRoundHUD::HandleRoundStateChanged(const FMouseRoundState& PreviousState, const FMouseRoundState& NewState)
{
	RefreshFromGameState();
}

void UMouseRoundHUD::HandleTeamRatChipsChanged(int32 Balance)
{
	RefreshTeamRatChips(Balance);
}

void UMouseRoundHUD::RefreshTeamRatChips(int32 Balance)
{
	if (TeamRatChipsText)
	{
		TeamRatChipsText->SetText(FText::Format(LOCTEXT("TeamRatChips", "团队鼠片：{0}"), FText::AsNumber(Balance)));
	}
}

void UMouseRoundHUD::RefreshFromGameState()
{
	FMouseRoundState Round;
	FMouseRatCollectionProgress Progress;
	if (const AMouseMouseGameState* GameState = BoundGameState.Get())
	{
		Round = GameState->GetRoundState();
		Progress = GameState->GetCollectionProgress();
	}

	FText ProgressText = LOCTEXT("CollectionPending", "鼠卡收集：同步中…");
	float ProgressPercent = 0.0f;
	// Phase and progress are replicated independently. Only show progress for this round.
	if (Progress.RoundId == Round.RoundId && Progress.RequiredCount > 0)
	{
		ProgressText = FText::Format(LOCTEXT("CollectionProgress", "鼠卡收集：{0} / {1}"),
			FText::AsNumber(Progress.CollectedCount), FText::AsNumber(Progress.RequiredCount));
		ProgressPercent = FMath::Clamp(static_cast<float>(Progress.CollectedCount) / Progress.RequiredCount, 0.0f, 1.0f);
	}

	FText PhaseLabel;
	switch (Round.Phase)
	{
	case ERoundPhase::Waiting:
		PhaseLabel = LOCTEXT("Waiting", "准备中");
		break;
	case ERoundPhase::InProgress:
		PhaseLabel = LOCTEXT("InProgress", "捕鼠进行中");
		break;
	case ERoundPhase::Succeeded:
		PhaseLabel = LOCTEXT("Succeeded", "捕鼠成功");
		break;
	case ERoundPhase::Failed:
		PhaseLabel = LOCTEXT("Failed", "捕鼠失败");
		break;
	}

	CollectionText->SetText(ProgressText);
	CollectionBar->SetPercent(ProgressPercent);
	PhaseText->SetText(PhaseLabel);
	RefreshResult(Round.Phase, ProgressText);
}

void UMouseRoundHUD::RefreshResult(ERoundPhase Phase, const FText& ProgressText)
{
	if (Phase != ERoundPhase::Succeeded)
	{
		if (RoundResult)
		{
			RoundResult->RemoveFromParent();
			RoundResult = nullptr;
		}
		return;
	}

	if (!RoundResult && RoundResultClass)
	{
		RoundResult = CreateWidget<UMouseRoundResult>(GetOwningPlayer(), RoundResultClass);
		if (RoundResult && !RoundResult->AddToPlayerScreen(10))
		{
			RoundResult = nullptr;
		}
	}
	if (RoundResult)
	{
		RoundResult->SetCollectionText(ProgressText);
	}
}

#undef LOCTEXT_NAMESPACE
