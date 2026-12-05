// InkFold. All Rights Reserved.
//
// F5b: pure planning for "move the selected tiles by Delta" (used by the Move tool; the same
// decisions arrow-key nudge makes). Nothing here writes to a layer or touches the editor state, so
// the caller can decide BEFORE opening a transaction whether anything would change (convention 20).

#pragma once

#include "CoreMinimal.h"

class FInkFoldTileRegion;
class FInkFoldTileSelection;
class UPaperTileLayer;

namespace InkFoldMove
{
	enum class EOutcome : uint8
	{
		Apply,      // something would change: write tiles and/or move the selection
		NoDelta,    // Delta is (0,0)
		OffMap,     // an occupied cell would leave the map: refuse, never destroy tiles
		NoChange    // nothing to move (empty region / layer) or nothing would change
	};

	struct FPlan
	{
		EOutcome Outcome = EOutcome::NoChange;
		FIntPoint Origin = FIntPoint::ZeroValue;   // where the region's top-left lands
		TArray<FIntPoint> NewCells;                // occupied cells after the move (the new selection)
		bool bChangesTiles = false;
		bool bChangesSelection = false;
	};

	/** Region = capture of Selection on Layer. Delta in tiles. Grid = map size. */
	INKFOLDTILEMAPEDITOR_API FPlan PlanMove(const UPaperTileLayer* Layer, const FInkFoldTileSelection& Selection, const FInkFoldTileRegion& Region, FIntPoint Delta, int32 GridW, int32 GridH);

	/** True if the selection's bounding box, shifted by Delta, stays inside GridW x GridH (cheap; used for the drag preview colour). */
	INKFOLDTILEMAPEDITOR_API bool BoundsFitGrid(const FInkFoldTileSelection& Selection, FIntPoint Delta, int32 GridW, int32 GridH);
}