// InkFold. All Rights Reserved.
//
// H10 (polish backlog item 3): PURE logic that works out which rectangle of the tile palette the current brush
// corresponds to, so the palette can show its highlight again when the Tile Palette tab is reopened (the brush
// lives in FInkFoldEditorState and survives; the grid widget is rebuilt and used to forget its highlight).
//
// Deriving the rectangle FROM THE BRUSH (instead of storing a second copy of it) has two benefits: there is no
// extra state that can go stale, and a tile picked with Pick (I) from the map also lights up in the palette when
// it belongs to the shown tile set. Flip flags are ignored (GetTileIndex strips them).
//
// Nothing here touches the asset, opens a transaction or draws anything.

#pragma once

#include "CoreMinimal.h"

struct FInkFoldBrush;
class UPaperTileSet;

namespace InkFoldPalette
{
	/**
	 * Indices: row-major, Width x Height, each entry the tile index INSIDE the shown tile set, or INDEX_NONE for an
	 * empty cell / a tile of another set. Succeeds only if the cells form exactly the rectangle of consecutive
	 * tile-set cells whose top-left is the first entry and that fits CountX x CountY. On failure the outputs are untouched.
	 */
	INKFOLDTILEMAPEDITOR_API bool DeriveSelection(const TArray<int32>& Indices, int32 Width, int32 Height, int32 CountX, int32 CountY, FIntPoint& OutTopLeft, FIntPoint& OutDimensions);

	/** Same, for a real brush and tile set. False for a null set, an invalid brush, or a brush that is not a plain rectangle of that set's tiles. */
	INKFOLDTILEMAPEDITOR_API bool DeriveSelectionForBrush(const FInkFoldBrush& Brush, const UPaperTileSet* TileSet, FIntPoint& OutTopLeft, FIntPoint& OutDimensions);
}
