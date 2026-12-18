#pragma once

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Tests/AutomationCommon.h"
#include "Core/MouseMouseGameState.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Items/RatBody/MouseCapturedRatActor.h"
#include "Items/RatCard/MouseRatCardActor.h"
#include "Kismet/GameplayStatics.h"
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

	bool Initialize(FAutomationTestBase& Test, bool bAutoStart = true, int32 RequiredCount = 3,
		TFunction<void(UWorld&)> BeforeBeginPlay = {})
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
		if (BeforeBeginPlay) { BeforeBeginPlay(*World); }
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

inline AActor* AddBubbleTestSurface(UWorld& World, const FVector& Center, const FVector& Extent)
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

inline void PlaceBubbleTestRat(AMouseRatCharacter& Rat, const FVector& FloorLocation)
{
	UCharacterMovementComponent* Movement = Rat.GetCharacterMovement();
	Rat.SetActorLocation(FloorLocation + FVector(0, 0, Rat.GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 2.0));
	Movement->bRunPhysicsWithNoController = true;
	Movement->SetMovementMode(MOVE_Falling);
}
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
}

#endif
