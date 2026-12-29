// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "RatDefinition.generated.h"

class UTexture2D;
class UMouseRatVisualProfile;

UENUM(BlueprintType)
enum class ERatRarity : uint8
{
	Common UMETA(DisplayName = "普通"),
	Epic UMETA(DisplayName = "史诗"),
	Mythic UMETA(DisplayName = "神话"),
	Mutant UMETA(DisplayName = "变异种")
};

USTRUCT(BlueprintType)
struct MOUSEMOUSE_API FRatToolTheftSettings
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tool Theft")
	bool bEnabled = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tool Theft", meta = (ClampMin = "0"))
	float SearchRadius = 1050.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tool Theft", meta = (ClampMin = "0.5"))
	float SearchInterval = 1.25f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tool Theft", meta = (ClampMin = "0.5", ClampMax = "1.0"))
	float DismantleSeconds = 0.75f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tool Theft", meta = (ClampMin = "0"))
	float PlayerInterruptRadius = 260.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tool Theft", meta = (ClampMin = "1"))
	float Cooldown = 6.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tool Theft", meta = (ClampMin = "1"))
	float MaxCarrySeconds = 12.0f;
};

/** Reaction and active pursuit settings for a rat that can volley flying objects. */
USTRUCT(BlueprintType)
struct MOUSEMOUSE_API FRatVolleySettings
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Volley")
	bool bEnabled = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Volley", meta = (ClampMin = "100"))
	float TargetRange = 1250.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Volley", meta = (ClampMin = "1"))
	float TeammateWeight = 3.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Volley", meta = (ClampMin = "100"))
	float MinimumReturnSpeed = 820.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Volley", meta = (ClampMin = "50"))
	float ActiveSearchRadius = 620.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Volley", meta = (ClampMin = "0"))
	float PressureRadius = 155.0f;
};

/** Immutable identity data shared by a rat and its captured card. */
UCLASS(BlueprintType)
class MOUSEMOUSE_API URatDefinition : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rat Definition")
	FName RatId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rat Definition|Appearance")
	TObjectPtr<UMouseRatVisualProfile> VisualProfile;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rat Definition")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rat Definition")
	ERatRarity Rarity = ERatRarity::Common;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rat Definition")
	FText Description;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rat Definition")
	int32 BaseCaptureValue = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rat Definition|Behavior")
	FRatToolTheftSettings ToolTheft;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rat Definition|Behavior")
	FRatVolleySettings Volley;

	/** Gameplay weight for captured-body processing. Physics mass is independent. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rat Definition|Processing", meta = (ClampMin = "0.01"))
	float DefaultBodyMassKg = 0.35f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rat Definition|Processing", meta = (Categories = "Rat.Trait"))
	FGameplayTagContainer DefaultBodyTraitTags;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rat Definition")
	TObjectPtr<UTexture2D> Icon;
};
