// InkFold. All Rights Reserved.

#include "InkFoldLayerOps.h"

int32 InkFoldLayerOps::PlanSelectRelative(int32 NumLayers, int32 Selected, int32 Delta)
{
	if (NumLayers <= 0 || Delta == 0)
	{
		return INDEX_NONE;
	}
	if (Selected < 0 || Selected >= NumLayers)
	{
		return 0;
	}

	const int32 Target = Selected + Delta;
	return (Target >= 0 && Target < NumLayers) ? Target : INDEX_NONE;
}

InkFoldLayerOps::FMovePlan InkFoldLayerOps::PlanMove(int32 NumLayers, int32 Selected, int32 Delta)
{
	FMovePlan Plan;
	if (NumLayers <= 0 || Selected < 0 || Selected >= NumLayers)
	{
		Plan.Outcome = EMoveOutcome::NoLayer;
		return Plan;
	}
	if (Delta == 0)
	{
		Plan.Outcome = EMoveOutcome::NoChange;
		return Plan;
	}

	const int32 Target = Selected + Delta;
	if (Target < 0 || Target >= NumLayers)
	{
		Plan.Outcome = EMoveOutcome::AtEdge;
		return Plan;
	}

	Plan.Outcome = EMoveOutcome::Apply;
	Plan.Target = Target;
	return Plan;
}
