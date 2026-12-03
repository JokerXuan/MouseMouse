#if WITH_DEV_AUTOMATION_TESTS

#include "Capture/RatCaptureAreaComponent.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Items/Food/MouseFoodActor.h"
#include "Items/RatBody/MouseCapturedRatActor.h"
#include "Items/RatCard/MouseRatCardActor.h"
#include "Items/Tools/MouseRatBlowerActor.h"
#include "Misc/AutomationTest.h"
#include "MouseMouseCharacter.h"
#include "NavigationData.h"
#include "Navigation/PathFollowingComponent.h"
#include "Rat/MouseRatAIController.h"
#include "Rat/MouseRatCharacter.h"
#include "Tests/AutomationCommon.h"

namespace MouseRatBlowerTests
{
struct FFixture
{
	FTestWorldWrapper TestWorld;
	UWorld* World = nullptr;
	UClass* PlayerClass = nullptr;

	bool Initialize(FAutomationTestBase& Test)
	{
		if (!TestWorld.CreateTestWorld(EWorldType::Game) || !TestWorld.BeginPlayInTestWorld())
		{
			TestWorld.ForwardErrorMessages(&Test);
			return false;
		}
		World = TestWorld.GetTestWorld();
		PlayerClass = LoadClass<AMouseMouseCharacter>(nullptr,
			TEXT("/Game/FirstPerson/Blueprints/BP_FirstPersonCharacter.BP_FirstPersonCharacter_C"));
		AddBox(FVector(0, 0, -25), FVector(2000, 2000, 25));
		return Test.TestNotNull(TEXT("Player Blueprint"), PlayerClass);
	}

	template<typename T>
	T* Spawn(const FVector& Location, UClass* Class = T::StaticClass())
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		return World->SpawnActor<T>(Class, Location, FRotator::ZeroRotator, Params);
	}

	void AddBox(const FVector& Location, const FVector& Extent)
	{
		AActor* Wall = Spawn<AActor>(FVector::ZeroVector);
		UBoxComponent* Box = NewObject<UBoxComponent>(Wall);
		Wall->SetRootComponent(Box);
		Wall->AddInstanceComponent(Box);
		Box->SetBoxExtent(Extent);
		Box->SetRelativeLocation(Location);
		Box->SetCollisionObjectType(ECC_WorldStatic);
		Box->SetCollisionResponseToAllChannels(ECR_Block);
		Box->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		Box->RegisterComponent();
	}

	AMouseMouseCharacter* SpawnPlayer(const FVector& Location)
	{
		APlayerController* Controller = Spawn<APlayerController>(FVector::ZeroVector);
		AMouseMouseCharacter* Player = Spawn<AMouseMouseCharacter>(Location, PlayerClass);
		Controller->Possess(Player);
		Controller->SetControlRotation(FRotator(-13.0, 0.0, 0.0));
		return Player;
	}

