#include "UI/MouseWorldStatusComponent.h"

#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Styling/CoreStyle.h"
#include "TimerManager.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Notifications/SProgressBar.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

TSharedRef<SWidget> UMouseWorldStatusWidget::RebuildWidget()
{
	return SNew(SBorder)
		.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
		.BorderBackgroundColor(FLinearColor(0.015f, 0.027f, 0.045f))
		.Padding(FMargin(6.0f, 3.0f))
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().FillHeight(1).VAlign(VAlign_Center)
			[
				SAssignNew(Label, STextBlock)
				.Justification(ETextJustify::Center)
				.Font(FCoreStyle::GetDefaultFontStyle("Bold", 18))
				.ColorAndOpacity(FLinearColor::White)
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 2)
			[
				SAssignNew(Progress, SProgressBar)
				.FillColorAndOpacity(FLinearColor(0.1f, 0.78f, 0.64f))
			]
		];
}

void UMouseWorldStatusWidget::SetStatus(const FText& Text, float Fraction)
{
	if (Label)
	{
		Label->SetText(Text);
		Progress->SetVisibility(Fraction >= 0.0f ? EVisibility::HitTestInvisible : EVisibility::Collapsed);
		Progress->SetPercent(FMath::Clamp(Fraction, 0.0f, 1.0f));
	}
}

void UMouseWorldStatusWidget::ReleaseSlateResources(bool bReleaseChildren)
{
	Super::ReleaseSlateResources(bReleaseChildren);
	Label.Reset();
	Progress.Reset();
}

UMouseWorldStatusComponent::UMouseWorldStatusComponent()
{
	SetWidgetClass(UMouseWorldStatusWidget::StaticClass());
	SetWidgetSpace(EWidgetSpace::World);
	SetDrawSize(FVector2D(192.0, 44.0));
	SetTwoSided(true);
	SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SetCanEverAffectNavigation(false);
	SetVisibility(false);
	SetAbsolute(false, true, true);
	SetRelativeScale3D(FVector(0.36));
}

void UMouseWorldStatusComponent::ShowStatus(const FText& Text, float Fraction, float Seconds)
{
	UWorld* World = GetWorld();
	if (!World || World->GetNetMode() == NM_DedicatedServer)
	{
		return;
	}

	VisibleUntil = FMath::Max(VisibleUntil, World->GetTimeSeconds() + Seconds);
	SetVisibility(true);
	InitWidget();
	if (UMouseWorldStatusWidget* StatusWidget = Cast<UMouseWorldStatusWidget>(GetUserWidgetObject()))
	{
		StatusWidget->TakeWidget();
		StatusWidget->SetStatus(Text, Fraction);
	}
	UpdateBillboard();
	if (!World->GetTimerManager().IsTimerActive(BillboardTimer))
	{
		World->GetTimerManager().SetTimer(BillboardTimer, this, &ThisClass::UpdateBillboard, 0.05f, true);
	}
}

void UMouseWorldStatusComponent::UpdateBillboard()
{
	UWorld* World = GetWorld();
	const APlayerController* LocalPlayer = World->GetFirstPlayerController();
	if (World->GetTimeSeconds() >= VisibleUntil || !LocalPlayer || !LocalPlayer->IsLocalController())
	{
		SetVisibility(false);
		World->GetTimerManager().ClearTimer(BillboardTimer);
		return;
	}

	FVector ViewLocation;
	FRotator ViewRotation;
	LocalPlayer->GetPlayerViewPoint(ViewLocation, ViewRotation);
	SetWorldRotation((ViewLocation - GetComponentLocation()).Rotation());
}

void UMouseWorldStatusComponent::EndPlay(EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(BillboardTimer);
	}
	Super::EndPlay(EndPlayReason);
}
