#include "Items/Tools/MouseRatBlowerActor.h"

#include "Capture/MouseDeployableCaptureTool.h"
#include "Components/AudioComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/MouseMouseGameState.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Items/Tools/MouseBubbleProjectile.h"
#include "Items/Tools/MouseDeflectableFlight.h"
#include "Items/Tools/MousePackedPropShell.h"
#include "Kismet/GameplayStatics.h"
#include "MouseMouse.h"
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

	WarningAudio = CreateDefaultSubobject<UAudioComponent>(TEXT("Overload Audio"));
	WarningAudio->SetupAttachment(Nozzle);
	WarningAudio->bAutoActivate = false;
	WarningAudio->bOverrideAttenuation = true;
	WarningAudio->AttenuationOverrides = WindAudio->AttenuationOverrides;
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
	WarningAudio->SetSound(GurgleSound);
}

void AMouseRatBlowerActor::BeginPlay()
{
	Super::BeginPlay();
	ApplyPresentationAssets();
	ApplyHolderState();
	NozzleRestRotation = Nozzle->GetRelativeRotation();
	OnRep_WindMode(ERatBlowerMode::Idle);
}

void AMouseRatBlowerActor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AMouseRatBlowerActor, WindMode);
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

void AMouseRatBlowerActor::SecondaryUseStarted()
{
	const AMouseMouseCharacter* Holder = GetValidHolder();
	if (Holder && Holder->IsLocallyControlled() && IsSuctionUnlocked())
	{
		ServerSetSuction(true);
	}
}

void AMouseRatBlowerActor::SecondaryUseCompleted()
{
	const AMouseMouseCharacter* Holder = GetValidHolder();
	if (Holder && Holder->IsLocallyControlled() && IsSuctionUnlocked())
	{
		ServerSetSuction(false);
	}
}

bool AMouseRatBlowerActor::IsSuctionUnlocked() const
{
	const AMouseMouseGameState* State = GetWorld() ? GetWorld()->GetGameState<AMouseMouseGameState>() : nullptr;
	return bAllowSuctionUpgrade && State && State->IsBelchBlowerAvailable();
}

bool AMouseRatBlowerActor::IsSuctionActive() const
{
	return WindMode == ERatBlowerMode::Suction || WindMode == ERatBlowerMode::OverloadWarning;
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
		if (IsBlowing()) { StopWind(); }
		return;
	}
	if (WindMode != ERatBlowerMode::Idle)
	{
		return;
	}

	WindDirection = Holder->GetBaseAimRotation().Vector();
	SetWindMode(ERatBlowerMode::Blowing);
	StartWindTimer();
}

void AMouseRatBlowerActor::ServerSetSuction_Implementation(bool bPressed)
{
	const AMouseMouseCharacter* Holder = GetValidHolder();
	if (!Holder || !CanBePickedUp())
	{
		return;
	}
	if (!bPressed)
	{
		bSuctionInputDown = false;
		if (IsSuctionActive()) { StopWind(); }
		return;
	}
	if (bSuctionInputDown || !IsSuctionUnlocked())
	{
		return;
	}
	bSuctionInputDown = true;
	if (WindMode != ERatBlowerMode::Idle)
	{
		return;
	}

	WindDirection = Holder->GetBaseAimRotation().Vector();
	SetWindMode(ERatBlowerMode::Suction);
	StartWindTimer();
	const float TimeToBackfire = FMath::Max(OverloadTime, 0.2f);
	const float TimeToWarn = FMath::Clamp(OverloadWarningTime, 0.05f, TimeToBackfire - 0.05f);
	GetWorldTimerManager().SetTimer(WarningTimer, this, &ThisClass::BeginOverloadWarning, TimeToWarn);
	GetWorldTimerManager().SetTimer(OverloadTimer, this, &ThisClass::TriggerBackfire, TimeToBackfire);
}

void AMouseRatBlowerActor::StartWindTimer()
{
	ActiveWindInterval = FMath::Clamp(WindInterval, 0.05f, 0.25f);
	FTimerManagerTimerParameters Params;
	Params.bLoop = true;
	Params.bMaxOncePerFrame = true;
	GetWorldTimerManager().SetTimer(WindTimer, this, &ThisClass::ApplyWind, ActiveWindInterval, Params);
}

