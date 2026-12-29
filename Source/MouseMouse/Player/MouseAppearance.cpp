#include "Player/MouseAppearance.h"

#include "Engine/SkeletalMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "MouseMouseCharacter.h"
#include "Net/UnrealNetwork.h"
#include "Player/MouseCrewAnim.h"
#include "UObject/ConstructorHelpers.h"

const FMouseStyle* UMouseWardrobe::Find(FName Id) const
{
	return Styles.FindByPredicate([Id](const FMouseStyle& Item) { return Item.Id == Id; });
}

bool UMouseWardrobe::Accepts(const FMouseCharacterAppearance& Look) const
{
	if (Look.Parts.Num() < 9 || Look.Parts.Num() > 18)
	{
		return false;
	}

	TSet<EMouseSlot> Used, Blocked;
	USkeleton* Shared = nullptr;
	for (const FMouseWear& Part : Look.Parts)
	{
		const FMouseStyle* Item = Find(Part.Id);
		if (!Item || Part.Id.IsNone() || Part.Color.A != 255 || Used.Contains(Item->Slot) ||
			!Item->Material || (Item->Garment != nullptr) == (Item->Detail != nullptr))
		{
			return false;
		}
		if (Item->Garment)
		{
			if (!Shared)
			{
				Shared = Item->Garment->GetSkeleton();
			}
			if (!Shared || Shared != Item->Garment->GetSkeleton())
			{
				return false;
			}
		}
		else if (Item->Socket.IsNone() || Item->Slot == EMouseSlot::Body)
		{
			return false;
		}
		Used.Add(Item->Slot);
		Blocked.Append(Item->Excludes);
	}
	for (EMouseSlot Slot : { EMouseSlot::Body, EMouseSlot::Head, EMouseSlot::Eyes, EMouseSlot::Brows,
		EMouseSlot::Mouth, EMouseSlot::Upper, EMouseSlot::Lower, EMouseSlot::Shoes, EMouseSlot::Gloves })
	{
		if (!Used.Contains(Slot))
		{
			return false;
		}
	}
	return !Used.Intersect(Blocked).Num();
}

void AMouseCrewPlayerState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AMouseCrewPlayerState, Appearance);
}

void AMouseCrewPlayerState::CopyProperties(APlayerState* Other)
{
	Super::CopyProperties(Other);
	if (auto* NewState = Cast<AMouseCrewPlayerState>(Other))
	{
		NewState->Appearance = Appearance;
	}
}

bool AMouseCrewPlayerState::CanWear(const FMouseCharacterAppearance& Look) const
{
	const auto* Player = Cast<AMouseMouseCharacter>(GetPawn());
	return Player && Player->GetPlayerState() == this && Player->Crew->Wardrobe && Player->Crew->Wardrobe->Accepts(Look);
}

void AMouseCrewPlayerState::ServerSetAppearance_Implementation(const FMouseCharacterAppearance& Look)
{
	if (!ServerTicket.IsValid() && CanWear(Look) && Appearance.Parts != Look.Parts)
	{
		Appearance = Look;
		OnRep_Appearance();
		ForceNetUpdate();
	}
}

void AMouseCrewPlayerState::OnRep_Appearance()
{
	if (auto* Player = Cast<AMouseMouseCharacter>(GetPawn()))
	{
		Player->RefreshAppearance();
	}
}

UMouseCrewMesh::UMouseCrewMesh()
{
#if WITH_EDITOR
	if (!FParse::Param(FCommandLine::Get(), TEXT("CrewAuthoring")))
#endif
	{
		static ConstructorHelpers::FObjectFinder<UMouseWardrobe> Registry(
			TEXT("/Game/MouseGame/Characters/Player/Data/DA_Crew.DA_Crew"));
		Wardrobe = Registry.Object;
	}
	SetCollisionProfileName(TEXT("NoCollision"));
	SetGenerateOverlapEvents(false);
	SetCanEverAffectNavigation(false);
	VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	BoundsScale = 1.8f;
}

void UMouseCrewMesh::PickPreset(int32 Index)
{
	auto* Pawn = Cast<APawn>(GetOwner());
	auto* State = Pawn ? Pawn->GetPlayerState<AMouseCrewPlayerState>() : nullptr;
	if (State && Wardrobe && Wardrobe->Presets.IsValidIndex(Index))
	{
		State->ServerSetAppearance(Wardrobe->Presets[Index]);
	}
}

void UMouseCrewMesh::ShowGrip(bool bShow)
{
	for (USkeletalMeshComponent* Part : ViewParts)
	{
		if (Part->IsVisible() != bShow)
		{
			Part->SetVisibility(bShow);
		}
	}
}

