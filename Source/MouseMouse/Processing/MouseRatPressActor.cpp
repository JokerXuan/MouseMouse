#include "Processing/MouseRatPressActor.h"

#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/MouseMouseGameState.h"
#include "MouseMouseGameMode.h"
#include "Items/RatBody/MouseCapturedRatActor.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"
#include "Processing/RatProcessingRules.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

AMouseRatPressActor::AMouseRatPressActor()
{
	bReplicates = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	MachineMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Machine"));
	MachineMesh->SetupAttachment(RootComponent);
	MachineMesh->SetStaticMesh(Cube.Object);
	MachineMesh->SetRelativeLocation(FVector(0, 0, 9));
	MachineMesh->SetRelativeScale3D(FVector(1.85, 1.65, 0.18));
	MachineMesh->SetCollisionProfileName(TEXT("BlockAll"));

	Intake = CreateDefaultSubobject<UBoxComponent>(TEXT("Intake"));
	Intake->SetupAttachment(RootComponent);
	Intake->SetRelativeLocation(FVector(0, 0, 55));
	Intake->SetBoxExtent(FVector(78, 68, 43));
	Intake->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Intake->SetCollisionResponseToAllChannels(ECR_Ignore);
	Intake->SetCollisionResponseToChannel(ECC_PhysicsBody, ECR_Overlap);
	Intake->SetCollisionResponseToChannel(ECC_WorldDynamic, ECR_Overlap);
	Intake->SetGenerateOverlapEvents(true);
	Intake->OnComponentBeginOverlap.AddDynamic(this, &ThisClass::OnIntakeOverlap);

	ProcessingPoint = CreateDefaultSubobject<USceneComponent>(TEXT("Processing Point"));
	ProcessingPoint->SetupAttachment(RootComponent);
	ProcessingPoint->SetRelativeLocation(FVector(0, 0, 36));

	Platen = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Platen"));
	Platen->SetupAttachment(RootComponent);
	Platen->SetStaticMesh(Cube.Object);
	Platen->SetRelativeLocation(FVector(0, 0, 84));
	Platen->SetRelativeScale3D(FVector(1.4, 1.28, 0.12));
	Platen->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	OutputPoint = CreateDefaultSubobject<USceneComponent>(TEXT("Output Point"));
	OutputPoint->SetupAttachment(RootComponent);
	OutputPoint->SetRelativeLocation(FVector(76, 48, 22));

	OutputChip = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Output Chip"));
	OutputChip->SetupAttachment(OutputPoint);
	OutputChip->SetStaticMesh(Cylinder.Object);
	OutputChip->SetRelativeScale3D(FVector(0.25, 0.25, 0.06));
	OutputChip->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	OutputChip->SetVisibility(false);
}

void AMouseRatPressActor::PostInitializeComponents()
{
	Super::PostInitializeComponents();
	PlatenRestPosition = Platen->GetRelativeLocation();
}

void AMouseRatPressActor::BeginPlay()
{
	Super::BeginPlay();
	OnRep_PressState();
	QueueIntakeScan();
}

void AMouseRatPressActor::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	bEndingPlay = true;
	GetWorldTimerManager().ClearTimer(ScanTimer);
	ClearBatch(HasAuthority() && (EndPlayReason == EEndPlayReason::Destroyed || EndPlayReason == EEndPlayReason::RemovedFromWorld));
	Super::EndPlay(EndPlayReason);
}

void AMouseRatPressActor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AMouseRatPressActor, PressState);
}

void AMouseRatPressActor::OnIntakeOverlap(UPrimitiveComponent* Component, AActor* OtherActor,
	UPrimitiveComponent* OtherComponent, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	if (IsValid(OtherActor) && OtherActor->IsA<AMouseCapturedRatActor>())
	{
		QueueIntakeScan();
	}
}

void AMouseRatPressActor::QueueIntakeScan()
{
	if (HasAuthority() && !bEndingPlay && !PressState.bProcessing && !ScanTimer.IsValid())
	{
		ScanTimer = GetWorldTimerManager().SetTimerForNextTick(this, &ThisClass::ScanIntake);
	}
}

