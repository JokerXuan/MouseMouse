// Server-rule regressions. These run in a temporary game world, not a network PIE session.

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Tests/AutomationCommon.h"
#include "Core/MouseMouseGameState.h"
#include "Engine/World.h"
#include "Items/RatCard/MouseRatCardActor.h"
#include "MouseMouseCharacter.h"
#include "MouseMouseGameMode.h"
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
			Rat->FinishSpawning(Transform);
		}
		return Rat;
	}

	AMouseRatCardActor* Capture(FAutomationTestBase& Test)
	{
		AMouseRatCharacter* Rat = SpawnRat();
		if (!Test.TestNotNull(TEXT("Spawned rat"), Rat)) { return nullptr; }
		AMouseRatCardActor* Card = nullptr;
		const FDelegateHandle Handle = World->AddOnActorSpawnedHandler(
			FOnActorSpawned::FDelegate::CreateLambda([&Card](AActor* Actor)
			{
				if (AMouseRatCardActor* SpawnedCard = Cast<AMouseRatCardActor>(Actor))
				{
					Card = SpawnedCard;
				}
			}));
		Test.TestTrue(TEXT("Normal rat conversion succeeds"), Rat->TryCapture());
		World->RemoveOnActorSpawnedHandler(Handle);
		Test.TestFalse(TEXT("Same rat cannot convert twice"), Rat->TryCapture());
		Test.TestNotNull(TEXT("Conversion spawned card"), Card);
		return Card;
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

#endif // WITH_DEV_AUTOMATION_TESTS
