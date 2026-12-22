#if WITH_DEV_AUTOMATION_TESTS

#include "Tests/MouseRoundTestWorld.h"
#include "Camera/CameraComponent.h"
#include "Camera/CameraActor.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/StaticMeshComponent.h"
#include "Core/MouseBlowerUpgradeStation.h"
#include "Engine/StaticMeshActor.h"
#include "EngineUtils.h"
#include "Engine/TargetPoint.h"
#include "Engine/LocalPlayer.h"
#include "HAL/PlatformFileManager.h"
#include "HAL/FileManager.h"
#include "Misc/Paths.h"
#include "GameFramework/PlayerController.h"
#include "Items/Tools/MouseBubbleVisualComponent.h"
#include "Items/Tools/MouseDeflectableFlight.h"
#include "Items/Tools/MouseLaunchPad.h"
#include "Items/Tools/MousePackedPropShell.h"
#include "Items/Tools/MouseRatBlowerActor.h"
#include "Navigation/PathFollowingComponent.h"
#include "Persistence/MouseTeamSaveGame.h"
#include "Processing/MouseRatPressActor.h"
#include "Rat/MouseRatAIController.h"

namespace MousePadTests
{
using namespace MouseRoundObjectiveTests;

UClass* PadClass()
{
	return LoadClass<AMouseLaunchPad>(nullptr, TEXT("/Game/MouseGame/Blueprints/BP_LaunchPad.BP_LaunchPad_C"));
}

struct FCourt : FFixture
{
	AMouseLaunchPad* Pad = nullptr;
	AMouseMouseCharacter* Player = nullptr;
	APlayerController* PC = nullptr;
	FVector Floor;

	void Advance(int32 Frames)
	{
		for (int32 i = 0; i < Frames; ++i) { TestWorld.TickTestWorld(.02f); }
	}

	bool Deploy(FAutomationTestBase& Test)
	{
		if (!Initialize(Test) || !Test.TestNotNull(TEXT("Pad Blueprint"), PadClass())) { return false; }
		AddBubbleTestSurface(*World, FVector(0, 0, -20), FVector(3000, 3000, 20))
			->GetRootComponent()->SetMobility(EComponentMobility::Static);
		Player = SpawnPlayer();
		PC = World->SpawnActor<APlayerController>();
		Player->SetActorLocation(FVector(-320, 0, 98));
		PC->Possess(Player);
		Pad = World->SpawnActor<AMouseLaunchPad>(PadClass(), FVector(-130, 0, 30), FRotator::ZeroRotator);
		if (!Pad || !Player->TryPickupActor(Pad)) { return false; }
		UCameraComponent* Camera = Player->GetFirstPersonCameraComponent();
		PC->SetControlRotation((-Camera->GetComponentLocation()).Rotation());
		Pad->PrimaryUseStarted();
		Advance(27);
		Camera->SetWorldRotation(PC->GetControlRotation());
		Pad->PrimaryUseTriggered();
		Pad->PrimaryUseCompleted();
		Floor = Pad->GetActorLocation();
		Floor.Z = 0;
		Test.AddInfo(FString::Printf(TEXT("Placed at %s, V=%s"), *Pad->GetActorLocation().ToCompactString(),
			*Pad->GetLaunchVelocity().ToCompactString()));
		return Test.TestTrue(TEXT("Server approved deployment and cleared owner"),
			Pad->GetPadState() == EMousePadState::Arming && !Pad->GetOwner() && !Player->GetHeldActor()) &&
			Test.TestTrue(TEXT("Arm delay reaches ready"), TickUntil([&] { return Pad->GetPadState() == EMousePadState::Ready; }));
	}

	void OnDeck(AMouseRatCharacter& Rat)
	{
		PlaceBubbleTestRat(Rat, Floor + FVector(0, 0, 13));
	}