void UMouseCrewMesh::Dress(const FMouseCharacterAppearance& Look)
{
	if (!Wardrobe || Wardrobe->Presets.IsEmpty())
	{
		return;
	}
	const FMouseCharacterAppearance& Selected = Look.Parts.IsEmpty() ? Wardrobe->Presets[0] : Look;
	if (!Wardrobe->Accepts(Selected))
	{
		return;
	}
	for (UMeshComponent* Old : Modules)
	{
		if (IsValid(Old))
		{
			Old->DestroyComponent();
		}
	}
	Modules.Reset();
	ViewParts.Reset();
	SetOwnerNoSee(true);
	SetCastHiddenShadow(true);
	FName Head;
	FColor Skin;
	for (const FMouseWear& Part : Selected.Parts)
	{
		const FMouseStyle& Style = *Wardrobe->Find(Part.Id);
		if (Style.Slot == EMouseSlot::Body)
		{
			Skin = Part.Color;
			if (Style.Garment != GetSkeletalMeshAsset())
			{
				SetSkeletalMesh(Style.Garment);
				SetAnimInstanceClass(UMouseCrewAnim::StaticClass());
			}
		}
		if (Style.Slot == EMouseSlot::Head)
		{
			Head = Part.Id;
		}
	}

	for (const FMouseWear& Part : Selected.Parts)
	{
		const FMouseStyle& Style = *Wardrobe->Find(Part.Id);
		UMeshComponent* Target = this;
		if (Style.Slot != EMouseSlot::Body)
		{
			if (Style.Garment)
			{
				auto* Follower = NewObject<USkeletalMeshComponent>(GetOwner(), NAME_None, RF_Transient);
				Follower->SetSkeletalMesh(Style.Garment);
				Follower->SetLeaderPoseComponent(this);
				Target = Follower;
			}
			else
			{
				auto* Detail = NewObject<UStaticMeshComponent>(GetOwner(), NAME_None, RF_Transient);
				Detail->SetStaticMesh(Style.Detail);
				Target = Detail;
			}
			Modules.Add(Target);
			Target->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Target->SetGenerateOverlapEvents(false);
			Target->SetCanEverAffectNavigation(false);
			Target->SetupAttachment(this, Style.Socket);
			const FTransform* Fit = Style.FitByHead.Find(Head);
			Target->SetRelativeTransform(Fit ? *Fit : Style.Offset);
			Target->bUseAttachParentBound = true;
			Target->SetOwnerNoSee(true);
			Target->SetCastHiddenShadow(true);
			Target->RegisterComponent();
		}
		const FColor Dye = Style.Slot == EMouseSlot::Head || Style.Slot == EMouseSlot::Eyes ? Skin : Part.Color;
		UMaterialInstanceDynamic* Paint = Target->CreateDynamicMaterialInstance(0, Style.Material);
		if (Paint)
		{
			Paint->SetVectorParameterValue(TEXT("Tint"), FLinearColor::FromSRGBColor(Dye));
		}
		// First-person arms share the world-space pose and dye. A separate FOV here
		// would detach fingers from the existing world-space pickup at the screen edges.
		if (GetOwner()->IsA<AMouseMouseCharacter>() && Wardrobe->ViewArms &&
			(Style.Slot == EMouseSlot::Body || Style.Slot == EMouseSlot::Gloves))
		{
			auto* View = NewObject<USkeletalMeshComponent>(GetOwner(), NAME_None, RF_Transient);
			View->SetupAttachment(this);
			View->SetSkeletalMesh(Style.Slot == EMouseSlot::Body ? Wardrobe->ViewArms : Style.Garment);
			View->SetLeaderPoseComponent(this);
			View->SetMaterial(0, Paint);
			View->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			View->SetGenerateOverlapEvents(false);
			View->SetCanEverAffectNavigation(false);
			View->bUseAttachParentBound = true;
			View->SetOnlyOwnerSee(true);
			View->SetVisibility(false);
			View->SetCastShadow(false);
			View->RegisterComponent();
			Modules.Add(View);
			ViewParts.Add(View);
		}
	}
}

AMouseCrewPreview::AMouseCrewPreview()
{
	Crew = CreateDefaultSubobject<UMouseCrewMesh>(TEXT("Crew"));
	RootComponent = Crew;
}

void AMouseCrewPreview::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	if (Crew->Wardrobe && Crew->Wardrobe->Presets.IsValidIndex(Preset))
	{
		Crew->Dress(Override.Parts.IsEmpty() ? Crew->Wardrobe->Presets[Preset] : Override);
	}
}