void AMouseRatBlowerActor::SetWindMode(ERatBlowerMode NewMode)
{
	if (NewMode != WindMode)
	{
		const ERatBlowerMode Previous = WindMode;
		WindMode = NewMode;
		OnRep_WindMode(Previous);
		ForceNetUpdate();
	}
}

void AMouseRatBlowerActor::ClearAirflowTimers()
{
	FTimerManager& Timers = GetWorldTimerManager();
	Timers.ClearTimer(WindTimer);
	Timers.ClearTimer(WarningTimer);
	Timers.ClearTimer(OverloadTimer);
}

void AMouseRatBlowerActor::StopWind()
{
	ClearAirflowTimers();
	GetWorldTimerManager().ClearTimer(CooldownTimer);
	SetWindMode(ERatBlowerMode::Idle);
}

void AMouseRatBlowerActor::BeginOverloadWarning()
{
	if (WindMode == ERatBlowerMode::Suction && GetValidHolder())
	{
		SetWindMode(ERatBlowerMode::OverloadWarning);
	}
}

void AMouseRatBlowerActor::TriggerBackfire()
{
	const AMouseMouseCharacter* Holder = GetValidHolder();
	if (!Holder || !CanBePickedUp() || !IsSuctionActive())
	{
		StopWind();
		return;
	}

	ClearAirflowTimers();
	const FVector Direction = Holder->GetControlRotation().Vector();
	const FVector Origin = GetSuctionOrigin(*Holder);
	WindDirection = Direction;
	SetWindMode(ERatBlowerMode::Cooldown);
	GetWorldTimerManager().SetTimer(CooldownTimer, this, &ThisClass::FinishCooldown, FMath::Max(BackfireCooldown, 0.05f));
	ApplyWindPulse(*Holder, Origin, Direction, BackfireRange, BackfireHalfAngle, BackfireStrength, false);
	MulticastBackfire(Origin, Direction);
	UE_LOG(LogMouseMouse, Verbose, TEXT("Belch blower backfire from %s aimed %s"),
		*Origin.ToCompactString(), *Direction.ToCompactString());
}

void AMouseRatBlowerActor::FinishCooldown()
{
	SetWindMode(ERatBlowerMode::Idle);
}

void AMouseRatBlowerActor::OnHolderChanged(ACharacter* OldHolder, ACharacter* NewHolder)
{
	Super::OnHolderChanged(OldHolder, NewHolder);
	if (OldHolder != NewHolder)
	{
		bSuctionInputDown = false;
		StopWind();
	}
}

void AMouseRatBlowerActor::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	ClearAirflowTimers();
	GetWorldTimerManager().ClearTimer(CooldownTimer);
	WindMode = ERatBlowerMode::Idle;
	WarningAudio->Stop();
	WindAudio->Stop();
	Super::EndPlay(EndPlayReason);
}

void AMouseRatBlowerActor::ApplyWind()
{
	const AMouseMouseCharacter* Holder = GetValidHolder();
	if (!Holder || !CanBePickedUp())
	{
		bSuctionInputDown = false;
		StopWind();
		return;
	}

	const FVector Direction = Holder->GetBaseAimRotation().Vector();
	WindDirection = Direction;
	if (IsSuctionActive())
	{
		ApplyWindPulse(*Holder, GetSuctionOrigin(*Holder), Direction,
			SuctionRange, SuctionHalfAngle, ActiveWindInterval * SuctionStrength, true);
	}
	else if (IsBlowing())
	{
		ApplyWindPulse(*Holder, Holder->GetPawnViewLocation(), Direction, WindRange, WindHalfAngle, ActiveWindInterval, false);
	}
}

FVector AMouseRatBlowerActor::GetSuctionOrigin(const AMouseMouseCharacter& Holder) const
{
	const FVector View = Holder.GetPawnViewLocation();
	const FVector NozzleTip = NozzleRim->GetComponentLocation();
	FCollisionQueryParams Query(SCENE_QUERY_STAT(RatBlowerNozzle), false, this);
	Query.AddIgnoredActor(&Holder);
	return GetWorld()->LineTraceTestByChannel(View, NozzleTip, ECC_Visibility, Query) ? View : NozzleTip;
}