	AStaticMeshActor* Crate(double Y = 0, double Z = 37)
	{
		auto* Box = World->SpawnActor<AStaticMeshActor>(Floor + FVector(0, Y, Z), FRotator::ZeroRotator);
		UStaticMeshComponent* Root = Box->GetStaticMeshComponent();
		Root->SetMobility(EComponentMobility::Movable);
		Root->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
		Box->SetActorScale3D(FVector(.4));
		Root->SetCollisionProfileName(TEXT("PhysicsActor"));
		Root->SetMassOverrideInKg(NAME_None, 5.f);
		Root->SetSimulatePhysics(true);
		return Box;
	}
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPadContactTest, "MouseMouse.P3A7.DeployContactAndRecovery",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FPadContactTest::RunTest(const FString& Parameters)
{
	using namespace MousePadTests;
	FCourt F;
	if (!F.Deploy(*this)) { return false; }
	// One snapshot must launch both loose payloads while the carried rat stays in the slot.
	auto* Rider = F.SpawnRat();
	auto* Passenger = F.SpawnRat();
	PlaceBubbleTestRat(*Passenger, F.Floor + FVector(-170, 0, 0));
	if (!TestTrue(TEXT("Wrap passenger"), Passenger->TryWrapInBubble()) ||
		!TestTrue(TEXT("Carry passenger"), F.Player->TryPickupActor(AMousePackedPropShell::FindForActor(*Passenger)))) { return false; }
	F.Player->SetActorLocation(F.Floor + FVector(0, -48, 111));
	PlaceBubbleTestRat(*Rider, F.Floor + FVector(0, 48, 13));
	F.Advance(10);
	TestTrue(TEXT("One activation launched player and loose rat together"), F.Player->GetVelocity().Z > 300 &&
		Rider->GetVelocity().Z > 300 && Rider->IsInImpactFlight());
	TestTrue(TEXT("Player retains carried rat without launching it independently"),
		Passenger->GetAttachParentActor() == F.Player && !Passenger->IsInImpactFlight() && F.Player->GetHeldActor());
	if (!TestTrue(TEXT("Recovered after shared launch"), F.TickUntil([&] { return F.Pad->GetPadState() == EMousePadState::Ready; }))) { return false; }
	F.Player->ReleaseHeldPickup(Cast<AMousePickupActor>(F.Player->GetHeldActor()));
	F.Player->SetActorLocation(F.Floor + FVector(-320, 0, 98));

	auto* Box = F.Crate(85);
	auto* Root = Box->GetStaticMeshComponent();
	const FVector Start = F.Floor + FVector(0, 0, 37);
	F.Advance(5);
	AddInfo(FString::Printf(TEXT("Grazing at %s pad scale %s yaw %.1f"), *Root->Bounds.Origin.ToCompactString(),
		*F.Pad->GetActorScale3D().ToCompactString(), F.Pad->GetActorRotation().Yaw));
	TestEqual(TEXT("Side graze cannot fire"), F.Pad->GetPadState(), EMousePadState::Ready);
	Box->SetActorLocation(Start, false, nullptr, ETeleportType::TeleportPhysics);
	AMousePackedPropShell::TryPack(*Root, 10, 6, F.Player);
	auto* Shell = AMousePackedPropShell::FindForActor(*Box);
	if (!TestNotNull(TEXT("Original crate wrapped"), Shell)) { return false; }
	if (!TestTrue(TEXT("Single discharge"), F.TickUntil([&] { return F.Pad->GetPadState() == EMousePadState::Recovering; }, 5))) { return false; }
	auto* Flight = Box->FindComponentByClass<UMouseDeflectableFlight>();
	if (Flight)
	{
		AddInfo(FString::Printf(TEXT("First sample %s, active %d physics %d"), *Flight->Velocity.ToCompactString(),
			Flight->IsPhysicalFlightActive(), Root->IsSimulatingPhysics()));
	}
	// Newly registered projectile movement can already have advanced one 20 ms gravity step.
	if (!TestTrue(TEXT("One original payload, one swept driver"), Shell->GetPayload() == Box &&
		Flight && Flight->IsPhysicalFlightActive() && !Root->IsSimulatingPhysics() &&
		Flight->Velocity.Equals(F.Pad->GetLaunchVelocity(), 21) && !Shell->FindComponentByClass<UMouseDeflectableFlight>())) { return false; }
	F.Advance(10);
	TestTrue(TEXT("Same crate rises inside shell"), Box->GetActorLocation().Z > Start.Z + 90 && Shell->GetPayload() == Box);

	// Arrive during recovery. A low ceiling and end stop keep the next crate inside for two cooldowns.
	AddBubbleTestSurface(*F.World, F.Floor + FVector(0, 0, 72), FVector(80, 80, 8));
	AddBubbleTestSurface(*F.World, F.Floor + FVector(48, 0, 32), FVector(10, 80, 32));
	AddBubbleTestSurface(*F.World, F.Floor + FVector(-48, 0, 32), FVector(10, 80, 32));
	auto* Second = F.Crate();
	TestTrue(TEXT("Scans the newcomer when the timer elapses"), F.TickUntil([&]
	{
		return Second->FindComponentByClass<UMouseDeflectableFlight>() != nullptr;
	}, 60));
	F.Advance(65);
	TestEqual(TEXT("No re-trigger while still over the plate"), F.Pad->GetPadState(), EMousePadState::Ready);
	TestTrue(TEXT("Stopped crate remained on the pad"), FVector::Dist2D(Second->GetActorLocation(), Start) < 69);
	Second->SetActorLocation(Start - FVector(230, 0, 0), false, nullptr, ETeleportType::TeleportPhysics);
	F.Advance(5);
	Second->SetActorLocation(Start, false, nullptr, ETeleportType::TeleportPhysics);
	TestTrue(TEXT("Leaving and re-entering re-arms that payload"), F.TickUntil([&]
	{
		return F.Pad->GetPadState() == EMousePadState::Recovering;
	}, 6));
	TestTrue(TEXT("Recover while cooling down"), F.Player->TryPickupActor(F.Pad));
	TestTrue(TEXT("Drop instead of placing"), F.Player->ReleaseHeldPickup(F.Pad));
	F.Advance(65);
	TestEqual(TEXT("No stale timer after ordinary drop"), F.Pad->GetPadState(), EMousePadState::Inactive);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPadSurfaceTest, "MouseMouse.P3A7.SurfaceObstruction",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FPadSurfaceTest::RunTest(const FString& Parameters)
{
	using namespace MousePadTests;
	FCourt F;
	if (!F.Deploy(*this)) { return false; }
	// Only the off-centre crate sits on this shelf. Its bottom is 44 cm above the plate.
	auto* Platform = AddBubbleTestSurface(*F.World, F.Floor + FVector(0, 40, 54), FVector(40, 29, 2));
	Platform->GetRootComponent()->SetMobility(EComponentMobility::Static);
	auto* Box = F.Crate(40, 76);
	F.Advance(12);
	const double Bottom = Box->GetStaticMeshComponent()->Bounds.GetBox().Min.Z;
	AddInfo(FString::Printf(TEXT("Shelf crate bottom %.1f, pad state %d"), Bottom, int32(F.Pad->GetPadState())));
	TestTrue(TEXT("Solid shelf blocks discharge inside trigger height"),
		FMath::IsNearlyEqual(Bottom, 56.0, 2.0) && Box->GetStaticMeshComponent()->IsSimulatingPhysics() &&
		!Box->FindComponentByClass<UMouseDeflectableFlight>() && F.Pad->GetPadState() == EMousePadState::Ready);
	Platform->Destroy();
	if (!TestTrue(TEXT("Same crate launches on the next unobstructed scan without re-entry"), F.TickUntil([&]
	{
		auto* Flight = Box->FindComponentByClass<UMouseDeflectableFlight>();
		return Flight && Flight->IsPhysicalFlightActive() && Flight->Velocity.Z > 450;
	}, 5))) { return false; }
	if (!F.TickUntil([&] { return F.Pad->GetPadState() == EMousePadState::Ready; })) { return false; }
	auto* GroundBox = F.Crate(0, 20);
	F.Advance(12);
	AddInfo(FString::Printf(TEXT("Ground crate %s"), *GroundBox->GetActorLocation().ToCompactString()));
	TestTrue(TEXT("Floor-level physical crate still fires"), GroundBox->GetActorLocation().Z > 90);
	if (!F.TickUntil([&] { return F.Pad->GetPadState() == EMousePadState::Ready; })) { return false; }
	auto* Rat = F.SpawnRat();
	PlaceBubbleTestRat(*Rat, F.Floor + FVector(0, 0, 72));
	if (!TestTrue(TEXT("Free low bubble"), Rat->TryWrapInBubble())) { return false; }
	auto* Shell = AMousePackedPropShell::FindForActor(*Rat);
	TestTrue(TEXT("Low floating original payload launches through the full height"), F.TickUntil([&]
	{
		return Rat->IsInImpactFlight() && Rat->GetVelocity().Z > 450 && IsValid(Shell) && Shell->GetPayload() == Rat;
	}, 5));
	AddInfo(FString::Printf(TEXT("Low bubble %s state %d"), *Rat->GetActorLocation().ToCompactString(), int32(F.Pad->GetPadState())));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPadWallTest, "MouseMouse.P3A7.ContinuousFlightAfterWall",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FPadWallTest::RunTest(const FString& Parameters)
{
	using namespace MousePadTests;
	for (bool bVolley : {false, true})
	{
		FCourt F;
		if (!F.Deploy(*this)) { return false; }
		AddBubbleTestSurface(*F.World, F.Floor + FVector(145, 0, 350), FVector(10, 400, 350))
			->GetRootComponent()->SetMobility(EComponentMobility::Static);
		auto* Rat = F.SpawnRat();
		auto* AI = F.World->SpawnActor<AMouseRatAIController>();
		AI->Possess(Rat);
		F.OnDeck(*Rat);
		if (bVolley && !Rat->TryWrapInBubble()) { return false; }
		if (!TestTrue(TEXT("Real wall impact during ascent"), F.TickUntil([&]
		{
			return Rat->GetHealth() < 100 && Rat->GetHealth() > 0 && Rat->GetVelocity().Z > 0;
		}, 25))) { return false; }
		const float AfterWall = Rat->GetHealth();
		AddInfo(FString::Printf(TEXT("Volley %d wall %s HP %.1f V=%s"), bVolley,
			*Rat->GetActorLocation().ToCompactString(), AfterWall, *Rat->GetVelocity().ToCompactString()));
		TestTrue(TEXT("Shell cleared but flight survives"), !Rat->IsBubbleWrapped() && Rat->IsInImpactFlight());
		F.Advance(19);
		if (bVolley)
		{
			// A receiver below the rising rat can only intercept on the way down.
			F.Definition = NewObject<URatDefinition>(F.World);
			F.Definition->RatId = TEXT("Rat.Volley");
			F.Definition->Volley.bEnabled = true;
			auto* Defender = F.SpawnRat();
			F.Player->SetActorLocation(F.Floor + FVector(-280, -540, 98));
			PlaceBubbleTestRat(*Defender, F.Floor + FVector(98, 46, 0));
			TestTrue(TEXT("Real descending capsule contact returns original rat"), F.TickUntil([&]
			{
				return Rat->GetLastFlightDefender() == Defender && Rat->GetVelocity().Y < -100;
			}, 60));
		}
		else
		{
			auto* Peer = F.SpawnPlayer();
			auto* PC = F.World->SpawnActor<APlayerController>();
			PC->Possess(Peer);
			Peer->SetActorLocation(F.Floor + FVector(0, -230, 98));
			auto* Fan = F.World->SpawnActor<AMouseRatBlowerActor>();
			if (!Peer->TryPickupActor(Fan)) { return false; }
			const FVector Eye = Peer->GetPawnViewLocation();
			const FRotator Aim = (Rat->GetActorLocation() - Eye).Rotation();
			PC->SetControlRotation(Aim);
			PC->SetViewTarget(F.World->SpawnActor<ACameraActor>(Eye, Aim));
			PC->PlayerCameraManager->UpdateCamera(.02f);
			const FVector Before = Rat->GetVelocity();
			Fan->PrimaryUseStarted();
			F.Advance(7);
			Fan->PrimaryUseCompleted();
			AddInfo(FString::Printf(TEXT("Peer wind %s -> %s"), *Before.ToCompactString(), *Rat->GetVelocity().ToCompactString()));
			TestTrue(TEXT("Bare rat accepts lateral and upward wind"), Rat->GetVelocity().Y > 150 && Rat->GetVelocity().Z > Before.Z);
		}
		AddInfo(FString::Printf(TEXT("Follow-up %s V=%s"), *Rat->GetActorLocation().ToCompactString(), *Rat->GetVelocity().ToCompactString()));
		TestTrue(TEXT("Continuation keeps original launcher and paused AI"), Rat->IsInImpactFlight() &&
			Rat->GetInstigator() == F.Player && AI->GetMoveStatus() == EPathFollowingStatus::Idle);
		bool bInterrupted = false;
		TestTrue(TEXT("Real landing and recovery"), F.TickUntil([&]
		{
			if (Rat->GetCharacterMovement()->IsFalling())
			{
				bInterrupted |= !Rat->IsInImpactFlight() || AI->GetMoveStatus() != EPathFollowingStatus::Idle ||
					AI->GetFoodBehaviorState() != ERatFoodBehaviorState::SeekingFood;
			}
			return Rat->GetCharacterMovement()->IsMovingOnGround() && !Rat->IsExternalMovementActive();
		}, 200));
		TestFalse(TEXT("No mid-flight AI recovery"), bInterrupted);
		TestTrue(TEXT("Landing clears flight, launcher and contact"),
			!Rat->IsInImpactFlight() && !Rat->GetInstigator() && !Rat->GetLastFlightDefender());
		TestEqual(TEXT("No second damage on landing"), Rat->GetHealth(), AfterWall);
		TestFalse(TEXT("No capture products"), bool(TActorIterator<AMouseCapturedRatActor>(F.World)) ||
			bool(TActorIterator<AMouseRatCardActor>(F.World)));
		if (!bVolley)
		{
			// A new launch after returning to the ground must have its own damage opportunity.
			TestTrue(TEXT("New flight can deal landing damage"), Rat->ApplyExternalLaunch(FVector(0, 0, 710), F.Player) &&
				F.TickUntil([&] { return Rat->GetHealth() < AfterWall && Rat->GetCharacterMovement()->IsMovingOnGround(); }));
			AddInfo(FString::Printf(TEXT("Separate launch landed with %.1f HP"), Rat->GetHealth()));
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPadReturnTest, "MouseMouse.P3A7.AirbornePadReentry",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FPadReturnTest::RunTest(const FString& Parameters)
{
	using namespace MousePadTests;
	FCourt F;
	if (!F.Deploy(*this)) { return false; }
	// Leave room for the capsule to fall back into the trigger above a recovered pad.
	AddBubbleTestSurface(*F.World, F.Floor + FVector(100, 0, 350), FVector(10, 400, 350))
		->GetRootComponent()->SetMobility(EComponentMobility::Static);
	auto* Rat = F.SpawnRat();
	F.OnDeck(*Rat);
	if (!TestTrue(TEXT("First launch hits wall"), F.TickUntil([&]
	{
		return Rat->GetHealth() < 100 && Rat->IsInImpactFlight();
	}, 25))) { return false; }
	const float HP = Rat->GetHealth();
	if (!TestTrue(TEXT("Descending over ready plate"), F.TickUntil([&]
	{
		return F.Pad->GetPadState() == EMousePadState::Ready && Rat->GetVelocity().Z < -100;
	}))) { return false; }
	if (!TestTrue(TEXT("Re-entry launches before landing"), F.TickUntil([&]
	{
		return F.Pad->GetPadState() == EMousePadState::Recovering && Rat->IsInImpactFlight() && Rat->GetVelocity().Z > 500;
	}, 40))) { return false; }
	F.Advance(6);
	AddInfo(FString::Printf(TEXT("Re-entry HP %.1f -> %.1f, V=%s"), HP, Rat->GetHealth(), *Rat->GetVelocity().ToCompactString()));
	TestTrue(TEXT("Second ascent against the wall"), Rat->GetVelocity().Z > 300 && FMath::Abs(Rat->GetVelocity().X) < 10);
	TestEqual(TEXT("Airborne re-entry cannot grant another hit"), Rat->GetHealth(), HP);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPadRatTest, "MouseMouse.P3A7.FlightPausesAIAndSurvives",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FPadRatTest::RunTest(const FString& Parameters)
{
	using namespace MousePadTests;
	for (int32 Kind = 0; Kind < 3; ++Kind)
	{
		FCourt F;
		if (!F.Deploy(*this)) { return false; }
		F.Definition->Volley.bEnabled = Kind == 1;
		F.Definition->ToolTheft.bEnabled = Kind == 2;
		auto* Rat = F.SpawnRat();
		auto* AI = F.World->SpawnActor<AMouseRatAIController>();
		AI->Possess(Rat);
		F.OnDeck(*Rat);
		if (!TestTrue(TEXT("Rat launched"), F.TickUntil([&] { return Rat->IsInImpactFlight(); }, 6))) { return false; }
		TestTrue(TEXT("Launch is not damage"), Rat->GetHealth() == 100 && Rat->GetInstigator() == F.Player);
		F.Advance(34);
		TestTrue(TEXT("Still suspended after ordinary wind recovery time"), Rat->IsExternalMovementActive() &&
			Rat->GetActorLocation().Z > 225 && AI->GetMoveStatus() == EPathFollowingStatus::Idle &&
			AI->GetFoodBehaviorState() == ERatFoodBehaviorState::SeekingFood);
		TestTrue(TEXT("Actual landing releases decision loop"), F.TickUntil([&]
		{
			return !Rat->IsExternalMovementActive() && Rat->GetCharacterMovement()->IsMovingOnGround() &&
				AI->GetFoodBehaviorState() != ERatFoodBehaviorState::SeekingFood;
		}, 132));
		AddInfo(FString::Printf(TEXT("Kind %d landed %s HP %.1f"), Kind, *Rat->GetActorLocation().ToCompactString(), Rat->GetHealth()));
		TestTrue(TEXT("Survives same-level fall with real damage"), Rat->GetHealth() > 0 && Rat->GetHealth() < 100);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPadWindTest, "MouseMouse.P3A7.BubbleAndBareWind",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FPadWindTest::RunTest(const FString& Parameters)
{
	using namespace MousePadTests;
	for (bool Wrapped : {false, true})
	{
		FCourt F;
		if (!F.Deploy(*this)) { return false; }
		auto* Rat = F.SpawnRat();
		F.OnDeck(*Rat);
		if (Wrapped && !Rat->TryWrapInBubble()) { return false; }
		auto* Shell = AMousePackedPropShell::FindForActor(*Rat);
		auto* Fan = F.World->SpawnActor<AMouseRatBlowerActor>();
		if (!F.Player->TryPickupActor(Fan)) { return false; }
		F.Player->SetActorLocation(F.Floor + FVector(250, -260, 98));
		F.Advance(25);
		if (!TestTrue(TEXT("Original payload is airborne"), Rat->GetActorLocation().Z > 195 && Rat->IsInImpactFlight() &&
			(!Wrapped || (Shell && Shell->GetPayload() == Rat)))) { return false; }
		const FVector Before = Rat->GetVelocity();
		const FVector Eye = F.Player->GetPawnViewLocation();
		const FRotator Aim = (Rat->GetActorLocation() - Eye).Rotation();
		F.PC->SetControlRotation(Aim);
		F.PC->SetViewTarget(F.World->SpawnActor<ACameraActor>(Eye, Aim));
		F.PC->PlayerCameraManager->UpdateCamera(.02f);
		TestTrue(TEXT("Test viewpoint aims at rat"), F.Player->GetBaseAimRotation().Vector().Equals(Aim.Vector(), .05));
		Fan->PrimaryUseStarted();
		F.Advance(7);
		Fan->PrimaryUseCompleted();
		AddInfo(FString::Printf(TEXT("Wrapped %d wind %s -> %s"), Wrapped, *Before.ToCompactString(), *Rat->GetVelocity().ToCompactString()));
		TestTrue(TEXT("Real wind changes lateral speed and adds lift"), Rat->GetVelocity().Y > 175 && Rat->GetVelocity().Z > Before.Z);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPadVolleyTest, "MouseMouse.P3A7.RealVolleyContacts",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FPadVolleyTest::RunTest(const FString& Parameters)
{
	using namespace MousePadTests;
	for (int32 Lane = 0; Lane < 4; ++Lane)
	{
		FCourt F;
		if (!F.Deploy(*this)) { return false; }
		AMouseRatCharacter* Rat = nullptr;
		AMouseCapturedRatActor* Body = nullptr;
		FCapturedRatBodyData Original;
		AActor* Payload = nullptr;
		if (Lane < 2)
		{
			Rat = F.SpawnRat();
			F.OnDeck(*Rat);
			if (Lane && !Rat->TryWrapInBubble()) { return false; }
			Payload = Rat;
		}
		else if (Lane == 2)
		{
			Payload = F.Crate();
		}
		else
		{
			if (!F.Capture(*this, FRatCaptureContext::WindImpact(ERatDefeatMethod::HighFall, 3), &Body) || !Body) { return false; }
			Original = Body->GetBodyData();
			Body->SetActorLocation(F.Floor + FVector(0, 0, 44), false, nullptr, ETeleportType::TeleportPhysics);
			Payload = Body;
		}
		F.Definition = NewObject<URatDefinition>(F.World);
		F.Definition->RatId = TEXT("Rat.Volley");
		F.Definition->Volley.bEnabled = true;
		auto* Defender = F.SpawnRat();
		// Put the defender on a ledge below the incoming arc.
		const FVector Stand = F.Floor + FVector(206, 0, Rat ? 140 : 93);
		AddBubbleTestSurface(*F.World, Stand - FVector(0, 0, 15), FVector(45, 70, 15));
		PlaceBubbleTestRat(*Defender, Stand);
		double Peak = 0;
		const bool Returned = F.TickUntil([&]
		{
			Peak = FMath::Max(Peak, Payload->GetActorLocation().Z);
			if (Rat) { return Rat->GetLastFlightDefender() == Defender && Rat->GetVelocity().X < -100; }
			auto* Flight = Payload->FindComponentByClass<UMouseDeflectableFlight>();
			return Flight && Flight->GetLastVolley().Defender == Defender && Flight->Velocity.X < -100;
		}, 52);
		AddInfo(FString::Printf(TEXT("Lane %d peak %.1f contact %s"), Lane, Peak, *Payload->GetActorLocation().ToCompactString()));
		TestTrue(TEXT("Actual swept collision returned original payload"), Returned && Payload->GetInstigator() == F.Player);
		if (Rat) { TestEqual(TEXT("Wrapping remains independent"), Rat->IsBubbleWrapped(), Lane == 1); }
		if (Body)
		{
			auto After = Body->GetBodyData();
			TestTrue(TEXT("Body identity and payout unchanged"), After.SourceCardInstanceId == Original.SourceCardInstanceId &&
				After.CaptureMethod == Original.CaptureMethod && After.DefeatMethod == Original.DefeatMethod &&
				After.GetRewardMultiplier() == Original.GetRewardMultiplier());
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPadDefeatTest, "MouseMouse.P3A7.ExpiredBubbleImpactPair",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FPadDefeatTest::RunTest(const FString& Parameters)
{
	using namespace MousePadTests;
	FCourt F;
	if (!F.Deploy(*this)) { return false; }
	auto* Rat = F.SpawnRat(true, 20.f);
	F.OnDeck(*Rat);
	FindFProperty<FFloatProperty>(Rat->GetClass(), TEXT("BubbleDuration"))->SetPropertyValue_InContainer(Rat, .35f);
	if (!Rat->TryWrapInBubble()) { return false; }
	F.Advance(25);
	if (!TestTrue(TEXT("Expiry keeps the flight and HP"), IsValid(Rat) && !Rat->IsBubbleWrapped() &&
		Rat->IsInImpactFlight() && Rat->GetHealth() == 20 && Rat->GetActorLocation().Z > 190)) { return false; }
	TestTrue(TEXT("Additional wind continues flight"), Rat->ApplyVolleyWind(FVector(20, 0, 480)));
	if (!TestTrue(TEXT("Reaches late descent below high-fall threshold"), F.TickUntil([&]
	{
		return Rat->GetVelocity().Z < -400 && Rat->GetActorLocation().Z < 300;
	}, 140))) { return false; }
	// Losing the earlier apex on this final pulse would reduce the payout to an ordinary fall.
	TestTrue(TEXT("Late pulse accepted"), Rat->ApplyVolleyWind(FVector(0, 15, 0)));
	if (!TestTrue(TEXT("Real high fall converts original rat"), F.TickUntil([&] { return !IsValid(Rat); }, 170))) { return false; }
	TActorIterator<AMouseCapturedRatActor> Body(F.World);
	TActorIterator<AMouseRatCardActor> Card(F.World);
	if (!Body || !Card) { AddError(TEXT("No impact pair")); return false; }
	const auto Data = Body->GetBodyData();
	TestEqual(TEXT("Pair shares GUID"), Data.SourceCardInstanceId, Card->GetCardInstance().InstanceId);
	TestEqual(TEXT("Pad attribution survives wind"), Data.CaptureMethod, FGameplayTag::RequestGameplayTag(TEXT("Capture.Method.LaunchPadImpact")));
	TestEqual(TEXT("High fall"), Data.DefeatMethod, ERatDefeatMethod::HighFall);
	TestEqual(TEXT("Existing reward"), Data.GetRewardMultiplier(), 3);
	auto* Product = *Body;
	auto* Visual = Body->FindComponentByClass<UMouseBubbleVisualComponent>();
	TestTrue(TEXT("Visual residue only"), Visual && Visual->IsVisible() && Body->CanBePickedUp() && !AMousePackedPropShell::FindForActor(**Body));
	++Body;
	++Card;
	TestFalse(TEXT("No duplicate pair"), bool(Body) || bool(Card));
	F.Advance(86);
	TestFalse(TEXT("Residue has expired"), Visual && Visual->IsVisible());

	const FVector Station(1200, 480, 0);
	auto* Press = F.World->SpawnActor<AMouseRatPressActor>(Station, FRotator::ZeroRotator);
	if (!Press || !IsValid(Product)) { return false; }
	Product->SetActorLocation(Station + FVector(0, 0, 48), false, nullptr, ETeleportType::TeleportPhysics);
	TestTrue(TEXT("Press processes the actual impact body"), F.TickUntil([&]
	{
		return Press->GetPressState().CompletedBatches == 1;
	}, 145));
	TestEqual(TEXT("High fall pays three chips"), F.GameState->GetTeamRatChips(), 3);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPadPurchaseTest, "MouseMouse.P3A7.LegacyTeamPurchaseAndSupply",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FPadPurchaseTest::RunTest(const FString& Parameters)
{
	using namespace MousePadTests;
	MouseTeamSaveTests::FScopedSlot Slot;
	const FString OldSlot = FPaths::ProjectDir() / TEXT("Source/MouseMouse/Tests/Fixtures/P3A4_Duo.sav");
	const FString Destination = UMouseTeamSaveGame::GetSlotPath(Slot.Name);
	IFileManager::Get().MakeDirectory(*FPaths::GetPath(Destination), true);
	if (!TestEqual(TEXT("Copy a genuine pre-pad team save to a new slot"),
		IFileManager::Get().Copy(*Destination, *OldSlot), uint32(COPY_OK))) { return false; }
	FString Error;
	auto* Legacy = UMouseTeamSaveGame::ReadFromSlot(Slot.Name, Error);
	if (!TestNotNull(TEXT("v1 loads"), Legacy)) { return false; }
	TestTrue(TEXT("Absent tag defaults to locked and original team survives"), !Legacy->bLaunchPadUnlocked &&
		Legacy->bBelchBlowerUnlocked && Legacy->TeamRatChips == 1 && Legacy->RatCards.Num() == 3);
	const auto PlaceStation = [](UWorld& World)
	{
		auto* Shop = World.SpawnActor<AMouseBlowerUpgradeStation>();
		Shop->Upgrade = EMouseTeamUpgrade::LaunchPad;
		Shop->SupplyClass = PadClass();
		Shop->SupplyPoint = World.SpawnActor<ATargetPoint>(FVector(300, -300, 35), FRotator::ZeroRotator);
	};
	for (int32 Balance : {1, 7})
	{
		if (Balance == 7)
		{
			Legacy->TeamRatChips = Balance;
			if (!Legacy->WriteToSlot(Slot.Name)) { return false; }
		}
		FFixture F;
		if (!F.Initialize(*this, true, 3, PlaceStation)) { return false; }
		auto* A = F.SpawnPlayer();
		auto* B = F.SpawnPlayer();
		F.World->SpawnActor<APlayerController>()->Possess(A);
		F.World->SpawnActor<APlayerController>()->Possess(B);
		auto* Shop = *TActorIterator<AMouseBlowerUpgradeStation>(F.World);
		TestFalse(TEXT("No free pad"), bool(TActorIterator<AMouseLaunchPad>(F.World)));
		Shop->Interact_Implementation(A);
		TestEqual(TEXT("Cannot buy during round"), Shop->GetLastResult(), EMouseBlowerPurchaseResult::Unavailable);
		if (!F.GameMode->FinishRound(true)) { return false; }
		if (Balance < 3)
		{
			Shop->Interact_Implementation(A);
			TestEqual(TEXT("Insufficient funds"), Shop->GetLastResult(), EMouseBlowerPurchaseResult::InsufficientChips);
			continue;
		}
#if PLATFORM_WINDOWS
		auto& Files = FPlatformFileManager::Get().GetPlatformFile();
		if (!Files.SetReadOnly(*Destination, true)) { return false; }
		Shop->Interact_Implementation(A);
		TestTrue(TEXT("Restore isolated save permissions"), Files.SetReadOnly(*Destination, false));
		TestTrue(TEXT("Failed write does not charge or unlock"), Shop->GetLastResult() == EMouseBlowerPurchaseResult::SaveFailed &&
			F.GameState->GetTeamRatChips() == Balance && !F.GameState->HasLaunchPadUnlock());
#endif
		Shop->Interact_Implementation(A);
		Shop->Interact_Implementation(B);
		TestTrue(TEXT("Same-frame purchase commits once and only for next round"), F.GameState->HasLaunchPadUnlock() &&
			!F.GameState->IsLaunchPadAvailable() && F.GameState->GetTeamRatChips() == Balance - 3 &&
			!TActorIterator<AMouseLaunchPad>(F.World));
	}
	FFixture Next;
	if (!Next.Initialize(*this, true, 3, PlaceStation)) { return false; }
	TestTrue(TEXT("Both licenses, original cards and correct balance restored"), Next.GameState->IsLaunchPadAvailable() &&
		Next.GameState->IsBelchBlowerAvailable() && Next.GameState->GetTeamRatChips() == 4 &&
		Next.GameState->GetTeamRatCardInventory().Num() == 3 &&
		Next.GameState->GetTeamRatCardInventory()[0].InstanceId == Legacy->RatCards[0].InstanceId);
	TActorIterator<AMouseLaunchPad> Pads(Next.World);
	if (!Pads) { AddError(TEXT("No shared pad")); return false; }
	auto* Shared = *Pads;
	TestTrue(TEXT("Actual pad at supply point"), Shared->GetActorLocation().Equals(FVector(300, -300, 35), 1));
	for (int i = 0; i < 3; ++i)
	{
		auto* PC = Next.World->SpawnActor<APlayerController>();
		PC->Possess(Next.SpawnPlayer());
		// PostLogin reads Player->CurrentNetSpeed even in a viewport-less test world.
		PC->Player = NewObject<ULocalPlayer>(GEngine);
		Next.GameMode->PostLogin(PC);
		PC->Player = nullptr;
		Next.TestWorld.TickTestWorld(.02f);
	}
	TActorIterator<AMouseLaunchPad> AfterLogin(Next.World);
	TestTrue(TEXT("Late login retains only original tool"), AfterLogin && *AfterLogin == Shared);
	if (AfterLogin) { ++AfterLogin; }
	TestFalse(TEXT("No extra copies"), bool(AfterLogin));
	return true;
}

#endif
