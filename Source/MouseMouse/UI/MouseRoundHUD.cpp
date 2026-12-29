#include "UI/MouseRoundHUD.h"
#include "UI/MouseMapText.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"

#include "Components/ProgressBar.h"
#include "Components/TextBlock.h"
#include "Engine/World.h"
#include "UI/MouseRoundResult.h"

void UMouseRoundHUD::NativeConstruct()
{
	Super::NativeConstruct();

	const FName HintName(TEXT("CrewShortcut"));
	if (auto* Canvas = Cast<UCanvasPanel>(WidgetTree->RootWidget); Canvas && !WidgetTree->FindWidget(HintName))
	{
		auto* Hint = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), HintName);
		Hint->SetText(MouseMapText::Get(TEXT("CrewShortcut")));
		auto Font = Hint->GetFont();
		Font.Size = 16;
		Hint->SetFont(Font);
		Hint->SetShadowColorAndOpacity(FLinearColor(0,0,0,.85f));
		Hint->SetShadowOffset(FVector2D(1,2));
		Hint->SetVisibility(ESlateVisibility::HitTestInvisible);
		auto* Corner = Canvas->AddChildToCanvas(Hint);
		Corner->SetAnchors(FAnchors(1,1));
		Corner->SetAlignment(FVector2D(1,1));
		Corner->SetAutoSize(true);
		Corner->SetPosition(FVector2D(-28,-26));
	}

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
		TeamRatChipsText->SetText(FText::Format(MouseMapText::Get(TEXT("TeamRatChips")), FText::AsNumber(Balance)));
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

	FText ProgressText = MouseMapText::Get(TEXT("CollectionPending"));
	float ProgressPercent = 0.0f;
	// Phase and progress are replicated independently. Only show progress for this round.
	if (Progress.RoundId == Round.RoundId && Progress.RequiredCount > 0)
	{
		ProgressText = FText::Format(MouseMapText::Get(TEXT("CollectionProgress")),
			FText::AsNumber(Progress.CollectedCount), FText::AsNumber(Progress.RequiredCount));
		ProgressPercent = FMath::Clamp(static_cast<float>(Progress.CollectedCount) / Progress.RequiredCount, 0.0f, 1.0f);
	}

	FText PhaseLabel;
	switch (Round.Phase)
	{
	case ERoundPhase::Waiting:
		PhaseLabel = MouseMapText::Get(TEXT("Waiting"));
		break;
	case ERoundPhase::InProgress:
		PhaseLabel = MouseMapText::Get(TEXT("InProgress"));
		break;
	case ERoundPhase::Succeeded:
		PhaseLabel = MouseMapText::Get(TEXT("Succeeded"));
		break;
	case ERoundPhase::Failed:
		PhaseLabel = MouseMapText::Get(TEXT("Failed"));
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
