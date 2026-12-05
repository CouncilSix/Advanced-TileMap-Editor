// InkFold. All Rights Reserved.
//
// Phase H1: Map Doctor. READ-ONLY lint of a UPaperTileMap: Run() inspects, never modifies, never opens a
// transaction. Issues are plain data (code, severity, layer, counts) so tests assert on those, not on text;
// Describe() turns an issue into the line shown in the UI.
//
// Checks (decision H-5): standard role layers missing / plain / wrong role / out of order; tiles whose tile set
// is gone; tiles whose index is outside their tile set; layer size different from the map; empty layers;
// layers that collide but hold no tiles.

#pragma once

#include "CoreMinimal.h"
#include "InkFoldTileLayerRole.h"

class UPaperTileMap;

enum class EInkFoldDoctorSeverity : uint8
{
	Info,
	Warning,
	Error
};

enum class EInkFoldDoctorCode : uint8
{
	NoLayers,
	NullLayer,
	MissingStandardLayer,
	PlainStandardLayer,
	WrongRole,
	LayersOutOfOrder,
	DanglingTileSet,
	TileOutOfRange,
	LayerSizeMismatch,
	EmptyLayer,
	CollidesButEmpty
};

struct FInkFoldDoctorIssue
{
	EInkFoldDoctorCode Code = EInkFoldDoctorCode::NoLayers;
	EInkFoldDoctorSeverity Severity = EInkFoldDoctorSeverity::Info;
	int32 LayerIndex = INDEX_NONE;          // index into TileLayers, INDEX_NONE for map-level or "layer missing"
	FString LayerName;                      // layer name, or the standard name that is missing
	FString OtherName;                      // LayersOutOfOrder: the standard layer this one should be below
	int32 Count = 0;                        // number of offending cells
	FIntPoint FirstCell = FIntPoint(-1, -1);// first offending cell (row-major)
	FIntPoint LayerSize = FIntPoint::ZeroValue;
	FIntPoint MapSize = FIntPoint::ZeroValue;
};

namespace InkFoldDoctor
{
	struct FStandardLayer
	{
		const TCHAR* Name;
		EInkFoldTileLayerRole Role;
	};

	/** Standard layers top to bottom. A test checks this table against what Ensure Default Layers creates. */
	INKFOLDTILEMAPEDITOR_API TArrayView<const FStandardLayer> GetStandardLayers();

	/** Errors first, then warnings, then notes; stable inside a severity. Null map = no issues. */
	INKFOLDTILEMAPEDITOR_API TArray<FInkFoldDoctorIssue> Run(const UPaperTileMap* Map);

	INKFOLDTILEMAPEDITOR_API FText Describe(const FInkFoldDoctorIssue& Issue);
}
