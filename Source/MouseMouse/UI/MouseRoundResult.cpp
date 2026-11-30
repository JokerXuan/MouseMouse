#include "UI/MouseRoundResult.h"

#include "Components/TextBlock.h"

void UMouseRoundResult::NativeConstruct()
{
	Super::NativeConstruct();

	PlayAnimation(VictoryFadeIn);
}

void UMouseRoundResult::SetCollectionText(const FText& Text)
{
	ResultCollectionText->SetText(Text);
}
