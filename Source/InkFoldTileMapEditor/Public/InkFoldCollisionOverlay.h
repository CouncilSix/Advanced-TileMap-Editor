// InkFold. All Rights Reserved.
//
// Phase H11: collision overlay. PURE planning of which cells of a layer should be highlighted. Nothing here
// draws, touches the editor state, opens a transaction or writes to the asset.
//
// Rule (user-stated defaults): a cell is highlighted when its tile carries collision shapes in the TILE SET
// (FPaperTileMetadata::HasCollision) AND the layer itself generates collision (UPaperTileLayer::GetLayerCollides).
// Only the selected layer is ever planned (the mode decides that; this file plans one layer).
//
// Cells are returned as horizontal RUNS (one rectangle per unbroken stretch in a row), so a 100x100 map needs a
// few hundred canvas draws at most instead of up to 10,000.
//
// Not covered here: the map-level collision domain (UPaperTileMap::GetSpriteCollisionDomain). The overlay shows
// "tile and layer say collide", not "the map will really build collision" [I].

#pragma once

#include "CoreMinimal.h"
#include "PaperTileLayer.h"   // FPaperTileInfo

namespace InkFoldCollision
{
	/** One row segment: cells X0 .. X1-1 on row Y (X1 exclusive). */
	struct FRun
	{
		int32 Y = 0;
		int32 X0 = 0;
		int32 X1 = 0;
	};

	/**
	 * Row-major runs of the cells for which CellHasCollision is true. A layer that does not collide, or a grid with
	 * no cells, gives no runs. CellHasCollision is only ever called with 0 <= X < Width and 0 <= Y < Height.
	 */
	INKFOLDTILEMAPEDITOR_API TArray<FRun> PlanRuns(int32 Width, int32 Height, bool bLayerCollides, TFunctionRef<bool(int32, int32)> CellHasCollision);

	/** True if the cell holds a valid tile whose tile set has collision shapes for that tile index (flip flags ignored). */
	INKFOLDTILEMAPEDITOR_API bool TileHasCollision(const FPaperTileInfo& Cell);

	/** PlanRuns for a real layer. Null layer = no runs. */
	INKFOLDTILEMAPEDITOR_API TArray<FRun> PlanForLayer(const UPaperTileLayer* Layer);
}
