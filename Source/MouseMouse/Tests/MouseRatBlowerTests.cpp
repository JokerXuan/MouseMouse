#if WITH_DEV_AUTOMATION_TESTS

#include "Camera/CameraComponent.h"
#include "Capture/MouseDeployableCaptureTool.h"
#include "Capture/RatCaptureAreaComponent.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Items/Food/MouseFoodActor.h"
#include "Items/RatBody/MouseCapturedRatActor.h"
#include "Items/RatCard/MouseRatCardActor.h"
#include "Items/Tools/MouseRatBlowerActor.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/AutomationTest.h"
#include "MouseMouseCharacter.h"
#include "MouseMouseGameMode.h"
#include "NavigationData.h"
#include "Navigation/PathFollowingComponent.h"
#include "Persistence/MouseTeamSaveGame.h"
#include "Rat/MouseRatAIController.h"
#include "Rat/MouseRatCharacter.h"
#include "Tests/AutomationCommon.h"
#include "UObject/UnrealType.h"

namespace MouseRatBlowerTests
{
struct FScopedUnlockedBlowerSlot
{
	const FString Name = TEXT("P3A4_Wind_") + FGuid::NewGuid().ToString(EGuidFormats::Digits);
	TGuardValue<FString> Override{AMouseMouseGameMode::AutomationTeamSaveSlot, Name};

	~FScopedUnlockedBlowerSlot()
	{
		UGameplayStatics::DeleteGameInSlot(Name, 0);
	}
};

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

