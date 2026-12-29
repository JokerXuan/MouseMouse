#pragma once

#include "CoreMinimal.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/DataAsset.h"
#include "GameFramework/PlayerState.h"
#include "MouseAppearance.generated.h"

UENUM(BlueprintType)
enum class EMouseSlot : uint8
{
	Body, Head, Eyes, Brows, Mouth, Upper, Lower, Shoes, Gloves,
	Nose, Hair, Hat, Glasses, Ears, Beard, Chest, Backpack, Waist
};

// One stable ID per choice. The registry, never the client, determines the slot.
USTRUCT(BlueprintType)
struct FMouseWear
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FName Id;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FColor Color = FColor::White;

	bool operator==(const FMouseWear& Other) const { return Id == Other.Id && Color == Other.Color; }
};

USTRUCT(BlueprintType)
struct FMouseCharacterAppearance
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(TitleProperty="Id"))
	TArray<FMouseWear> Parts;
};

USTRUCT(BlueprintType)
struct FMouseStyle
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName Id;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FText Label;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	EMouseSlot Slot = EMouseSlot::Body;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TObjectPtr<USkeletalMesh> Garment;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TObjectPtr<UStaticMesh> Detail;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TObjectPtr<UMaterialInterface> Material;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName Socket;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FTransform Offset;

	// Optional replacement offsets in socket space for individual face profiles.
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TMap<FName, FTransform> FitByHead;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TArray<EMouseSlot> Excludes;
};

UCLASS(BlueprintType)
class UMouseWardrobe : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(TitleProperty="Id"))
	TArray<FMouseStyle> Styles;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TArray<FMouseCharacterAppearance> Presets;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TMap<FName, TObjectPtr<UAnimSequence>> Motions;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TObjectPtr<USkeletalMesh> ViewArms;

	const FMouseStyle* Find(FName Id) const;
	bool Accepts(const FMouseCharacterAppearance& Look) const;
	const FMouseWear* Equipped(const FMouseCharacterAppearance& Look, EMouseSlot Slot) const;
	bool Select(FMouseCharacterAppearance& Look, EMouseSlot Slot, FName Id) const;
	bool Dye(FMouseCharacterAppearance& Look, EMouseSlot Slot, FColor Color) const;
	bool Randomize(FMouseCharacterAppearance& Look, FRandomStream& Random) const;
	static TConstArrayView<FColor> Palette();
};

UCLASS()
class AMouseCrewPlayerState : public APlayerState
{
	GENERATED_BODY()
public:
	UPROPERTY(ReplicatedUsing=OnRep_Appearance, BlueprintReadOnly, Category="Appearance")
	FMouseCharacterAppearance Appearance;

	UFUNCTION(Server, Reliable, BlueprintCallable, Category="Appearance")
	void ServerSetAppearance(const FMouseCharacterAppearance& Look);

	// Only the owning player can start a personal save. Edits stay private until disk confirms.
	void SubmitPersonalLook(const FMouseCharacterAppearance& Look);
	void RestorePersonalLook();
	bool IsSaving() const { return LocalTicket.IsValid(); }

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
	virtual void CopyProperties(APlayerState* Other) override;

private:
	bool CanWear(const FMouseCharacterAppearance& Look) const;
	FGuid LocalTicket;
	FMouseCharacterAppearance LocalDraft;
	FGuid ServerTicket;
	FMouseCharacterAppearance Approved;

	UFUNCTION(Server, Reliable)
	void ServerSubmitLook(FGuid Ticket, const FMouseCharacterAppearance& Look);

	UFUNCTION(Client, Reliable)
	void ClientWriteLook(FGuid Ticket);

	UFUNCTION(Server, Reliable)
	void ServerConfirmWrite(FGuid Ticket, bool bWritten);

	UFUNCTION(Client, Reliable)
	void ClientFinishSave(FGuid Ticket, bool bSaved);

	UFUNCTION()
	void OnRep_Appearance();
};

UCLASS()
class UMouseCrewMesh : public USkeletalMeshComponent
{
	GENERATED_BODY()
public:
	UMouseCrewMesh();

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Appearance")
	TObjectPtr<UMouseWardrobe> Wardrobe;

	void Dress(const FMouseCharacterAppearance& Look);
	void PickPreset(int32 Index);
	void ShowGrip(bool bShow);
	FName CurrentMotion;
private:
	UPROPERTY(Transient)
	TArray<TObjectPtr<UMeshComponent>> Modules;

	UPROPERTY(Transient)
	TArray<TObjectPtr<USkeletalMeshComponent>> ViewParts;
};

// Spawn from Place Actors in a scratch level. All geometry is transient.
UCLASS()
class AMouseCrewPreview : public AActor
{
	GENERATED_BODY()
public:
	AMouseCrewPreview();

	UPROPERTY(VisibleAnywhere, Category="Appearance")
	TObjectPtr<UMouseCrewMesh> Crew;

	UPROPERTY(EditAnywhere, Category="Appearance", meta=(ClampMin=0))
	int32 Preset = 0;

	UPROPERTY(EditAnywhere, Category="Appearance")
	FMouseCharacterAppearance Override;

	virtual void OnConstruction(const FTransform& Transform) override;
};
