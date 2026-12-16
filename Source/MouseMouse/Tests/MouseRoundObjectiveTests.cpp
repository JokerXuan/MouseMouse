// Server-rule regressions. These run in a temporary game world, not a network PIE session.

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Tests/AutomationCommon.h"
#include "Camera/PlayerCameraManager.h"
#include "Camera/CameraActor.h"
#include "Capture/MouseDeployableCaptureTool.h"
#include "Capture/RatCaptureAreaComponent.h"
#include "Core/MouseBlowerUpgradeStation.h"
#include "Core/MouseMouseGameState.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "HAL/PlatformFileManager.h"
#include "Items/RatBody/MouseCapturedRatActor.h"
#include "Items/RatCard/MouseRatCardActor.h"
#include "Items/Tools/MouseBubbleGun.h"
#include "Items/Tools/MouseBubbleProjectile.h"
#include "Items/Tools/MouseBubbleVisualComponent.h"
#include "Items/Tools/MouseDeflectableFlight.h"
#include "Items/Tools/MousePackedPropShell.h"
#include "Items/Tools/MouseRatBlowerActor.h"
#include "Kismet/GameplayStatics.h"
#include "MouseMouseCharacter.h"
#include "MouseMouseGameMode.h"
#include "Persistence/MouseTeamSaveGame.h"
#include "Processing/MouseRatPressActor.h"
#include "Processing/RatProcessingRules.h"
#include "Rat/MouseRatCharacter.h"
#include "Rat/RatDefinition.h"
#include "UObject/UnrealType.h"

namespace MouseRoundObjectiveTests
{
struct FFixture
{
	FTestWorldWrapper TestWorld;
	UWorld* World = nullptr;
	AMouseMouseGameMode* GameMode = nullptr;
	AMouseMouseGameState* GameState = nullptr;
	UClass* PlayerClass = nullptr;
	UClass* CardClass = nullptr;
	URatDefinition* Definition = nullptr;
	int32 SpawnIndex = 0;

	bool Initialize(FAutomationTestBase& Test, bool bAutoStart = true, int32 RequiredCount = 3)
	{
		if (!TestWorld.CreateTestWorld(EWorldType::Game))
		{
			TestWorld.ForwardErrorMessages(&Test);
			return false;
		}
		World = TestWorld.GetTestWorld();
		World->SetGameMode(FURL());
		GameMode = World->GetAuthGameMode<AMouseMouseGameMode>();
		if (!Test.TestNotNull(TEXT("Configured GameMode derives from MouseMouseGameMode"), GameMode))
		{
			return false;
		}
		// Configure the same defaults that a GameMode Blueprint exposes; no private
		// provenance, objective setter, or test-only gameplay backdoor is introduced.
		FindFProperty<FBoolProperty>(GameMode->GetClass(), TEXT("bAutoStartRound"))
			->SetPropertyValue_InContainer(GameMode, bAutoStart);
		FindFProperty<FIntProperty>(GameMode->GetClass(), TEXT("RequiredRatCards"))
			->SetPropertyValue_InContainer(GameMode, RequiredCount);
		if (!TestWorld.BeginPlayInTestWorld())
		{
			TestWorld.ForwardErrorMessages(&Test);
			return false;
		}
		GameState = World->GetGameState<AMouseMouseGameState>();
		PlayerClass = LoadClass<AMouseMouseCharacter>(nullptr,
			TEXT("/Game/FirstPerson/Blueprints/BP_FirstPersonCharacter.BP_FirstPersonCharacter_C"));
		CardClass = LoadClass<AMouseRatCardActor>(nullptr,
			TEXT("/Game/MouseGame/Blueprints/BP_TestCard.BP_TestCard_C"));
		Definition = NewObject<URatDefinition>(World);
		Definition->RatId = TEXT("Rat_Test");
		return Test.TestNotNull(TEXT("GameState"), GameState) &&
			Test.TestNotNull(TEXT("Player Blueprint"), PlayerClass) &&
			Test.TestNotNull(TEXT("Existing test card Blueprint"), CardClass);
	}

	FVector NextLocation() { return FVector(++SpawnIndex * 500.0f, 0.0f, 200.0f); }

	AMouseMouseCharacter* SpawnPlayer()
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		return World->SpawnActor<AMouseMouseCharacter>(PlayerClass, NextLocation(), FRotator::ZeroRotator, Params);
	}

