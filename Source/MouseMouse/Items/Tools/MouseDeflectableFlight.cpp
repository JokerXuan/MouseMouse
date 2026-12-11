#include "Items/Tools/MouseDeflectableFlight.h"

#include "Components/PrimitiveComponent.h"
#include "Engine/World.h"
#include "Net/UnrealNetwork.h"
#include "MouseMouseCharacter.h"
#include "Rat/MouseRatCharacter.h"

UMouseDeflectableFlight::UMouseDeflectableFlight()
{
	SetIsReplicatedByDefault(true);
}

void UMouseDeflectableFlight::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UMouseDeflectableFlight, LastVolley);
}

bool UMouseDeflectableFlight::LaunchPhysicalActor(AActor& Actor, APawn* Source, const FVector& LaunchVelocity,
	const FMouseVolleyResult* InitialVolley)
{
	UPrimitiveComponent* Body = Cast<UPrimitiveComponent>(Actor.GetRootComponent());
	if (!Actor.HasAuthority() || !Body || Actor.GetAttachParentActor() || LaunchVelocity.ContainsNaN() ||
		LaunchVelocity.IsNearlyZero() || !Body->IsQueryCollisionEnabled())
	{
		return false;
	}
	UMouseDeflectableFlight* Flight = Actor.FindComponentByClass<UMouseDeflectableFlight>();
	if (!Flight)
	{
		Flight = NewObject<UMouseDeflectableFlight>(&Actor);
		Flight->bAutoActivate = false;
		Flight->bInitialVelocityInLocalSpace = false;
		Flight->bShouldBounce = false;
		Flight->MaxSpeed = 2600.0f;
		Actor.AddInstanceComponent(Flight);
		Flight->RegisterComponent();
		Flight->OnProjectileStop.AddDynamic(Flight, &ThisClass::FinishPhysicalFlight);
	}
	Flight->CancelPhysicalFlight();
	Body->SetSimulatePhysics(false);
	Actor.SetInstigator(Source);
	if (Source && !InitialVolley)
	{
		Body->IgnoreActorWhenMoving(Source, true);
	}
	Flight->LaunchSource = InitialVolley ? nullptr : Source;
	Flight->PhysicalBody = Body;
	Flight->LastVolley = FMouseVolleyResult();
	if (InitialVolley)
	{
		Flight->LastVolley = *InitialVolley;
		AMouseRatCharacter* Defender = InitialVolley->Defender;
		Body->IgnoreActorWhenMoving(Defender, true);
		Flight->DeflectionIgnores.Add(Defender, Actor.GetWorld()->GetTimeSeconds() + 0.09);
	}
	Flight->bPhysicalFlight = true;
	Flight->SetUpdatedComponent(Body);
	Flight->Velocity = LaunchVelocity;
	Flight->Activate(true);
	Actor.ForceNetUpdate();
	return true;
}

void UMouseDeflectableFlight::CancelPhysicalFlight()
{
	if (!bPhysicalFlight)
	{
		return;
	}
	if (UPrimitiveComponent* Body = PhysicalBody.Get())
	{
		if (APawn* Source = LaunchSource.Get())
		{
			Body->IgnoreActorWhenMoving(Source, false);
		}
		for (const auto& Pair : DeflectionIgnores)
		{
			if (AActor* Rat = Pair.Key.Get())
			{
				Body->IgnoreActorWhenMoving(Rat, false);
			}
		}
	}
	DeflectionIgnores.Reset();
	bPhysicalFlight = false;
	SetUpdatedComponent(nullptr);
	Deactivate();
}

void UMouseDeflectableFlight::FinishPhysicalFlight(const FHitResult& Hit)
{
	if (!bPhysicalFlight || !GetOwner()->HasAuthority())
	{
		return;
	}
	if (AMouseMouseCharacter* Player = Cast<AMouseMouseCharacter>(Hit.GetActor()))
	{
		Player->ApplyVolleyKnockback(LastImpactVelocity);
	}
	CancelPhysicalFlight();
	if (UPrimitiveComponent* Body = PhysicalBody.Get())
	{
		Body->SetSimulatePhysics(true);
		if (Body->IsSimulatingPhysics())
		{
			const FVector Bounce = LastImpactVelocity.MirrorByVector(Hit.ImpactNormal) * 0.24;
			Body->SetPhysicsLinearVelocity(Bounce);
		}
	}
	GetOwner()->ForceNetUpdate();
}

void UMouseDeflectableFlight::TickComponent(float DeltaTime, ELevelTick TickType,
	FActorComponentTickFunction* TickFunction)
{
	if (!GetOwner()->HasAuthority())
	{
		return;
	}
	if (bPhysicalFlight && LaunchSource.IsValid() && UpdatedPrimitive &&
		!UpdatedPrimitive->Bounds.GetBox().Intersect(LaunchSource->GetComponentsBoundingBox(true)))
	{
		UpdatedPrimitive->IgnoreActorWhenMoving(LaunchSource.Get(), false);
		LaunchSource.Reset();
	}
	for (auto It = DeflectionIgnores.CreateIterator(); It; ++It)
	{
		AActor* Rat = It.Key().Get();
		if (!Rat || !UpdatedPrimitive)
		{
			It.RemoveCurrent();
		}
		else if (GetWorld()->GetTimeSeconds() >= It.Value() &&
			!UpdatedPrimitive->Bounds.GetBox().Intersect(Rat->GetComponentsBoundingBox(true)))
		{
			UpdatedPrimitive->IgnoreActorWhenMoving(Rat, false);
			It.RemoveCurrent();
		}
	}
	Super::TickComponent(DeltaTime, TickType, TickFunction);
}

UProjectileMovementComponent::EHandleBlockingHitResult UMouseDeflectableFlight::HandleBlockingHit(
	const FHitResult& Hit, float TimeTick, const FVector& MoveDelta, float& SubTickTimeRemaining)
{
	LastImpactVelocity = Velocity;
	AMouseRatCharacter* Rat = Cast<AMouseRatCharacter>(Hit.GetActor());
	FMouseVolleyResult Result;
	if (Rat && UpdatedPrimitive && Rat->TryVolleyFlight(*GetOwner(), Velocity, Hit, Result))
	{
		LastVolley = Result;
		Velocity = Result.Velocity;
		UpdatedPrimitive->IgnoreActorWhenMoving(Rat, true);
		DeflectionIgnores.Add(Rat, GetWorld()->GetTimeSeconds() + 0.09);
		// The launch-time ignore only prevents a muzzle overlap. A returned shot can hit its sender.
		if (AActor* Source = GetOwner()->GetInstigator())
		{
			UpdatedPrimitive->IgnoreActorWhenMoving(Source, false);
		}
		if (GetOwner()->GetLifeSpan() > 0.0f && GetOwner()->GetLifeSpan() < MinimumLifetimeAfterVolley)
		{
			GetOwner()->SetLifeSpan(MinimumLifetimeAfterVolley);
		}
		GetOwner()->ForceNetUpdate();
		return EHandleBlockingHitResult::AdvanceNextSubstep;
	}
	return Super::HandleBlockingHit(Hit, TimeTick, MoveDelta, SubTickTimeRemaining);
}
