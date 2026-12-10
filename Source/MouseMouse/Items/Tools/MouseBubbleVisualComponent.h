#pragma once

#include "Components/StaticMeshComponent.h"
#include "MouseBubbleVisualComponent.generated.h"

/** Collision-free visual shared by the projectile, rats, and packed props. */
UCLASS()
class MOUSEMOUSE_API UMouseBubbleVisualComponent : public UStaticMeshComponent
{
	GENERATED_BODY()

public:
	UMouseBubbleVisualComponent();
	void Resize(float Radius);
};