void AMouseRatBlowerActor::ApplyWindPulse(const AMouseMouseCharacter& Holder, const FVector& Origin,
	const FVector& Direction, float Range, float HalfAngle, float PulseSeconds, bool bPull)
{
	const FVector HorizontalDirection = Direction.GetSafeNormal2D();
	if (Direction.IsNearlyZero() || Range <= 0.0f || PulseSeconds <= 0.0f)
	{
		return;
	}

	const FCollisionObjectQueryParams Types(FCollisionObjectQueryParams::AllDynamicObjects);
	FCollisionQueryParams Query(SCENE_QUERY_STAT(RatBlower), false, this);
	Query.AddIgnoredActor(&Holder);
	TArray<FOverlapResult> Overlaps;
	GetWorld()->OverlapMultiByObjectType(Overlaps, Origin, FQuat::Identity, Types,
		FCollisionShape::MakeSphere(Range), Query);

	const float MinDot = FMath::Cos(FMath::DegreesToRadians(HalfAngle));
	TSet<AActor*> Checked;
	TSet<const FBodyInstance*> AffectedBodies;
	for (const FOverlapResult& Overlap : Overlaps)
	{
		AActor* Target = Overlap.GetActor();
		AMousePackedPropShell* Shell = Cast<AMousePackedPropShell>(Target);
		if (Shell)
		{
			Target = Shell->GetPayload();
		}
		if (!IsValid(Target) || Checked.Contains(Target) || Target->GetAttachParentActor())
		{
			continue;
		}

		AMouseRatCharacter* Rat = Cast<AMouseRatCharacter>(Target);
		AMouseBubbleProjectile* Bubble = Cast<AMouseBubbleProjectile>(Target);
		AMouseMouseCharacter* Player = Cast<AMouseMouseCharacter>(Target);
		if (!Shell && !Rat && !Bubble && !Player)
		{
			Shell = AMousePackedPropShell::FindForActor(*Target);
		}
		UMouseDeflectableFlight* PropFlight = !Rat && !Bubble && !Player && !Shell ?
			Target->FindComponentByClass<UMouseDeflectableFlight>() : nullptr;
		if (PropFlight && !PropFlight->IsPhysicalFlightActive())
		{
			PropFlight = nullptr;
		}
		AMouseDeployableCaptureTool* Tool = Cast<AMouseDeployableCaptureTool>(Target);
		if (Tool && !Tool->CanSlideFromWind())
		{
			Tool = nullptr;
		}

		UPrimitiveComponent* Prop = nullptr;
		if (!Rat && !Bubble && !Player && !Tool && !Shell && !PropFlight)
		{
			const AMousePickupActor* Pickup = Cast<AMousePickupActor>(Target);
			if (Pickup && (Pickup->GetHolder() || !Pickup->CanBePickedUp()))
			{
				continue;
			}
			Prop = Cast<UPrimitiveComponent>(Target->GetRootComponent());
			if (!Prop || !Prop->IsSimulatingPhysics())
			{
				Prop = Overlap.GetComponent();
			}
			if (!Prop || !Prop->IsSimulatingPhysics() || Prop->GetMobility() != EComponentMobility::Movable)
			{
				continue;
			}
		}

		// A mesh's pivot can differ from the part of the object exposed to the wind.
		const FVector TargetPoint = Prop ? Prop->Bounds.Origin : Target->GetActorLocation();
		const FVector Offset = TargetPoint - Origin;
		const double Distance = Offset.Size();
		if (Distance <= UE_SMALL_NUMBER || Distance > Range || FVector::DotProduct(Direction, Offset) < MinDot * Distance)
		{
			continue;
		}

		FCollisionQueryParams SightQuery(Query);
		SightQuery.AddIgnoredActor(Target);
		SightQuery.AddIgnoredActor(Shell);
		if (GetWorld()->LineTraceTestByChannel(Origin, TargetPoint, ECC_Visibility, SightQuery))
		{
			continue;
		}

		const bool bAirborneTarget = Bubble || Shell || PropFlight || (Rat && (Rat->IsBubbleWrapped() || Rat->IsVolleyRat() || Rat->IsInImpactFlight()));
		if (HorizontalDirection.IsNearlyZero() && !bAirborneTarget)
		{
			continue;
		}

		Checked.Add(Target);
		const double Strength = FMath::Lerp(1.0, double(EdgeStrength), Distance / Range);
		const FVector TravelDirection = bPull ? -Offset.GetSafeNormal2D() : HorizontalDirection;
		const FVector FlightDirection = bPull ? -Offset.GetSafeNormal() : Direction;
		const double StepSeconds = Strength * PulseSeconds;
		const FVector Step = TravelDirection * StepSeconds;
		if (Bubble)
		{
			Bubble->ApplyWind(FlightDirection * (StepSeconds * BubbleFlightAcceleration));
		}
		else if (Rat && Rat->IsBubbleWrapped())
		{
			Rat->ApplyBubbleWind(FlightDirection * (StepSeconds * RatAcceleration), GetHolder());
		}
		else if (Rat && (Rat->IsVolleyRat() || Rat->IsInImpactFlight()))
		{
			Rat->ApplyVolleyWind(FlightDirection * (StepSeconds * RatAcceleration), GetHolder());
		}
		else if (Rat)
		{
			Rat->ApplyExternalHorizontalVelocityChange(Step * RatAcceleration, MaxRatSpeed, RatRecoveryTime);
		}
		else if (Player)
		{
			UCharacterMovementComponent* Movement = Player->GetCharacterMovement();
			const double SpeedAlongWind = FVector::DotProduct(Movement->Velocity, TravelDirection);
			const double Available = FMath::Max(0.0, MaxPlayerWindSpeed - SpeedAlongWind);
			Movement->AddImpulse(TravelDirection * FMath::Min(Available, PlayerAcceleration * StepSeconds), true);
		}
		else if (Tool)
		{
			Tool->ApplyWindSlide(Step * ToolSlideAcceleration, MaxToolSlideSpeed);
		}
		else if (Shell)
		{
			Shell->ApplyPropWind(FlightDirection * (StepSeconds * PropAcceleration), GetHolder());
		}
		else if (PropFlight)
		{
			PropFlight->Velocity = (PropFlight->Velocity + FlightDirection * (StepSeconds * PropAcceleration))
				.GetClampedToMaxSize(1650.0);
		}
		else if (Prop && PropAcceleration > 0.0f)
		{
			const FBodyInstance* Body = Prop->GetBodyInstance();
			if (!Body || AffectedBodies.Contains(Body))
			{
				continue;
			}
			AffectedBodies.Add(Body);
			const FVector Velocity = Prop->GetPhysicsLinearVelocity();
			const FVector HorizontalVelocity(Velocity.X, Velocity.Y, 0.0);
			const double MassScale = FMath::Clamp(FMath::Sqrt(12.0 / FMath::Max(Prop->GetMass(), 1.0f)), 0.18, 1.75);
			const FVector Result = (HorizontalVelocity + Step * PropAcceleration * MassScale).GetClampedToMaxSize(MaxPropSpeed);
			if (!Target->GetInstigator() && !Result.Equals(HorizontalVelocity))
			{
				Target->SetInstigator(GetHolder());
			}
			Prop->SetPhysicsLinearVelocity(FVector(Result.X, Result.Y, Velocity.Z));
		}
	}
}