	AStaticMeshActor* SpawnCrate(const FVector& Location, float Mass)
	{
		AStaticMeshActor* Crate = Spawn<AStaticMeshActor>(Location);
		UStaticMeshComponent* Mesh = Crate->GetStaticMeshComponent();
		Mesh->SetMobility(EComponentMobility::Movable);
		Mesh->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
		Mesh->SetCollisionProfileName(TEXT("PhysicsActor"));
		Crate->SetActorScale3D(FVector(0.30));
		Mesh->SetMassOverrideInKg(NAME_None, Mass);
		Mesh->SetSimulatePhysics(true);
		return Crate;
	}
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRatBlowerBackfireTest, "MouseMouse.P3A4.SuctionReleaseAndOneBackfire",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRatBlowerBackfireTest::RunTest(const FString& Parameters)
{
	using namespace MouseRatBlowerTests;
	FScopedUnlockedBlowerSlot Slot;
	UMouseTeamSaveGame* Save = NewObject<UMouseTeamSaveGame>();
	Save->SaveVersion = UMouseTeamSaveGame::CurrentVersion;
	Save->bBelchBlowerUnlocked = true;
	FFixture F;
	if (!TestTrue(TEXT("Save an upgrade for this world"), Save->WriteToSlot(Slot.Name)) || !F.Initialize(*this))
	{
		return false;
	}

	AMouseMouseCharacter* Operator = F.SpawnPlayer(FVector(0, 0, 98));
	APlayerController* Controller = CastChecked<APlayerController>(Operator->GetController());
	AMouseRatBlowerActor* Blower = F.Spawn<AMouseRatBlowerActor>(FVector(-100, 0, 45));
	FindFProperty<FBoolProperty>(Blower->GetClass(), TEXT("bAllowSuctionUpgrade"))->SetPropertyValue_InContainer(Blower, true);
	if (!TestTrue(TEXT("The saved upgrade can be used on this placement"), Blower->IsSuctionUnlocked()) ||
		!TestTrue(TEXT("Operator holds blower"), Operator->TryPickupActor(Blower)))
	{
		return false;
	}

	AMouseRatCharacter* Rat = F.SpawnRat(FVector(430, -30, 50));
	AStaticMeshActor* BackfireTarget = F.SpawnCrate(FVector(10, 465, 18), 8.0f);
	F.Tick(0.25f);
	Blower->SecondaryUseStarted();
	TestEqual(TEXT("Secondary input starts suction"), Blower->GetWindMode(), ERatBlowerMode::Suction);
	F.Tick(0.36f);
	TestTrue(TEXT("Suction draws the rat toward the holder"), Rat->GetActorLocation().X < 405.0);
	Blower->SecondaryUseCompleted();
	TestEqual(TEXT("Early release stops immediately"), Blower->GetWindMode(), ERatBlowerMode::Idle);
	bool bBackfiredAfterRelease = false;
	F.Tick(2.3f, [&]
	{
		bBackfiredAfterRelease |= Blower->GetWindMode() == ERatBlowerMode::Cooldown;
	});
	TestFalse(TEXT("Early release clears the overload timer"), bBackfiredAfterRelease);

	Blower->SecondaryUseStarted();
	F.Tick(1.60f);
	TestEqual(TEXT("A warning precedes backfire"), Blower->GetWindMode(), ERatBlowerMode::OverloadWarning);
	F.Tick(0.42f);
	const FVector Start = BackfireTarget->GetActorLocation();
	Controller->SetControlRotation(FRotator(-14, 90, 0));
	F.Tick(0.32f);
	TestEqual(TEXT("Overload switches to cooldown"), Blower->GetWindMode(), ERatBlowerMode::Cooldown);
	AddInfo(FString::Printf(TEXT("Backfire target travelled %.1f cm along the new aim"), BackfireTarget->GetActorLocation().Y - Start.Y));
	TestTrue(TEXT("The backfire follows the aim at the threshold"), BackfireTarget->GetActorLocation().Y > Start.Y + 18.0);

	F.Tick(1.3f);
	TestEqual(TEXT("Cooldown finishes while the input is still down"), Blower->GetWindMode(), ERatBlowerMode::Idle);
	Blower->SecondaryUseStarted();
	F.Tick(0.24f);
	TestEqual(TEXT("The same hold cannot start another cycle"), Blower->GetWindMode(), ERatBlowerMode::Idle);
	Blower->SecondaryUseCompleted();
	Blower->SecondaryUseStarted();
	TestEqual(TEXT("A new press after release can start suction"), Blower->GetWindMode(), ERatBlowerMode::Suction);
	TestTrue(TEXT("Dropping the upgraded tool uses the usual release"), Operator->ReleaseHeldPickup(Blower));
	F.Tick(2.25f);
	TestEqual(TEXT("Dropping clears active suction and its timers"), Blower->GetWindMode(), ERatBlowerMode::Idle);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRatBlowerWorldObjectsTest, "MouseMouse.P3A4.WindMovesWorldObjects",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRatBlowerWorldObjectsTest::RunTest(const FString& Parameters)
{
	using namespace MouseRatBlowerTests;
	FFixture F;
	if (!F.Initialize(*this))
	{
		return false;
	}

	UClass* CageClass = LoadClass<AMouseDeployableCaptureTool>(nullptr,
		TEXT("/Game/MouseGame/Blueprints/BP_RatCage.BP_RatCage_C"));
	if (!TestNotNull(TEXT("Configured capture cage"), CageClass))
	{
		return false;
	}

	AMouseMouseCharacter* Operator = F.SpawnPlayer(FVector(0, 0, 98));
	AMouseDeployableCaptureTool* Cage = F.Spawn<AMouseDeployableCaptureTool>(FVector(35, 0, 70), CageClass);
	Cage->SetActorScale3D(FVector(0.57));
	AMouseRatBlowerActor* Blower = F.Spawn<AMouseRatBlowerActor>(FVector(-110, 0, 40));

	if (!TestTrue(TEXT("Operator can hold cage"), Operator->TryPickupActor(Cage)))
	{
		return false;
	}
	APlayerController* Controller = CastChecked<APlayerController>(Operator->GetController());
	UCameraComponent* Camera = Operator->GetFirstPersonCameraComponent();
	Controller->SetControlRotation((FVector(395, 0, 0) - Camera->GetComponentLocation()).Rotation());
	Cage->PrimaryUseStarted();
	F.Tick(0.55f);
	Camera->SetWorldRotation(Controller->GetControlRotation());
	Cage->PrimaryUseTriggered();
	Cage->PrimaryUseCompleted();
	F.Tick(1.4f);
	if (!TestTrue(TEXT("Cage armed through the normal use path"), Cage->IsArmed()) ||
		!TestTrue(TEXT("Operator can hold blower"), Operator->TryPickupActor(Blower)))
	{
		return false;
	}

	AMouseMouseCharacter* Teammate = F.SpawnPlayer(FVector(275, -80, 98));
	AStaticMeshActor* Light = F.SpawnCrate(FVector(320, 60, 18), 7.0f);
	AStaticMeshActor* Heavy = F.SpawnCrate(FVector(390, 153, 18), 55.0f);
	AStaticMeshActor* Shielded = F.SpawnCrate(FVector(485, -235, 18), 7.0f);
	F.AddBox(FVector(310, -151, 80), FVector(16, 26, 80));
	F.Tick(0.3f);

	const FVector CageStart = Cage->GetActorLocation();
	const FVector PlayerStart = Teammate->GetActorLocation();
	const FVector LightStart = Light->GetActorLocation();
	const FVector HeavyStart = Heavy->GetActorLocation();
	const FVector ShieldedStart = Shielded->GetActorLocation();
	Controller->SetControlRotation(FRotator(-15, 0, 0));
	Blower->PrimaryUseStarted();
	F.Tick(0.65f);
	Blower->PrimaryUseCompleted();
	F.Tick(0.75f);

	const double LightTravel = FVector::Dist2D(LightStart, Light->GetActorLocation());
	const double HeavyTravel = FVector::Dist2D(HeavyStart, Heavy->GetActorLocation());
	AddInfo(FString::Printf(TEXT("Travel: cage %.1f, teammate %.1f, light %.1f, heavy %.1f"),
		Cage->GetActorLocation().X - CageStart.X, Teammate->GetActorLocation().X - PlayerStart.X, LightTravel, HeavyTravel));
	TestTrue(TEXT("Deployed cage slides on the floor"), Cage->GetActorLocation().X > CageStart.X + 60.0);
	TestTrue(TEXT("Cage remains armed and its child capture area remains enabled"), Cage->IsArmed() &&
		Cage->GetCaptureArea()->IsCaptureEnabled());
	TestTrue(TEXT("Teammate is pushed through CharacterMovement"), Teammate->GetActorLocation().X > PlayerStart.X + 3.0);
	TestTrue(TEXT("A light crate travels farther than a heavy crate"), LightTravel > HeavyTravel + 25.0 && HeavyTravel > 10.0);
	TestTrue(TEXT("The wall protects a movable crate"), FVector::Dist2D(ShieldedStart, Shielded->GetActorLocation()) < 3.0);

	const FVector Stopped = Cage->GetActorLocation();
	F.Tick(0.35f);
	TestTrue(TEXT("Deployed cage comes to a stop after release"), Cage->GetActorLocation().Equals(Stopped, 2.0));

	UClass* WildRatClass = LoadClass<AMouseRatCharacter>(nullptr,
		TEXT("/Game/MouseGame/Blueprints/BP_MouseRat.BP_MouseRat_C"));
	if (!TestNotNull(TEXT("Wild rat used for the moving volume"), WildRatClass)) { return false; }
	const URatCaptureAreaComponent* Area = Cage->GetCaptureArea();
	const FVector AreaCenter = Area->GetComponentLocation();
	const FVector RatLocation(AreaCenter.X + Area->Bounds.BoxExtent.X + 55.0, AreaCenter.Y, 39.0);
	const FTransform RatTransform(FRotator::ZeroRotator, RatLocation, FVector(0.42));
	AMouseRatCharacter* Rat = F.World->SpawnActorDeferred<AMouseRatCharacter>(WildRatClass, RatTransform,
		nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	Rat->AutoPossessAI = EAutoPossessAI::Disabled;
	FindFProperty<FFloatProperty>(Rat->GetClass(), TEXT("MaxHealth"))->SetPropertyValue_InContainer(Rat, 10.0f);
	Rat->FinishSpawning(RatTransform);
	F.Tick(0.1f);
	TestTrue(TEXT("Rat stays outside the stationary capture volume"), IsValid(Rat) && Cage->IsArmed());
	Cage->ApplyWindSlide(FVector(380, 0, 0), 380.0f);
	F.Tick(0.95f);
	TestTrue(TEXT("The moving cage captured the unforced rat"), !IsValid(Rat) && Cage->GetToolState() == ECaptureToolState::Triggered);
	int32 Cards = 0;
	int32 Bodies = 0;
	for (TActorIterator<AMouseRatCardActor> It(F.World); It; ++It) { ++Cards; }
	for (TActorIterator<AMouseCapturedRatActor> It(F.World); It; ++It) { ++Bodies; }
	TestEqual(TEXT("Cage movement produced exactly one card"), Cards, 1);
	TestEqual(TEXT("Cage movement produced exactly one body"), Bodies, 1);

	TestTrue(TEXT("Holder can put away blower"), Operator->ReleaseHeldPickup(Blower));
	TestTrue(TEXT("The same cage remains available for pickup"), Operator->TryPickupActor(Cage));
	TestTrue(TEXT("Pickup clears deployment and attaches the actual cage"), Cage->GetHolder() == Operator &&
		Cage->GetToolState() == ECaptureToolState::Held && !Cage->GetCaptureArea()->IsCaptureEnabled());
	return true;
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
	FindFProperty<FFloatProperty>(Rat->GetClass(), TEXT("MaxHealth"))->SetPropertyValue_InContainer(Rat, 10.0f);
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
