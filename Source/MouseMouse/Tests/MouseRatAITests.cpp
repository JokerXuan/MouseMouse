#if WITH_DEV_AUTOMATION_TESTS

#include "Components/BoxComponent.h"
#include "Engine/World.h"
#include "GameFramework/PawnMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Items/Food/MouseFoodActor.h"
#include "Misc/AutomationTest.h"
#include "MouseMouseCharacter.h"
#include "NavigationSystem.h"
#include "NavMesh/NavMeshBoundsVolume.h"
#include "Rat/MouseRatAIController.h"
#include "Rat/MouseRatCharacter.h"
#include "Rat/MouseRatNest.h"
#include "Tests/AutomationCommon.h"

namespace MouseRatAITests
{
struct FFixture
{
	FTestWorldWrapper TestWorld;
	UWorld* World = nullptr;

	bool Initialize(FAutomationTestBase& Test)
	{
		if (!TestWorld.CreateTestWorld(EWorldType::Game))
		{
			TestWorld.ForwardErrorMessages(&Test);
			return false;
		}
		World = TestWorld.GetTestWorld();
		return true;
	}

	bool BeginPlay(FAutomationTestBase& Test)
	{
		if (!TestWorld.BeginPlayInTestWorld())
		{
			TestWorld.ForwardErrorMessages(&Test);
			return false;
		}
		return true;
	}

	template<typename T>
	T* Spawn(const FVector& Location = FVector::ZeroVector)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		return World->SpawnActor<T>(Location, FRotator::ZeroRotator, Params);
	}

