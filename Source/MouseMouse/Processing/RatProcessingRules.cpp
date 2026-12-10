#include "Processing/RatProcessingRules.h"

int32 URatProcessingRules::CalculateRatChipYield(const FCapturedRatBodyData& Body, ERatCapturedLifeState AcceptedLifeState) const
{
	if (!Body.IsValid() || (AcceptedLifeState != ERatCapturedLifeState::Alive && AcceptedLifeState != ERatCapturedLifeState::Dead))
	{
		return 0;
	}

	return static_cast<int32>(FMath::Min<int64>(MAX_int32,
		static_cast<int64>(FMath::Max(1, FixedChipYield)) * Body.GetRewardMultiplier()));
}
