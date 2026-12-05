// InkFold. All Rights Reserved.
//
// Phase H7: PURE planning for the layer keyboard shortcuts (select above/below, move up/down).
// No UObjects, no transactions. The mode asks these functions BEFORE touching the map, so a refused or
// no-op key never opens a transaction (convention 20).
//
// Index convention (same as the map): index 0 = front/top. "Above" / "up" = a LOWER index.

#pragma once

#include "CoreMinimal.h"

namespace InkFoldLayerOps
{
	/**
	 * New selected index after moving the selection by Delta (-1 = one layer above, +1 = one below).
	 * Returns INDEX_NONE when nothing would change: no layers, Delta == 0, or the target is off either end
	 * (no wrap-around). An invalid current selection with layers present selects index 0.
	 */
	INKFOLDTILEMAPEDITOR_API int32 PlanSelectRelative(int32 NumLayers, int32 Selected, int32 Delta);

	enum class EMoveOutcome : uint8
	{
		Apply,      // swap Selected with Target
		NoLayer,    // no layers, or the selection is not a valid index
		AtEdge,     // the target would be outside the layer array
		NoChange    // Delta == 0
	};

	struct FMovePlan
	{
		EMoveOutcome Outcome = EMoveOutcome::NoLayer;
		int32 Target = INDEX_NONE;
	};

	INKFOLDTILEMAPEDITOR_API FMovePlan PlanMove(int32 NumLayers, int32 Selected, int32 Delta);
}