	AMouseRatCharacter* SpawnRat(const FVector& Location, bool bWithAI = false)
	{
		const FTransform Transform(FRotator::ZeroRotator, Location);
		AMouseRatCharacter* Rat = World->SpawnActorDeferred<AMouseRatCharacter>(
			AMouseRatCharacter::StaticClass(), Transform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		if (!bWithAI)
		{
			Rat->AutoPossessAI = EAutoPossessAI::Disabled;
		}
		Rat->FinishSpawning(Transform);
		if (!bWithAI)
		{
			Rat->GetCharacterMovement()->bRunPhysicsWithNoController = true;
			Rat->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
		}
		return Rat;
	}

	void Tick(float Seconds, TFunctionRef<void()> Observe)
	{
		for (int32 Frame = 0; Frame < FMath::RoundToInt(Seconds / 0.02f); ++Frame)
		{
			TestWorld.TickTestWorld(0.02f);
			Observe();
		}
	}
	void Tick(float Seconds) { Tick(Seconds, [] {}); }
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRatBlowerConeTest, "MouseMouse.P3A1.WindConeAndAIRecovery",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRatBlowerConeTest::RunTest(const FString& Parameters)
{
	using namespace MouseRatBlowerTests;
	FFixture F;
	if (!F.Initialize(*this))
	{
		return false;
	}

	AMouseMouseCharacter* Player = F.SpawnPlayer(FVector(0, 0, 96));
	AMouseRatBlowerActor* Blower = F.Spawn<AMouseRatBlowerActor>(FVector(-100, 0, 30));
	AMouseRatCharacter* Rat = F.SpawnRat(FVector(410, 0, 88), true);
	AMouseRatCharacter* BeyondRange = F.SpawnRat(FVector(1250, 0, 88));
	AMouseRatCharacter* OutsideCone = F.SpawnRat(FVector(430, -520, 88));
	AMouseRatCharacter* BehindWall = F.SpawnRat(FVector(705, 300, 88));
	F.AddBox(FVector(350, 148, 100), FVector(22, 60, 150));
	AMouseFoodActor* Bread = F.Spawn<AMouseFoodActor>(FVector(410, 0, 40));

	AMouseRatAIController* AI = Cast<AMouseRatAIController>(Rat->GetController());
	if (!TestNotNull(TEXT("Rat controlled by normal AI"), AI) ||
		!TestTrue(TEXT("Player holds blower"), Player->TryPickupActor(Blower)) ||
		!TestTrue(TEXT("Rat is already carrying bread"), Rat->TryPickupFood(Bread)))
	{
		return false;
	}

	const FVector Start = Rat->GetNavAgentLocation();
	const FVector Goal = Start + FVector(0, -500, 0);
	TArray<FVector> Points{Start, Goal};
	const FNavPathSharedPtr Path = MakeShared<FNavigationPath, ESPMode::ThreadSafe>(MoveTemp(Points));
	TestTrue(TEXT("Rat has a movement request before the wind"), AI->RequestMove(FAIMoveRequest(Goal), Path).IsValid());
	Blower->PrimaryUseStarted();
	TestTrue(TEXT("Primary use starts wind for the valid holder"), Blower->IsBlowing());

	bool bPathInterrupted = false;
	double MaxSpeed = 0.0;
	F.Tick(0.8f, [&]
	{
		bPathInterrupted |= Rat->IsExternalMovementActive() && AI->GetMoveStatus() == EPathFollowingStatus::Idle;
		MaxSpeed = FMath::Max(MaxSpeed, Rat->GetVelocity().Size2D());
	});
	AddInfo(FString::Printf(TEXT("Rat after cone test: %s, peak %.1f"), *Rat->GetActorLocation().ToCompactString(), MaxSpeed));
	TestTrue(TEXT("Wind moves the gameplay rat forward"), Rat->GetActorLocation().X > 505.0);
	TestTrue(TEXT("Wind aborts the existing navigation request"), bPathInterrupted);
	TestTrue(TEXT("Wind stays under the horizontal speed cap"), MaxSpeed > 100.0 && MaxSpeed <= 701.0);
	TestFalse(TEXT("Rat beyond range does not receive wind"), BeyondRange->IsExternalMovementActive());
	TestFalse(TEXT("Rat outside the cone does not receive wind"), OutsideCone->IsExternalMovementActive());
	TestFalse(TEXT("Wall blocks wind"), BehindWall->IsExternalMovementActive());
	TestTrue(TEXT("The rat and food retain both sides of the carry relationship"),
		Rat->GetCarriedFood() == Bread && Bread->GetHolder() == Rat);

	Blower->PrimaryUseCompleted();
	TestFalse(TEXT("Mouse release stops the tool immediately"), Blower->IsBlowing());
	F.Tick(0.12f);
	TestTrue(TEXT("The rat has a short recovery window"), Rat->IsExternalMovementActive());
	F.Tick(0.63f);
	TestFalse(TEXT("The external movement expires after the last pulse"), Rat->IsExternalMovementActive());
	TestTrue(TEXT("The AI reevaluates threats or the task after recovery"),
		AI->GetFoodBehaviorState() != ERatFoodBehaviorState::SeekingFood);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRatBlowerOwnershipTest, "MouseMouse.P3A1.WindOwnershipAndCombinedCap",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRatBlowerOwnershipTest::RunTest(const FString& Parameters)
{
	using namespace MouseRatBlowerTests;
	FFixture F;
	if (!F.Initialize(*this))
	{
		return false;
	}
	AMouseMouseCharacter* PlayerA = F.SpawnPlayer(FVector(0, -75, 96));
	AMouseMouseCharacter* PlayerB = F.SpawnPlayer(FVector(0, 75, 96));
	AMouseRatBlowerActor* First = F.Spawn<AMouseRatBlowerActor>(FVector(-100, -75, 30));
	AMouseRatBlowerActor* Second = F.Spawn<AMouseRatBlowerActor>(FVector(-100, 75, 30));
	AMouseRatCharacter* Rat = F.SpawnRat(FVector(350, 0, 88));

	First->PrimaryUseStarted();
	TestFalse(TEXT("World tool cannot start without a holder"), First->IsBlowing());
	TestTrue(TEXT("First player picks up blower"), PlayerA->TryPickupActor(First));
	TestTrue(TEXT("Second player picks up blower"), PlayerB->TryPickupActor(Second));
	First->PrimaryUseStarted();
	Second->PrimaryUseStarted();
	double MaxSpeed = 0.0;
	F.Tick(0.48f, [&] { MaxSpeed = FMath::Max(MaxSpeed, Rat->GetVelocity().Size2D()); });
	AddInfo(FString::Printf(TEXT("Peak speed from two sources: %.1f"), MaxSpeed));
	TestTrue(TEXT("Both simultaneous sources share the rat's horizontal speed cap"), MaxSpeed > 300.0 && MaxSpeed <= 701.0);

	TestTrue(TEXT("Drop uses existing release"), PlayerA->ReleaseHeldPickup(First));
	TestFalse(TEXT("Drop stops first blower"), First->IsBlowing());
	Second->Destroy();
	F.Tick(0.52f);
	TestFalse(TEXT("No pulses from dropped or destroyed tools extend recovery"), Rat->IsExternalMovementActive());

	TestTrue(TEXT("Other player picks up the same tool"), PlayerB->TryPickupActor(First));
	TestFalse(TEXT("Handoff starts idle"), First->IsBlowing());
	First->PrimaryUseStarted();
	TestTrue(TEXT("New holder can start wind"), First->IsBlowing());
	PlayerB->GetController()->UnPossess();
	F.Tick(0.18f);
	TestFalse(TEXT("Holder loss stops wind on the next authority pulse"), First->IsBlowing());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRatBlowerCaptureTest, "MouseMouse.P3A1.WindIntoCaptureAndProps",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRatBlowerCaptureTest::RunTest(const FString& Parameters)
{
	using namespace MouseRatBlowerTests;
	FFixture F;
	if (!F.Initialize(*this))
	{
		return false;
	}
	UClass* RatClass = LoadClass<AMouseRatCharacter>(nullptr,
		TEXT("/Game/MouseGame/Blueprints/BP_MouseRat.BP_MouseRat_C"));
	UClass* BreadClass = LoadClass<AMouseFoodActor>(nullptr,
		TEXT("/Game/MouseGame/Blueprints/BP_Bread.BP_Bread_C"));
	if (!TestNotNull(TEXT("Configured wild rat class"), RatClass) ||
		!TestNotNull(TEXT("Configured physical bread"), BreadClass))
	{
		return false;
	}

	AMouseMouseCharacter* Player = F.SpawnPlayer(FVector(0, 0, 96));
	AMouseRatBlowerActor* Blower = F.Spawn<AMouseRatBlowerActor>(FVector(-80, 0, 30));
	AMouseFoodActor* Bread = F.Spawn<AMouseFoodActor>(FVector(370, 100, 20), BreadClass);
	const FTransform Start(FRotator::ZeroRotator, FVector(400, 0, 50));
	AMouseRatCharacter* Rat = F.World->SpawnActorDeferred<AMouseRatCharacter>(
		RatClass, Start, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	Rat->AutoPossessAI = EAutoPossessAI::Disabled;
	Rat->FinishSpawning(Start);
	Rat->GetCharacterMovement()->bRunPhysicsWithNoController = true;
	Rat->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	UStaticMeshComponent* BreadMesh = CastChecked<UStaticMeshComponent>(Bread->GetRootComponent());
	BreadMesh->SetSimulatePhysics(true);

	AActor* Zone = F.Spawn<AActor>(FVector::ZeroVector);
	URatCaptureAreaComponent* CaptureArea = NewObject<URatCaptureAreaComponent>(Zone);
	Zone->SetRootComponent(CaptureArea);
	Zone->AddInstanceComponent(CaptureArea);
	CaptureArea->SetBoxExtent(FVector(35, 65, 70));
	CaptureArea->SetRelativeLocation(FVector(670, 0, 70));
	CaptureArea->RegisterComponent();
	CaptureArea->SetCaptureEnabled(true);
	F.Tick(0.12f);
	TestTrue(TEXT("Rat begins outside the capture area"), IsValid(Rat));
	TestTrue(TEXT("Blower pickup succeeds"), Player->TryPickupActor(Blower));
	const double BreadStart = Bread->GetActorLocation().X;
	Blower->PrimaryUseStarted();
	F.Tick(1.65f);

	AddInfo(FString::Printf(TEXT("Loose bread displaced %.1f cm"), Bread->GetActorLocation().X - BreadStart));
	TestFalse(TEXT("Moving into the capture area converts the blown rat"), IsValid(Rat));
	TestTrue(TEXT("Loose bread also moves forward"), Bread->GetActorLocation().X > BreadStart + 15.0);
	FGuid CardId;
	int32 CardCount = 0;
	int32 BodyCount = 0;
	for (TActorIterator<AMouseRatCardActor> Card(F.World); Card; ++Card)
	{
		++CardCount;
		CardId = Card->GetCardInstance().InstanceId;
	}
	for (TActorIterator<AMouseCapturedRatActor> Body(F.World); Body; ++Body)
	{
		++BodyCount;
		TestEqual(TEXT("Captured body links to the generated card"), Body->GetBodyData().SourceCardInstanceId, CardId);
	}
	TestTrue(TEXT("Capture produced one card and one body with a stable ID"), CardCount == 1 && BodyCount == 1 && CardId.IsValid());
	return true;
}
#endif
