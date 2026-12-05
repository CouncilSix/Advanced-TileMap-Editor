// InkFold. All Rights Reserved.
//
// H10 (polish backlog item 1): a small widget that draws ONE tile (a sub-rectangle of the tile set's sheet
// texture) so the Find & Replace tab can show the tiles instead of describing them in text.
//
// How it stays current: it does not use a Slate attribute. It asks a getter on every paint and repaints when
// FInkFoldEditorState::OnChanged fires (Find / Replace-with / brush edits all broadcast it, [V] source), the same
// pattern SInkFoldTilePalette uses. The delegate is bound with AddSP, so it unbinds when the widget dies.
//
// Limits (shown as text next to it by the caller): flip flags are NOT drawn (the preview shows the unflipped tile);
// an empty or invalid tile is drawn as an empty framed box.
// Draws a brush built per paint: no texture is kept alive by this widget (the tile set in the state's GC report does it).

#pragma once

#include "CoreMinimal.h"
#include "PaperTileLayer.h"   // FPaperTileInfo
#include "Widgets/SLeafWidget.h"

class FInkFoldEditorState;

class SInkFoldTilePreview : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SInkFoldTilePreview)
		: _PreviewSize(32.0f)
	{}
		/** Width and height of the box in Slate units. */
		SLATE_ARGUMENT(float, PreviewSize)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs, TSharedRef<FInkFoldEditorState> InState, TFunction<FPaperTileInfo()> InGetTile);

	// SWidget interface
	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;
	virtual FVector2D ComputeDesiredSize(float LayoutScaleMultiplier) const override;

private:
	void OnStateChanged();

	TSharedPtr<FInkFoldEditorState> StateRef;
	TFunction<FPaperTileInfo()> GetTileInfo;
	float BoxSize = 32.0f;
};
