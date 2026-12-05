// InkFold. All Rights Reserved.
//
// Phase H1: Find & Replace tile. PURE planning (reads a layer, writes nothing) plus one helper that
// writes the plan through an open FInkFoldStroke. The mode decides BEFORE opening the stroke whether
// anything would change (convention 20), so a no-op never creates an undo entry.
//
// Rules (decisions H-1..H-4, recommended defaults, adopted on "continue"):
//  - Scope: one layer (the active layer).
//  - Match: EXACT packed tile, flip flags included (same rule as the Magic Wand, D6). "Find" must be a real tile.
//  - Clip: if the selection is non-empty, only selected cells are replaced.
//  - "Replace with" may be empty (= remove that tile from the layer).

#pragma once

#include "CoreMinimal.h"
#include "PaperTileLayer.h"   // FPaperTileInfo

class FInkFoldStroke;
class FInkFoldTileSelection;

namespace InkFoldReplace
{
	enum class EOutcome : uint8
	{
		Apply,        // at least one cell would change
		NoSource,     // "Find" is empty / not a valid tile
		SameTile,     // Find == Replace-with: nothing to do
		NoMatch,      // Find does not occur (inside the clip, if any)
		StaleClip     // a non-empty selection whose size does not match the layer
	};

	struct FPlan
	{
		EOutcome Outcome = EOutcome::NoMatch;
		TArray<FIntPoint> Cells;   // row-major cells that hold the Find tile (already clipped)
	};

	/** Clip may be null. An empty clip means "no clip". */
	INKFOLDTILEMAPEDITOR_API FPlan PlanReplace(const UPaperTileLayer* Layer, const FPaperTileInfo& From, const FPaperTileInfo& To, const FInkFoldTileSelection* Clip);

	/** Writes To (an invalid To is normalised to an empty cell) into every planned cell. Returns how many cells changed. */
	INKFOLDTILEMAPEDITOR_API int32 ApplyPlan(FInkFoldStroke& Stroke, const FPlan& Plan, const FPaperTileInfo& To);
}