void AMouseRatBlowerActor::OnRep_WindMode(ERatBlowerMode Previous)
{
	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}

	const bool bContinuousFlow = IsBlowing() || IsSuctionActive();
	const bool bWasFlowing = Previous == ERatBlowerMode::Blowing || Previous == ERatBlowerMode::Suction ||
		Previous == ERatBlowerMode::OverloadWarning;
	if (bContinuousFlow)
	{
		WindAudio->SetPitchMultiplier(IsBlowing() ? 1.0f : 0.78f);
		if (!bWasFlowing || !WindAudio->IsPlaying())
		{
			WindAudio->FadeIn(0.10f);
		}
	}
	else
	{
		Airflow->SetVisibility(false);
		WindAudio->FadeOut(0.14f, 0.0f);
	}

	if (WindMode == ERatBlowerMode::OverloadWarning && Previous != WindMode)
	{
		if (GurgleSound) { WarningAudio->Play(); }
	}
	else if (WindMode != ERatBlowerMode::OverloadWarning)
	{
		WarningAudio->Stop();
		Nozzle->SetRelativeRotation(NozzleRestRotation);
	}
	if (WindMode == ERatBlowerMode::Idle)
	{
		BackfireVisualEnd = 0.0;
	}

	SetActorTickEnabled(bContinuousFlow || GetWorld()->GetTimeSeconds() < BackfireVisualEnd);
	if ((Previous == ERatBlowerMode::Blowing) != IsBlowing())
	{
		BP_OnBlowingChanged(IsBlowing());
	}
	BP_OnWindModeChanged(WindMode);
}

