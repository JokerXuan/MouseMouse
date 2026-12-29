#include "Player/MouseAppearance.h"

TConstArrayView<FColor> UMouseWardrobe::Palette()
{
	static const FColor Colors[] = {
		FColor(255,241,210), FColor(255,206,32), FColor(255,132,44), FColor(238,65,63),
		FColor(255,151,179), FColor(189,141,246), FColor(105,78,178), FColor(59,130,231),
		FColor(64,211,221), FColor(29,130,125), FColor(133,210,96), FColor(120,71,54),
		FColor(35,55,87), FColor(44,32,47)
	};
	return Colors;
}

const FMouseWear* UMouseWardrobe::Equipped(const FMouseCharacterAppearance& Look, EMouseSlot Slot) const
{
	return Look.Parts.FindByPredicate([&](const FMouseWear& Part)
	{
		const FMouseStyle* Style = Find(Part.Id);
		return Style && Style->Slot == Slot;
	});
}

bool UMouseWardrobe::Select(FMouseCharacterAppearance& Look, EMouseSlot Slot, FName Id) const
{
	const FMouseStyle* Choice = Find(Id);
	if (!Id.IsNone() && (!Choice || Choice->Slot != Slot))
	{
		return false;
	}

	// Check both directions: e.g. beard excludes nose, nose need not list beard.
	FMouseCharacterAppearance Next = Look;
	Next.Parts.RemoveAll([&](const FMouseWear& Part)
	{
		const FMouseStyle* Old = Find(Part.Id);
		return Old && (Old->Slot == Slot || (Choice &&
			(Old->Excludes.Contains(Slot) || Choice->Excludes.Contains(Old->Slot))));
	});
	if (Choice)
	{
		const FMouseWear* Existing = Equipped(Look, Slot);
		FMouseWear Wear{Id};
		if (Existing)
		{
			Wear.Color = Existing->Color;
		}
		else
		{
			// Borrow the authored dye when equipping an optional part for the first time.
			for (const auto& Sample : Presets)
			{
				if (const auto* Match = Sample.Parts.FindByPredicate([Id](const auto& Part){ return Part.Id == Id; }))
				{
					Wear.Color = Match->Color;
					break;
				}
			}
		}
		Next.Parts.Add(Wear);
	}
	if (!Accepts(Next))
	{
		return false;
	}
	Look = MoveTemp(Next);
	return true;
}

bool UMouseWardrobe::Dye(FMouseCharacterAppearance& Look, EMouseSlot Slot, FColor Color) const
{
	if (Color.A != 255 || !Accepts(Look) || Slot == EMouseSlot::Head ||
		Slot == EMouseSlot::Eyes || Slot == EMouseSlot::Mouth)
	{
		return false;
	}
	for (auto& Part : Look.Parts)
	{
		if (Find(Part.Id)->Slot == Slot)
		{
			Part.Color = Color;
			return true;
		}
	}
	return false;
}

bool UMouseWardrobe::Randomize(FMouseCharacterAppearance& Look, FRandomStream& Random) const
{
	if (Presets.IsEmpty() || !Accepts(Presets[0]))
	{
		return false;
	}
	FMouseCharacterAppearance Next = Presets[0];
	TArray<EMouseSlot> Optional;
	for (const FMouseStyle& Style : Styles)
	{
		if (Style.Slot >= EMouseSlot::Nose)
		{
			Optional.AddUnique(Style.Slot);
		}
	}
	for (auto Slot : Optional)
	{
		Select(Next, Slot, NAME_None);
	}
	TArray<EMouseSlot> Order;
	for (const FMouseWear& Part : Next.Parts)
	{
		Order.Add(Find(Part.Id)->Slot);
	}
	// Choose a legal part per slot, visiting optional slots in a different order each time.
	while (!Optional.IsEmpty())
	{
		const int32 Index = Random.RandRange(0, Optional.Num() - 1);
		if (Random.FRand() < .55f)
		{
			Order.Add(Optional[Index]);
		}
		Optional.RemoveAtSwap(Index);
	}
	for (auto Slot : Order)
	{
		TArray<FName> Choices;
		for (const FMouseStyle& Choice : Styles)
		{
			if (Choice.Slot == Slot && !Next.Parts.ContainsByPredicate([&](const auto& Worn)
			{
				const FMouseStyle& Other = *Find(Worn.Id);
				return Other.Slot != Slot && (Choice.Excludes.Contains(Other.Slot) || Other.Excludes.Contains(Slot));
			}))
			{
				Choices.Add(Choice.Id);
			}
		}
		if (!Choices.IsEmpty())
		{
			Select(Next, Slot, Choices[Random.RandRange(0, Choices.Num()-1)]);
		}
		if (Slot == EMouseSlot::Body || Slot == EMouseSlot::Hair || Slot == EMouseSlot::Upper ||
			Slot == EMouseSlot::Lower || Slot == EMouseSlot::Shoes || Slot == EMouseSlot::Gloves || Slot >= EMouseSlot::Hat)
		{
			Dye(Next, Slot, Palette()[Random.RandRange(0, Palette().Num()-1)]);
		}
	}
	if (!Accepts(Next))
	{
		return false;
	}
	Look = MoveTemp(Next);
	return true;
}
