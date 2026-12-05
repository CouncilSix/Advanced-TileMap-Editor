// InkFold. All Rights Reserved.

#include "InkFoldTileReplace.h"

#include "InkFoldStroke.h"
#include "InkFoldTileSelection.h"

InkFoldReplace::FPlan InkFoldReplace::PlanReplace(const UPaperTileLayer* Layer, const FPaperTileInfo& From, const FPaperTileInfo& To, const FInkFoldTileSelection* Clip)
{
	FPlan Plan;

	if (!From.IsValid())
	{
		Plan.Outcome = EOutcome::NoSource;
		return Plan;
	}

	// An invalid "To" (null set, or index -1) means "empty cell".
	const FPaperTileInfo Target = To.IsValid() ? To : FPaperTileInfo();
	if (From == Target)
	{
		Plan.Outcome = EOutcome::SameTile;
		return Plan;
	}

	if (!Layer)
	{
		Plan.Outcome = EOutcome::NoMatch;
		return Plan;
	}

	const int32 Width = Layer->GetLayerWidth();
	const int32 Height = Layer->GetLayerHeight();

	const bool bClip = Clip && !Clip->IsEmpty();
	if (bClip && !Clip->IsCompatibleWith(Width, Height))
	{
		Plan.Outcome = EOutcome::StaleClip;
		return Plan;
	}

	for (int32 Y = 0; Y < Height; ++Y)
	{
		for (int32 X = 0; X < Width; ++X)
		{
			if (Layer->GetCell(X, Y) == From && (!bClip || Clip->Contains(X, Y)))
			{
				Plan.Cells.Add(FIntPoint(X, Y));
			}
		}
	}

	Plan.Outcome = Plan.Cells.Num() > 0 ? EOutcome::Apply : EOutcome::NoMatch;
	return Plan;
}

int32 InkFoldReplace::ApplyPlan(FInkFoldStroke& Stroke, const FPlan& Plan, const FPaperTileInfo& To)
{
	const FPaperTileInfo Target = To.IsValid() ? To : FPaperTileInfo();

	int32 NumChanged = 0;
	for (const FIntPoint& Cell : Plan.Cells)
	{
		if (Stroke.SetCell(Cell.X, Cell.Y, Target))
		{
			++NumChanged;
		}
	}
	return NumChanged;
}
