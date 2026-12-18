#include "Core/MouseBlowerUpgradeStation.h"

#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/World.h"
#include "MouseMouseCharacter.h"
#include "MouseMouseGameMode.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"

#define LOCTEXT_NAMESPACE "MouseBlowerUpgradeStation"

AMouseBlowerUpgradeStation::AMouseBlowerUpgradeStation()
{
	bReplicates = true;
	Panel = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Panel"));
	SetRootComponent(Panel);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	Panel->SetStaticMesh(Cube.Object);
	Panel->SetCollisionProfileName(TEXT("BlockAll"));

	Sign = CreateDefaultSubobject<UTextRenderComponent>(TEXT("Sign"));
	Sign->SetupAttachment(Panel);
	Sign->SetRelativeLocation(FVector(51, 0, 0));
	Sign->SetHorizontalAlignment(EHTA_Center);
	Sign->SetVerticalAlignment(EVRTA_TextCenter);
	Sign->SetWorldSize(11.0f);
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
	FText Status = LOCTEXT("WinFirst", "Win the round to buy");
	const bool bPad = SellsLaunchPad();
	if (State && (bPad ? State->IsLaunchPadAvailable() : State->IsBelchBlowerAvailable()))
	{
		Status = bPad ? LOCTEXT("PadAvailable", "UNLOCKED   One shared pad") : LOCTEXT("Available", "UNLOCKED   Hold RMB to suck");
	}
	else if (State && (bPad ? State->HasLaunchPadUnlock() : State->HasBelchBlowerUnlock()))
	{
		Status = LOCTEXT("Purchased", "PURCHASED   Available next round");
	}
	else if (State && State->IsRoundSucceeded())
	{
		if (Balance < GetUpgradePrice())
		{
			Status = LOCTEXT("Insufficient", "Not enough chips   Press rat bodies");
		}
		else if (LastResult == EMouseBlowerPurchaseResult::SaveFailed)
		{
			Status = LOCTEXT("Retry", "Save failed   Press E to retry");
		}
		else
		{
			Status = LOCTEXT("Ready", "Press E to buy for the team");
		}
	}

	Sign->SetText(FText::Format(bPad ? LOCTEXT("PadStation", "LAUNCH PAD LICENSE\n{0} chips   Team balance {1}\n{2}") :
		LOCTEXT("Station", "BELCH VACUUM UPGRADE\n{0} chips   Team balance {1}\n{2}"),
		FText::AsNumber(GetUpgradePrice()), FText::AsNumber(Balance), Status));
}

#undef LOCTEXT_NAMESPACE
