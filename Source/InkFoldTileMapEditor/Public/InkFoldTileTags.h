// InkFold. All Rights Reserved.
//
// Phase H4: tile tags. A tag is the stock per-tile `FPaperTileMetadata::UserDataName` of Paper2D's UPaperTileSet
// (decision H4-1): ONE tag per tile, saved in the tile set asset, no new Runtime type.
//
// Two layers in this header:
//  1. PURE planning (NormalizeTag, PlanSetTag, PlanSelectByTag). They take lookup lambdas and touch no UObject,
//     so tests need no tile sheet texture. They decide BEFORE any transaction opens whether anything would change
//     (convention 20).
//  2. Thin tile-set helpers (GetTileTag, PlanSetTagForSet, ApplyTag) over the exported Paper2D accessors
//     GetTileUserData / GetTileMetadata / GetMutableTileMetadata (PAPER2D_API, [V] PaperTileSet.h).
//
// ApplyTag does NOT open a transaction and does NOT call PostEditChange: the caller owns one FScopedTransaction.
// PostEditChange is deliberately avoided: UPaperTileSet::PostEditChangeProperty re-registers EVERY tile map
// component, and metadata does not affect rendering (decision H4-3).
// A tag applies to the tile INDEX only: flip flags are ignored (GetTileIndex strips them).

#pragma once

#include "CoreMinimal.h"
#include "PaperTileLayer.h"   // FPaperTileInfo

class UPaperTileSet;

namespace InkFoldTileTags
{
	constexpr int32 MaxTagLength = 64;

	/** Trims the text and stores it as an FName (case-insensitive). Empty or blank = NAME_None (= "no tag"). Longer than MaxTagLength is cut. */
	INKFOLDTILEMAPEDITOR_API FName NormalizeTag(const FString& Text);

	//////////////////////////////////////////////////////////////////////////
	// Set / clear a tag on tiles of one tile set

	enum class ESetTagOutcome : uint8
	{
		Apply,      // at least one tile would change
		NoTiles,    // no usable tile index (empty list, or every index out of range)
		NoChange    // every usable tile already carries NewTag
	};

	struct FSetTagPlan
	{
		ESetTagOutcome Outcome = ESetTagOutcome::NoTiles;
		TArray<int32> TileIndices;   // unique indices that WOULD change, first-appearance order
	};

	/** Indices outside 0..TileCount-1 and duplicates are ignored. NewTag == NAME_None means "clear". */
	INKFOLDTILEMAPEDITOR_API FSetTagPlan PlanSetTag(const TArray<int32>& TileIndices, int32 TileCount, FName NewTag, TFunctionRef<FName(int32)> GetCurrentTag);

	//////////////////////////////////////////////////////////////////////////
	// Select cells by tag

	enum class ESelectByTagOutcome : uint8
	{
		Apply,      // at least one cell matches
		NoTag,      // the tag is NAME_None: there is nothing to look for
		NoMatch     // no cell carries the tag
	};

	struct FSelectByTagPlan
	{
		ESelectByTagOutcome Outcome = ESelectByTagOutcome::NoMatch;
		TArray<FIntPoint> Cells;   // row-major
	};

	/** Only valid (non-empty) tiles can match. */
	INKFOLDTILEMAPEDITOR_API FSelectByTagPlan PlanSelectByTag(int32 Width, int32 Height, TFunctionRef<FPaperTileInfo(int32, int32)> GetCell, TFunctionRef<FName(const FPaperTileInfo&)> GetTag, FName Tag);

	//////////////////////////////////////////////////////////////////////////
	// Tile set access

	/** The tag of the tile (NAME_None for an empty cell, or a tile with no tag / no metadata). */
	INKFOLDTILEMAPEDITOR_API FName GetTileTag(const FPaperTileInfo& Info);

	/** PlanSetTag against a real tile set; indices without metadata are dropped so ApplyTag always writes what the plan says. */
	INKFOLDTILEMAPEDITOR_API FSetTagPlan PlanSetTagForSet(const UPaperTileSet* TileSet, const TArray<int32>& TileIndices, FName NewTag);

	/** Writes Tag into every planned tile. Calls Modify() (undo + dirty) but opens no transaction and calls no PostEditChange. Returns tiles written. */
	INKFOLDTILEMAPEDITOR_API int32 ApplyTag(UPaperTileSet* TileSet, const FSetTagPlan& Plan, FName Tag);
}
