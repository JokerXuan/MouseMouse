#include "Items/Tools/MouseRatBlowerActor.h"

#include "Components/AudioComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Items/Food/MouseFoodActor.h"
#include "Items/RatBody/MouseCapturedRatActor.h"
#include "MouseMouseCharacter.h"
#include "Net/UnrealNetwork.h"
#include "Rat/MouseRatCharacter.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

AMouseRatBlowerActor::AMouseRatBlowerActor()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
	PrimaryActorTick.TickInterval = 1.0f / 30.0f;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	Mesh->SetStaticMesh(Cube.Object);
	Mesh->SetRelativeScale3D(FVector(0.36, 0.24, 0.26));
	Mesh->SetCollisionProfileName(TEXT("PhysicsActor"));
	Mesh->SetCanEverAffectNavigation(false);

	Handle = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Handle"));
	Handle->SetupAttachment(Mesh);
	Handle->SetStaticMesh(Cube.Object);
	Handle->SetAbsolute(false, false, true);
	Handle->SetRelativeLocation(FVector(-20, 0, 67));
	Handle->SetRelativeRotation(FRotator(-15, 0, 0));
	Handle->SetRelativeScale3D(FVector(0.12, 0.15, 0.25));
	Handle->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Handle->SetCanEverAffectNavigation(false);

	Nozzle = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Nozzle"));
	Nozzle->SetupAttachment(Mesh);
	Nozzle->SetStaticMesh(Cylinder.Object);
	Nozzle->SetAbsolute(false, false, true);
	Nozzle->SetRelativeLocation(FVector(77, 0, 3));
	Nozzle->SetRelativeRotation(FRotator(90, 0, 0));
	Nozzle->SetRelativeScale3D(FVector(0.15, 0.15, 0.27));
	Nozzle->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Nozzle->SetCanEverAffectNavigation(false);

	NozzleRim = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Nozzle Rim"));
	NozzleRim->SetupAttachment(Nozzle);
	NozzleRim->SetStaticMesh(Cylinder.Object);
	NozzleRim->SetAbsolute(false, false, true);
	NozzleRim->SetRelativeLocation(FVector(0, 0, -45));
	NozzleRim->SetRelativeScale3D(FVector(0.19, 0.19, 0.045));
	NozzleRim->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	NozzleRim->SetCanEverAffectNavigation(false);

	Airflow = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Airflow"));
	Airflow->SetupAttachment(Mesh);
	Airflow->SetMobility(EComponentMobility::Movable);
	Airflow->SetStaticMesh(Sphere.Object);
	Airflow->SetAbsolute(false, false, true);
	Airflow->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Airflow->SetCanEverAffectNavigation(false);
	Airflow->SetCastShadow(false);
	Airflow->SetVisibility(false);

	WindAudio = CreateDefaultSubobject<UAudioComponent>(TEXT("Wind Audio"));
	WindAudio->SetupAttachment(Nozzle);
	WindAudio->bAutoActivate = false;
	WindAudio->bOverrideAttenuation = true;
	WindAudio->AttenuationOverrides.AttenuationShapeExtents.X = 180.0f;
	WindAudio->AttenuationOverrides.FalloffDistance = 1900.0f;
}

void AMouseRatBlowerActor::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	ApplyPresentationAssets();
}

void AMouseRatBlowerActor::ApplyPresentationAssets()
{
	Mesh->SetMaterial(0, BodyMaterial);
	Handle->SetMaterial(0, TrimMaterial);
	Nozzle->SetMaterial(0, TrimMaterial);
	NozzleRim->SetMaterial(0, BodyMaterial);
	Airflow->SetMaterial(0, AirflowMaterial);
	WindAudio->SetSound(WindLoopSound);
}

void AMouseRatBlowerActor::BeginPlay()
{
	Super::BeginPlay();
	ApplyPresentationAssets();
	ApplyHolderState();
	if (bBlowing && !IsActorTickEnabled())
	{
		OnRep_Blowing();
	}
}

void AMouseRatBlowerActor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AMouseRatBlowerActor, bBlowing);
	DOREPLIFETIME(AMouseRatBlowerActor, WindDirection);
}

const AMouseMouseCharacter* AMouseRatBlowerActor::GetValidHolder() const
{
	const AMouseMouseCharacter* Holder = Cast<AMouseMouseCharacter>(GetHolder());
	if (!IsValid(Holder) || GetOwner() != Holder || Holder->GetHeldActor() != this)
	{
		return nullptr;
	}
	const APlayerController* Controller = Cast<APlayerController>(Holder->GetController());
	return IsValid(Controller) && Controller->GetPawn() == Holder ? Holder : nullptr;
}

