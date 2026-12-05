// InkFold. All Rights Reserved.
//
// Draws the persistent tile selection as an animated ("marching ants") outline in the viewport.
// Boundary edges are computed once per selection revision, in tile-corner coordinates, so changing
// the active layer does not invalidate the cache. Very large boundaries fall back to the selection's
// bounding box so a checkerboard-style wand result cannot stall the viewport.

#pragma once

#include "CoreMinimal.h"

class FInkFoldEditorState;
class FInkFoldTileSelection;
class FPrimitiveDrawInterface;
class UPaperTileMap;

class FInkFoldSelectionOverlay
{
public:
	/** Draws the outline. Cheap when nothing is selected. */
	void Draw(const FInkFoldEditorState& State, UPaperTileMap* Map, const FTransform& ComponentToWorld, int32 LayerIndex, FPrimitiveDrawInterface* PDI);

private:
	struct FEdge
	{
		int32 X0;
		int32 Y0;
		int32 X1;
		int32 Y1;
	};

	void Rebuild(const FInkFoldTileSelection& Selection);

	/** Above this many boundary edges the overlay draws only the bounding box. */
	static constexpr int32 MaxEdges = 40000;

	TArray<FEdge> Edges;
	bool bUsingBoundsFallback = false;
	int32 CachedRevision = -1;
};
