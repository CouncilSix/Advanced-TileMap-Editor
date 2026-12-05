// InkFold. All Rights Reserved.
//
// Phase 1, Step 1 (see handoff.md): the asset-level replacement for
// ATopDownPaperTileMapActor::EnsureDefaultLayers(). That function required
// an actor placed in a level (it reads TileMap off GetRenderComponent());
// this one operates on a UPaperTileMap asset directly, so it can be driven
// from a Content Browser right-click action with no level/actor involved.

#pragma once

#include "CoreMinimal.h"

class UPaperTileMap;

namespace FInkFoldTileMapEditorUtils
{
	/**
	 * Makes sure the tile map has InkFold's standard layers, top to bottom (index 0 = front):
	 * Markers, Overhead, Wall_Decor, Walls, Shadows, Foliage, Ground_Decor, Ground, BelowGround, Background.
	 *
	 * Layers are matched by NAME (case-insensitive). An existing typed layer only gets its role
	 * corrected; a plain UPaperTileLayer with a default name is replaced in place by a UInkFoldTileLayer
	 * (tiles and settings are copied); missing layers are inserted after the previous spec's layer.
	 * Existing layers are never reordered, and the selected layer stays selected.
	 *
	 * One FScopedTransaction (one undo step); nothing to do = no transaction. Refresh: PostEditChange,
	 * a TileLayers change broadcast (the InkFold Details panel listens), and MarkRenderStateDirty on
	 * every UPaperTileMapComponent using the map.
	 *
	 * Per-role collision for NEWLY created layers only: Ground (thickness 10) and Walls (thickness 300).
	 *
	 * @return true if anything changed; false if nothing needed doing or TileMapAsset is null.
	 */
	INKFOLDTILEMAPEDITOR_API bool EnsureDefaultLayersOnAsset(UPaperTileMap* TileMapAsset);
}