void AMouseRatBlowerActor::PrimaryUseStarted()
{
	const AMouseMouseCharacter* Holder = GetValidHolder();
	if (Holder && Holder->IsLocallyControlled())
	{
		ServerSetBlowing(true);
	}
}

void AMouseRatBlowerActor::PrimaryUseCompleted()
{
	const AMouseMouseCharacter* Holder = GetValidHolder();
	if (Holder && Holder->IsLocallyControlled())
	{
		ServerSetBlowing(false);
	}
}

void AMouseRatBlowerActor::ServerSetBlowing_Implementation(bool bWantsWind)
{
	const AMouseMouseCharacter* Holder = GetValidHolder();
	if (!Holder || !CanBePickedUp())
	{
		return;
	}
	if (!bWantsWind)
	{
		StopBlowing();
		return;
	}
	if (bBlowing)
	{
		return;
	}

	bBlowing = true;
	WindDirection = Holder->GetBaseAimRotation().Vector();
	ActiveWindInterval = FMath::Clamp(WindInterval, 0.05f, 0.25f);
	FTimerManagerTimerParameters Params;
	Params.bLoop = true;
	Params.bMaxOncePerFrame = true;
	GetWorldTimerManager().SetTimer(WindTimer, this, &ThisClass::ApplyWind, ActiveWindInterval, Params);
	OnRep_Blowing();
	ForceNetUpdate();
}

void AMouseRatBlowerActor::StopBlowing()
{
	GetWorldTimerManager().ClearTimer(WindTimer);
	if (bBlowing)
	{
		bBlowing = false;
		OnRep_Blowing();
		ForceNetUpdate();
	}
}

void AMouseRatBlowerActor::OnHolderChanged(ACharacter* OldHolder, ACharacter* NewHolder)
{
	Super::OnHolderChanged(OldHolder, NewHolder);
	if (OldHolder != NewHolder)
	{
		StopBlowing();
	}
}

void AMouseRatBlowerActor::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearTimer(WindTimer);
	bBlowing = false;
	Super::EndPlay(EndPlayReason);
}

void AMouseRatBlowerActor::ApplyWind()
{
	const AMouseMouseCharacter* Holder = GetValidHolder();
	if (!Holder || !CanBePickedUp())
	{
		StopBlowing();
		return;
	}

	const FVector Origin = Holder->GetPawnViewLocation();
	const FVector Direction = Holder->GetBaseAimRotation().Vector();
	const FVector HorizontalDirection = Direction.GetSafeNormal2D();
	WindDirection = Direction;
	if (HorizontalDirection.IsNearlyZero() || WindRange <= 0.0f)
	{
		return;
	}

	FCollisionObjectQueryParams Types;
	Types.AddObjectTypesToQuery(ECC_Pawn);
	Types.AddObjectTypesToQuery(ECC_PhysicsBody);
	Types.AddObjectTypesToQuery(ECC_WorldDynamic);
	FCollisionQueryParams Query(SCENE_QUERY_STAT(RatBlower), false, this);
	Query.AddIgnoredActor(Holder);
	TArray<FOverlapResult> Overlaps;
	GetWorld()->OverlapMultiByObjectType(Overlaps, Origin, FQuat::Identity, Types,
		FCollisionShape::MakeSphere(WindRange), Query);

	const float MinDot = FMath::Cos(FMath::DegreesToRadians(WindHalfAngle));
	TSet<AActor*> Checked;
	for (const FOverlapResult& Overlap : Overlaps)
	{
		AActor* Target = Overlap.GetActor();
		if (!IsValid(Target) || Checked.Contains(Target))
		{
			continue;
		}
		Checked.Add(Target);

		AMouseRatCharacter* Rat = Cast<AMouseRatCharacter>(Target);
		AMousePickupActor* Pickup = Cast<AMousePickupActor>(Target);
		UPrimitiveComponent* Prop = nullptr;
		if (!Rat)
		{
			if (!Pickup || (!Target->IsA<AMouseFoodActor>() && !Target->IsA<AMouseCapturedRatActor>()) ||
				IsValid(Pickup->GetHolder()) || !Pickup->CanBePickedUp())
			{
				continue;
			}
			Prop = Cast<UPrimitiveComponent>(Pickup->GetRootComponent());
			if (!Prop || !Prop->IsSimulatingPhysics())
			{
				continue;
			}
		}

		const FVector Offset = Target->GetActorLocation() - Origin;
		const double Distance = Offset.Size();
		if (Distance <= UE_SMALL_NUMBER || Distance > WindRange || FVector::DotProduct(Direction, Offset) < MinDot * Distance)
		{
			continue;
		}

		FCollisionQueryParams SightQuery(Query);
		SightQuery.AddIgnoredActor(Target);
		if (GetWorld()->LineTraceTestByChannel(Origin, Target->GetActorLocation(), ECC_Visibility, SightQuery))
		{
			continue;
		}

		const double Strength = FMath::Lerp(1.0, double(EdgeStrength), Distance / WindRange);
		const FVector Step = HorizontalDirection * (Strength * ActiveWindInterval);
		if (Rat)
		{
			Rat->ApplyExternalHorizontalVelocityChange(Step * RatAcceleration, MaxRatSpeed, RatRecoveryTime);
		}
		else if (PropAcceleration > 0.0f)
		{
			const FVector Velocity = Prop->GetPhysicsLinearVelocity();
			const FVector HorizontalVelocity(Velocity.X, Velocity.Y, 0.0);
			const FVector Result = (HorizontalVelocity + Step * PropAcceleration).GetClampedToMaxSize(MaxPropSpeed);
			Prop->SetPhysicsLinearVelocity(FVector(Result.X, Result.Y, Velocity.Z));
		}
	}
}

