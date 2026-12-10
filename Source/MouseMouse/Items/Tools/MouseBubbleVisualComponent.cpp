#include "Items/Tools/MouseBubbleVisualComponent.h"

#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

UMouseBubbleVisualComponent::UMouseBubbleVisualComponent()
{
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinderOptional<UMaterialInterface> Bubble(
		TEXT("/Game/MouseGame/Materials/M_RatBubble.M_RatBubble"));
	SetStaticMesh(Sphere.Object);
	if (UMaterialInterface* Surface = Bubble.Get())
	{
		SetMaterial(0, Surface);
	}
	SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SetGenerateOverlapEvents(false);
	SetCanEverAffectNavigation(false);
	SetCastShadow(false);
	SetAbsolute(false, false, true);
}

void UMouseBubbleVisualComponent::Resize(float Radius)
{
	SetWorldScale3D(FVector(FMath::Max(1.0f, Radius) / 50.0f));
}