	AMouseRatCharacter* SpawnRat(bool bValidDefinition = true, float InitialHealth = 100.0f)
	{
		const FTransform Transform(FRotator::ZeroRotator, NextLocation());
		AMouseRatCharacter* Rat = World->SpawnActorDeferred<AMouseRatCharacter>(
			AMouseRatCharacter::StaticClass(), Transform, nullptr, nullptr,
			ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		if (Rat)
		{
			Rat->AutoPossessAI = EAutoPossessAI::Disabled;
			FindFProperty<FObjectProperty>(Rat->GetClass(), TEXT("RatDefinition"))
				->SetObjectPropertyValue_InContainer(Rat, bValidDefinition ? Definition : nullptr);
			FindFProperty<FClassProperty>(Rat->GetClass(), TEXT("RatCardClass"))
				->SetObjectPropertyValue_InContainer(Rat, CardClass);
			FindFProperty<FClassProperty>(Rat->GetClass(), TEXT("CapturedRatClass"))
				->SetObjectPropertyValue_InContainer(Rat, AMouseCapturedRatActor::StaticClass());
			FindFProperty<FFloatProperty>(Rat->GetClass(), TEXT("MaxHealth"))
				->SetPropertyValue_InContainer(Rat, InitialHealth);
			Rat->FinishSpawning(Transform);
		}
		return Rat;
	}

	AMouseRatCardActor* Capture(FAutomationTestBase& Test, const FRatCaptureContext& Context = FRatCaptureContext(),
		AMouseCapturedRatActor** OutBody = nullptr)
	{
		AMouseRatCharacter* Rat = SpawnRat(true, 10.0f);
		if (!Test.TestNotNull(TEXT("Spawned rat"), Rat)) { return nullptr; }
		AMouseRatCardActor* Card = nullptr;
		const FDelegateHandle Handle = World->AddOnActorSpawnedHandler(
			FOnActorSpawned::FDelegate::CreateLambda([&Card, OutBody](AActor* Actor)
			{
				if (AMouseRatCardActor* SpawnedCard = Cast<AMouseRatCardActor>(Actor))
				{
					Card = SpawnedCard;
				}
				else if (OutBody)
				{
					*OutBody = Cast<AMouseCapturedRatActor>(Actor);
				}
			}));
		Test.TestTrue(TEXT("Normal rat conversion succeeds"), Rat->TryCapture(Context));
		World->RemoveOnActorSpawnedHandler(Handle);
		Test.TestFalse(TEXT("Same rat cannot convert twice"), Rat->TryCapture());
		Test.TestNotNull(TEXT("Conversion spawned card"), Card);
		return Card;
	}

	bool TickUntil(TFunctionRef<bool()> Condition, int32 MaxFrames = 100)
	{
		for (int32 Frame = 0; Frame < MaxFrames && !Condition(); ++Frame)
		{
			TestWorld.TickTestWorld(0.02f);
		}
		return Condition();
	}
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMouseObjectiveSharedCollectionTest,
	"MouseMouse.P1.SharedCollectionAndVictory",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMouseObjectiveSharedCollectionTest::RunTest(const FString& Parameters)
{
	using namespace MouseRoundObjectiveTests;
	// Both player contribution orders, in independent worlds. This tests server
	// ownership rules; actual Host/Client RPC transport is a separate PIE check.
	for (int32 Order = 0; Order < 2; ++Order)
	{
		FFixture F;
		if (!F.Initialize(*this)) { return false; }
		TestEqual(TEXT("Auto-started round"), F.GameState->GetRoundState().Phase, ERoundPhase::InProgress);
		TestEqual(TEXT("Initial required cards"), F.GameState->GetRequiredRatCardCount(), 3);
		TestEqual(TEXT("Initially zero collected"), F.GameState->GetCollectedRatCardCount(), 0);
		AMouseMouseCharacter* A = F.SpawnPlayer();
		AMouseMouseCharacter* B = F.SpawnPlayer();
		if (!TestNotNull(TEXT("Player A"), A) || !TestNotNull(TEXT("Player B"), B)) { return false; }
		// Create an extra legitimate card before victory, then pick it up afterward.
		AMouseRatCardActor* Extra = F.Capture(*this);
		for (int32 Index = 0; Index < 3; ++Index)
		{
			AMouseRatCardActor* Card = F.Capture(*this);
			AMouseMouseCharacter* Player = ((Index < 2) == (Order == 0)) ? A : B;
			if (!TestNotNull(TEXT("Card"), Card)) { return false; }
			TestEqual(TEXT("Capture alone does not count"), F.GameState->GetCollectedRatCardCount(), Index);
			TestTrue(TEXT("Authoritative pickup"), Player->TryPickupActor(Card));
			TestEqual(TEXT("Shared objective increment"), F.GameState->GetCollectedRatCardCount(), Index + 1);
			TestTrue(TEXT("Release card"), Player->ReleaseHeldPickup(Card));
		}
		TestTrue(TEXT("Third card automatically wins"), F.GameState->IsRoundSucceeded());
		TestFalse(TEXT("No repeated settlement"), F.GameMode->FinishRound(true));
		TestFalse(TEXT("Cannot replace final result"), F.GameMode->FinishRound(false));
		TestFalse(TEXT("No next round"), F.GameMode->StartRound());
		TestTrue(TEXT("Post-result pickup still works"), A->TryPickupActor(Extra));
		TestEqual(TEXT("Post-result progress frozen"), F.GameState->GetCollectedRatCardCount(), 3);
		TestEqual(TEXT("Same species remains one codex entry"), F.GameState->TeamRatCodex.Num(), 1);
		if (F.GameState->TeamRatCodex.Num() == 1)
		{
			TestEqual(TEXT("Codex still records fourth distinct card"), F.GameState->TeamRatCodex[0].CapturedCount, 4);
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMouseObjectiveDedupTest,
	"MouseMouse.P1.PreplacedCardsAndRepeatedPickup",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMouseObjectiveDedupTest::RunTest(const FString& Parameters)
{
	using namespace MouseRoundObjectiveTests;
	FFixture F;
	if (!F.Initialize(*this)) { return false; }
	AMouseMouseCharacter* A = F.SpawnPlayer();
	AMouseMouseCharacter* B = F.SpawnPlayer();
	if (!TestNotNull(TEXT("Player A"), A) || !TestNotNull(TEXT("Player B"), B)) { return false; }
	// An ordinary spawn has exactly the same invalid provenance as a placed card.
	AMouseRatCardActor* TestCard = F.World->SpawnActor<AMouseRatCardActor>(F.CardClass);
	if (!TestNotNull(TEXT("Unstamped test card"), TestCard)) { return false; }
	TestCard->SetRatDefinition(F.Definition);
	TestTrue(TEXT("Test card can be picked up"), A->TryPickupActor(TestCard));
	TestEqual(TEXT("Test card excluded from objective"), F.GameState->GetCollectedRatCardCount(), 0);
	TestEqual(TEXT("Test card excluded from team inventory"), F.GameState->GetTeamRatCardInventory().Num(), 0);
	A->ReleaseHeldPickup(TestCard);
	AMouseRatCardActor* Card = F.Capture(*this);
	if (!TestNotNull(TEXT("Captured card"), Card)) { return false; }
	for (int32 Index = 0; Index < 10; ++Index)
	{
		AMouseMouseCharacter* Player = Index % 2 == 0 ? A : B;
		AMouseMouseCharacter* Other = Player == A ? B : A;
		TestTrue(TEXT("Pickup or handoff"), Player->TryPickupActor(Card));
		TestFalse(TEXT("Second player cannot take held card"), Other->TryPickupActor(Card));
		TestEqual(TEXT("Ten pickups count once"), F.GameState->GetCollectedRatCardCount(), 1);
		Player->ReleaseHeldPickup(Card);
	}
	if (TestEqual(TEXT("Codex entry count"), F.GameState->TeamRatCodex.Num(), 1))
	{
		TestEqual(TEXT("Codex counts distinct test and captured cards once each"),
			F.GameState->TeamRatCodex[0].CapturedCount, 2);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMouseObjectiveCaptureValidationTest,
	"MouseMouse.P1.CaptureValidationAndRoundGates",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMouseObjectiveCaptureValidationTest::RunTest(const FString& Parameters)
{
	using namespace MouseRoundObjectiveTests;
	FFixture F;
	if (!F.Initialize(*this, false, 0)) { return false; }
	TestEqual(TEXT("Waiting before explicit start"), F.GameState->GetRoundState().Phase, ERoundPhase::Waiting);
	TestFalse(TEXT("Waiting cannot finish"), F.GameMode->FinishRound(true));
	AMouseRatCharacter* Rat = F.SpawnRat(true, 10.0f);
	if (!TestNotNull(TEXT("Waiting rat"), Rat)) { return false; }
	TestFalse(TEXT("Cannot capture before round"), Rat->TryCapture());
	TestTrue(TEXT("Start from Waiting"), F.GameMode->StartRound());
	TestEqual(TEXT("Invalid target clamped to one"), F.GameState->GetRequiredRatCardCount(), 1);
	TestEqual(TEXT("Round and objective identities match"),
		F.GameState->GetCollectionProgress().RoundId, F.GameState->GetRoundState().RoundId);
	TestFalse(TEXT("Repeated start rejected"), F.GameMode->StartRound());
	AMouseRatCharacter* InvalidRat = F.SpawnRat(false, 10.0f);
	if (!TestNotNull(TEXT("Invalid-definition rat"), InvalidRat)) { return false; }
	TestFalse(TEXT("Invalid definition rejected"), InvalidRat->TryCapture());
	TestTrue(TEXT("Rejected capture keeps rat alive"), IsValid(InvalidRat));
	TestFalse(TEXT("Rejected capture does not destroy rat"), InvalidRat->IsActorBeingDestroyed());
	TestEqual(TEXT("Rejected capture keeps zero progress"), F.GameState->GetCollectedRatCardCount(), 0);
	TestTrue(TEXT("Existing explicit failure API remains legal"), F.GameMode->FinishRound(false));
	TestFalse(TEXT("No capture after result"), Rat->TryCapture());
	TestFalse(TEXT("Failure also terminal"), F.GameMode->FinishRound(true));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMouseTeamInventoryAssetIdentityTest,
	"MouseMouse.P2B.WildCaptureAssetIdentity",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMouseTeamInventoryAssetIdentityTest::RunTest(const FString& Parameters)
{
	MouseRoundObjectiveTests::FFixture F;
	if (!F.Initialize(*this)) { return false; }
	F.Definition = LoadObject<URatDefinition>(nullptr,
		TEXT("/Game/MouseGame/Data/Rats/DA_Rat_Normal.DA_Rat_Normal"));
	if (!TestNotNull(TEXT("Normal rat definition asset"), F.Definition)) { return false; }
	TestEqual(TEXT("Normal rat species key"), F.Definition->RatId, FName(TEXT("Rat.Normal")));

	const AMouseRatCardActor* Card = F.Capture(*this);
	if (!TestNotNull(TEXT("Card created from normal rat asset"), Card)) { return false; }
	const FRatCardInstance Instance = Card->GetCardInstance();
	TestTrue(TEXT("Card has an identity immediately after capture"), Instance.HasValidIdentity());
	TestEqual(TEXT("Card uses the asset's species key"), Instance.RatId, F.Definition->RatId);
	TestEqual(TEXT("Wild source"), Instance.SourceType, ERatCardSourceType::WildCapture);
	TestFalse(TEXT("Wild card has no parent A"), Instance.ParentAId.IsValid());
	TestFalse(TEXT("Wild card has no parent B"), Instance.ParentBId.IsValid());
	TestEqual(TEXT("Wild generation"), Instance.Generation, 0);
	TestEqual(TEXT("Uncollected capture is not in inventory"), F.GameState->GetTeamRatCardInventory().Num(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMouseTeamInventoryEmptySpeciesTest,
	"MouseMouse.P2B.EmptyRatId",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMouseTeamInventoryEmptySpeciesTest::RunTest(const FString& Parameters)
{
	MouseRoundObjectiveTests::FFixture F;
	if (!F.Initialize(*this)) { return false; }
	F.Definition->RatId = NAME_None;
	AMouseRatCharacter* Rat = F.SpawnRat(true, 10.0f);
	if (!TestNotNull(TEXT("Rat with missing species key"), Rat)) { return false; }

	int32 SpawnedCards = 0;
	const FDelegateHandle Handle = F.World->AddOnActorSpawnedHandler(
		FOnActorSpawned::FDelegate::CreateLambda([&SpawnedCards](AActor* Actor)
		{
			SpawnedCards += Actor->IsA<AMouseRatCardActor>() ? 1 : 0;
		}));
	TestFalse(TEXT("Capture rejects empty species key"), Rat->TryCapture());
	F.World->RemoveOnActorSpawnedHandler(Handle);
	TestTrue(TEXT("Rejected capture keeps rat alive"), IsValid(Rat));
	TestEqual(TEXT("Rejected capture produces no card"), SpawnedCards, 0);
	TestEqual(TEXT("Inventory remains empty"), F.GameState->GetTeamRatCardInventory().Num(), 0);
	TestEqual(TEXT("Progress remains zero"), F.GameState->GetCollectedRatCardCount(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMouseTeamInventoryDedupTest,
	"MouseMouse.P2B.TeamInventoryDedupAndHandoff",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMouseTeamInventoryDedupTest::RunTest(const FString& Parameters)
{
	MouseRoundObjectiveTests::FFixture F;
	if (!F.Initialize(*this, true, 2)) { return false; }
	AMouseMouseCharacter* A = F.SpawnPlayer();
	AMouseMouseCharacter* B = F.SpawnPlayer();
	AMouseRatCardActor* First = F.Capture(*this);
	AMouseRatCardActor* Second = F.Capture(*this);
	AMouseRatCardActor* Duplicate = F.Capture(*this);
	AMouseRatCardActor* Extra = F.Capture(*this);
	if (!A || !B || !First || !Second || !Duplicate || !Extra) { return false; }

	const FRatCardInstance FirstInstance = First->GetCardInstance();
	const FRatCardInstance SecondInstance = Second->GetCardInstance();
	TestEqual(TEXT("Cards share the species key"), FirstInstance.RatId, SecondInstance.RatId);
	TestTrue(TEXT("Same-species cards have distinct IDs"), FirstInstance.InstanceId != SecondInstance.InstanceId);

	TestTrue(TEXT("Player A picks up first card"), A->TryPickupActor(First));
	TestTrue(TEXT("Player A releases first card"), A->ReleaseHeldPickup(First));
	TestTrue(TEXT("Player B picks up the same card"), B->TryPickupActor(First));
	TestEqual(TEXT("Handoff retains original identity"), First->GetCardInstance().InstanceId, FirstInstance.InstanceId);
	TestEqual(TEXT("Handoff retains original seed"), First->GetCardInstance().VariationSeed, FirstInstance.VariationSeed);
	TestTrue(TEXT("Player B releases first card"), B->ReleaseHeldPickup(First));

	// Simulate a duplicate record on a different, otherwise eligible actor.
	FStructProperty* InstanceProperty = FindFProperty<FStructProperty>(AMouseRatCardActor::StaticClass(), TEXT("CardInstance"));
	if (!TestNotNull(TEXT("Reflected instance field"), InstanceProperty)) { return false; }
	InstanceProperty->ContainerPtrToValuePtr<FRatCardInstance>(Duplicate)->InstanceId = FirstInstance.InstanceId;
	TestTrue(TEXT("Duplicate still supports physical pickup"), A->TryPickupActor(Duplicate));
	TestTrue(TEXT("Duplicate still supports physical release"), A->ReleaseHeldPickup(Duplicate));
	const TArray<FRatCardInstance>& Inventory = F.GameState->GetTeamRatCardInventory();
	if (TestEqual(TEXT("Handoff and duplicate keep one inventory record"), Inventory.Num(), 1))
	{
		TestEqual(TEXT("Registered ID matches the first card"), Inventory[0].InstanceId, FirstInstance.InstanceId);
		TestEqual(TEXT("Registered seed matches the first card"), Inventory[0].VariationSeed, FirstInstance.VariationSeed);
	}
	TestEqual(TEXT("Duplicates do not advance the objective"), F.GameState->GetCollectedRatCardCount(), 1);

	TestTrue(TEXT("Player B collects a distinct same-species card"), B->TryPickupActor(Second));
	TestTrue(TEXT("Two distinct records complete the objective"), F.GameState->IsRoundSucceeded());
	if (TestEqual(TEXT("Both same-species instances are kept"), Inventory.Num(), 2))
	{
		TestEqual(TEXT("Second record has second card's ID"), Inventory[1].InstanceId, SecondInstance.InstanceId);
	}

	TestTrue(TEXT("Player A collects an earlier capture after victory"), A->TryPickupActor(Extra));
	TestEqual(TEXT("Post-victory card enters inventory"), Inventory.Num(), 3);
	TestEqual(TEXT("Post-victory objective stays frozen"), F.GameState->GetCollectedRatCardCount(), 2);
	if (TestEqual(TEXT("Codex keeps one species entry"), F.GameState->TeamRatCodex.Num(), 1))
	{
		TestEqual(TEXT("Distinct pickups still count in codex"), F.GameState->TeamRatCodex[0].CapturedCount, 3);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMouseCapturePairTest,
	"MouseMouse.P2C.CapturePairAndRollback",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMouseCapturePairTest::RunTest(const FString& Parameters)
{
	MouseRoundObjectiveTests::FFixture F;
	if (!F.Initialize(*this)) { return false; }
	AMouseMouseCharacter* Player = F.SpawnPlayer();
	AMouseRatCharacter* Rat = F.SpawnRat(true, 10.0f);
	if (!Player || !Rat) { return false; }

	AMouseRatCardActor* PendingCard = nullptr;
	AMouseCapturedRatActor* PendingBody = nullptr;
	int32 PendingProducts = 0;
	bool bDestroyBodyDuringFinish = false;
	const FDelegateHandle Handle = F.World->AddOnActorSpawnedHandler(FOnActorSpawned::FDelegate::CreateLambda(
		[&](AActor* Actor)
		{
			if (auto* Card = Cast<AMouseRatCardActor>(Actor)) { PendingCard = Card; }
			else if (auto* Body = Cast<AMouseCapturedRatActor>(Actor)) { PendingBody = Body; }
			else { return; }
			++PendingProducts;
			TestFalse(TEXT("Product rejects early pickup during FinishSpawning"), Player->TryPickupActor(Actor));
			if (bDestroyBodyDuringFinish && Actor == PendingBody)
			{
				Actor->Destroy();
			}
		}));
	F.Definition->DefaultBodyMassKg = 0.0f;
	TestFalse(TEXT("Invalid body preparation aborts the pair"), Rat->TryCapture());
	TestEqual(TEXT("Rejected pair never finishes spawning"), PendingProducts, 0);
	TestFalse(TEXT("Abort leaves no card in the world"), static_cast<bool>(TActorIterator<AMouseRatCardActor>(F.World)));
	TestFalse(TEXT("Abort leaves no body in the world"), static_cast<bool>(TActorIterator<AMouseCapturedRatActor>(F.World)));
	TestTrue(TEXT("Abort preserves original rat"), IsValid(Rat));
	TestEqual(TEXT("Abort keeps inventory empty"), F.GameState->GetTeamRatCardInventory().Num(), 0);

	F.Definition->DefaultBodyMassKg = 0.75f;
	FRatCaptureContext Trap;
	Trap.LifeState = ERatCapturedLifeState::Dead;
	Trap.CaptureMethod = FGameplayTag::RequestGameplayTag(TEXT("Capture.Method.Trap"));
	bDestroyBodyDuringFinish = true;
	TestFalse(TEXT("A body destroyed in a spawn callback aborts the pair"), Rat->TryCapture(Trap));
	TestEqual(TEXT("Both products reached the finish callback"), PendingProducts, 2);
	TestFalse(TEXT("Failed finish removes the card"), IsValid(PendingCard));
	TestFalse(TEXT("Failed finish removes the body"), IsValid(PendingBody));
	TestTrue(TEXT("Failed finish preserves the original rat"), IsValid(Rat));

	bDestroyBodyDuringFinish = false;
	PendingProducts = 0;
	TestTrue(TEXT("Same rat can retry with valid data"), Rat->TryCapture(Trap));
	F.World->RemoveOnActorSpawnedHandler(Handle);
	TestEqual(TEXT("Both products finished spawning"), PendingProducts, 2);
	if (!TestNotNull(TEXT("Committed card"), PendingCard) || !TestNotNull(TEXT("Committed body"), PendingBody))
	{
		return false;
	}
	const FRatCardInstance CardData = PendingCard->GetCardInstance();
	const FCapturedRatBodyData BodyData = PendingBody->GetBodyData();
	TestTrue(TEXT("Original rat removed after pair commits"), !IsValid(Rat));
	TestTrue(TEXT("Both captures create valid data"), CardData.HasValidIdentity() && BodyData.IsValid());
	TestEqual(TEXT("Body shares card GUID"), BodyData.SourceCardInstanceId, CardData.InstanceId);
	TestEqual(TEXT("Body shares species"), BodyData.RatId, CardData.RatId);
	TestEqual(TEXT("Body shares seed"), BodyData.VariationSeed, CardData.VariationSeed);
	TestEqual(TEXT("Trap method preserved"), BodyData.CaptureMethod, Trap.CaptureMethod);
	TestEqual(TEXT("Default gameplay mass copied"), BodyData.BodyMassKg, 0.75f);
	TestEqual(TEXT("Dead life state preserved"), PendingBody->GetLifeState(), ERatCapturedLifeState::Dead);
	TestTrue(TEXT("Committed body can be held"), Player->TryPickupActor(PendingBody));
	TestEqual(TEXT("Body pickup does not add an inventory record"), F.GameState->GetTeamRatCardInventory().Num(), 0);
	TestEqual(TEXT("Body pickup does not add a codex entry"), F.GameState->TeamRatCodex.Num(), 0);
	TestEqual(TEXT("Body pickup keeps objective zero"), F.GameState->GetCollectedRatCardCount(), 0);
	return true;
}

namespace MouseRoundObjectiveTests
{
AActor* AddBubbleTestSurface(UWorld& World, const FVector& Center, const FVector& Extent)
{
	AActor* Surface = World.SpawnActor<AActor>();
	UBoxComponent* Collision = NewObject<UBoxComponent>(Surface);
	Surface->SetRootComponent(Collision);
	Surface->AddInstanceComponent(Collision);
	Collision->SetBoxExtent(Extent);
	Collision->SetRelativeLocation(Center);
	Collision->SetCollisionProfileName(TEXT("BlockAll"));
	Collision->RegisterComponent();
	return Surface;
}

void PlaceBubbleTestRat(AMouseRatCharacter& Rat, const FVector& FloorLocation)
{
	UCharacterMovementComponent* Movement = Rat.GetCharacterMovement();
	Rat.SetActorLocation(FloorLocation + FVector(0, 0, Rat.GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 2.0));
	Movement->bRunPhysicsWithNoController = true;
	Movement->SetMovementMode(MOVE_Falling);
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMouseBubbleLiveCatchTest, "MouseMouse.P3A5.ProjectileAndLiveCatch",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMouseBubbleLiveCatchTest::RunTest(const FString& Parameters)
{
	using namespace MouseRoundObjectiveTests;
	FFixture F;
	if (!F.Initialize(*this)) { return false; }
	AddBubbleTestSurface(*F.World, FVector(0, 0, -20), FVector(2000, 2000, 20));
	AMouseMouseCharacter* PlayerPawn = F.SpawnPlayer();
	AMouseRatCharacter* Rat = F.SpawnRat();
	APlayerController* Controller = F.World->SpawnActor<APlayerController>();
	AMouseBubbleGun* Gun = F.World->SpawnActor<AMouseBubbleGun>(FVector(-110, -25, 30), FRotator::ZeroRotator);
	if (!PlayerPawn || !Rat || !Controller || !Gun) { return false; }
	PlayerPawn->SetActorLocation(FVector(-246, -106, 98));
	Controller->Possess(PlayerPawn);
	PlaceBubbleTestRat(*Rat, FVector(0, 0, 0));
	if (!TestTrue(TEXT("Player holds the bubble gun"), PlayerPawn->TryPickupActor(Gun))) { return false; }
	TestTrue(TEXT("Rat reached the floor"), F.TickUntil([&] { return Rat->GetCharacterMovement()->IsMovingOnGround(); }));
	const FVector ShotDirection = (Rat->GetActorLocation() - PlayerPawn->GetPawnViewLocation()).GetSafeNormal();
	Controller->SetControlRotation(ShotDirection.Rotation());
	AActor* MuzzleBlocker = AddBubbleTestSurface(*F.World, PlayerPawn->GetPawnViewLocation() + ShotDirection * 34.0,
		FVector(6, 10, 13));
	Gun->PrimaryUseStarted();
	TestFalse(TEXT("Blocked muzzle does not spawn a shot"), static_cast<bool>(TActorIterator<AMouseBubbleProjectile>(F.World)));
	MuzzleBlocker->Destroy();
	Gun->PrimaryUseStarted();
	Gun->PrimaryUseStarted();
	int32 FlyingShots = 0;
	for (TActorIterator<AMouseBubbleProjectile> Shot(F.World); Shot; ++Shot) { ++FlyingShots; }
	TestEqual(TEXT("Two starts in one frame launch one projectile"), FlyingShots, 1);
	if (!TestTrue(TEXT("An angled projectile actually hits and wraps the rat"),
		F.TickUntil([&] { return Rat->IsBubbleWrapped(); }))) { return false; }
	TestEqual(TEXT("A hit leaves the rat alive at full HP"), Rat->GetHealth(), 100.0f);
	TestFalse(TEXT("A wrapped rat cannot stack another wrap"), Rat->TryWrapInBubble());
	PlayerPawn->ReleaseHeldPickup(Gun);
	Gun->SetActorLocation(FVector(-450, 400, 65), false, nullptr, ETeleportType::TeleportPhysics);
	Rat->Interact_Implementation(PlayerPawn);
	AMousePackedPropShell* Shell = Cast<AMousePackedPropShell>(PlayerPawn->GetHeldActor());
	if (!TestTrue(TEXT("In-range E carries the existing full-health rat"), Shell && Shell->GetPayload() == Rat)) { return false; }
	Shell->PrimaryUseStarted();
	TestTrue(TEXT("Primary use rejects a full-health rat without uncoupling it"), IsValid(Rat) && Shell->GetHolder() == PlayerPawn);
	PlayerPawn->ReleaseHeldPickup(Shell);
	FindFProperty<FFloatProperty>(Rat->GetClass(), TEXT("Health"))->SetPropertyValue_InContainer(Rat, 10.0f);
	const FVector NearPosition = PlayerPawn->GetActorLocation();
	PlayerPawn->SetActorLocation(NearPosition - ShotDirection * 500.0);
	Rat->Interact_Implementation(PlayerPawn);
	TestTrue(TEXT("Out of reach E leaves rat loose"), IsValid(Rat) && Rat->IsBubbleWrapped() && !PlayerPawn->GetHeldActor());
	PlayerPawn->SetActorLocation(NearPosition);
	AActor* SightBlocker = AddBubbleTestSurface(*F.World, FMath::Lerp(PlayerPawn->GetPawnViewLocation(),
		Rat->GetActorLocation(), 0.5), FVector(9, 15, 23));
	Rat->Interact_Implementation(PlayerPawn);
	TestTrue(TEXT("Obstructed E leaves rat loose"), IsValid(Rat) && Rat->IsBubbleWrapped() && !PlayerPawn->GetHeldActor());
	SightBlocker->Destroy();
	Rat->Interact_Implementation(PlayerPawn);
	if (!TestTrue(TEXT("E picks up the injured rat"), PlayerPawn->GetHeldActor() == Shell)) { return false; }
	Shell->PrimaryUseStarted();
	TestTrue(TEXT("Primary use captures and frees the slot"), !IsValid(Rat) && !PlayerPawn->GetHeldActor());

	TActorIterator<AMouseRatCardActor> Card(F.World);
	TActorIterator<AMouseCapturedRatActor> Body(F.World);
	if (!Card || !Body) { AddError(TEXT("Live catch produced no pair")); return false; }
	TestEqual(TEXT("Catch produces an alive body"), Body->GetLifeState(), ERatCapturedLifeState::Alive);
	TestEqual(TEXT("Catch method"), Body->GetBodyData().CaptureMethod, FRatCaptureContext::BubbleCatch().CaptureMethod);
	TestEqual(TEXT("One shared GUID"), Body->GetBodyData().SourceCardInstanceId, Card->GetCardInstance().InstanceId);
	TestEqual(TEXT("Live catch preserves base payout"), Body->GetBodyData().GetRewardMultiplier(), 1);
	++Body;
	++Card;
	TestFalse(TEXT("Only one pair spawned"), static_cast<bool>(Body) || static_cast<bool>(Card));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMouseLiveCaptureBoundariesTest, "MouseMouse.P3A51.LiveCaptureHealthBoundaries",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMouseLiveCaptureBoundariesTest::RunTest(const FString& Parameters)
{
	using namespace MouseRoundObjectiveTests;
	UClass* CageClass = LoadClass<AMouseDeployableCaptureTool>(nullptr,
		TEXT("/Game/MouseGame/Blueprints/BP_RatCage.BP_RatCage_C"));
	if (!TestNotNull(TEXT("Real cage Blueprint"), CageClass)) { return false; }
	struct FCaptureCase { float Health; bool bAccepted; };
	const FCaptureCase Cases[] = {{11.0f, false}, {10.01f, false}, {10.0f, true}, {9.5f, true}, {0.0f, false}};
	for (bool bUseCage : {false, true})
	{
		for (const FCaptureCase& Case : Cases)
		{
			FFixture F;
			if (!F.Initialize(*this)) { return false; }
			const FString Label = FString::Printf(TEXT("%s at %.2f HP"), bUseCage ? TEXT("Cage") : TEXT("Held bubble primary use"), Case.Health);
			AMouseRatCharacter* Rat = F.SpawnRat();
			if (!Rat) { return false; }
			const FFloatProperty* HealthProperty = FindFProperty<FFloatProperty>(Rat->GetClass(), TEXT("Health"));
			AMouseDeployableCaptureTool* Cage = nullptr;
			if (bUseCage)
			{
				Cage = F.World->SpawnActor<AMouseDeployableCaptureTool>(CageClass, FVector(0, 0, 75), FRotator::ZeroRotator);
				if (!Cage) { return false; }
				// Start already deployed here to exercise the real Blueprint's capture box and Triggered event.
				const FEnumProperty* State = FindFProperty<FEnumProperty>(Cage->GetClass(), TEXT("ToolState"));
				State->GetUnderlyingProperty()->SetIntPropertyValue(State->ContainerPtrToValuePtr<void>(Cage),
					static_cast<uint64>(ECaptureToolState::Armed));
				Cage->ProcessEvent(Cage->FindFunctionChecked(TEXT("OnRep_ToolState")), nullptr);
				HealthProperty->SetPropertyValue_InContainer(Rat, Case.Health);
				Rat->SetActorLocation(Cage->GetCaptureArea()->GetComponentLocation());
				TestEqual(Label + TEXT(" tool state"), Cage->GetToolState(),
					Case.bAccepted ? ECaptureToolState::Triggered : ECaptureToolState::Armed);
				if (!Case.bAccepted)
				{
					TestTrue(Label + TEXT(" still enabled for the next rat"), Cage->GetCaptureArea()->IsCaptureEnabled());
				}
			}
			else
			{
				AMouseMouseCharacter* Player = F.SpawnPlayer();
				APlayerController* Controller = F.World->SpawnActor<APlayerController>();
				if (!Player || !Controller) { return false; }
				Player->SetActorLocation(FVector(-180, 0, 98));
				Controller->Possess(Player);
				PlaceBubbleTestRat(*Rat, FVector::ZeroVector);
				if (!TestTrue(Label + TEXT(" starts wrapped"), Rat->TryWrapInBubble())) { return false; }
				HealthProperty->SetPropertyValue_InContainer(Rat, Case.Health);
				Rat->Interact_Implementation(Player);
				if (AMousePackedPropShell* Shell = Cast<AMousePackedPropShell>(Player->GetHeldActor()))
				{
					Shell->PrimaryUseStarted();
				}
				if (!Case.bAccepted)
				{
					TestTrue(Label + TEXT(" leaves wrap available"), IsValid(Rat) && Rat->IsBubbleWrapped());
				}
			}
			TestEqual(Label + TEXT(" Wild rat converted"), !IsValid(Rat), Case.bAccepted);
			TActorIterator<AMouseRatCardActor> Card(F.World);
			TActorIterator<AMouseCapturedRatActor> Body(F.World);
			if (Case.bAccepted && TestTrue(Label + TEXT(" produced both pickups"), Card && Body))
			{
				TestEqual(Label + TEXT(" alive"), Body->GetLifeState(), ERatCapturedLifeState::Alive);
				TestEqual(Label + TEXT(" base reward"), Body->GetBodyData().GetRewardMultiplier(), 1);
				TestEqual(Label + TEXT(" paired GUID"), Body->GetBodyData().SourceCardInstanceId, Card->GetCardInstance().InstanceId);
				++Card;
				++Body;
			}
			TestFalse(Label + TEXT(" no extra products"), static_cast<bool>(Card) || static_cast<bool>(Body));
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMouseCageRechecksHealthTest, "MouseMouse.P3A51.CageRechecksAlreadyOverlappingRat",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMouseCageRechecksHealthTest::RunTest(const FString& Parameters)
{
	using namespace MouseRoundObjectiveTests;
	FFixture F;
	if (!F.Initialize(*this)) { return false; }
	AddBubbleTestSurface(*F.World, FVector(0, 0, -20), FVector(1000, 1000, 20));
	AddBubbleTestSurface(*F.World, FVector(220, 0, 170), FVector(20, 150, 170));
	AActor* Cage = F.World->SpawnActor<AActor>();
	URatCaptureAreaComponent* Area = NewObject<URatCaptureAreaComponent>(Cage);
	Cage->SetRootComponent(Area);
	Cage->AddInstanceComponent(Area);
	Area->SetBoxExtent(FVector(300, 250, 200));
	Area->CaptureContext.CaptureMethod = FGameplayTag::RequestGameplayTag(TEXT("Capture.Method.Cage"));
	Area->RegisterComponent();

	AMouseRatCharacter* Rat = F.SpawnRat();
	if (!Rat) { return false; }
	PlaceBubbleTestRat(*Rat, FVector::ZeroVector);
	if (!TestTrue(TEXT("Full-health rat is inside the active volume"), Area->IsOverlappingActor(Rat) && Area->IsCaptureEnabled()))
	{
		return false;
	}
	const FStructProperty* Impact = FindFProperty<FStructProperty>(Rat->GetClass(), TEXT("BubbleImpactSettings"));
	Impact->ContainerPtrToValuePtr<FRatBubbleImpactSettings>(Rat)->MaximumDamage = 95.0f;
	if (!TestTrue(TEXT("Rat can wrap"), Rat->TryWrapInBubble()) ||
		!TestTrue(TEXT("Rat receives a wind impulse"), Rat->ApplyBubbleWind(FVector(1300, 0, 0))))
	{
		return false;
	}
	if (!TestTrue(TEXT("The live cage catches on health crossing without re-entry"),
		F.TickUntil([&] { return !IsValid(Rat); }))) { return false; }
	TestEqual(TEXT("Actual impact leaves 5 HP"), Rat->GetHealth(), 5.0f);
	const TActorIterator<AMouseCapturedRatActor> Body(F.World);
	return TestTrue(TEXT("The volume converts the injured rat alive"), Body &&
		Body->GetLifeState() == ERatCapturedLifeState::Alive &&
		Body->GetBodyData().CaptureMethod == Area->CaptureContext.CaptureMethod);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMouseBubbleWindPropsTest, "MouseMouse.P3A5.FlightAndPackedPropUseSharedWind",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMouseBubbleWindPropsTest::RunTest(const FString& Parameters)
{
	using namespace MouseRoundObjectiveTests;
	FFixture F;
	if (!F.Initialize(*this)) { return false; }
	AddBubbleTestSurface(*F.World, FVector(0, 0, -20), FVector(2300, 2300, 20));
	AMouseMouseCharacter* Shooter = F.SpawnPlayer();
	AMouseMouseCharacter* Operator = F.SpawnPlayer();
	APlayerController* GunController = F.World->SpawnActor<APlayerController>();
	APlayerController* WindController = F.World->SpawnActor<APlayerController>();
	AMouseBubbleGun* Gun = F.World->SpawnActor<AMouseBubbleGun>(FVector(-150, -180, 40), FRotator::ZeroRotator);
	AMouseRatBlowerActor* Blower = F.World->SpawnActor<AMouseRatBlowerActor>(FVector(-190, -185, 40), FRotator::ZeroRotator);
	if (!Shooter || !Operator || !GunController || !WindController || !Gun || !Blower) { return false; }
	Shooter->SetActorLocation(FVector(0, 0, 98));
	Operator->SetActorLocation(FVector(-145, 220, 98));
	GunController->Possess(Shooter);
	WindController->Possess(Operator);
	if (!TestTrue(TEXT("Shooter holds gun"), Shooter->TryPickupActor(Gun)) ||
		!TestTrue(TEXT("Operator holds blower"), Operator->TryPickupActor(Blower)))
	{
		return false;
	}

	GunController->SetControlRotation(FRotator(0, 90, 0));
	WindController->SetControlRotation(FRotator::ZeroRotator);
	Blower->PrimaryUseStarted();
	Gun->PrimaryUseStarted();
	TActorIterator<AMouseBubbleProjectile> Shot(F.World);
	if (!Shot) { AddError(TEXT("Gun did not spawn a projectile")); return false; }
	const TWeakObjectPtr<AMouseBubbleProjectile> FlyingBubble(*Shot);
	TestTrue(TEXT("Ordinary wind deflects the flying bubble sideways"),
		F.TickUntil([&] { return FlyingBubble.IsValid() && FlyingBubble->GetActorLocation().X > 40.0; }));
	Blower->PrimaryUseCompleted();
	TestTrue(TEXT("Projectile expires after flight"), F.TickUntil([&] { return !FlyingBubble.IsValid(); }));

	Shooter->SetActorLocation(FVector(0, -555, 98));
	Operator->SetActorLocation(FVector(-170, -555, 98));
	AStaticMeshActor* Crate = F.World->SpawnActor<AStaticMeshActor>(FVector(310, -555, 31), FRotator::ZeroRotator);
	UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (!Crate || !Cube) { return false; }
	UStaticMeshComponent* Mesh = Crate->GetStaticMeshComponent();
	Mesh->SetMobility(EComponentMobility::Movable);
	Mesh->SetStaticMesh(Cube);
	Crate->SetActorScale3D(FVector(0.60));
	Mesh->SetCollisionProfileName(TEXT("PhysicsActor"));
	Mesh->SetMassOverrideInKg(NAME_None, 8.0f);
	Mesh->SetSimulatePhysics(true);
	GunController->SetControlRotation((Crate->GetActorLocation() - Shooter->GetPawnViewLocation()).Rotation());
	Gun->PrimaryUseStarted();
	AMousePackedPropShell* Shell = nullptr;
	if (!TestTrue(TEXT("Bubble attaches a shell to the original crate"), F.TickUntil([&]
	{
		TActorIterator<AMousePackedPropShell> It(F.World);
		Shell = It ? *It : nullptr;
		return Shell && Shell->GetAttachParentActor() == Crate;
	}))) { return false; }
	TestTrue(TEXT("Packed crate still simulates physics"), Mesh->IsSimulatingPhysics());
	Shooter->SetActorLocation(FVector(0, -730, 98));
	const double OriginalX = Crate->GetActorLocation().X;
	WindController->SetControlRotation((Crate->GetActorLocation() - Operator->GetPawnViewLocation()).Rotation());
	Blower->PrimaryUseStarted();
	TestTrue(TEXT("Wind physically moves the packed crate"),
		F.TickUntil([&] { return Crate->GetActorLocation().X > OriginalX + 35.0; }));
	Blower->PrimaryUseCompleted();
	TestTrue(TEXT("Only the shell expires"), F.TickUntil([&] { return !IsValid(Shell); }, 650));
	TestTrue(TEXT("The same crate remains"), IsValid(Crate) && Mesh->IsSimulatingPhysics());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMouseVolleyReturnsShotTest, "MouseMouse.P3A6.ReturnedShotHitsTeammate",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMouseVolleyReturnsShotTest::RunTest(const FString& Parameters)
{
	using namespace MouseRoundObjectiveTests;
	FFixture F;
	if (!F.Initialize(*this)) { return false; }
	AddBubbleTestSurface(*F.World, FVector(0, 0, -20), FVector(3000, 3000, 20));
	AMouseRatCharacter* Defender = F.SpawnRat();
	AMouseMouseCharacter* Sender = F.SpawnPlayer();
	AMouseMouseCharacter* Teammate = F.SpawnPlayer();
	APlayerController* SenderController = F.World->SpawnActor<APlayerController>();
	APlayerController* ReceiverController = F.World->SpawnActor<APlayerController>();
	if (!Defender || !Sender || !Teammate || !SenderController || !ReceiverController) { return false; }
	F.Definition->Volley.bEnabled = true;
	F.Definition->Volley.TargetRange = 460.0f;
	SenderController->Possess(Sender);
	ReceiverController->Possess(Teammate);
	Sender->SetActorLocation(FVector(-700, 0, 98));
	Teammate->SetActorLocation(FVector(-250, 180, 98));
	PlaceBubbleTestRat(*Defender, FVector::ZeroVector);
	TestTrue(TEXT("Defender stands on the floor"), F.TickUntil([&] { return Defender->GetCharacterMovement()->IsMovingOnGround(); }));
	TestFalse(TEXT("Defender rejects direct wrapping"), Defender->TryWrapInBubble());
	const auto ShootAtDefender = [&](const FVector& Origin)
	{
		const FVector Aim = (Defender->GetActorLocation() - Origin).GetSafeNormal();
		const FTransform Transform(Aim.Rotation(), Origin);
		AMouseBubbleProjectile* Shot = F.World->SpawnActorDeferred<AMouseBubbleProjectile>(
			AMouseBubbleProjectile::StaticClass(), Transform, nullptr, Sender, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		if (Shot)
		{
			Shot->ConfigureShot(Aim, 975.0f, 2.0f);
			Shot->FinishSpawning(Transform);
		}
		return Shot;
	};
	AMouseBubbleProjectile* First = ShootAtDefender(FVector(-310, 0, 92));
	AMouseBubbleProjectile* Rear = ShootAtDefender(FVector(310, 0, 92));
	if (!First || !Rear) { return false; }
	const auto* FirstFlight = First->FindComponentByClass<UMouseDeflectableFlight>();
	const auto* RearFlight = Rear->FindComponentByClass<UMouseDeflectableFlight>();
	if (!TestTrue(TEXT("Front and rear shots deflect before stopping on the same rat"), F.TickUntil([&]
	{
		return IsValid(First) && IsValid(Rear) && FirstFlight->GetLastVolley().Defender == Defender &&
			RearFlight->GetLastVolley().Defender == Defender;
	}))) { return false; }
	TestEqual(TEXT("A different player can be selected"), FirstFlight->GetLastVolley().Target.Get(), Teammate);
	TestEqual(TEXT("Selection does not overwrite original source"), First->GetInstigator(), static_cast<APawn*>(Sender));
	TestFalse(TEXT("Target has not been hit at the moment of selection"), Teammate->IsBubbleControlled());
	TestTrue(TEXT("The real return shot controls the teammate on collision"), F.TickUntil([&] { return Teammate->IsBubbleControlled(); }));
	TestTrue(TEXT("Teammate recovers when the effect timer ends"), F.TickUntil([&] { return !Teammate->IsBubbleControlled(); }, 170));
	TestTrue(TEXT("No wrap, damage or capture on the defender"), !Defender->IsBubbleWrapped() && Defender->GetHealth() == 100.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMouseVolleyReturnsPayloadTest, "MouseMouse.P3A6.ReturnedPayloadAndWindDefeat",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMouseVolleyReturnsPayloadTest::RunTest(const FString& Parameters)
{
	using namespace MouseRoundObjectiveTests;
	FFixture F;
	if (!F.Initialize(*this)) { return false; }
	AddBubbleTestSurface(*F.World, FVector(0, 0, -20), FVector(3000, 3000, 20));
	AMouseRatCharacter* Payload = F.SpawnRat();
	F.Definition = NewObject<URatDefinition>(F.World);
	F.Definition->RatId = TEXT("Rat.Volley");
	F.Definition->Volley.bEnabled = true;
	AMouseRatCharacter* Defender = F.SpawnRat();
	AMouseMouseCharacter* Sender = F.SpawnPlayer();
	if (!Payload || !Defender || !Sender) { return false; }
	PlaceBubbleTestRat(*Defender, FVector::ZeroVector);
	PlaceBubbleTestRat(*Payload, FVector(-240, 0, 0));
	F.TickUntil([&] { return Payload->GetCharacterMovement()->IsMovingOnGround() && Defender->GetCharacterMovement()->IsMovingOnGround(); });
	if (!TestTrue(TEXT("Normal rat takes the bubble"), Payload->TryWrapInBubble(Sender))) { return false; }
	AMousePackedPropShell* Shell = AMousePackedPropShell::FindForActor(*Payload);
	Payload->ReleaseBubbleCarry(FVector(950, 0, 146), Sender);
	TestTrue(TEXT("Actual capsule contact redirects the incoming wrapped rat"),
		F.TickUntil([&] { return Payload->GetVelocity().X < -300.0; }, 80));
	TestTrue(TEXT("Redirection leaves the original payload and its wrap intact"),
		Shell && Shell->GetPayload() == Payload && Payload->IsBubbleWrapped() && Payload->GetHealth() == 100.0f);
	TestEqual(TEXT("Redirection preserves source"), Payload->GetInstigator(), static_cast<APawn*>(Sender));

	AddBubbleTestSurface(*F.World, FVector(220, 500, 170), FVector(20, 145, 170));
	PlaceBubbleTestRat(*Defender, FVector(0, 500, 0));
	F.TickUntil([&] { return Defender->GetCharacterMovement()->IsMovingOnGround(); });
	TestTrue(TEXT("Unwrapped volley rat takes a strong wind pulse"), Defender->ApplyVolleyWind(FVector(1510, 0, 140)));
	TestTrue(TEXT("Actual wall collision can defeat an unwrapped volley rat"), F.TickUntil([&] { return !IsValid(Defender); }));
	const TActorIterator<AMouseCapturedRatActor> Body(F.World);
	if (!TestTrue(TEXT("Impact produced the original species' body"), Body && Body->GetBodyData().RatId == TEXT("Rat.Volley")))
	{
		return false;
	}
	TestEqual(TEXT("An unwrapped defeat has the wind capture method"), Body->GetBodyData().CaptureMethod,
		FRatCaptureContext::WindImpact(ERatDefeatMethod::WallImpact, 2).CaptureMethod);
	TestEqual(TEXT("Wall wind defeat uses the existing physical reward"), Body->GetBodyData().GetRewardMultiplier(), 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMouseBubbleCarryLifecycleTest, "MouseMouse.P3A6.BubbleFloatCarryAndRelease",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMouseBubbleCarryLifecycleTest::RunTest(const FString& Parameters)
{
	using namespace MouseRoundObjectiveTests;
	FFixture F;
	if (!F.Initialize(*this)) { return false; }
	AddBubbleTestSurface(*F.World, FVector(0, 0, -20), FVector(3000, 3000, 20));
	AMouseRatCharacter* Rat = F.SpawnRat();
	AMouseMouseCharacter* Player = F.SpawnPlayer();
	APlayerController* Controller = F.World->SpawnActor<APlayerController>();
	if (!Rat || !Player || !Controller) { return false; }
	PlaceBubbleTestRat(*Rat, FVector::ZeroVector);
	Player->SetActorLocation(FVector(-170, 0, 98));
	Controller->Possess(Player);
	const auto* Impact = FindFProperty<FStructProperty>(Rat->GetClass(), TEXT("BubbleImpactSettings"));
	Impact->ContainerPtrToValuePtr<FRatBubbleImpactSettings>(Rat)->FallDamagePerHeight = 1.1f;
	TestTrue(TEXT("Practice rat stands"), F.TickUntil([&] { return Rat->GetCharacterMovement()->IsMovingOnGround(); }));
	const FVector Start = Rat->GetActorLocation();
	TestTrue(TEXT("Initial wrap succeeds"), Rat->TryWrapInBubble(Player));
	TestTrue(TEXT("Slow rise reaches nearby support-relative height"), F.TickUntil([&] { return Rat->GetActorLocation().Z > Start.Z + 18.0; }, 130));
	TestTrue(TEXT("There is a horizontal drift"), FVector::Dist2D(Start, Rat->GetActorLocation()) > 3.0);
	TestEqual(TEXT("Sensitive practice rat takes no float damage"), Rat->GetHealth(), 100.0f);
	Rat->Interact_Implementation(Player);
	AMousePackedPropShell* Shell = Cast<AMousePackedPropShell>(Player->GetHeldActor());
	if (!TestTrue(TEXT("Same payload, one occupied slot"), Shell && Shell->GetPayload() == Rat)) { return false; }
	TestEqual(TEXT("Carried motion disabled"), Rat->GetCharacterMovement()->MovementMode.GetValue(), MOVE_None);
	TestEqual(TEXT("No round progress from carrying"), F.GameState->GetCollectedRatCardCount(), 0);
	Controller->SetControlRotation(FRotator(0, 0, 0));
	Shell->StartReleaseCharge(*Player);
	F.TestWorld.TickTestWorld(0.08f);
	Shell->FinishReleaseCharge(*Player, false);
	TestTrue(TEXT("Tap frees the slot and preserves the original rat"), !Player->GetHeldActor() && Shell->GetPayload() == Rat);
	F.TickUntil([] { return false; }, 40);
	TestEqual(TEXT("Low release produces no damage"), Rat->GetHealth(), 100.0f);
	TestTrue(TEXT("Can claim the same bubble again"), Player->TryPickupActor(Shell));
	Shell->StartReleaseCharge(*Player);
	F.TickUntil([] { return false; }, 75);
	TestTrue(TEXT("Holding past full charge does not release"), Player->GetHeldActor() == Shell);
	Shell->FinishReleaseCharge(*Player, false);
	TestTrue(TEXT("Full charge sends that rat forward at capped speed"), !Player->GetHeldActor() &&
		FMath::IsNearlyEqual(Rat->GetVelocity().X, 1100.0, 1.0));
	TestTrue(TEXT("Can carry a third time without replacing the rat"), Player->TryPickupActor(Shell));
	Shell->StartReleaseCharge(*Player);
	TestTrue(TEXT("Expiry clears the holder while charging"), F.TickUntil([&] { return !IsValid(Shell); }, 650));
	TestTrue(TEXT("Expiry safely unpacks the same wild rat"), IsValid(Rat) && !Rat->IsBubbleWrapped() && !Player->GetHeldActor());
	TestEqual(TEXT("No accidental capture or damage"), Rat->GetHealth(), 100.0f);
	TestTrue(TEXT("The same rat can be wrapped again after expiry"), Rat->TryWrapInBubble(Player));
	Shell = AMousePackedPropShell::FindForActor(*Rat);
	if (!TestTrue(TEXT("The new bubble occupies the existing slot"), Shell && Player->TryPickupActor(Shell))) { return false; }
	Shell->StartReleaseCharge(*Player);
	F.TickUntil([] { return false; }, 30);
	Shell->FinishReleaseCharge(*Player, false);
	TestTrue(TEXT("Half charge is strictly between minimum and maximum throw speed"),
		!Player->GetHeldActor() && Rat->GetVelocity().Size() > 400.0 && Rat->GetVelocity().Size() < 960.0);
	if (!TestTrue(TEXT("The original rat can be picked up again"), Player->TryPickupActor(Shell))) { return false; }
	Shell->StartReleaseCharge(*Player);
	F.TickUntil([] { return false; }, 35);
	Controller->UnPossess();
	TestTrue(TEXT("Unpossessing clears the holder and owner while keeping the bubble available"),
		!Player->GetHeldActor() && !Shell->GetHolder() && !Shell->GetOwner() && Shell->GetPayload() == Rat && Shell->IsFreeForVolley());
	TestTrue(TEXT("The unpossess release does not apply the stored throw"), Rat->GetVelocity().Size() < 100.0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMouseBubbleCollisionTest, "MouseMouse.P3A5.RealImpactsAndSettlement",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMouseBubbleCollisionTest::RunTest(const FString& Parameters)
{
	using namespace MouseRoundObjectiveTests;
	const FRatBubbleImpactSettings Settings;
	TestEqual(TEXT("A fast glancing slide does no damage"),
		Settings.Evaluate(FVector(120, 1650, -30), -FVector::ForwardVector, false, 0).Damage, 0.0f);
	TestEqual(TEXT("A separating contact does no damage"),
		Settings.Evaluate(FVector(-1650, 0, 0), -FVector::ForwardVector, false, 0).Damage, 0.0f);
	TestEqual(TEXT("Resting contact with no drop does no damage"),
		Settings.Evaluate(FVector(0, 0, -500), FVector::UpVector, true, 1).Damage, 0.0f);

	FFixture F;
	if (!F.Initialize(*this)) { return false; }
	AddBubbleTestSurface(*F.World, FVector(0, 0, -20), FVector(2400, 2400, 20));
	AddBubbleTestSurface(*F.World, FVector(220, 0, 170), FVector(20, 150, 170));
	AddBubbleTestSurface(*F.World, FVector(700, -560, 170), FVector(20, 280, 170));
	AMouseRatCharacter* WallRat = F.SpawnRat();
	AMouseRatCharacter* FallRat = F.SpawnRat();
	AMouseRatCharacter* GlanceRat = F.SpawnRat();
	if (!WallRat || !FallRat || !GlanceRat) { return false; }
	PlaceBubbleTestRat(*WallRat, FVector(0, 0, 0));
	PlaceBubbleTestRat(*FallRat, FVector(0, 560, 0));
	const double GlanceContactX = 680.0 - GlanceRat->GetCapsuleComponent()->GetScaledCapsuleRadius();
	PlaceBubbleTestRat(*GlanceRat, FVector(GlanceContactX - 12, -580, 0));
	if (!TestTrue(TEXT("All test rats land"), F.TickUntil([&]
		{
			return WallRat->GetCharacterMovement()->IsMovingOnGround() &&
				FallRat->GetCharacterMovement()->IsMovingOnGround() &&
				GlanceRat->GetCharacterMovement()->IsMovingOnGround();
		})))
	{
		return false;
	}
	if (!TestTrue(TEXT("Glancing target wraps"), GlanceRat->TryWrapInBubble()) ||
		!TestTrue(TEXT("Tangential push applies"), GlanceRat->ApplyBubbleWind(FVector(125, 1130, 0))) ||
		!TestTrue(TEXT("The rat physically reaches and slides along the wall"), F.TickUntil([&]
		{
			const FVector Position = GlanceRat->GetActorLocation();
			return Position.X > GlanceContactX - 2.0 && Position.Y > -510.0;
		})))
	{
		return false;
	}
	TestEqual(TEXT("Physical wall graze leaves health unchanged"), GlanceRat->GetHealth(), 100.0f);
	TestTrue(TEXT("Physical wall graze leaves the bubble intact"), GlanceRat->IsBubbleWrapped());
	if (!TestTrue(TEXT("Low-fall target wraps"), FallRat->TryWrapInBubble()) ||
		!TestTrue(TEXT("Weak lift applies"), FallRat->ApplyBubbleWind(FVector(0, 0, 500))) ||
		!TestTrue(TEXT("Actual low landing breaks the bubble"), F.TickUntil([&] { return !FallRat->IsBubbleWrapped(); })))
	{
		return false;
	}
	const float HealthAfterLowFall = FallRat->GetHealth();
	TestTrue(TEXT("Low drop damages without killing"), HealthAfterLowFall > 0.0f && HealthAfterLowFall < 100.0f);

	if (!TestTrue(TEXT("Wall target wraps"), WallRat->TryWrapInBubble()) ||
		!TestTrue(TEXT("Hard push applies"), WallRat->ApplyBubbleWind(FVector(1300, 0, 0))))
	{
		return false;
	}
	int32 RivalRequests = 0;
	const FDelegateHandle Rival = F.World->AddOnActorSpawnedHandler(FOnActorSpawned::FDelegate::CreateLambda(
		[&](AActor* Product)
		{
			if (Product->IsA<AMouseRatCardActor>() && IsValid(WallRat))
			{
				++RivalRequests;
				TestEqual(TEXT("Impact locks the result at exactly zero HP"), WallRat->GetHealth(), 0.0f);
				TestFalse(TEXT("Competing capture cannot win while impact products commit"),
					WallRat->TryCapture(FRatCaptureContext::BubbleCatch()));
			}
		}));
	const bool bWallDefeated = F.TickUntil([&] { return !IsValid(WallRat); });
	F.World->RemoveOnActorSpawnedHandler(Rival);
	if (!TestTrue(TEXT("Actual wall impact defeats rat"), bWallDefeated)) { return false; }
	TestEqual(TEXT("A competing request ran while the wild rat was still valid"), RivalRequests, 1);
	TActorIterator<AMouseCapturedRatActor> WallBody(F.World);
	if (!WallBody) { AddError(TEXT("Wall impact produced no body")); return false; }
	const auto* Residue = WallBody->FindComponentByClass<UMouseBubbleVisualComponent>();
	const auto* BodyCollision = Cast<UPrimitiveComponent>(WallBody->GetRootComponent());
	TestTrue(TEXT("The same body shows residue while remaining an active physics object"),
		Residue && Residue->IsVisible() && BodyCollision && BodyCollision->IsSimulatingPhysics());
	TestFalse(TEXT("Capture request following the impact cannot create another pair"),
		WallRat->TryCapture(FRatCaptureContext::BubbleCatch()));
	if (!TestTrue(TEXT("Surviving rat wraps again"), FallRat->TryWrapInBubble())) { return false; }
	TestEqual(TEXT("Second bubble preserves remaining HP"), FallRat->GetHealth(), HealthAfterLowFall);
	if (!TestTrue(TEXT("Strong upward push applies"), FallRat->ApplyBubbleWind(FVector(0, 0, 1375))) ||
		!TestTrue(TEXT("Actual high landing defeats rat"), F.TickUntil([&] { return !IsValid(FallRat); }, 225)))
	{
		return false;
	}

	TMap<FGuid, ERatDefeatMethod> BodyMethods;
	const FVector Station(1550, 450, 0);
	AMouseRatPressActor* Press = F.World->SpawnActor<AMouseRatPressActor>(Station, FRotator::ZeroRotator);
	if (!Press) { return false; }
	FindFProperty<FFloatProperty>(Press->GetClass(), TEXT("ProcessingDuration"))->SetPropertyValue_InContainer(Press, 0.22f);
	for (TActorIterator<AMouseCapturedRatActor> It(F.World); It; ++It)
	{
		const FCapturedRatBodyData& Data = It->GetBodyData();
		BodyMethods.Add(Data.SourceCardInstanceId, Data.DefeatMethod);
		const int32 Expected = Data.DefeatMethod == ERatDefeatMethod::WallImpact ? 2 :
			Data.DefeatMethod == ERatDefeatMethod::HighFall ? 3 : 0;
		TestEqual(TEXT("The final actual impact determines the payout"), Data.GetRewardMultiplier(), Expected);
		TestEqual(TEXT("Impact produces a dead body"), It->GetLifeState(), ERatCapturedLifeState::Dead);
		It->SetActorLocation(Station + FVector(0, BodyMethods.Num() == 1 ? -33 : 33, 48),
			false, nullptr, ETeleportType::TeleportPhysics);
	}
	TestEqual(TEXT("One body per terminal event"), BodyMethods.Num(), 2);
	int32 PairedCards = 0;
	for (TActorIterator<AMouseRatCardActor> It(F.World); It; ++It)
	{
		PairedCards += BodyMethods.Contains(It->GetCardInstance().InstanceId) ? 1 : 0;
	}
	TestEqual(TEXT("One matching card per impact body"), PairedCards, 2);
	TestTrue(TEXT("Press batches both bodies through normal intake"),
		F.TickUntil([&] { return Press->GetPressState().CompletedBatches == 2; }));
	TestEqual(TEXT("Chips are the sum of the wall and high-fall multipliers"), F.GameState->GetTeamRatChips(), 5);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMouseRatPressOrderTest,
	"MouseMouse.P2C.ProcessingOrdersAndSettlement",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMouseRatPressOrderTest::RunTest(const FString& Parameters)
{
	MouseRoundObjectiveTests::FFixture F;
	if (!F.Initialize(*this, true, 1)) { return false; }
	AMouseMouseCharacter* Player = F.SpawnPlayer();
	AMouseCapturedRatActor* BodyA = nullptr;
	AMouseCapturedRatActor* BodyB = nullptr;
	AMouseRatCardActor* CardA = F.Capture(*this, FRatCaptureContext(), &BodyA);
	AMouseRatCardActor* CardB = F.Capture(*this, FRatCaptureContext(), &BodyB);
	if (!Player || !CardA || !CardB || !BodyA || !BodyB) { return false; }
	const FGuid CardBId = CardB->GetCardInstance().InstanceId;
	TestEqual(TEXT("Default conversion creates live body"), BodyA->GetLifeState(), ERatCapturedLifeState::Alive);

	const FVector Station = F.NextLocation();
	AMouseRatPressActor* Press = F.World->SpawnActor<AMouseRatPressActor>(Station, FRotator::ZeroRotator);
	if (!TestNotNull(TEXT("Press"), Press)) { return false; }
	FindFProperty<FFloatProperty>(Press->GetClass(), TEXT("ProcessingDuration"))->SetPropertyValue_InContainer(Press, 0.28f);
	BodyA->SetActorLocation(Station + FVector(0, -31, 48), false, nullptr, ETeleportType::TeleportPhysics);
	if (!TestTrue(TEXT("Press accepts an uncollected body's input"), F.TickUntil([&] { return Press->GetPressState().bProcessing; })))
	{
		return false;
	}
	TestEqual(TEXT("Balance remains zero while working"), F.GameState->GetTeamRatChips(), 0);
	TestFalse(TEXT("Processing body cannot be picked up"), Player->TryPickupActor(BodyA));
	TestEqual(TEXT("Press did not collect Card A"), F.GameState->GetTeamRatCardInventory().Num(), 0);

	TestTrue(TEXT("Card B can be collected before processing"), Player->TryPickupActor(CardB));
	TestTrue(TEXT("Card B can be put down"), Player->ReleaseHeldPickup(CardB));
	TestTrue(TEXT("Card B wins the round"), F.GameState->IsRoundSucceeded());
	BodyB->SetActorLocation(Station + FVector(0, 39, 48), false, nullptr, ETeleportType::TeleportPhysics);
	TestEqual(TEXT("Second body waits while first is active"), BodyB->GetProcessingState(), ERatBodyProcessingState::Available);

	if (!TestTrue(TEXT("First body pays once"), F.TickUntil([&] { return F.GameState->GetTeamRatChips() == 1; })))
	{
		return false;
	}
	TestTrue(TEXT("Card A still collectible after its body was consumed"), Player->TryPickupActor(CardA));
	TestTrue(TEXT("Waiting body is processed next"), F.TickUntil([&] { return Press->GetPressState().CompletedBatches == 2; }));
	TestEqual(TEXT("Two bodies paid one chip each"), F.GameState->GetTeamRatChips(), 2);
	TestFalse(TEXT("Body A consumed"), IsValid(BodyA));
	TestFalse(TEXT("Body B consumed"), IsValid(BodyB));
	TestTrue(TEXT("Both card actors remain"), IsValid(CardA) && IsValid(CardB));
	TestTrue(TEXT("Inventory retains Card B by ID"), F.GameState->GetTeamRatCardInventory().ContainsByPredicate(
		[CardBId](const FRatCardInstance& Card) { return Card.InstanceId == CardBId; }));
	TestEqual(TEXT("Both cards remain in inventory"), F.GameState->GetTeamRatCardInventory().Num(), 2);
	TestEqual(TEXT("Terminal objective remains frozen"), F.GameState->GetCollectedRatCardCount(), 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMouseRatProcessingRulesTest,
	"MouseMouse.P2C.UniformYield",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMouseRatProcessingRulesTest::RunTest(const FString& Parameters)
{
	URatProcessingRules* Rules = NewObject<URatProcessingRules>();
	Rules->FixedChipYield = 3;
	FCapturedRatBodyData Body;
	TestEqual(TEXT("Uninitialized body has no yield"), Rules->CalculateRatChipYield(Body, ERatCapturedLifeState::Alive), 0);
	Body.SourceCardInstanceId = FGuid::NewGuid();
	Body.RatId = TEXT("Rat.One");
	Body.BodyMassKg = 0.35f;
	Body.CaptureMethod = FGameplayTag::RequestGameplayTag(TEXT("Capture.Method.Cage"));
	TestEqual(TEXT("Live cage catch receives fixed yield"), Rules->CalculateRatChipYield(Body, ERatCapturedLifeState::Alive), 3);
	Body.RatId = TEXT("Rat.Two");
	Body.BodyMassKg = 3.5f;
	Body.CaptureMethod = FGameplayTag::RequestGameplayTag(TEXT("Capture.Method.Trap"));
	Body.TraitTags.AddTag(FGameplayTag::RequestGameplayTag(TEXT("Rat.Trait.Heavy")));
	TestEqual(TEXT("Dead trap catch with other species, mass and traits receives same yield"),
		Rules->CalculateRatChipYield(Body, ERatCapturedLifeState::Dead), 3);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMouseRatPressCancellationTest,
	"MouseMouse.P2C.PressCancellationAndDuplicateCredit",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMouseRatPressCancellationTest::RunTest(const FString& Parameters)
{
	MouseRoundObjectiveTests::FFixture F;
	if (!F.Initialize(*this)) { return false; }
	AMouseCapturedRatActor* Body = nullptr;
	AMouseCapturedRatActor* Duplicate = nullptr;
	if (!F.Capture(*this, FRatCaptureContext(), &Body) ||
		!F.Capture(*this, FRatCaptureContext(), &Duplicate) || !Body || !Duplicate)
	{
		return false;
	}
	FStructProperty* DataProperty = FindFProperty<FStructProperty>(AMouseCapturedRatActor::StaticClass(), TEXT("BodyData"));
	if (!TestNotNull(TEXT("Reflected body data"), DataProperty)) { return false; }
	DataProperty->ContainerPtrToValuePtr<FCapturedRatBodyData>(Duplicate)->SourceCardInstanceId = Body->GetBodyData().SourceCardInstanceId;

	const FVector Station = F.NextLocation();
	AMouseRatPressActor* First = F.World->SpawnActor<AMouseRatPressActor>(Station, FRotator::ZeroRotator);
	AMouseRatPressActor* Second = F.World->SpawnActor<AMouseRatPressActor>(Station, FRotator::ZeroRotator);
	if (!First || !Second) { return false; }
	for (AMouseRatPressActor* Press : {First, Second})
	{
		FindFProperty<FFloatProperty>(Press->GetClass(), TEXT("ProcessingDuration"))
			->SetPropertyValue_InContainer(Press, 0.22f);
	}
	Body->SetActorLocation(Station + FVector(0, 0, 48), false, nullptr, ETeleportType::TeleportPhysics);
	if (!TestTrue(TEXT("At most one overlapping press claims the body"), F.TickUntil([&]
		{ return First->GetPressState().bProcessing != Second->GetPressState().bProcessing; })))
	{
		return false;
	}
	AMouseRatPressActor* Active = First->GetPressState().bProcessing ? First : Second;
	AMouseRatPressActor* Remaining = Active == First ? Second : First;
	TestTrue(TEXT("Remove active press"), Active->Destroy());
	TestEqual(TEXT("Removal releases an unconsumed body"), Body->GetProcessingState(), ERatBodyProcessingState::Available);
	TestEqual(TEXT("Canceled batch pays nothing"), F.GameState->GetTeamRatChips(), 0);
	Body->SetActorLocation(Station + FVector(0, 25, 48), false, nullptr, ETeleportType::TeleportPhysics);
	if (!TestTrue(TEXT("Remaining press settles the released body"), F.TickUntil([&] { return Remaining->GetPressState().CompletedBatches == 1; })))
	{
		return false;
	}

	Duplicate->SetActorLocation(Station + FVector(0, 0, 48), false, nullptr, ETeleportType::TeleportPhysics);
	for (int32 Frame = 0; Frame < 35; ++Frame)
	{
		F.TestWorld.TickTestWorld(0.02f);
	}
	TestTrue(TEXT("Duplicate source remains unprocessed"), IsValid(Duplicate) && Duplicate->CanBePickedUp());
	TestEqual(TEXT("Duplicate source cannot credit again"), F.GameState->GetTeamRatChips(), 1);
	TestEqual(TEXT("Only one batch completed"), Remaining->GetPressState().CompletedBatches, 1);
	return true;
}

namespace MouseTeamSaveTests
{
struct FScopedSlot
{
	const FString Name = TEXT("P2D_Automation_") + FGuid::NewGuid().ToString(EGuidFormats::Digits);
	TGuardValue<FString> Override = TGuardValue<FString>(AMouseMouseGameMode::AutomationTeamSaveSlot, Name);

	~FScopedSlot()
	{
		if (UGameplayStatics::DoesSaveGameExist(Name, 0))
		{
			UGameplayStatics::DeleteGameInSlot(Name, 0);
		}
	}
};

URatDefinition* LoadNormalRat()
{
	return LoadObject<URatDefinition>(nullptr, TEXT("/Game/MouseGame/Data/Rats/DA_Rat_Normal.DA_Rat_Normal"));
}

bool SameCard(const FRatCardInstance& A, const FRatCardInstance& B)
{
	return A.InstanceId == B.InstanceId && A.RatId == B.RatId && A.VariationSeed == B.VariationSeed &&
		A.SourceType == B.SourceType && A.ParentAId == B.ParentAId && A.ParentBId == B.ParentBId && A.Generation == B.Generation;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMouseTeamSaveRoundTripTest,
	"MouseMouse.P2D.CardFieldsAndIndependentCodexRoundTrip",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMouseTeamSaveRoundTripTest::RunTest(const FString& Parameters)
{
	using namespace MouseTeamSaveTests;
	FScopedSlot Slot;
	FRatCardInstance Original;
	Original.InstanceId = FGuid::NewGuid();
	Original.RatId = TEXT("Rat.Normal");
	Original.VariationSeed = 987654;
	Original.SourceType = ERatCardSourceType::Breeding;
	Original.ParentAId = FGuid::NewGuid();
	Original.ParentBId = FGuid::NewGuid();
	Original.Generation = 4;

	UMouseTeamSaveGame* Source = NewObject<UMouseTeamSaveGame>();
	Source->SaveVersion = UMouseTeamSaveGame::CurrentVersion;
	Source->RatCards.Add(Original);
	Source->FormalCodexCounts.Add(Original.RatId, 7);
	Source->TeamRatChips = 19;
	if (!TestTrue(TEXT("Write temporary slot"), Source->WriteToSlot(Slot.Name))) { return false; }

	FString Error;
	const UMouseTeamSaveGame* Disk = UMouseTeamSaveGame::ReadFromSlot(Slot.Name, Error);
	if (!TestNotNull(TEXT("Read versioned save"), Disk) || !TestEqual(TEXT("Disk inventory size"), Disk->RatCards.Num(), 1))
	{
		return false;
	}
	TestTrue(TEXT("All seven card fields round-trip on disk"), SameCard(Original, Disk->RatCards[0]));

	MouseRoundObjectiveTests::FFixture F;
	if (!F.Initialize(*this)) { return false; }
	const auto& Cards = F.GameState->GetTeamRatCardInventory();
	if (TestEqual(TEXT("Restored inventory size"), Cards.Num(), 1))
	{
		TestTrue(TEXT("All seven card fields are restored verbatim"), SameCard(Original, Cards[0]));
	}
	if (TestEqual(TEXT("Restored codex size"), F.GameState->TeamRatCodex.Num(), 1))
	{
		const FRatCodexEntry& Entry = F.GameState->TeamRatCodex[0];
		TestTrue(TEXT("RatId resolves to the real definition"), Entry.RatDefinition.Get() == LoadNormalRat());
		TestEqual(TEXT("Discovery history is independent of the number of remembered cards"), Entry.FormalCapturedCount, 7);
		TestEqual(TEXT("World codex begins with formal history"), Entry.CapturedCount, 7);
	}
	TestEqual(TEXT("Restored team balance"), F.GameState->GetTeamRatChips(), 19);
	TestEqual(TEXT("A fresh round starts from zero"), F.GameState->GetCollectedRatCardCount(), 0);
	TestEqual(TEXT("Fresh target uses GameMode default"), F.GameState->GetRequiredRatCardCount(), 3);
	TestEqual(TEXT("Restored assets do not settle the new round"), F.GameState->GetRoundState().Phase, ERoundPhase::InProgress);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMouseTeamSaveCommitTest,
	"MouseMouse.P2D.FormalPickupAndConsecutivePressSaves",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMouseTeamSaveCommitTest::RunTest(const FString& Parameters)
{
	using namespace MouseTeamSaveTests;
	FScopedSlot Slot;
	FRatCardInstance Original;
	{
		MouseRoundObjectiveTests::FFixture F;
		if (!F.Initialize(*this, true, 1)) { return false; }
		F.Definition = LoadNormalRat();
		AMouseMouseCharacter* Player = F.SpawnPlayer();
		AMouseRatCardActor* TestCard = F.World->SpawnActor<AMouseRatCardActor>(F.CardClass);
		if (!F.Definition || !Player || !TestCard) { return false; }
		TestCard->SetRatDefinition(F.Definition);
		TestTrue(TEXT("Pick up preplaced test card"), Player->TryPickupActor(TestCard));
		TestTrue(TEXT("Release preplaced test card"), Player->ReleaseHeldPickup(TestCard));
		TestFalse(TEXT("Test card does not create a team save"), UGameplayStatics::DoesSaveGameExist(Slot.Name, 0));
		if (TestEqual(TEXT("Test card appears in this world's codex"), F.GameState->TeamRatCodex.Num(), 1))
		{
			TestEqual(TEXT("World count includes the test card"), F.GameState->TeamRatCodex[0].CapturedCount, 1);
			TestEqual(TEXT("Formal count excludes the test card"), F.GameState->TeamRatCodex[0].FormalCapturedCount, 0);
		}

		AMouseCapturedRatActor* PressBodyA = nullptr;
		AMouseCapturedRatActor* PressBodyB = nullptr;
		AMouseRatCardActor* Collect = F.Capture(*this);
		AMouseRatCardActor* UncollectedA = F.Capture(*this, FRatCaptureContext(), &PressBodyA);
		AMouseRatCardActor* UncollectedB = F.Capture(*this, FRatCaptureContext(), &PressBodyB);
		if (!Collect || !UncollectedA || !UncollectedB || !PressBodyA || !PressBodyB) { return false; }
		Original = Collect->GetCardInstance();
		TestTrue(TEXT("Pick up formal card"), Player->TryPickupActor(Collect));
		TestTrue(TEXT("This pickup wins the round"), F.GameState->IsRoundSucceeded());
		FString Error;
		const UMouseTeamSaveGame* AfterPickup = UMouseTeamSaveGame::ReadFromSlot(Slot.Name, Error);
		if (!TestNotNull(TEXT("Winning pickup saved before observers"), AfterPickup)) { return false; }
		TestEqual(TEXT("Only the formal card is saved"), AfterPickup->RatCards.Num(), 1);
		TestEqual(TEXT("Only formal discoveries are exported"), AfterPickup->FormalCodexCounts.FindRef(Original.RatId), 1);
		TestEqual(TEXT("Before press settlement the saved balance is zero"), AfterPickup->TeamRatChips, 0);

		const FVector Station = F.NextLocation();
		AMouseRatPressActor* Press = F.World->SpawnActor<AMouseRatPressActor>(Station, FRotator::ZeroRotator);
		if (!Press) { return false; }
		FindFProperty<FFloatProperty>(Press->GetClass(), TEXT("ProcessingDuration"))->SetPropertyValue_InContainer(Press, 0.15f);
		PressBodyA->SetActorLocation(Station + FVector(0, -34, 50), false, nullptr, ETeleportType::TeleportPhysics);
		PressBodyB->SetActorLocation(Station + FVector(0, 34, 50), false, nullptr, ETeleportType::TeleportPhysics);
		if (!TestTrue(TEXT("Two press settlements after victory"), F.TickUntil([&] { return F.GameState->GetTeamRatChips() == 2; })))
		{
			return false;
		}
		const UMouseTeamSaveGame* Latest = UMouseTeamSaveGame::ReadFromSlot(Slot.Name, Error);
		if (!TestNotNull(TEXT("Latest complete disk snapshot"), Latest)) { return false; }
		TestEqual(TEXT("Latest save includes both credits"), Latest->TeamRatChips, 2);
		TestEqual(TEXT("Corpses can pay independently of their cards"), Latest->RatCards.Num(), 1);
		TestEqual(TEXT("Pressing bodies does not add discoveries"), Latest->FormalCodexCounts.FindRef(Original.RatId), 1);
	}

	MouseRoundObjectiveTests::FFixture Next;
	if (!Next.Initialize(*this)) { return false; }
	const auto& Restored = Next.GameState->GetTeamRatCardInventory();
	if (TestEqual(TEXT("Next world still has just the original card"), Restored.Num(), 1))
	{
		TestTrue(TEXT("Next world restored original GUID and seed"), SameCard(Original, Restored[0]));
	}
	TestEqual(TEXT("Next world restored both credits"), Next.GameState->GetTeamRatChips(), 2);
	TestEqual(TEXT("Next world starts empty progress"), Next.GameState->GetCollectedRatCardCount(), 0);
	if (TestEqual(TEXT("One species is restored"), Next.GameState->TeamRatCodex.Num(), 1))
	{
		TestEqual(TEXT("Test card's count was discarded"), Next.GameState->TeamRatCodex[0].CapturedCount, 1);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMouseTeamSaveProtectionTest,
	"MouseMouse.P2D.RejectedFilesArePreserved",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMouseTeamSaveProtectionTest::RunTest(const FString& Parameters)
{
	using namespace MouseTeamSaveTests;
	for (int32 Kind = 0; Kind < 4; ++Kind)
	{
		FScopedSlot Slot;
		if (Kind == 0)
		{
			const TArray<uint8> BrokenBytes = {0x4d, 0x4d, 0x54, 0x31, 0, 0, 0, 0, 0xaa};
			if (!UGameplayStatics::SaveDataToSlot(BrokenBytes, Slot.Name, 0)) { return false; }
		}
		else
		{
			UMouseTeamSaveGame* Save = NewObject<UMouseTeamSaveGame>();
			Save->SaveVersion = UMouseTeamSaveGame::CurrentVersion + (Kind == 1 ? 1 : 0);
			Save->TeamRatChips = 50;
			if (Kind >= 2)
			{
				FRatCardInstance& Card = Save->RatCards.AddDefaulted_GetRef();
				Card.RatId = Kind == 2 ? FName(TEXT("Rat.Normal")) : FName(TEXT("Rat.Unregistered"));
				Card.InstanceId = Kind == 3 ? FGuid::NewGuid() : FGuid();
			}
			if (!Save->WriteToSlot(Slot.Name)) { return false; }
		}

		TArray<uint8> OriginalBytes;
		if (!UGameplayStatics::LoadDataFromSlot(OriginalBytes, Slot.Name, 0)) { return false; }
		MouseRoundObjectiveTests::FFixture F;
		if (!F.Initialize(*this)) { return false; }
		TestEqual(TEXT("Rejected data does not partly restore the balance"), F.GameState->GetTeamRatChips(), 0);
		TestEqual(TEXT("Rejected data does not partly restore the inventory"), F.GameState->GetTeamRatCardInventory().Num(), 0);
		F.Definition = LoadNormalRat();
		AMouseMouseCharacter* Player = F.SpawnPlayer();
		AMouseRatCardActor* Card = F.Capture(*this);
		if (!F.Definition || !Player || !Card) { return false; }
		TestTrue(TEXT("Gameplay can still collect a card"), Player->TryPickupActor(Card));
		TArray<uint8> AfterPickup;
		TestTrue(TEXT("Original slot still readable"), UGameplayStatics::LoadDataFromSlot(AfterPickup, Slot.Name, 0));
		TestTrue(TEXT("Autosave preserves the rejected file byte for byte"), AfterPickup == OriginalBytes);
	}
	return true;
}

#if PLATFORM_WINDOWS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMouseTeamSaveReplaceFailureTest,
	"MouseMouse.P2D.FailedReplaceKeepsLastSnapshot",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMouseTeamSaveReplaceFailureTest::RunTest(const FString& Parameters)
{
	MouseTeamSaveTests::FScopedSlot Slot;
	UMouseTeamSaveGame* Save = NewObject<UMouseTeamSaveGame>();
	Save->SaveVersion = UMouseTeamSaveGame::CurrentVersion;
	Save->TeamRatChips = 6;
	if (!TestTrue(TEXT("Create previous valid snapshot"), Save->WriteToSlot(Slot.Name))) { return false; }
	const FString Path = UMouseTeamSaveGame::GetSlotPath(Slot.Name);
	IPlatformFile& Files = FPlatformFileManager::Get().GetPlatformFile();
	if (!TestTrue(TEXT("Make the destination read-only"), Files.SetReadOnly(*Path, true))) { return false; }

	Save->TeamRatChips = 9;
	TestFalse(TEXT("Replacing a read-only save fails"), Save->WriteToSlot(Slot.Name));
	TestTrue(TEXT("Remove the test file's read-only flag"), Files.SetReadOnly(*Path, false));
	FString Error;
	const UMouseTeamSaveGame* Previous = UMouseTeamSaveGame::ReadFromSlot(Slot.Name, Error);
	if (TestNotNull(TEXT("The previous save remains readable"), Previous))
	{
		TestEqual(TEXT("A failed replace leaves the previous balance"), Previous->TeamRatChips, 6);
	}
	return true;
}
#endif

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMouseBlowerTeamPurchaseTest,
	"MouseMouse.P3A4.BlowerPurchaseIsSavedOnce",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMouseBlowerTeamPurchaseTest::RunTest(const FString& Parameters)
{
	using MouseRoundObjectiveTests::FFixture;
	using MouseTeamSaveTests::FScopedSlot;

	for (const int32 StartingBalance : {1, 3})
	{
		FScopedSlot Slot;
		UMouseTeamSaveGame* Save = NewObject<UMouseTeamSaveGame>();
		Save->SaveVersion = UMouseTeamSaveGame::CurrentVersion;
		Save->TeamRatChips = StartingBalance;
		if (!TestTrue(TEXT("Seed an isolated team slot"), Save->WriteToSlot(Slot.Name)))
		{
			return false;
		}

		{
			FFixture F;
			if (!F.Initialize(*this)) { return false; }
			AMouseMouseCharacter* BuyerA = F.SpawnPlayer();
			AMouseMouseCharacter* BuyerB = F.SpawnPlayer();
			F.World->SpawnActor<APlayerController>()->Possess(BuyerA);
			F.World->SpawnActor<APlayerController>()->Possess(BuyerB);
			AMouseBlowerUpgradeStation* Station = F.World->SpawnActor<AMouseBlowerUpgradeStation>();
			TestFalse(TEXT("An unpurchased team starts with the standard blower"), F.GameState->IsBelchBlowerAvailable());
			Station->Interact_Implementation(BuyerA);
			TestEqual(TEXT("In-progress purchases are rejected"), Station->GetLastResult(), EMouseBlowerPurchaseResult::Unavailable);

			TestTrue(TEXT("Enter the victory phase"), F.GameMode->FinishRound(true));
			if (StartingBalance < Station->GetUpgradePrice())
			{
				Station->Interact_Implementation(BuyerA);
				TestEqual(TEXT("Insufficient funds"), Station->GetLastResult(), EMouseBlowerPurchaseResult::InsufficientChips);
				TestEqual(TEXT("A rejected purchase leaves the balance intact"), F.GameState->GetTeamRatChips(), StartingBalance);
				continue;
			}

#if PLATFORM_WINDOWS
			const FString Path = UMouseTeamSaveGame::GetSlotPath(Slot.Name);
			IPlatformFile& Files = FPlatformFileManager::Get().GetPlatformFile();
			if (!TestTrue(TEXT("Make the temporary slot read-only"), Files.SetReadOnly(*Path, true))) { return false; }
			Station->Interact_Implementation(BuyerA);
			TestTrue(TEXT("Restore temporary slot write permission"), Files.SetReadOnly(*Path, false));
			TestEqual(TEXT("Save failure is returned to the station"), Station->GetLastResult(), EMouseBlowerPurchaseResult::SaveFailed);
			TestFalse(TEXT("Save failure does not grant the upgrade"), F.GameState->HasBelchBlowerUnlock());
			TestEqual(TEXT("Save failure does not charge the team"), F.GameState->GetTeamRatChips(), StartingBalance);
#endif

			Station->Interact_Implementation(BuyerA);
			Station->Interact_Implementation(BuyerB);
			TestEqual(TEXT("Both same-frame requests see the team unlock"), Station->GetLastResult(), EMouseBlowerPurchaseResult::Purchased);
			TestEqual(TEXT("A team upgrade only costs one payment"), F.GameState->GetTeamRatChips(), 1);
			TestTrue(TEXT("Victory phase sees the purchased upgrade"), F.GameState->HasBelchBlowerUnlock());
			TestFalse(TEXT("The purchased upgrade becomes usable next round"), F.GameState->IsBelchBlowerAvailable());
			FString Error;
			const UMouseTeamSaveGame* Purchased = UMouseTeamSaveGame::ReadFromSlot(Slot.Name, Error);
			if (!TestNotNull(TEXT("Purchase is readable from the isolated slot"), Purchased)) { return false; }
			TestEqual(TEXT("The charge is saved together with the unlock"), Purchased->TeamRatChips, 1);
			TestTrue(TEXT("The upgrade is saved"), Purchased->bBelchBlowerUnlocked);
		}

		FFixture NextWorld;
		if (!NextWorld.Initialize(*this)) { return false; }
		TestTrue(TEXT("Saved upgrade is available in the new world"), NextWorld.GameState->IsBelchBlowerAvailable());
		TestEqual(TEXT("New world restores balance"), NextWorld.GameState->GetTeamRatChips(), 1);
		TestEqual(TEXT("Purchase does not carry over the objective counter"), NextWorld.GameState->GetCollectedRatCardCount(), 0);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMouseChaosVolleyTest, "MouseMouse.P3A61.ChaosWindAndWallReturn",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMouseChaosVolleyTest::RunTest(const FString& Parameters)
{
	using namespace MouseRoundObjectiveTests;
	for (int32 Lane = 0; Lane < 3; ++Lane)
	{
		const bool bWind = Lane == 0;
		const bool bWall = Lane == 1;
		FFixture F;
		if (!F.Initialize(*this)) { return false; }
		AddBubbleTestSurface(*F.World, FVector(0, 0, -20), FVector(1500, 1500, 20));
		F.Definition->Volley.bEnabled = true;
		AMouseRatCharacter* Defender = F.SpawnRat();
		AMouseMouseCharacter* Player = F.SpawnPlayer();
		APlayerController* Controller = F.World->SpawnActor<APlayerController>();
		if (!Defender || !Player || !Controller) { return false; }
		PlaceBubbleTestRat(*Defender, FVector(bWall ? -115 : 115, 0, 0));
		Player->SetActorLocation(FVector(-290, 0, 98));
		Controller->Possess(Player);
		if (bWind)
		{
			AddBubbleTestSurface(*F.World, FVector(-90, 0, 50), FVector(90, 90, 50));
		}
		if (bWall)
		{
			AddBubbleTestSurface(*F.World, FVector(105, 0, 120), FVector(15, 180, 120));
		}
		F.TickUntil([&] { return Defender->GetCharacterMovement()->IsMovingOnGround(); });
		const FVector Start = bWind ? FVector(-44, 0, 121) : FVector(0, 0, bWall ? 135 : 20);
		AStaticMeshActor* Crate = F.World->SpawnActor<AStaticMeshActor>(Start, FRotator::ZeroRotator);
		if (!Crate) { return false; }
		UStaticMeshComponent* Mesh = Crate->GetStaticMeshComponent();
		Mesh->SetMobility(EComponentMobility::Movable);
		Mesh->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
		Crate->SetActorScale3D(FVector(0.4));
		Mesh->SetCollisionProfileName(TEXT("PhysicsActor"));
		Mesh->SetMassOverrideInKg(NAME_None, 7.0f);
		Mesh->SetSimulatePhysics(true);
		if (bWind)
		{
			AMouseRatBlowerActor* Blower = F.World->SpawnActor<AMouseRatBlowerActor>();
			if (!Blower || !Player->TryPickupActor(Blower)) { return false; }
			// Limit the cone to the platform so the defender itself isn't blown away.
			FindFProperty<FFloatProperty>(Blower->GetClass(), TEXT("WindRange"))->SetPropertyValue_InContainer(Blower, 348.f);
			Controller->SetControlRotation((Start - Player->GetPawnViewLocation()).Rotation());
			Blower->PrimaryUseStarted();
			TestTrue(TEXT("Wind carries an unwrapped Chaos crate clear of the lip"), F.TickUntil([&]
			{
				return Crate->GetActorLocation().X > 22 && Mesh->IsSimulatingPhysics();
			}, 50));
			Blower->PrimaryUseCompleted();
		}
		else if (bWall)
		{
			if (!UMouseDeflectableFlight::LaunchPhysicalActor(*Crate, Player, FVector(2150, 0, 0))) { return false; }
			TestTrue(TEXT("Real wall stop hands the same crate back to Chaos with reversed velocity"), F.TickUntil([&]
			{
				return Mesh->IsSimulatingPhysics() && Mesh->GetPhysicsLinearVelocity().X < -350;
			}, 12));
		}
		else
		{
			Mesh->SetPhysicsLinearVelocity(FVector(450, 0, 0));
		}
		const bool bReturned = F.TickUntil([&]
		{
			const auto* Flight = Crate->FindComponentByClass<UMouseDeflectableFlight>();
			return Flight && Flight->GetLastVolley().Defender == Defender;
		}, 60);
		AddInfo(FString::Printf(TEXT("Lane %d crate %s physics %d returned %d"), Lane,
			*Crate->GetActorLocation().ToCompactString(), Mesh->IsSimulatingPhysics(), bReturned));
		TestEqual(bWind ? TEXT("Airborne wind crate returns") : bWall ? TEXT("Post-wall flight returns") :
			TEXT("Supported sliding crate stays in Chaos"), bReturned, bWind || bWall);
		if (bReturned)
		{
			TestFalse(TEXT("Only the swept movement drives a returned crate"), Mesh->IsSimulatingPhysics());
			TestEqual(TEXT("Original source survives handoff"), Crate->GetInstigator(), static_cast<APawn*>(Player));
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMouseHorizontalBodyTest, "MouseMouse.P3A61.HorizontalBody",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMouseHorizontalBodyTest::RunTest(const FString& Parameters)
{
	using namespace MouseRoundObjectiveTests;
	FFixture F;
	if (!F.Initialize(*this)) { return false; }
	AddBubbleTestSurface(*F.World, FVector(0, 0, -20), FVector(1500, 1500, 20));
	AMouseCapturedRatActor* Body = nullptr;
	const AMouseRatCardActor* Card = F.Capture(*this, FRatCaptureContext::BubbleImpact(ERatDefeatMethod::WallImpact, 2), &Body);
	if (!Card || !Body) { return false; }
	const FCapturedRatBodyData Before = Body->GetBodyData();
	F.Definition->Volley.bEnabled = true;
	AMouseRatCharacter* Defender = F.SpawnRat();
	AMouseMouseCharacter* Player = F.SpawnPlayer();
	if (!Defender || !Player) { return false; }
	PlaceBubbleTestRat(*Defender, FVector::ZeroVector);
	F.TickUntil([&] { return Defender->GetCharacterMovement()->IsMovingOnGround(); });
	Body->SetActorLocation(FVector(-113, 0, 100), false, nullptr, ETeleportType::TeleportPhysics);
	auto* Mesh = CastChecked<UPrimitiveComponent>(Body->GetRootComponent());
	Mesh->SetPhysicsLinearVelocity(FVector(2200, 0, 0));
	const UMouseDeflectableFlight* Flight = nullptr;
	if (!TestTrue(TEXT("Horizontal airborne body is intercepted at speed"), F.TickUntil([&]
	{
		Flight = Body->FindComponentByClass<UMouseDeflectableFlight>();
		return Flight && Flight->GetLastVolley().Defender == Defender;
	}, 8))) { return false; }
	const FCapturedRatBodyData After = Body->GetBodyData();
	TestTrue(TEXT("Same physical reward and GUID"), After.SourceCardInstanceId == Card->GetCardInstance().InstanceId &&
		After.SourceCardInstanceId == Before.SourceCardInstanceId && After.DefeatMethod == Before.DefeatMethod &&
		After.CaptureMethod == Before.CaptureMethod && After.GetRewardMultiplier() == 2);
	TestTrue(TEXT("Picking up the moving body cancels flight immediately"), Player->TryPickupActor(Body) &&
		!Flight->IsPhysicalFlightActive() && !Mesh->IsSimulatingPhysics() && Body->GetHolder() == Player);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMouseBubbleTopContactTest, "MouseMouse.P3A61.OverheadContact",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMouseBubbleTopContactTest::RunTest(const FString& Parameters)
{
	using namespace MouseRoundObjectiveTests;
	FFixture F;
	if (!F.Initialize(*this)) { return false; }
	AddBubbleTestSurface(*F.World, FVector(0, 0, -20), FVector(1500, 1500, 20));
	AMouseRatCharacter* Payload = F.SpawnRat();
	F.Definition = NewObject<URatDefinition>(F.World);
	F.Definition->Volley.bEnabled = true;
	AMouseRatCharacter* Defender = F.SpawnRat();
	if (!Defender || !Payload) { return false; }
	PlaceBubbleTestRat(*Defender, FVector::ZeroVector);
	PlaceBubbleTestRat(*Payload, FVector(0, 0, 520));
	if (!Payload->TryWrapInBubble()) { return false; }
	TestTrue(TEXT("Unsupported bubble falls"), F.TickUntil([&] { return Payload->GetVelocity().Z < -400; }));
	TestTrue(TEXT("The upward-facing capsule contact sends the same bubble back up before landing"),
		F.TickUntil([&] { return IsValid(Payload) && Payload->GetVelocity().Z > 400 && Payload->IsBubbleWrapped(); }));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMouseBubbleSetDownTest, "MouseMouse.P3A61.SetDownAndExpiry",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMouseBubbleSetDownTest::RunTest(const FString& Parameters)
{
	using namespace MouseRoundObjectiveTests;
	struct FCase { const TCHAR* Name; float Pitch; double Deck; bool bHeldExpiry; bool bAirExpiry; bool bWall = false; };
	const FCase Cases[] = {
		{TEXT("Level"), 0, 0, false, false}, {TEXT("Look up"), 85, 0, false, false},
		{TEXT("Look down"), -85, 0, false, false}, {TEXT("Held expiry"), 85, 0, true, false},
		{TEXT("Wall"), 0, 0, false, false, true},
		{TEXT("Ledge"), 0, 360, false, false}, {TEXT("Ledge expiry"), 0, 360, true, false},
		{TEXT("Air expiry"), 0, 360, false, true}, {TEXT("High expiry"), 85, 522, true, false}
	};
	for (const FCase& Case : Cases)
	{
		const FString Name(Case.Name);
		FFixture F;
		if (!F.Initialize(*this)) { return false; }
		AddBubbleTestSurface(*F.World, FVector(0, 0, -20), FVector(1500, 1500, 20));
		const double Deck = Case.Deck;
		if (Deck > 0) { AddBubbleTestSurface(*F.World, FVector(-300, 0, Deck - 20), FVector(300, 500, 20)); }
		if (Case.bWall) { AddBubbleTestSurface(*F.World, FVector(16, 0, 120), FVector(6, 170, 120)); }
		AMouseRatCharacter* Rat = F.SpawnRat();
		AMouseMouseCharacter* Player = F.SpawnPlayer();
		APlayerController* Controller = F.World->SpawnActor<APlayerController>();
		if (!Rat || !Player || !Controller) { return false; }
		Rat->SetActorScale3D(FVector(0.48));
		PlaceBubbleTestRat(*Rat, FVector(-170, 0, Deck));
		Player->SetActorLocation(FVector(-45, 0, Deck + 98));
		Controller->Possess(Player);
		F.TickUntil([&] { return Rat->GetCharacterMovement()->IsMovingOnGround(); });
		if (Case.bHeldExpiry || Case.bAirExpiry)
		{
			FindFProperty<FFloatProperty>(Rat->GetClass(), TEXT("BubbleDuration"))->SetPropertyValue_InContainer(Rat, 0.48f);
		}
		if (!Rat->TryWrapInBubble(Player)) { return false; }
		AMousePackedPropShell* Shell = AMousePackedPropShell::FindForActor(*Rat);
		if (!Shell || !Player->TryPickupActor(Shell)) { return false; }
		TestTrue(Name + TEXT(" same hand, one slot, payload association intact"),
			Player->GetHeldActor() == Shell && Rat->GetAttachParentActor() == Player &&
			Shell->GetAttachParentActor() == Player && AMousePackedPropShell::FindForActor(*Rat) == Shell);
		const FRotator View(Case.Pitch, 0, 0);
		Controller->SetControlRotation(View);
		// A viewport-less test controller otherwise reads the pawn's yaw-only transform.
		Controller->SetViewTarget(F.World->SpawnActor<ACameraActor>(Player->GetPawnViewLocation(), View));
		Controller->PlayerCameraManager->UpdateCamera(0.02f);
		TestTrue(Name + TEXT(" actual aim includes pitch"), Player->GetBaseAimRotation().Equals(View, 1.0f));
		Shell->StartReleaseCharge(*Player);
		if (Case.bHeldExpiry)
		{
			TestTrue(Name + TEXT(" timer expires in hand"), F.TickUntil([&] { return !IsValid(Shell); }));
		}
		else
		{
			F.TickUntil([] { return false; }, 4);
			Shell->FinishReleaseCharge(*Player, false);
		}
		TestTrue(Name + TEXT(" same wild rat, no automatic throw"), !Player->GetHeldActor() &&
			!Rat->GetAttachParentActor() && Rat->GetVelocity().Size() < 50 && Rat->GetHealth() == 100.f);
		const FVector Release = Rat->GetActorLocation();
		TestTrue(Name + TEXT(" release near body height"), Release.Z > Deck && Release.Z < Deck + 135);
		if (Case.bWall)
		{
			TestTrue(TEXT("Blocked front chooses a clear side without crossing the wall"),
				Release.X + Rat->GetCapsuleComponent()->GetScaledCapsuleRadius() < 10 && FMath::Abs(Release.Y) > 45);
		}
		if (Case.bAirExpiry)
		{
			TestTrue(TEXT("Bubble expires during the real fall"), F.TickUntil([&] { return !IsValid(Shell); }) &&
				Rat->GetActorLocation().Z > 150 && Rat->GetVelocity().Z < -150);
		}
		F.TickUntil([&] { return !IsValid(Rat); }, 90);
		AddInfo(FString::Printf(TEXT("%s released %s HP %.1f"), *Name, *Release.ToCompactString(),
			IsValid(Rat) ? Rat->GetHealth() : 0.f));
		if (Deck > 0)
		{
			TestTrue(Name + TEXT(" actual fall damage"), !IsValid(Rat) || (Rat->GetHealth() < 100 &&
				Rat->GetCharacterMovement()->IsMovingOnGround()));
			if (Deck == 522) { TestFalse(TEXT("Full-height expiry is lethal at default HP"), IsValid(Rat)); }
		}
		else
		{
			TestTrue(Name + TEXT(" safe on flat ground"), IsValid(Rat) && Rat->GetHealth() == 100 &&
				Rat->IsBubbleWrapped() == !Case.bHeldExpiry);
		}
		if (!IsValid(Rat))
		{
			TActorIterator<AMouseRatCardActor> Card(F.World);
			TActorIterator<AMouseCapturedRatActor> Body(F.World);
			if (!TestTrue(Name + TEXT(" death pairs card with high fall body"), Card && Body &&
				Body->GetBodyData().SourceCardInstanceId == Card->GetCardInstance().InstanceId &&
				Body->GetBodyData().DefeatMethod == ERatDefeatMethod::HighFall &&
				Body->GetBodyData().GetRewardMultiplier() == 3)) { return false; }
			++Card;
			++Body;
			TestTrue(TEXT("Only one pair"), !Card && !Body);
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMouseBubbleChargeAimTest, "MouseMouse.P3A61.ChargeAimAndCap",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMouseBubbleChargeAimTest::RunTest(const FString& Parameters)
{
	using namespace MouseRoundObjectiveTests;
	FFixture F;
	if (!F.Initialize(*this)) { return false; }
	AddBubbleTestSurface(*F.World, FVector(0, 0, -20), FVector(1500, 1500, 20));
	AMouseRatCharacter* Rat = F.SpawnRat();
	AMouseMouseCharacter* Player = F.SpawnPlayer();
	APlayerController* Controller = F.World->SpawnActor<APlayerController>();
	if (!Rat || !Player || !Controller) { return false; }
	Player->SetActorLocation(FVector(-170, 0, 98));
	Controller->Possess(Player);
	Rat->SetActorScale3D(FVector(.48));
	PlaceBubbleTestRat(*Rat, FVector::ZeroVector);
	ACameraActor* Camera = F.World->SpawnActor<ACameraActor>(Player->GetPawnViewLocation(), FRotator::ZeroRotator);
	if (!Camera || !Rat->TryWrapInBubble(Player)) { return false; }
	Controller->SetViewTarget(Camera);
	AMousePackedPropShell* Shell = AMousePackedPropShell::FindForActor(*Rat);
	for (const int32 Frames : {35, 60, 85})
	{
		if (!Shell || !Player->TryPickupActor(Shell)) { return false; }
		Camera->SetActorRotation(FRotator::ZeroRotator);
		Controller->PlayerCameraManager->UpdateCamera(.02f);
		Shell->StartReleaseCharge(*Player);
		F.TickUntil([] { return false; }, Frames);
		TestTrue(TEXT("No auto launch while held"), Player->GetHeldActor() == Shell);
		const FRotator Aim(24, 35, 0);
		Camera->SetActorRotation(Aim);
		Controller->PlayerCameraManager->UpdateCamera(.02f);
		Shell->FinishReleaseCharge(*Player, false);
		const double Expected = Frames == 35 ? 725. : 1100.;
		AddInfo(FString::Printf(TEXT("Q %.2fs launch speed %.1f"), Frames * .02, Rat->GetVelocity().Size()));
		TestTrue(TEXT("Launch uses release-time aim with capped speed"),
			!Player->GetHeldActor() && Rat->GetVelocity().Equals(Aim.Vector() * Expected, 1.));
		F.TestWorld.TickTestWorld(.02f);
	}
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
