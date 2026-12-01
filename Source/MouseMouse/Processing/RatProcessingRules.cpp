#include "Processing/RatProcessingRules.h"

int32 URatProcessingRules::CalculateRatChipYield(const FCapturedRatBodyData& Body, ERatCapturedLifeState AcceptedLifeState) const
{
	if (!Body.IsValid() || (AcceptedLifeState != ERatCapturedLifeState::Alive && AcceptedLifeState != ERatCapturedLifeState::Dead))
	{
		return 0;
	}

	return FMath::Max(1, FixedChipYield);
}