	UBoxComponent* AddBox(AActor* Actor, const FVector& Extent, bool bSolid,
		const FVector& Location = FVector::ZeroVector)
	{
		UBoxComponent* Box = NewObject<UBoxComponent>(Actor);
		Actor->AddInstanceComponent(Box);
		Box->SetBoxExtent(Extent);
		Box->SetRelativeLocation(Location);
		Box->SetMobility(EComponentMobility::Static);
		Box->SetCollisionObjectType(ECC_WorldStatic);
		Box->SetCollisionResponseToAllChannels(ECR_Block);
		Box->SetCollisionEnabled(bSolid ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
		Box->SetCanEverAffectNavigation(bSolid);
		if (Actor->GetRootComponent())
		{
			Box->SetupAttachment(Actor->GetRootComponent());
		}
		else
		{
			Actor->SetRootComponent(Box);
		}
		Box->RegisterComponent();
		return Box;
	}

	AActor* SpawnWall(const FVector& Location, const FVector& Extent)
	{
		AActor* Wall = Spawn<AActor>();
		AddBox(Wall, Extent, true, Location);
		return Wall;
	}

	AMouseMouseCharacter* SpawnPlayer(const FVector& Location)
	{
		UClass* PlayerClass = LoadClass<AMouseMouseCharacter>(nullptr,
			TEXT("/Game/FirstPerson/Blueprints/BP_FirstPersonCharacter.BP_FirstPersonCharacter_C"));
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		AMouseMouseCharacter* Player = PlayerClass ?
			World->SpawnActor<AMouseMouseCharacter>(PlayerClass, Location, FRotator::ZeroRotator, Params) : nullptr;
		APlayerController* Controller = Spawn<APlayerController>();
		if (Controller && Player)
		{
			Controller->Possess(Player);
		}
		return Player;
	}

	void Tick(float Seconds, TFunctionRef<void()> Observe)
	{
		for (int32 Frame = 0; Frame < FMath::RoundToInt(Seconds / 0.05f); ++Frame)
		{
			TestWorld.TickTestWorld(0.05f);
			Observe();
		}
	}

	void Tick(float Seconds) { Tick(Seconds, [] {}); }

	bool BuildNavigation(FAutomationTestBase& Test, float FloorHalfWidth)
	{
		SpawnWall(FVector(0, 0, -25), FVector(2000, FloorHalfWidth, 25));
		ANavMeshBoundsVolume* Volume = Spawn<ANavMeshBoundsVolume>();
		AddBox(Volume, FVector(2100, FloorHalfWidth + 100, 250), false);

		// Bake the temporary level as the editor does. Gameplay then uses
		// the baked tiles in a Game world with the project's normal settings.
		TGuardValue<TEnumAsByte<EWorldType::Type>> BakingWorldType(World->WorldType, EWorldType::Editor);
		FNavigationSystem::AddNavigationSystemToWorld(*World, FNavigationSystemRunMode::EditorMode);
		UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World);
		if (!Test.TestNotNull(TEXT("Navigation system"), Nav))
		{
			return false;
		}
		Nav->Build();
		FNavLocation Projected;
		return Test.TestTrue(TEXT("Real Recast navigation is available"), Nav->ProjectPointToNavigation(
			FVector(-1100, 0, 30), Projected, FVector(50, 50, 150)));
	}
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMouseRatSightTest, "MouseMouse.RatAI.ThreatSightAndHysteresis",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMouseRatSightTest::RunTest(const FString& Parameters)
{
	using namespace MouseRatAITests;
	FFixture F;
	if (!F.Initialize(*this) || !F.BeginPlay(*this))
	{
		return false;
	}

	AMouseRatCharacter* Rat = F.Spawn<AMouseRatCharacter>(FVector(0, 0, 100));
	AMouseRatAIController* AI = Cast<AMouseRatAIController>(Rat->GetController());
	if (!TestNotNull(TEXT("Server AI possesses the rat"), AI))
	{
		return false;
	}
	// Hold the fixture at known heights without a NavMesh.
	Rat->GetMovementComponent()->Deactivate();
	AMouseMouseCharacter* Hidden = F.SpawnPlayer(FVector(300, 0, 100));
	if (!TestNotNull(TEXT("Occluded player"), Hidden))
	{
		return false;
	}
	Hidden->GetMovementComponent()->Deactivate();
	F.SpawnWall(FVector(150, 0, 100), FVector(20, 85, 130));
	F.Tick(0.5f);
	TestTrue(TEXT("Nearby player behind a solid wall does not cause flight"),
		AI->GetFoodBehaviorState() == ERatFoodBehaviorState::Wandering);

	AMouseMouseCharacter* Visible = F.SpawnPlayer(FVector(0, 500, 100));
	if (!TestNotNull(TEXT("Visible player"), Visible))
	{
		return false;
	}
	Visible->GetMovementComponent()->Deactivate();
	F.SpawnWall(FVector(0, 250, 100), FVector(15, 15, 16));
	F.Tick(0.5f);
	TestTrue(TEXT("A small prop does not conceal the second player"),
		AI->GetFoodBehaviorState() == ERatFoodBehaviorState::Fleeing);
	Visible->SetActorLocation(FVector(0, 950, 100));
	F.Tick(2.5f);
	TestTrue(TEXT("Already detected player remains a threat within the 1100 cm radius"),
		AI->GetFoodBehaviorState() == ERatFoodBehaviorState::Fleeing);
	// Occlusion begins the same safe interval used when leaving detection range.
	F.SpawnWall(FVector(0, 300, 100), FVector(100, 20, 130));
	F.Tick(1.0f);
	TestTrue(TEXT("The rat stays alert during the safe interval"),
		AI->GetFoodBehaviorState() == ERatFoodBehaviorState::Fleeing);
	F.Tick(1.5f);
	TestTrue(TEXT("Both hidden players let the rat resume wandering once safe"),
		AI->GetFoodBehaviorState() == ERatFoodBehaviorState::Wandering);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMouseRatWanderTest, "MouseMouse.RatAI.WanderAndFood",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMouseRatWanderTest::RunTest(const FString& Parameters)
{
	using namespace MouseRatAITests;
	FFixture F;
	if (!F.Initialize(*this) || !F.BuildNavigation(*this, 1100.0f) || !F.BeginPlay(*this))
	{
		return false;
	}

	const FVector Spawn(-1100, 0, 90);
	AMouseRatCharacter* Rat = F.Spawn<AMouseRatCharacter>(Spawn);
	AMouseRatAIController* AI = Cast<AMouseRatAIController>(Rat->GetController());
	if (!TestNotNull(TEXT("Rat AI"), AI))
	{
		return false;
	}

	double Furthest = 0.0;
	bool bPausedAfterMoving = false;
	F.Tick(12.0f, [&]
	{
		Furthest = FMath::Max(Furthest, FVector::Dist2D(Rat->GetActorLocation(), Spawn));
		bPausedAfterMoving |= Furthest >= 80.0 && AI->GetMoveStatus() == EPathFollowingStatus::Idle;
	});
	TestTrue(TEXT("Rat wanders when there is no food or nest"), Furthest >= 80.0);
	TestTrue(TEXT("Wandering stays within the configured radius of the spawn"), Furthest <= 505.0);
	TestTrue(TEXT("Rat pauses between moves"), bPausedAfterMoving);

	const FVector FoodLocation(250, 0, 30);
	AMouseFoodActor* Food = F.Spawn<AMouseFoodActor>(FoodLocation);
	bool bChasedFood = false;
	F.Tick(12.0f, [&]
	{
		bChasedFood |= AI->GetFoodBehaviorState() == ERatFoodBehaviorState::MovingToFood;
	});
	TestTrue(TEXT("Food interrupts wandering"), bChasedFood);
	TestTrue(TEXT("Rat retains food while it has no nest"), Rat->GetCarriedFood() == Food);
	TestTrue(TEXT("A missing nest leaves a carrying rat waiting"),
		AI->GetFoodBehaviorState() == ERatFoodBehaviorState::WaitingForSafeRoute);

	AMouseRatNest* Nest = F.Spawn<AMouseRatNest>(FVector(1100, 0, 30));
	F.Tick(10.0f);
	TestTrue(TEXT("Newly available nest receives the food"), Nest->GetStoredFoodValue() > 0.0f);
	double FurthestFromNest = 0.0;
	F.Tick(10.0f, [&]
	{
		FurthestFromNest = FMath::Max(FurthestFromNest,
			FVector::Dist2D(Rat->GetActorLocation(), Nest->GetDepositLocation()));
	});
	TestTrue(TEXT("After depositing, the rat wanders around the nest"), FurthestFromNest <= 505.0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMouseRatBlockedHomeTest, "MouseMouse.RatAI.BlockedHomeAndRecovery",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMouseRatBlockedHomeTest::RunTest(const FString& Parameters)
{
	using namespace MouseRatAITests;
	FFixture F;
	if (!F.Initialize(*this) || !F.BuildNavigation(*this, 310.0f) || !F.BeginPlay(*this))
	{
		return false;
	}

	AMouseRatCharacter* Rat = F.Spawn<AMouseRatCharacter>(FVector(-1650, 0, 90));
	AMouseRatAIController* AI = Cast<AMouseRatAIController>(Rat->GetController());
	if (!TestNotNull(TEXT("Rat AI"), AI))
	{
		return false;
	}
	AMouseFoodActor* Food = F.Spawn<AMouseFoodActor>(FVector(-1650, 0, 30));
	AMouseRatNest* Nest = F.Spawn<AMouseRatNest>(FVector(1250, 0, 30));
	AMouseMouseCharacter* Player = F.SpawnPlayer(FVector(0, 0, 95));
	if (!TestNotNull(TEXT("Guarding player"), Player))
	{
		return false;
	}

	F.Tick(1.0f);
	TestTrue(TEXT("Rat picks up food before approaching the guarded route"), Rat->GetCarriedFood() == Food);
	TestTrue(TEXT("A stationary distant guard blocks the return route"),
		AI->GetFoodBehaviorState() == ERatFoodBehaviorState::WaitingForSafeRoute);
	const FVector WaitingLocation = Rat->GetActorLocation();
	F.Tick(6.0f);
	TestTrue(TEXT("Wait and retry do not start another unsafe move"),
		FVector::Dist2D(Rat->GetActorLocation(), WaitingLocation) < 5.0);
	TestEqual(TEXT("Food has not reached the nest yet"), Nest->GetStoredFoodValue(), 0.0f);

	Player->SetActorLocation(FVector(0, 3000, 100));
	F.Tick(1.75f);
	TestTrue(TEXT("The rat starts following a safe route"),
		AI->GetFoodBehaviorState() == ERatFoodBehaviorState::ReturningHome);
	Player->SetActorLocation(FVector(0, 0, 95));
	F.Tick(1.0f);
	TestTrue(TEXT("A player moving onto the remaining route sends the rat back to waiting"),
		AI->GetFoodBehaviorState() == ERatFoodBehaviorState::WaitingForSafeRoute);

	Player->SetActorLocation(Rat->GetActorLocation() + FVector(400, 0, 0));
	F.Tick(0.6f);
	TestTrue(TEXT("Threat can interrupt the waiting state"), AI->GetFoodBehaviorState() == ERatFoodBehaviorState::Fleeing);
	TestTrue(TEXT("Fleeing retains ownership of the food"), Rat->GetCarriedFood() == Food && Food->GetHolder() == Rat);
	Player->SetActorLocation(FVector(0, 3000, 100));
	F.Tick(19.0f);
	TestTrue(TEXT("Once safe, the rat returns and deposits the original food"), Nest->GetStoredFoodValue() > 0.0f);
	TestNull(TEXT("Food is no longer held after deposit"), Rat->GetCarriedFood());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMouseRatAlternateHomeTest, "MouseMouse.RatAI.AlternateHomeRoute",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMouseRatAlternateHomeTest::RunTest(const FString& Parameters)
{
	using namespace MouseRatAITests;
	FFixture F;
	if (!F.Initialize(*this))
	{
		return false;
	}
	// The shorter route passes south of the wall and close to the guard.
	F.SpawnWall(FVector(0, 100, 100), FVector(400, 250, 100));
	if (!F.BuildNavigation(*this, 1100.0f) || !F.BeginPlay(*this))
	{
		return false;
	}

	AMouseRatCharacter* Rat = F.Spawn<AMouseRatCharacter>(FVector(-1400, 0, 90));
	AMouseRatAIController* AI = Cast<AMouseRatAIController>(Rat->GetController());
	if (!TestNotNull(TEXT("Rat AI"), AI))
	{
		return false;
	}
	F.Spawn<AMouseFoodActor>(FVector(-1400, 0, 30));
	AMouseRatNest* Nest = F.Spawn<AMouseRatNest>(FVector(1400, 0, 30));
	if (!TestNotNull(TEXT("Guarding player"), F.SpawnPlayer(FVector(0, -275, 95))))
	{
		return false;
	}

	bool bPassedOnOtherSide = false;
	bool bFled = false;
	F.Tick(20.0f, [&]
	{
		const FVector Location = Rat->GetActorLocation();
		bPassedOnOtherSide |= FMath::Abs(Location.X) < 200.0 && Location.Y > 350.0;
		bFled |= AI->GetFoodBehaviorState() == ERatFoodBehaviorState::Fleeing;
	});
	TestTrue(TEXT("The rat crosses behind the wall on the alternative side"), bPassedOnOtherSide);
	TestFalse(TEXT("Safe detour avoids fleeing from the guard"), bFled);
	TestTrue(TEXT("The rat deposits food without waiting for the guard to leave"), Nest->GetStoredFoodValue() > 0.0f);
	return true;
}

#endif
