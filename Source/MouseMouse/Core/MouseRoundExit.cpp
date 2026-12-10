#include "Core/MouseRoundExit.h"

#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "GameFramework/PlayerController.h"
#include "MouseMouseCharacter.h"
#include "MouseMouseGameMode.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"

#define LOCTEXT_NAMESPACE "MouseRoundExit"

AMouseRoundExit::AMouseRoundExit()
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
		Sign->SetText(LOCTEXT("Ready", "NEXT ROUND\nHost: press E after victory\nUnpressed bodies will be cleared"));
		break;
	case EMouseRoundExitStatus::WaitingForPress:
		Sign->SetText(LOCTEXT("Press", "FINISHING ACTIVE PRESS BATCHES"));
		break;
	case EMouseRoundExitStatus::Travelling:
		Sign->SetText(LOCTEXT("Travelling", "STARTING NEXT ROUND"));
		break;
	case EMouseRoundExitStatus::Failed:
		Sign->SetText(LOCTEXT("Failed", "COULD NOT START NEXT ROUND\nHost: press E to retry"));
		break;
	}
}

#undef LOCTEXT_NAMESPACE
