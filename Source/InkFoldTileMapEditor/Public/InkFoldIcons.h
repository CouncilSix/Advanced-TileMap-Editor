// InkFold. All Rights Reserved.
//
// Phase H8: the icon TABLE and the pure rules around it. No Slate, no UObjects, no file access.
// Replaces the H6 version (the H6 FToolIcon table is gone: 11 tools became 36 icon ids).
//
// One row per icon id. Brush name: tools keep "<commands context>.<command name>" (what FInkFoldCommands asks
// for); every other id is "InkFoldIcon.<Id>". Files live in <Plugin>/Resources/Icons/InkFold_<Id>.png (or .svg).
// Ids with a large variant (tools, header) also look for InkFold_<Id>@2x.png (2x the base size).
// Source priority per icon (decision H8-1): icon set asset (H8b) > PNG > SVG > nothing (text fallback, convention 34).

#pragma once

#include "CoreMinimal.h"

namespace InkFoldIcons
{
	/** Must equal the context name FInkFoldCommands passes to TCommands (InkFoldCommands.h). */
	inline constexpr const TCHAR* CommandsContextName = TEXT("InkFoldTileMapEditor");

	/** The plugin's name as the plugin manager knows it (verified in H6). */
	inline constexpr const TCHAR* PluginName = TEXT("InkFoldTileMapEditor");

	inline constexpr const TCHAR* IconBrushPrefix = TEXT("InkFoldIcon.");

	/** Size in pixels of the tag marker badge drawn on palette tiles. */
	inline constexpr int32 TagBadgeSize = 8;

	enum class EIconGroup : uint8
	{
		Tool,
		LayerState,
		LayerAction,
		SelectionOp,
		ShapeFill,
		Transform,
		Header,
		Marker
	};

	struct FIconSpec
	{
		const TCHAR* Id;            // also the UPROPERTY name in UInkFoldIconSet
		const TCHAR* CommandName;   // non-null only for tool icons (the FInkFoldCommands member name)
		EIconGroup Group;
		int32 Size;                 // author-at size in pixels (square)
		bool bHasLargeVariant;      // also registers a 2x brush (and looks for @2x.png)
	};

	INKFOLDTILEMAPEDITOR_API TArrayView<const FIconSpec> GetIconSpecs();

	/** Null if the id is unknown. */
	INKFOLDTILEMAPEDITOR_API const FIconSpec* FindSpec(const TCHAR* Id);

	/** Style brush name of the BASE brush (the large one for ids with a large variant; ".Small" is the 1x one). */
	INKFOLDTILEMAPEDITOR_API FString BrushNameFor(const FIconSpec& Spec);

	/** "Icons/InkFold_<Id>" (relative to <Plugin>/Resources, no extension). */
	INKFOLDTILEMAPEDITOR_API FString FileStemFor(const FIconSpec& Spec);

	enum class EIconSource : uint8
	{
		None,
		IconSet,
		Png,
		Svg
	};

	/** Priority: icon set texture, then PNG, then SVG, else None. */
	INKFOLDTILEMAPEDITOR_API EIconSource ChooseSource(bool bIconSetHasTexture, bool bPngExists, bool bSvgExists);

	/** Reads width/height from the first 24 bytes of a PNG (signature + IHDR). False if it is not a PNG header or a size is 0. */
	INKFOLDTILEMAPEDITOR_API bool ReadPngSize(TArrayView<const uint8> Bytes, FIntPoint& OutSize);

	enum class EFileCheck : uint8
	{
		Ok,
		Missing,
		Unreadable,
		WrongSize
	};

	INKFOLDTILEMAPEDITOR_API EFileCheck CheckFile(FIntPoint Expected, bool bExists, bool bSizeKnown, FIntPoint Actual);
	/**
	 * H9e: true if a PNG of this size is accepted for an icon authored at BaseSize: square, and either BaseSize or
	 * 2 x BaseSize (a 32x32 file drawn at 0.5x is the user's preferred look). Used by InkFold.IconCheck.
	 */
	INKFOLDTILEMAPEDITOR_API bool IsAcceptedPngSize(FIntPoint Actual, int32 BaseSize);

	/** Top-right corner badge for a palette tile (all values in widget pixels). False if the tile is too small for a badge. */
	INKFOLDTILEMAPEDITOR_API bool TagBadgePosition(float TileX, float TileY, float TileW, float TileH, FVector2f& OutPosition);

	/** Icon id of the shape-fill toggles: RectFilled / RectOutline / OvalFilled / OvalOutline (decision H8-4, user-stated: four icons). */
	INKFOLDTILEMAPEDITOR_API const TCHAR* ShapeIconId(bool bOval, bool bFilled);
}
