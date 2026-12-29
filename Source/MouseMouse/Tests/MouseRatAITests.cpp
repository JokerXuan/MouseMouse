#if WITH_DEV_AUTOMATION_TESTS

#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Capture/MouseDeployableCaptureTool.h"
#include "Capture/RatCaptureAreaComponent.h"
#include "Core/MouseMouseGameState.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PawnMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Items/Food/MouseFoodActor.h"
#include "Items/RatBody/MouseCapturedRatActor.h"
#include "Items/RatCard/MouseRatCardActor.h"
#include "Items/Tools/MouseRatBlowerActor.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/AutomationTest.h"
#include "MouseMouseCharacter.h"
#include "MouseMouseGameMode.h"
#include "NavigationSystem.h"
#include "Navigation/PathFollowingComponent.h"
#include "NavMesh/NavMeshBoundsVolume.h"
#include "Rat/MouseRatAIController.h"
#include "Rat/MouseRatCharacter.h"
#include "Rat/MouseRatNest.h"
#include "Rat/MouseRatVisual.h"
#include "Animation/AnimSequence.h"
#include "Engine/SkeletalMesh.h"
#include "Rat/RatDefinition.h"
#include "Processing/MouseRatPressActor.h"
#include "Tests/AutomationCommon.h"
#include "UObject/UnrealType.h"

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


namespace MouseThiefTests
{
struct FFixture : MouseRatAITests::FFixture
{
	template<typename T>
	T* SpawnBlueprint(const TCHAR* ClassPath, const FVector& Location, float Scale = 1.0f)
	{
		UClass* Class = LoadClass<T>(nullptr, ClassPath);
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		return Class ? World->SpawnActor<T>(Class, FTransform(FRotator::ZeroRotator, Location, FVector(Scale)), Params) : nullptr;
	}

	AMouseRatCharacter* Thief(const FVector& Location)
	{
		return SpawnBlueprint<AMouseRatCharacter>(TEXT("/Game/MouseGame/Blueprints/BP_Rat_Thief.BP_Rat_Thief_C"),
			Location, 0.42f);
	}

	AMouseDeployableCaptureTool* Tool(const FVector& Location, bool bLethal = true)
	{
		return SpawnBlueprint<AMouseDeployableCaptureTool>(bLethal ?
			TEXT("/Game/MouseGame/Blueprints/BP_RatLethalTrap.BP_RatLethalTrap_C") :
			TEXT("/Game/MouseGame/Blueprints/BP_RatCage.BP_RatCage_C"), Location, 0.42f);
	}

	void Arm(AMouseDeployableCaptureTool& Tool)
	{
		// Seed an already deployed tool in server-rule tests. PIE separately drives deploy input.
		FEnumProperty* State = FindFProperty<FEnumProperty>(Tool.GetClass(), TEXT("ToolState"));
		State->GetUnderlyingProperty()->SetIntPropertyValue(State->ContainerPtrToValuePtr<void>(&Tool),
			static_cast<uint64>(ECaptureToolState::Armed));
		Tool.ProcessEvent(Tool.FindFunctionChecked(TEXT("OnRep_ToolState")), nullptr);
	}

