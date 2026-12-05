// InkFold. All Rights Reserved.
//
// Pure tile-coordinate generators for the Line / Rectangle / Ellipse tools.
// No UObjects, no editor state: each returns the cells a shape covers, in
// row-major order (Line: from A to B). Corners may be given in any order.
//
// Phase E1: drag-modifier helpers (constrain / from-centre), also pure.

#pragma once

#include "CoreMinimal.h"

namespace InkFoldTileShapes
{
	/** Bresenham line, both endpoints included, ordered from A to B. */
	INKFOLDTILEMAPEDITOR_API TArray<FIntPoint> Line(FIntPoint A, FIntPoint B);

	/** Border cells of the rectangle with opposite corners A and B (inclusive). */
	INKFOLDTILEMAPEDITOR_API TArray<FIntPoint> RectangleOutline(FIntPoint A, FIntPoint B);

	/** Every cell of the rectangle with opposite corners A and B (inclusive). */
	INKFOLDTILEMAPEDITOR_API TArray<FIntPoint> RectangleFilled(FIntPoint A, FIntPoint B);

	/** Cells whose centres lie inside the ellipse inscribed in the rectangle A..B (inclusive). */
	INKFOLDTILEMAPEDITOR_API TArray<FIntPoint> EllipseFilled(FIntPoint A, FIntPoint B);

	/** Cells of EllipseFilled that touch (4-neighbour) a cell outside the ellipse. */
	INKFOLDTILEMAPEDITOR_API TArray<FIntPoint> EllipseOutline(FIntPoint A, FIntPoint B);

	//////////////////////////////////////////////////////////////////////////
	// Drag modifiers (Phase E1)

	/**
	 * Square constrain: moves Cursor so the inclusive box Anchor..Result is square. Side = max(|dx|,|dy|),
	 * each axis keeps the direction of the drag (a zero delta counts as positive). Used for Shift on
	 * Rectangle (square) and Ellipse (circle).
	 */
	INKFOLDTILEMAPEDITOR_API FIntPoint ConstrainSquare(FIntPoint Anchor, FIntPoint Cursor);

	/**
	 * 45-degree constrain for lines: snaps the drag direction to horizontal, vertical or diagonal.
	 * Horizontal if 2*|dy| < |dx|, vertical if 2*|dx| < |dy|, otherwise diagonal of length max(|dx|,|dy|).
	 */
	INKFOLDTILEMAPEDITOR_API FIntPoint Constrain45(FIntPoint Anchor, FIntPoint Cursor);

	/**
	 * From-centre: Centre is the press cell. Outputs the two opposite corners of the box centred on it
	 * that reaches Cursor (odd width/height, symmetric about Centre).
	 */
	INKFOLDTILEMAPEDITOR_API void FromCentre(FIntPoint Centre, FIntPoint Cursor, FIntPoint& OutA, FIntPoint& OutB);

	/**
	 * Corners for Rectangle / Ellipse while dragging. Order of operations: square-constrain (if bConstrain),
	 * then from-centre (if bFromCentre). With neither, returns Anchor and Cursor unchanged.
	 */
	INKFOLDTILEMAPEDITOR_API void ResolveDragBox(FIntPoint Anchor, FIntPoint Cursor, bool bConstrain, bool bFromCentre, FIntPoint& OutA, FIntPoint& OutB);

	/**
	 * Endpoints for the Line tool while dragging: 45-degree constrain (if bConstrain), then from-centre
	 * (if bFromCentre, so the line passes through Anchor with Anchor as its midpoint).
	 */
	INKFOLDTILEMAPEDITOR_API void ResolveLineEnds(FIntPoint Anchor, FIntPoint Cursor, bool bConstrain, bool bFromCentre, FIntPoint& OutA, FIntPoint& OutB);
}