void AMouseRatPressActor::ScanIntake()
{
	ScanTimer.Invalidate();
	AMouseMouseGameState* State = GetWorld()->GetGameState<AMouseMouseGameState>();
	const AMouseMouseGameMode* Mode = GetWorld()->GetAuthGameMode<AMouseMouseGameMode>();
	if (bEndingPlay || PressState.bProcessing || !IsValid(State) || (Mode && Mode->bNextRoundRequested))
	{
		return;
	}

	const URatProcessingRules* Rules = ProcessingRules ? ProcessingRules.Get() : GetDefault<URatProcessingRules>();
	TArray<AActor*> Overlaps;
	Intake->GetOverlappingActors(Overlaps, AMouseCapturedRatActor::StaticClass());
	for (AActor* Actor : Overlaps)
	{
		AMouseCapturedRatActor* Body = CastChecked<AMouseCapturedRatActor>(Actor);
		if (!IsValid(Body) || Body->GetHolder() || !Body->CanBePickedUp())
		{
			continue;
		}

		const FCapturedRatBodyData BodyData = Body->GetBodyData();
		const ERatCapturedLifeState LifeState = Body->GetLifeState();
		const int32 Yield = Rules->CalculateRatChipYield(BodyData, LifeState);
		if (!State->CanCreditRatChips(BodyData.SourceCardInstanceId, Yield))
		{
			continue;
		}

		ActiveBody = Body;
		AcceptedBodyData = BodyData;
		PressState.AcceptedLifeState = LifeState;
		ExpectedYield = Yield;
		const float Duration = FMath::IsFinite(ProcessingDuration) ? FMath::Max(ProcessingDuration, 0.05f) : 2.0f;
		PressState.bProcessing = true;
		PressState.EndServerTime = State->GetServerWorldTimeSeconds() + Duration;
		Body->OnDestroyed.AddUniqueDynamic(this, &ThisClass::OnActiveBodyDestroyed);
		if (!Body->TryBeginProcessing(*this))
		{
			ClearBatch(false);
			continue;
		}
		if (bEndingPlay || !IsValid(Body) || ActiveBody != Body)
		{
			return;
		}

		Body->SetActorLocationAndRotation(ProcessingPoint->GetComponentLocation(), ProcessingPoint->GetComponentRotation(),
			false, nullptr, ETeleportType::TeleportPhysics);
		Body->ForceNetUpdate();
		GetWorldTimerManager().SetTimer(ProcessingTimer, this, &ThisClass::FinishProcessing, Duration);
		PublishPressState();
		return;
	}
}

void AMouseRatPressActor::FinishProcessing()
{
	AMouseMouseGameState* State = GetWorld()->GetGameState<AMouseMouseGameState>();
	AMouseCapturedRatActor* Body = ActiveBody;
	if (!IsValid(State) || !IsValid(Body) ||
		!State->TryCommitRatChips(*this, *Body, AcceptedBodyData.SourceCardInstanceId, ExpectedYield))
	{
		ClearBatch(true);
		PublishPressState();
		QueueIntakeScan();
		return;
	}

	ClearBatch(false);
	++PressState.CompletedBatches;
	if (AMouseMouseGameMode* Mode = GetWorld()->GetAuthGameMode<AMouseMouseGameMode>())
	{
		Mode->SaveTeamAssets();
	}
	Body->Destroy();
	State->NotifyTeamRatChips();
	PublishPressState();
	QueueIntakeScan();
}

void AMouseRatPressActor::OnActiveBodyDestroyed(AActor* DestroyedActor)
{
	if (ActiveBody == DestroyedActor)
	{
		ClearBatch(false);
		PublishPressState();
		QueueIntakeScan();
	}
}

void AMouseRatPressActor::ClearBatch(bool bReleaseBody)
{
	GetWorldTimerManager().ClearTimer(ProcessingTimer);
	AMouseCapturedRatActor* Body = ActiveBody;
	ActiveBody = nullptr;
	AcceptedBodyData = FCapturedRatBodyData();
	PressState.AcceptedLifeState = ERatCapturedLifeState::Alive;
	ExpectedYield = 0;
	PressState.bProcessing = false;
	PressState.EndServerTime = 0.0;
	if (IsValid(Body))
	{
		Body->OnDestroyed.RemoveDynamic(this, &ThisClass::OnActiveBodyDestroyed);
		if (bReleaseBody)
		{
			Body->CancelProcessing(*this);
		}
	}
}

void AMouseRatPressActor::PublishPressState()
{
	ForceNetUpdate();
	OnRep_PressState();
}

void AMouseRatPressActor::OnRep_PressState()
{
	Platen->SetRelativeLocation(PlatenRestPosition - FVector(0, 0, PressState.bProcessing ? PlatenStroke : 0.0f));
	OutputChip->SetVisibility(PressState.CompletedBatches > 0);
	if (!HasActorBegunPlay())
	{
		return;
	}

	const bool bStartSound = bPresentationInitialized && PressState.bProcessing && !bPresentedProcessing;
	const bool bOutputSound = bPresentationInitialized && PressState.CompletedBatches > PresentedCompletedBatches;
	bPresentationInitialized = true;
	bPresentedProcessing = PressState.bProcessing;
	PresentedCompletedBatches = PressState.CompletedBatches;
	if (GetNetMode() != NM_DedicatedServer)
	{
		if (bStartSound && PressStartSound)
		{
			UGameplayStatics::PlaySoundAtLocation(this, PressStartSound, Platen->GetComponentLocation());
		}
		if (bOutputSound && ChipOutputSound)
		{
			UGameplayStatics::PlaySoundAtLocation(this, ChipOutputSound, OutputPoint->GetComponentLocation());
		}
	}
	BP_OnPressStateChanged(PressState);
}