	bool Until(float Seconds, TFunctionRef<bool()> Condition)
	{
		for (float Duration = 0.0f; Duration < Seconds && !Condition(); Duration += 0.05f)
		{
			TestWorld.TickTestWorld(0.05f);
		}
		return Condition();
	}
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FThiefGripTest, "MouseMouse.P3A842.RealTheftGripAndInterrupts",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FThiefGripTest::RunTest(const FString& Parameters)
{
	using namespace MouseThiefTests;
	const FString Slot = TEXT("Grip_") + FGuid::NewGuid().ToString(EGuidFormats::Digits);
	TGuardValue<FString> SaveSlot(AMouseMouseGameMode::AutomationTeamSaveSlot, Slot);
	auto* Normal = LoadObject<URatDefinition>(nullptr, TEXT("/Game/MouseGame/Data/Rats/DA_Rat_Normal.DA_Rat_Normal"));
	if (!Normal || !Normal->VisualProfile || !Normal->VisualProfile->Mesh) return false;

	for (FName Variant : {FName(TEXT("Visual")), FName(TEXT("Slim")), FName(TEXT("Wide"))})
	{
		FFixture F;
		if (!F.Initialize(*this) || !F.BuildNavigation(*this, 1100.f)) return false;
		F.World->SetGameMode(FURL());
		if (!F.BeginPlay(*this)) return false;
		auto* Rat = F.Thief(FVector(0, 370, 39));
		auto* Trap = F.Tool(FVector(0, 0, 65));
		auto* Nest = F.Spawn<AMouseRatNest>(FVector(0, 900, 0));
		if (!Rat || !Trap || !Nest) return false;
		Rat->SetHomeNest(Nest);
		auto* V = Rat->FindComponentByClass<UMouseRatVisual>();
		const FString Asset = TEXT("DA_Thief_") + Variant.ToString();
		auto* Fit = LoadObject<UMouseRatVisualProfile>(nullptr, *(TEXT("/Game/MouseGame/Characters/Rats/Thief/Data/") + Asset + TEXT(".") + Asset));
		if (!V || !Fit || !Fit->Mesh || !Fit->AnimClass) return false;
		if (Variant == TEXT("Visual")) TestTrue(TEXT("Actual BP uses new species profile"), V->Profile == Fit);
		else V->Configure(Fit);
		const auto* Skeleton = Normal->VisualProfile->Mesh->GetSkeleton();
		TestTrue(TEXT("Original skeleton, distinct mesh"), Fit->Mesh->GetSkeleton() == Skeleton &&
			Fit->Mesh != Normal->VisualProfile->Mesh && Fit->Mesh->GetRefSkeleton().GetNum() == 35);
		TestTrue(TEXT("No gameplay collision"), !V->CanEverAffectNavigation() && V->GetCollisionEnabled() == ECollisionEnabled::NoCollision);
		TestEqual(TEXT("One section material"), Fit->Mesh->GetMaterials().Num(), 1);
		for (const TCHAR* Key : {TEXT("Sneak"), TEXT("ApproachTrap"), TEXT("StealTrap"), TEXT("Celebrate"),
			TEXT("CarryTrap"), TEXT("EscapeWithTrap"), TEXT("HideTrap"), TEXT("Suspicious")})
		{
			const auto* Clip = Fit->Motions.FindRef(Key).Get();
			TestTrue(Key, Clip && Clip->GetSkeleton() == Skeleton && Clip->GetPlayLength() > 0 && !Clip->HasRootMotion());
		}
		const FVector Scale = Trap->GetActorScale3D();
		const FTransform Original = Rat->GetCarryPoint()->GetRelativeTransform();
		// Only seed an armed target. AI must plan a path, operate, claim it and leave.
		F.Arm(*Trap);
		if (!TestTrue(TEXT("Real approach"), F.Until(3.f, [&]{ return V->Motion == TEXT("ApproachTrap"); }))) return false;
		if (!TestTrue(TEXT("Real dismantle"), F.Until(4.f, [&]{ return V->Motion == TEXT("StealTrap"); }))) return false;
		TestTrue(TEXT("No speculative theft"), Rat->IsDismantlingTool() && !Trap->GetHolder() && Trap->IsArmed());
		if (!TestTrue(TEXT("Celebrate only after claim"), F.Until(2.f, [&]{ return V->Motion == TEXT("Celebrate"); }))) return false;
		TestTrue(TEXT("Same actor"), Rat->GetCarriedTool() == Trap && Trap->GetHolder() == Rat && Trap->GetOwner() == Rat);
		if (!TestTrue(TEXT("Carrying gait"), F.Until(2.5f, [&]
			{ return V->Motion == TEXT("CarryTrap") && Rat->GetVelocity().Size2D() > 50.; }))) return false;
		const auto* Mesh = CastChecked<UStaticMeshComponent>(Trap->GetRootComponent());
		if (!TestTrue(TEXT("Existing trap mesh"), Mesh->GetStaticMesh() != nullptr)) return false;
		const FBox Box = Mesh->GetStaticMesh()->GetBoundingBox();
		const FVector Corner(Box.Min.X, Box.Max.Y, Box.Min.Z);
		const int32 Jaw = V->GetBoneIndex(TEXT("jaw"));
		if (!TestTrue(TEXT("Valid jaw bind"), !Fit->TrapBite.IsZero() && Fit->Mesh->GetRefBasesInvMatrix().IsValidIndex(Jaw))) return false;
		const FVector Local = FMatrix(Fit->Mesh->GetRefBasesInvMatrix()[Jaw]).TransformPosition(Fit->TrapBite);
		double Gap = 0., MinZ = BIG_NUMBER;
		F.Tick(.35f, [&]
		{
			const FVector Bite = V->GetSocketTransform(TEXT("jaw")).TransformPosition(Local);
			Gap = FMath::Max(Gap, FVector::Distance(Bite, Trap->GetActorTransform().TransformPosition(Corner)));
			MinZ = FMath::Min(MinZ, Box.TransformBy(Trap->GetActorTransform()).Min.Z);
		});
		AddInfo(FString::Printf(TEXT("%s contact gap %.3f cm, min Z %.2f"), *Asset, Gap, MinZ));
		TestTrue(TEXT("Grip retains scale and ground clearance"), Gap < .25 && MinZ > 0 && Scale.Equals(Trap->GetActorScale3D(), .001));
		if (Variant == TEXT("Visual"))
		{
			TestTrue(TEXT("Normal deposit"), F.Until(6.f, [&]{ return V->Motion == TEXT("HideTrap"); }));
		}
		else if (Variant == TEXT("Slim"))
		{
			TestTrue(TEXT("Wrap carrier"), Rat->TryWrapInBubble());
			F.Tick(.1f);
			TestTrue(TEXT("No stash on interruption"), V->Motion == TEXT("Float"));
		}
		else
		{
			TestTrue(TEXT("Launch carrier"), Rat->ApplyExternalLaunch(FVector(0, 430, 560), nullptr));
			F.Tick(.1f);
			TestTrue(TEXT("No stash on launch"), V->Motion == TEXT("Launch"));
		}
		TestTrue(TEXT("Released original and restored food anchor"), !Rat->GetCarriedTool() && !Trap->GetHolder() &&
			!Trap->GetAttachParentActor() && !Trap->GetOwner() && Trap->GetToolState() == ECaptureToolState::Inactive &&
			Original.Equals(Rat->GetCarryPoint()->GetRelativeTransform(), .001));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMouseThiefAIWindTest, "MouseMouse.P3A2.NavigationDismantleWindAndRecovery",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMouseThiefAIWindTest::RunTest(const FString& Parameters)
{
	using namespace MouseThiefTests;
	FFixture F;
	if (!F.Initialize(*this) || !F.BuildNavigation(*this, 1100.0f) || !F.BeginPlay(*this)) { return false; }
	AMouseRatCharacter* Thief = F.Thief(FVector(0, 360, 39));
	AMouseRatCharacter* Ordinary = F.SpawnBlueprint<AMouseRatCharacter>(
		TEXT("/Game/MouseGame/Blueprints/BP_MouseRat.BP_MouseRat_C"), FVector(450, -280, 39), 0.42f);
	AMouseDeployableCaptureTool* Trap = F.Tool(FVector(0, 0, 65));
	AMouseDeployableCaptureTool* Cage = F.Tool(FVector(650, -850, 65), false);
	if (!Thief || !Ordinary || !Trap || !Cage) { AddError(TEXT("Thief and tools must load from Blueprint")); return false; }
	FindFProperty<FFloatProperty>(Thief->GetClass(), TEXT("WanderRadius"))->SetPropertyValue_InContainer(Thief, 0.0f);
	AMouseRatNest* Nest = F.Spawn<AMouseRatNest>(FVector(0, 800, 0));
	Thief->SetHomeNest(Nest);
	F.Arm(*Cage);
	F.Tick(0.5f);
	TestFalse(TEXT("An armed cage is excluded"), Cage->IsStealableByRat());
	TestFalse(TEXT("An inactive lethal trap is excluded"), Trap->IsStealableByRat());
	F.Arm(*Trap);
	const FVector Start = Thief->GetActorLocation();
	bool bOrdinaryTriedToSteal = false;
	if (!TestTrue(TEXT("Thief walks to a legal side position and begins dismantling"), F.Until(6.0f, [&]
		{
			const auto State = CastChecked<AMouseRatAIController>(Ordinary->GetController())->GetFoodBehaviorState();
			bOrdinaryTriedToSteal |= State == ERatFoodBehaviorState::ApproachingTool || Ordinary->IsDismantlingTool();
			return Thief->IsDismantlingTool();
		})))
	{
		AddInfo(FString::Printf(TEXT("Start %s / current %s"), *Start.ToCompactString(), *Thief->GetActorLocation().ToCompactString()));
		return false;
	}
	TestTrue(TEXT("Thief moved toward trap"), FVector::Dist2D(Start, Thief->GetActorLocation()) > 150.0f);
	TestTrue(TEXT("Server verifies side and reach"), Trap->CanRatOperateAt(*Thief, Thief->GetActorLocation()));
	TestFalse(TEXT("Ordinary rat never tries to steal"), bOrdinaryTriedToSteal);
	TestTrue(TEXT("Capture area stays armed during the tell"), Trap->GetCaptureArea()->IsCaptureEnabled());
	F.Tick(0.35f);
	TestTrue(TEXT("Dismantling takes visible time"), Thief->IsDismantlingTool() && !Trap->GetHolder());
	if (!TestTrue(TEXT("Theft commits after preparation"), F.Until(1.0f, [&] { return Thief->GetCarriedTool() == Trap; })))
	{
		return false;
	}
	TestEqual(TEXT("Trap moves to the Held state"), Trap->GetToolState(), ECaptureToolState::Held);
	TestFalse(TEXT("Capture area shuts off"), Trap->GetCaptureArea()->IsCaptureEnabled());
	TestTrue(TEXT("Holder, Owner and attachment agree"), Trap->GetHolder() == Thief && Trap->GetOwner() == Thief &&
		Trap->GetAttachParentActor() == Thief);
	TestFalse(TEXT("Food and trap slots are exclusive"), Thief->TryPickupFood(F.Spawn<AMouseFoodActor>(Thief->GetActorLocation())));

	AMouseMouseCharacter* Player = F.SpawnPlayer(Thief->GetActorLocation() + FVector(-350, 0, 60));
	AMouseRatBlowerActor* Blower = F.Spawn<AMouseRatBlowerActor>(Player->GetActorLocation());
	Player->GetController()->SetControlRotation((Thief->GetActorLocation() - Player->GetPawnViewLocation()).Rotation());
	TestTrue(TEXT("Player equips blower"), Player->TryPickupActor(Blower));
	Blower->PrimaryUseStarted();
	TestTrue(TEXT("Valid blower drops stolen trap"), F.Until(0.6f, [&] { return Thief->IsExternalMovementActive() && !Trap->GetHolder(); }));
	Blower->PrimaryUseCompleted();
	TestEqual(TEXT("Dropped trap is inactive"), Trap->GetToolState(), ECaptureToolState::Inactive);
	TestTrue(TEXT("Dropped trap is detached and has no owner"), !Trap->GetOwner() && !Trap->GetAttachParentActor());
	Player->ReleaseHeldPickup(Blower);
	TestTrue(TEXT("The player can recover the same trap"), Player->TryPickupActor(Trap));
	F.Tick(0.75f);
	TestFalse(TEXT("External movement expires"), Thief->IsExternalMovementActive());
	TestEqual(TEXT("Recovered AI reevaluates players"), CastChecked<AMouseRatAIController>(Thief->GetController())->GetFoodBehaviorState(),
		ERatFoodBehaviorState::Fleeing);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMouseThiefContentionTest, "MouseMouse.P3A2.DismantleInterruptionsAndContention",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMouseThiefContentionTest::RunTest(const FString& Parameters)
{
	using namespace MouseThiefTests;
	FFixture F;
	if (!F.Initialize(*this) || !F.BuildNavigation(*this, 1100.0f) || !F.BeginPlay(*this)) { return false; }
	AMouseRatCharacter* A = F.Thief(FVector(0, 340, 39));
	AMouseRatCharacter* B = F.Thief(FVector(0, -340, 39));
	AMouseDeployableCaptureTool* Trap = F.Tool(FVector(0, 0, 65));
	if (!A || !B || !Trap) { return false; }
	// Between rounds an idle wander request can cross the newly rearmed trigger
	// after the test teleports both contestants back. Keep real theft pathfinding.
	for (auto* Contestant : {A, B})
	{
		FindFProperty<FFloatProperty>(Contestant->GetClass(), TEXT("WanderRadius"))->SetPropertyValue_InContainer(Contestant, 0.f);
	}
	F.Arm(*Trap);
	if (!TestTrue(TEXT("Both thieves can work on opposite sides"), F.Until(4.0f, [&]
		{ return A->IsDismantlingTool() && B->IsDismantlingTool(); }))) { return false; }

	TestTrue(TEXT("External motion interrupts without disarming"), A->ApplyExternalHorizontalVelocityChange(FVector(0, 220, 0), 500, 0.5f));
	TestFalse(TEXT("Wind immediately clears dismantling tell"), A->IsDismantlingTool());
	TestTrue(TEXT("Trap remains armed after interruption"), Trap->IsArmed());
	AMouseMouseCharacter* Player = F.SpawnPlayer(FVector(1200, 0, 96));
	TestTrue(TEXT("Player wins a pickup before dismantling commits"), Player->TryPickupActor(Trap));
	F.Tick(0.3f);
	TestFalse(TEXT("Dismantling stops on player pickup"), B->IsDismantlingTool());
	TestTrue(TEXT("Player is still sole owner"), Trap->GetHolder() == Player && !A->GetCarriedTool() && !B->GetCarriedTool());

	Player->ReleaseHeldPickup(Trap);
	Trap->SetActorLocation(FVector(0, 0, 65), false, nullptr, ETeleportType::TeleportPhysics);
	F.Arm(*Trap);
	A->SetActorLocation(FVector(0, 340, 39), false, nullptr, ETeleportType::TeleportPhysics);
	B->SetActorLocation(FVector(0, -340, 39), false, nullptr, ETeleportType::TeleportPhysics);
	if (!TestTrue(TEXT("At least one rat completes theft"), F.Until(5.0f, [&] { return Trap->GetHolder() != nullptr; })))
	{
		return false;
	}
	F.Tick(0.25f);
	TestTrue(TEXT("Exactly one rat keeps both sides of the relationship"), (A->GetCarriedTool() == Trap) != (B->GetCarriedTool() == Trap));
	TestTrue(TEXT("The rat that lost the race stops dismantling"), !A->IsDismantlingTool() && !B->IsDismantlingTool());
	AMouseRatCharacter* Winner = CastChecked<AMouseRatCharacter>(Trap->GetHolder());
	Winner->Destroy();
	TestTrue(TEXT("Destroyed rat releases surviving trap"), !Trap->GetHolder() && !Trap->GetOwner() &&
		!Trap->GetAttachParentActor() && Trap->GetToolState() == ECaptureToolState::Inactive);
	TestTrue(TEXT("Player can recover the released trap"), Player->TryPickupActor(Trap));
	Trap->Destroy();
	TestNull(TEXT("Destroying a held tool clears player slot"), Player->GetHeldActor());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMouseThiefHolderCleanupTest, "MouseMouse.P3A2.GenericHolderCleanupAndHandoff",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMouseThiefHolderCleanupTest::RunTest(const FString& Parameters)
{
	using namespace MouseThiefTests;
	FFixture F;
	if (!F.Initialize(*this) || !F.BeginPlay(*this)) { return false; }
	AMouseMouseCharacter* A = F.SpawnPlayer(FVector(0, 0, 96));
	AMouseMouseCharacter* B = F.SpawnPlayer(FVector(200, 0, 96));
	AMouseDeployableCaptureTool* Trap = F.Tool(FVector(0, 300, 65));
	AMouseRatBlowerActor* Blower = F.Spawn<AMouseRatBlowerActor>(FVector(0, 400, 65));
	if (!A || !B || !Trap || !Blower) { return false; }

	TestTrue(TEXT("Player holds blower"), A->TryPickupActor(Blower));
	Blower->PrimaryUseStarted();
	A->GetController()->UnPossess();
	TestFalse(TEXT("Unpossession stops blowing"), Blower->IsBlowing());
	TestTrue(TEXT("Unpossession detaches the blower"), !Blower->GetHolder() && !Blower->GetOwner() && !Blower->GetAttachParentActor());
	TestTrue(TEXT("Remaining player can pick up blower"), B->TryPickupActor(Blower));
	B->ReleaseHeldPickup(Blower);

	TestTrue(TEXT("Player holds capture tool"), A->TryPickupActor(Trap));
	A->Destroy();
	TestEqual(TEXT("Destroying holder makes trap inactive"), Trap->GetToolState(), ECaptureToolState::Inactive);
	TestTrue(TEXT("Destroyed player leaves a detached pickup"), !Trap->GetHolder() && !Trap->GetOwner() && !Trap->GetAttachParentActor());
	TestTrue(TEXT("Remaining player can pick up capture tool"), B->TryPickupActor(Trap));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMouseThiefSafeDropTest, "MouseMouse.P3A2.SafeDropCooldownAndToolDestruction",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMouseThiefSafeDropTest::RunTest(const FString& Parameters)
{
	using namespace MouseThiefTests;
	FFixture F;
	if (!F.Initialize(*this) || !F.BuildNavigation(*this, 1100.0f) || !F.BeginPlay(*this)) { return false; }
	AMouseRatCharacter* Thief = F.Thief(FVector(0, 330, 39));
	AMouseRatNest* Nest = F.Spawn<AMouseRatNest>(FVector(0, 775, 0));
	AMouseDeployableCaptureTool* Trap = F.Tool(FVector(0, 0, 65));
	if (!Thief || !Nest || !Trap) { return false; }
	FindFProperty<FFloatProperty>(Thief->GetClass(), TEXT("WanderRadius"))->SetPropertyValue_InContainer(Thief, 0.0f);
	Thief->SetHomeNest(Nest);
	F.Arm(*Trap);
	if (!TestTrue(TEXT("Thief carries the deployed trap away"), F.Until(4.0f, [&]
		{ return Thief->GetCarriedTool() == Trap; }))) { return false; }
	if (!TestTrue(TEXT("Trap is dropped near the assigned nest"), F.Until(5.0f, [&]
		{ return !Trap->GetHolder() && FVector::Dist2D(Trap->GetActorLocation(), Nest->GetDepositLocation()) < 120.0f; }))) { return false; }
	TestTrue(TEXT("Safe drop leaves a free, physical, inactive trap"), !Trap->GetOwner() && !Trap->GetAttachParentActor() &&
		Trap->GetToolState() == ECaptureToolState::Inactive && Trap->FindComponentByClass<UStaticMeshComponent>()->IsSimulatingPhysics());
	TestEqual(TEXT("A trap does not become stored food"), Nest->GetStoredFoodValue(), 0.0f);

	Trap->SetActorLocationAndRotation(FVector(0, 0, 65), FRotator(0, 90, 0), false, nullptr, ETeleportType::TeleportPhysics);
	F.Arm(*Trap);
	Thief->SetActorLocation(FVector(0, 310, 39), false, nullptr, ETeleportType::TeleportPhysics);
	TestFalse(TEXT("Cooldown prevents another attempt for the first two seconds"), F.Until(2.0f, [&]
		{ return Thief->IsDismantlingTool() || Thief->GetCarriedTool(); }));
	Thief->SetActorLocation(FVector(0, 310, 39), false, nullptr, ETeleportType::TeleportPhysics);
	if (!TestTrue(TEXT("The same actor can be stolen after cooldown and rearming"), F.Until(9.0f, [&]
		{ return Thief->GetCarriedTool() == Trap; }))) { return false; }
	Trap->Destroy();
	TestNull(TEXT("Destroying trap clears the rat's carry reference"), Thief->GetCarriedTool());
	F.Tick(0.35f);
	TestFalse(TEXT("AI leaves the carry state"), CastChecked<AMouseRatAIController>(Thief->GetController())->GetFoodBehaviorState() ==
		ERatFoodBehaviorState::EscapingWithTool);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMouseThiefCapturePersistenceTest, "MouseMouse.P3A2.CaptureWhileCarryingAndTeamSave",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMouseThiefCapturePersistenceTest::RunTest(const FString& Parameters)
{
	using namespace MouseThiefTests;
	const FString Slot = TEXT("P3A2_") + FGuid::NewGuid().ToString(EGuidFormats::Digits);
	TGuardValue<FString> SaveSlot(AMouseMouseGameMode::AutomationTeamSaveSlot, Slot);
	FGuid InstanceId;
	const FName ThiefId(TEXT("Rat.Thief"));
	{
		FFixture F;
		if (!F.Initialize(*this) || !F.BuildNavigation(*this, 1100.0f)) { return false; }
		F.World->SetGameMode(FURL());
		if (!F.BeginPlay(*this)) { return false; }
		AMouseMouseGameState* State = F.World->GetGameState<AMouseMouseGameState>();
		AMouseRatCharacter* Thief = F.Thief(FVector(0, 310, 39));
		AMouseDeployableCaptureTool* Trap = F.Tool(FVector(0, 0, 65));
		AMouseDeployableCaptureTool* Cage = F.Tool(FVector(670, 0, 65), false);
		if (!State || !Thief || !Trap || !Cage) { return false; }
		F.Arm(*Trap);
		F.Arm(*Cage);
		if (!TestTrue(TEXT("Thief is caught while already holding trap"), F.Until(5.0f, [&]
			{ return Thief->GetCarriedTool() == Trap; }))) { return false; }

		FRatCaptureContext InvalidContext;
		InvalidContext.CaptureMethod = FGameplayTag();
		FindFProperty<FFloatProperty>(Thief->GetClass(), TEXT("Health"))->SetPropertyValue_InContainer(Thief, 10.0f);
		AddExpectedError(TEXT("invalid body class or capture context"), EAutomationExpectedErrorFlags::Contains, 1);
		TestFalse(TEXT("Rejected capture leaves rat active"), Thief->TryCapture(InvalidContext));
		TestTrue(TEXT("Rejected capture retains both holder sides"), Thief->GetCarriedTool() == Trap && Trap->GetHolder() == Thief);

		Thief->SetActorLocation(Cage->GetCaptureArea()->GetComponentLocation(), false, nullptr, ETeleportType::TeleportPhysics);
		TestEqual(TEXT("The live cage can convert a thief"), Cage->GetToolState(), ECaptureToolState::Triggered);
		TestTrue(TEXT("Capture frees the carried trap before destruction"), !IsValid(Thief) && !Trap->GetHolder() &&
			!Trap->GetOwner() && Trap->GetToolState() == ECaptureToolState::Inactive);
		const TActorIterator<AMouseRatCardActor> Cards(F.World);
		const TActorIterator<AMouseCapturedRatActor> Bodies(F.World);
		AMouseRatCardActor* Card = Cards ? *Cards : nullptr;
		AMouseCapturedRatActor* Body = Bodies ? *Bodies : nullptr;
		if (!TestNotNull(TEXT("Capture creates a card"), Card) || !TestNotNull(TEXT("Capture creates a body"), Body)) { return false; }
		InstanceId = Card->GetCardInstance().InstanceId;
		TestTrue(TEXT("Body and card share the Thief species and GUID"), Card->GetCardInstance().RatId == ThiefId &&
			Body->GetBodyData().RatId == ThiefId && Body->GetBodyData().SourceCardInstanceId == InstanceId);
		TestTrue(TEXT("Body retains the theft trait"), Body->GetBodyData().TraitTags.HasTagExact(
			FGameplayTag::RequestGameplayTag(FName(TEXT("Rat.Trait.TrapThief")))));
		TestEqual(TEXT("The cage preserves live state"), Body->GetLifeState(), ERatCapturedLifeState::Alive);
		AMouseMouseCharacter* Player = F.SpawnPlayer(FVector(-1250, 0, 95));
		TestTrue(TEXT("Freed trap is pickable"), Player->TryPickupActor(Trap));
		Player->ReleaseHeldPickup(Trap);
		TestTrue(TEXT("First pickup registers the thief card"), Player->TryPickupActor(Card));
		TestEqual(TEXT("One card enters shared inventory"), State->GetTeamRatCardInventory().Num(), 1);
		Player->ReleaseHeldPickup(Card);
		TestTrue(TEXT("Captured thief body can be picked up"), Player->TryPickupActor(Body));
		Body->PrimaryUseStarted();
		TestNull(TEXT("Throw releases body"), Body->GetHolder());
		F.Tick(0.25f);

		const FVector Station(-700, -350, 0);
		AMouseRatPressActor* Press = F.SpawnBlueprint<AMouseRatPressActor>(
			TEXT("/Game/MouseGame/Blueprints/BP_RatPress.BP_RatPress_C"), Station);
		if (!TestNotNull(TEXT("Real press blueprint"), Press)) { return false; }
		Body->SetActorLocation(Station + FVector(0, 0, 50), false, nullptr, ETeleportType::TeleportPhysics);
		Body->FindComponentByClass<UStaticMeshComponent>()->SetPhysicsLinearVelocity(FVector::ZeroVector);
		Body->FindComponentByClass<UStaticMeshComponent>()->SetPhysicsAngularVelocityInDegrees(FVector::ZeroVector);
		if (!TestTrue(TEXT("Thief body credits the standard single chip"), F.Until(3.0f, [&]
			{ return State->GetTeamRatChips() == 1 && Press->GetPressState().CompletedBatches == 1; })))
		{
			AddInfo(FString::Printf(TEXT("Body %s; press intake %s; chips %d"),
				IsValid(Body) ? *Body->GetActorLocation().ToCompactString() : TEXT("consumed"),
				*Press->FindComponentByClass<UBoxComponent>()->GetComponentLocation().ToCompactString(), State->GetTeamRatChips()));
		}
	}

	FFixture Next;
	if (!Next.Initialize(*this)) { return false; }
	Next.World->SetGameMode(FURL());
	if (!Next.BeginPlay(*this)) { return false; }
	const AMouseMouseGameState* Restored = Next.World->GetGameState<AMouseMouseGameState>();
	if (!Restored) { return false; }
	const auto& Cards = Restored->GetTeamRatCardInventory();
	TestTrue(TEXT("New round loads the same thief card"), Cards.Num() == 1 && Cards[0].InstanceId == InstanceId && Cards[0].RatId == ThiefId);
	TestTrue(TEXT("New round loads the thief codex entry"), Restored->TeamRatCodex.ContainsByPredicate([&](const FRatCodexEntry& Entry)
		{ return Entry.RatDefinition && Entry.RatDefinition->RatId == ThiefId && Entry.FormalCapturedCount == 1; }));
	TestEqual(TEXT("New round restores the chip"), Restored->GetTeamRatChips(), 1);
	UGameplayStatics::DeleteGameInSlot(Slot, 0);
	return true;
}

#endif
