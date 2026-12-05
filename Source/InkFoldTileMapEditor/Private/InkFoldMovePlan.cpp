// InkFold. All Rights Reserved.

#include "InkFoldMovePlan.h"

#include "InkFoldTileEdit.h"
#include "InkFoldTileRegion.h"
#include "InkFoldTileSelection.h"
#include "PaperTileLayer.h"

InkFoldMove::FPlan InkFoldMove::PlanMove(const UPaperTileLayer* Layer, const FInkFoldTileSelection& Selection, const FInkFoldTileRegion& Region, FIntPoint Delta, int32 GridW, int32 GridH)
{
	FPlan Plan;
	Plan.Origin = Region.GetSourceOrigin() + Delta;

	if (Delta == FIntPoint::ZeroValue)
	{
		Plan.Outcome = EOutcome::NoDelta;
		return Plan;
	}
	if (!Layer || Region.IsEmpty())
	{
		Plan.Outcome = EOutcome::NoChange;
		return Plan;
	}
	if (!InkFoldTileEdit::RegionFitsGrid(Region, Plan.Origin, GridW, GridH))
	{
		Plan.Outcome = EOutcome::OffMap;
		return Plan;
	}

	Plan.NewCells = InkFoldTileEdit::OccupiedCellsAt(Region, Plan.Origin);
	Plan.bChangesTiles = InkFoldTileEdit::WouldTransformChange(Layer, Selection, Region, Plan.Origin);

	FInkFoldTileSelection Predicted = Selection;
	Predicted.Apply(Plan.NewCells, EInkFoldSelectionOp::Replace);
	Plan.bChangesSelection = (Predicted != Selection);

	Plan.Outcome = (Plan.bChangesTiles || Plan.bChangesSelection) ? EOutcome::Apply : EOutcome::NoChange;
	return Plan;
}

bool InkFoldMove::BoundsFitGrid(const FInkFoldTileSelection& Selection, FIntPoint Delta, int32 GridW, int32 GridH)
{
	FIntRect Bounds;
	if (!Selection.GetBounds(Bounds))
	{
		return true;
	}
	return Bounds.Min.X + Delta.X >= 0 && Bounds.Min.Y + Delta.Y >= 0
		&& Bounds.Max.X + Delta.X <= GridW && Bounds.Max.Y + Delta.Y <= GridH;
}