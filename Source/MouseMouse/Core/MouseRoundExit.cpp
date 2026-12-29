#include "Core/MouseRoundExit.h"

#include "Components/StaticMeshComponent.h"
#include "UI/MouseMapText.h"
#include "GameFramework/PlayerController.h"
#include "MouseMouseCharacter.h"
#include "MouseMouseGameMode.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"

AMouseRoundExit::AMouseRoundExit()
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
	OnRep_Status();
}

void AMouseRoundExit::BeginPlay()
{
	Super::BeginPlay();
	OnRep_Status();
}

void AMouseRoundExit::Interact_Implementation(AActor* Interactor)
{
	const AMouseMouseCharacter* Player = Cast<AMouseMouseCharacter>(Interactor);
	APlayerController* Controller = Player ? Cast<APlayerController>(Player->GetController()) : nullptr;
	AMouseMouseGameMode* Mode = HasAuthority() ? GetWorld()->GetAuthGameMode<AMouseMouseGameMode>() : nullptr;
	if (Mode && Controller && Controller->GetPawn() == Player)
	{
		Mode->RequestNextRound(*Controller, *this);
	}
}

void AMouseRoundExit::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AMouseRoundExit, Status);
}

void AMouseRoundExit::SetStatus(EMouseRoundExitStatus NewStatus)
{
	Status = NewStatus;
	OnRep_Status();
	ForceNetUpdate();
}

void AMouseRoundExit::OnRep_Status()
{
	switch (Status)
	{
	case EMouseRoundExitStatus::Ready:
		PanelLabel->SetCaption(MouseMapText::Get(TEXT("NextRound")));
		break;
	case EMouseRoundExitStatus::WaitingForPress:
		PanelLabel->SetCaption(MouseMapText::Get(TEXT("Press")));
		break;
	case EMouseRoundExitStatus::Travelling:
		PanelLabel->SetCaption(MouseMapText::Get(TEXT("Travelling")));
		break;
	case EMouseRoundExitStatus::Failed:
		PanelLabel->SetCaption(MouseMapText::Get(TEXT("RetryRound")));
		break;
	}
}