void AMouseRatBlowerActor::MulticastBackfire_Implementation(FVector_NetQuantize Location, FVector_NetQuantizeNormal Direction)
{
	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	BackfireVisualOrigin = Location;
	BackfireVisualDirection = Direction;
	BackfireVisualEnd = GetWorld()->GetTimeSeconds() + 0.25;
	if (BackfireSound) { UGameplayStatics::PlaySoundAtLocation(this, BackfireSound, Location); }
	SetActorTickEnabled(true);
}

void AMouseRatBlowerActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const double Now = GetWorld()->GetTimeSeconds();
	const bool bBurst = Now < BackfireVisualEnd;
	const bool bContinuousFlow = IsBlowing() || IsSuctionActive();
	const AMouseMouseCharacter* Holder = Cast<AMouseMouseCharacter>(GetHolder());
	if (!bContinuousFlow && !bBurst)
	{
		Airflow->SetVisibility(false);
		SetActorTickEnabled(false);
		return;
	}
	if (!IsValid(Holder))
	{
		Airflow->SetVisibility(false);
		return;
	}

	if (WindMode == ERatBlowerMode::OverloadWarning)
	{
		Nozzle->SetRelativeRotation(NozzleRestRotation + FRotator(FMath::Sin(Now * 71.0) * 6.0,
			FMath::Sin(Now * 93.0) * 4.0, 0.0));
	}
	UpdateAirflow(*Holder, bBurst);
}

void AMouseRatBlowerActor::UpdateAirflow(const AMouseMouseCharacter& Holder, bool bBurst)
{
	while (Airflow->GetInstanceCount() < AirflowStreakCount)
	{
		Airflow->AddInstance(FTransform::Identity);
	}
	const bool bInward = !bBurst && IsSuctionActive();
	const FVector Direction = bBurst ? BackfireVisualDirection :
		(Holder.IsLocallyControlled() ? Holder.GetBaseAimRotation().Vector() : FVector(WindDirection));
	const FVector Origin = bBurst ? BackfireVisualOrigin : NozzleRim->GetComponentLocation() + Direction * 12.0f;
	const float Range = bBurst ? BackfireRange : (bInward ? SuctionRange : WindRange);
	const float HalfAngle = bBurst ? BackfireHalfAngle : (bInward ? SuctionHalfAngle : WindHalfAngle);
	FVector Side, Up;
	Direction.FindBestAxisVectors(Side, Up);

	FCollisionQueryParams Params(SCENE_QUERY_STAT(RatBlowerAirflow), false, this);
	Params.AddIgnoredActor(&Holder);
	FHitResult Hit;
	const FVector ViewLocation = bBurst ? Origin : (bInward ? GetSuctionOrigin(Holder) : Holder.GetPawnViewLocation());
	const bool bObstructed = GetWorld()->LineTraceSingleByChannel(Hit, ViewLocation,
		ViewLocation + Direction * Range, ECC_Visibility, Params);
	const double Length = (bObstructed ? Hit.Distance : Range) - FVector::DotProduct(Origin - ViewLocation, Direction);
	Airflow->SetVisibility(Length > 20.0);
	if (Length <= 20.0)
	{
		return;
	}

	const double Time = GetWorld()->GetTimeSeconds() * (bBurst ? 7.0 : 2.3);
	const double ConeSlope = FMath::Tan(FMath::DegreesToRadians(HalfAngle));
	for (int32 Index = 0; Index < AirflowStreakCount; ++Index)
	{
		const double Progress = FMath::Frac(Time + double(Index) / AirflowStreakCount);
		const double Phase = bInward ? 1.0 - Progress : Progress;
		const double Angle = Index * 2.399963;
		const FVector Radial = Side * FMath::Cos(Angle) + Up * FMath::Sin(Angle);
		const double Spread = Index % 2 == 0 ? 0.78 : 0.32;
		const FVector Ray = (Direction + Radial * ConeSlope * Spread).GetSafeNormal();
		const FVector Location = Origin + Ray * (Length * Phase);
		const double Width = 0.035 * FMath::Sin(UE_DOUBLE_PI * 0.5 * Phase);
		Airflow->UpdateInstanceTransform(Index, FTransform(Ray.Rotation(), Location, FVector(bBurst ? 1.2 : 0.55, Width, Width)),
			true, Index == AirflowStreakCount - 1, true);
	}
}
