// InkFold. All Rights Reserved.
//
// Tile palette for the InkFold editor's Toolbox tab: a tile set picker plus a grid view of the tile
// sheet. Click or drag to select a rectangle of tiles, which becomes the brush. Ctrl+mouse wheel zooms.
//
// Epic's STileSetSelectorViewport is not exported, so this is our own small implementation.
// Limitation (for now): assumes the tile set's tile size equals the map's tile size.

#pragma once

#include "CoreMinimal.h"
#include "Styling/SlateBrush.h"
#include "UObject/StrongObjectPtr.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/SLeafWidget.h"

class FInkFoldEditorState;
class UPaperTileSet;
class UTexture2D;
struct FAssetData;

DECLARE_DELEGATE_TwoParams(FOnInkFoldTileSelection, FIntPoint /*TopLeft*/, FIntPoint /*Dimensions*/);

//////////////////////////////////////////////////////////////////////////
// SInkFoldTileGrid

class SInkFoldTileGrid : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SInkFoldTileGrid) {}
		SLATE_EVENT(FOnInkFoldTileSelection, OnSelection)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

	void SetTileSet(UPaperTileSet* InTileSet);

	/** H10: shows a highlight rectangle (tile-set tile coordinates) without firing OnSelection. Zero size = no highlight. */
	void SetSelectionRect(FIntPoint TopLeft, FIntPoint Dimensions);

	// SWidget interface
	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;
	virtual FVector2D ComputeDesiredSize(float LayoutScaleMultiplier) const override;
	virtual FReply OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;
	virtual FReply OnMouseButtonUp(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;
	virtual FReply OnMouseMove(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;
	virtual FReply OnMouseWheel(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;

private:
	bool TileAtPosition(const FGeometry& Geometry, const FPointerEvent& MouseEvent, FIntPoint& OutTile) const;
	void UpdateSelection();

	TWeakObjectPtr<UPaperTileSet> TileSet;
	TStrongObjectPtr<UTexture2D> Texture;   // keeps the sheet alive while the brush references it
	FSlateBrush Brush;

	float Zoom = 1.0f;

	bool bDragging = false;
	FIntPoint DragStart = FIntPoint::ZeroValue;
	FIntPoint DragEnd = FIntPoint::ZeroValue;
	FIntPoint SelectionTopLeft = FIntPoint::ZeroValue;
	FIntPoint SelectionDimensions = FIntPoint::ZeroValue;

	FOnInkFoldTileSelection OnSelection;
};

//////////////////////////////////////////////////////////////////////////
// SInkFoldTilePalette

class SInkFoldTilePalette : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SInkFoldTilePalette) {}
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs, TSharedRef<FInkFoldEditorState> InState);

private:
	FString GetTileSetPath() const;
	void OnTileSetChanged(const FAssetData& AssetData);
	void OnGridSelection(FIntPoint TopLeft, FIntPoint Dimensions);
	void OnStateChanged();

	TSharedPtr<FInkFoldEditorState> State;
	TSharedPtr<SInkFoldTileGrid> Grid;
	TWeakObjectPtr<UPaperTileSet> ShownTileSet;
};
