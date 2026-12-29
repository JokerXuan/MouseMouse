#include "Core/MouseBlowerUpgradeStation.h"

#include "Components/StaticMeshComponent.h"
#include "UI/MouseMapText.h"
#include "Engine/World.h"
#include "MouseMouseCharacter.h"
#include "MouseMouseGameMode.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"

AMouseBlowerUpgradeStation::AMouseBlowerUpgradeStation()
{
	bReplicates = true;
	Panel = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Panel"));
	SetRootComponent(Panel);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	Panel->SetStaticMesh(Cube.Object);
	Panel->SetCollisionProfileName(TEXT("BlockAll"));

	PanelLabel = CreateDefaultSubobject<UMouseMapTextComponent>(TEXT("PanelText"));
	PanelLabel->SetupAttachment(Panel);
	PanelLabel->SetRelativeLocation(FVector(51.5, 0, 0));
	PanelLabel->ConfigurePanel();
}

void AMouseBlowerUpgradeStation::PostRegisterAllComponents()
{
	Super::PostRegisterAllComponents();
	RefreshSign();
}

void AMouseBlowerUpgradeStation::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	RefreshSign();
}

void AMouseBlowerUpgradeStation::BeginPlay()
{
	Super::BeginPlay();
	GameStateSetHandle = GetWorld()->GameStateSetEvent.AddUObject(this, &ThisClass::BindGameState);
	BindGameState(GetWorld()->GetGameState());
}

void AMouseBlowerUpgradeStation::EndPlay(EEndPlayReason::Type EndPlayReason)
{
	GetWorld()->GameStateSetEvent.Remove(GameStateSetHandle);
	UnbindGameState();
	Super::EndPlay(EndPlayReason);
}

void AMouseBlowerUpgradeStation::BindGameState(AGameStateBase* NewState)
{
	UnbindGameState();
	if (AMouseMouseGameState* State = Cast<AMouseMouseGameState>(NewState))
	{
		BoundGameState = State;
		State->OnTeamBlowerUpgradeChanged.AddUniqueDynamic(this, &ThisClass::RefreshSign);
		State->OnTeamLaunchPadChanged.AddUniqueDynamic(this, &ThisClass::RefreshSign);
		State->OnRoundStateChanged.AddUniqueDynamic(this, &ThisClass::HandleRoundChanged);
		State->OnTeamRatChipsChanged.AddUniqueDynamic(this, &ThisClass::HandleBalanceChanged);
	}
	RefreshSign();
}

void AMouseBlowerUpgradeStation::UnbindGameState()
{
	if (AMouseMouseGameState* State = BoundGameState.Get())
	{
		State->OnTeamBlowerUpgradeChanged.RemoveDynamic(this, &ThisClass::RefreshSign);
		State->OnTeamLaunchPadChanged.RemoveDynamic(this, &ThisClass::RefreshSign);
		State->OnRoundStateChanged.RemoveDynamic(this, &ThisClass::HandleRoundChanged);
		State->OnTeamRatChipsChanged.RemoveDynamic(this, &ThisClass::HandleBalanceChanged);
	}
	BoundGameState.Reset();
}

void AMouseBlowerUpgradeStation::HandleRoundChanged(const FMouseRoundState& Previous, const FMouseRoundState& Current)
{
	RefreshSign();
}

void AMouseBlowerUpgradeStation::HandleBalanceChanged(int32 NewBalance)
{
	RefreshSign();
}

void AMouseBlowerUpgradeStation::Interact_Implementation(AActor* Interactor)
{
	const AMouseMouseCharacter* Buyer = Cast<AMouseMouseCharacter>(Interactor);
	AMouseMouseGameMode* Mode = HasAuthority() ? GetWorld()->GetAuthGameMode<AMouseMouseGameMode>() : nullptr;
	if (Mode && Buyer)
	{
		LastResult = Mode->TryBuyTeamUpgrade(*this, *Buyer);
		RefreshSign();
		ForceNetUpdate();
	}
}

void AMouseBlowerUpgradeStation::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AMouseBlowerUpgradeStation, LastResult);
}

void AMouseBlowerUpgradeStation::RefreshSign()
{
	const AMouseMouseGameState* State = BoundGameState.Get();
	const int32 Balance = State ? State->GetTeamRatChips() : 0;
	FText Status = MouseMapText::Get(TEXT("WinFirst"));
	const bool bPad = SellsLaunchPad();
	if (State && (bPad ? State->IsLaunchPadAvailable() : State->IsBelchBlowerAvailable()))
	{
		Status = bPad ? MouseMapText::Get(TEXT("PadAvailable")) : MouseMapText::Get(TEXT("Available"));
	}
	else if (State && (bPad ? State->HasLaunchPadUnlock() : State->HasBelchBlowerUnlock()))
	{
		Status = MouseMapText::Get(TEXT("Purchased"));
	}
	else if (State && State->IsRoundSucceeded())
	{
		if (Balance < GetUpgradePrice())
		{
			Status = MouseMapText::Get(TEXT("Insufficient"));
		}
		else if (LastResult == EMouseBlowerPurchaseResult::SaveFailed)
		{
			Status = MouseMapText::Get(TEXT("Retry"));
		}
		else
		{
			Status = MouseMapText::Get(TEXT("Buy"));
		}
	}

	PanelLabel->SetCaption(FText::Format(bPad ? MouseMapText::Get(TEXT("PadStation")) :
		MouseMapText::Get(TEXT("Station")),
		FText::AsNumber(GetUpgradePrice()), FText::AsNumber(Balance), Status));
}