void AMouseRatBlowerActor::OnRep_Blowing()
{
	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}

	if (bBlowing)
	{
		while (Airflow->GetInstanceCount() < AirflowStreakCount)
		{
			Airflow->AddInstance(FTransform::Identity);
		}
		if (!WindAudio->IsPlaying())
		{
			WindAudio->FadeIn(0.10f);
		}
	}
	else
	{
		Airflow->SetVisibility(false);
		WindAudio->FadeOut(0.14f, 0.0f);
	}
	SetActorTickEnabled(bBlowing);
	BP_OnBlowingChanged(bBlowing);
}

void AMouseRatBlowerActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	UpdateAirflow(Cast<AMouseMouseCharacter>(GetHolder()));
}

void AMouseRatBlowerActor::UpdateAirflow(const AMouseMouseCharacter* Holder) const
{
	if (!bBlowing || !IsValid(Holder))
	{
		Airflow->SetVisibility(false);
		return;
	}

	const FVector Direction = Holder->IsLocallyControlled()
		? Holder->GetBaseAimRotation().Vector() : FVector(WindDirection);
	const FVector Origin = NozzleRim->GetComponentLocation() + Direction * 12.0f;
	FVector Side, Up;
	Direction.FindBestAxisVectors(Side, Up);

	FCollisionQueryParams Params(SCENE_QUERY_STAT(RatBlowerAirflow), false, this);
	Params.AddIgnoredActor(Holder);
	FHitResult Hit;
	const FVector ViewLocation = Holder->GetPawnViewLocation();
	const bool bObstructed = GetWorld()->LineTraceSingleByChannel(Hit, ViewLocation,
		ViewLocation + Direction * WindRange, ECC_Visibility, Params);
	const double Length = (bObstructed ? Hit.Distance : WindRange) - FVector::DotProduct(Origin - ViewLocation, Direction);
	Airflow->SetVisibility(Length > 20.0);
	if (Length <= 20.0)
	{
		return;
	}

	const double Time = GetWorld()->GetTimeSeconds() * 2.3;
	const double ConeSlope = FMath::Tan(FMath::DegreesToRadians(WindHalfAngle));
	for (int32 Index = 0; Index < AirflowStreakCount; ++Index)
	{
		const double Phase = FMath::Frac(Time + double(Index) / AirflowStreakCount);
		const double Angle = Index * 2.399963;
		const FVector Radial = Side * FMath::Cos(Angle) + Up * FMath::Sin(Angle);
		const double Spread = Index % 2 == 0 ? 0.78 : 0.32;
		const FVector Ray = (Direction + Radial * ConeSlope * Spread).GetSafeNormal();
		const FVector Location = Origin + Ray * (Length * Phase);
		const double Width = 0.035 * FMath::Sin(UE_DOUBLE_PI * 0.5 * Phase);
		Airflow->UpdateInstanceTransform(Index, FTransform(Ray.Rotation(), Location, FVector(0.55, Width, Width)),
			true, Index == AirflowStreakCount - 1, true);
	}
}
