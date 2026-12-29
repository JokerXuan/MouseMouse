#include "World/MouseHingedDoor.h"

#include "Components/StaticMeshComponent.h"
#include "UI/MouseMapText.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "MouseMouseCharacter.h"
#include "Net/UnrealNetwork.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

AMouseHingedDoor::AMouseHingedDoor()
{
	bReplicates = true;
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Frame")));
	Hinge = CreateDefaultSubobject<USceneComponent>(TEXT("Hinge"));
	Hinge->SetupAttachment(RootComponent);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	Panel = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Leaf"));
	Panel->SetupAttachment(Hinge);
	Panel->SetStaticMesh(Cube.Object);
	Handle = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Handle"));
	Handle->SetupAttachment(Hinge);
	Handle->SetStaticMesh(Cube.Object);
	Handle->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Handle->SetCanEverAffectNavigation(false);
	for (int32 Side = 0; Side < 2; ++Side)
	{
		auto* Prompt = CreateDefaultSubobject<UMouseMapTextComponent>(Side ? TEXT("BackPrompt") : TEXT("FrontPrompt"));
		Prompt->SetupAttachment(Hinge);
		DoorLabels.Add(Prompt);
	}
}

void AMouseHingedDoor::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	Panel->SetRelativeLocation(FVector(Width / 2, 0, Height / 2));
	Panel->SetRelativeRotation(FRotator(0, 0, bDisplayOnly ? 90 : 0));
	Panel->SetRelativeScale3D((bDisplayOnly ? FVector(Width, Height, 6) : FVector(Width, 6, Height)) / 100);
	Panel->SetCollisionProfileName(bDisplayOnly ? TEXT("NoCollision") : TEXT("BlockAllDynamic"));
	if (bDisplayOnly)
	{
		Panel->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		Panel->SetCollisionResponseToAllChannels(ECR_Ignore);
		Panel->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	}
	Panel->SetCanEverAffectNavigation(!bDisplayOnly);
	Handle->SetRelativeLocation(FVector(Width * .84, 0, Height * .48));
	Handle->SetRelativeScale3D(FVector(.065, .16, FMath::Min(.22, Height * .003)));
	for (int32 Index = 0; Index < DoorLabels.Num(); ++Index)
	{
		UMouseMapTextComponent* Prompt = DoorLabels[Index];
		const float Side = Index ? -1.f : 1.f;
		Prompt->SetRelativeLocation(FVector(Width * .5, Side * 3.6, Height * .62));
		Prompt->SetRelativeRotation(FRotator(0, Side * 90.f, 0));
		Prompt->SetRelativeScale3D(FVector(Width * .52 / 512.));
	}
	bOpen = bInitiallyOpen;
	ServerAngle = bOpen ? SwingDegrees : 0.f;
	SetAngle(ServerAngle);
	OnRep_Open();
}

void AMouseHingedDoor::BeginPlay()
{
	Super::BeginPlay();
	SetAngle(ServerAngle);
	OnRep_Open();
}

void AMouseHingedDoor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AMouseHingedDoor, bOpen);
	DOREPLIFETIME(AMouseHingedDoor, ServerAngle);
}

void AMouseHingedDoor::PostRegisterAllComponents()
{
	Super::PostRegisterAllComponents();
	RefreshDoorLabels();
}

void AMouseHingedDoor::RefreshDoorLabels()
{
	for (UMouseMapTextComponent* Prompt : DoorLabels)
	{
		Prompt->SetCaption(bOpen ? MouseMapText::Get(TEXT("Close")) : MouseMapText::Get(TEXT("Open")));
	}
}

void AMouseHingedDoor::OnRep_Open()
{
	RefreshDoorLabels();
	if (HasActorBegunPlay() && LatchSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, LatchSound, Handle->GetComponentLocation(), .45f);
	}
}

void AMouseHingedDoor::OnRep_Angle()
{
	SetActorTickEnabled(true);
}

void AMouseHingedDoor::SetAngle(float Angle)
{
	Hinge->SetRelativeRotation(FRotator(0, Angle, 0));
}

bool AMouseHingedDoor::CanSwing(float From, float To) const
{
	if (bDisplayOnly)
	{
		return true;
	}

	// Sample the arc, including between frames. Pad by half a step at the outer edge.
	const int32 Steps = FMath::Max(1, FMath::CeilToInt(FMath::Abs(To - From) / 4.f));
	const float Step = (To - From) / Steps;
	const FVector Scale = GetActorScale3D().GetAbs();
	const double Padding = Width * Scale.X * FMath::DegreesToRadians(FMath::Abs(Step)) * .5;
	const auto Box = FCollisionShape::MakeBox(Scale * FVector(Width / 2, 3, Height / 2) + FVector(0, Padding, 0));
	const FCollisionQueryParams Query(SCENE_QUERY_STAT(DoorClearance), false, this);
	for (int32 Index = 1; Index <= Steps; ++Index)
	{
		const FQuat Rotation = GetActorQuat() * FRotator(0, From + Step * Index, 0).Quaternion();
		const FVector Center = GetActorLocation() + Rotation.RotateVector(Scale * FVector(Width / 2, 0, Height / 2));
		if (GetWorld()->OverlapAnyTestByObjectType(Center, Rotation, FCollisionObjectQueryParams(ECC_Pawn), Box, Query))
		{
			return false;
		}
	}
	return true;
}

void AMouseHingedDoor::Interact_Implementation(AActor* Interactor)
{
	if (!HasAuthority() || !IsValid(Interactor) || !Interactor->IsA<AMouseMouseCharacter>() ||
		!CanSwing(ServerAngle, bOpen ? 0.f : SwingDegrees))
	{
		return;
	}
	bOpen = !bOpen;
	OnRep_Open();
	SetActorTickEnabled(true);
	ForceNetUpdate();
}

void AMouseHingedDoor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const bool bServer = HasAuthority();
	const float Goal = bServer ? (bOpen ? SwingDegrees : 0.f) : ServerAngle;
	const float Current = bServer ? ServerAngle : Hinge->GetRelativeRotation().Yaw;
	const float Next = FMath::FInterpConstantTo(Current, Goal, DeltaSeconds, bServer ? 260.f : 400.f);
	if (bServer)
	{
		if (!CanSwing(Current, Next))
		{
			return;
		}
		ServerAngle = Next;
	}
	SetAngle(Next);
	if (FMath::IsNearlyEqual(Next, Goal))
	{
		SetActorTickEnabled(false);
		if (bServer)
		{
			ForceNetUpdate();
		}
	}
}
