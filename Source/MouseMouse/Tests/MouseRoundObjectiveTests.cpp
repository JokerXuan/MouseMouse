// Server-rule regressions. These run in a temporary game world, not a network PIE session.

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Tests/AutomationCommon.h"
#include "Core/MouseMouseGameState.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Items/RatBody/MouseCapturedRatActor.h"
#include "Items/RatCard/MouseRatCardActor.h"
#include "MouseMouseCharacter.h"
#include "MouseMouseGameMode.h"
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

	AMouseRatCharacter* SpawnRat(bool bValidDefinition = true)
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
			Rat->FinishSpawning(Transform);
		}
		return Rat;
	}

	AMouseRatCardActor* Capture(FAutomationTestBase& Test, const FRatCaptureContext& Context = FRatCaptureContext(),
		AMouseCapturedRatActor** OutBody = nullptr)
	{
		AMouseRatCharacter* Rat = SpawnRat();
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

	bool TickUntil(TFunctionRef<bool()> Condition)
	{
		for (int32 Frame = 0; Frame < 100 && !Condition(); ++Frame)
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
	AMouseRatCharacter* Rat = F.SpawnRat();
	if (!TestNotNull(TEXT("Waiting rat"), Rat)) { return false; }
	TestFalse(TEXT("Cannot capture before round"), Rat->TryCapture());
	TestTrue(TEXT("Start from Waiting"), F.GameMode->StartRound());
	TestEqual(TEXT("Invalid target clamped to one"), F.GameState->GetRequiredRatCardCount(), 1);
	TestEqual(TEXT("Round and objective identities match"),
		F.GameState->GetCollectionProgress().RoundId, F.GameState->GetRoundState().RoundId);
	TestFalse(TEXT("Repeated start rejected"), F.GameMode->StartRound());
	AMouseRatCharacter* InvalidRat = F.SpawnRat(false);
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
	AMouseRatCharacter* Rat = F.SpawnRat();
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
	AMouseRatCharacter* Rat = F.SpawnRat();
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

#endif // WITH_DEV_AUTOMATION_TESTS
