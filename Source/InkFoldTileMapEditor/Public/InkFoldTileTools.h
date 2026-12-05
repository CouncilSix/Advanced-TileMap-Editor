// InkFold. All Rights Reserved.
//
// Tool abstraction for the InkFold editing mode. A tool never owns the viewport or the mode: it is
// handed a context (map, layer, the current stroke, editor state) and a tile cell, and edits only
// through the stroke, which guarantees one undo step per drag.
//
// Interaction model (Phase D2):
//   press   -> OnPress
//   drag    -> OnDrag      (only if TracksDrag())
//   release -> OnRelease   (commit)   or   OnCancel (Esc)
// A tool that ModifiesMap() gets a stroke (one transaction). A selection tool does not: it changes the
// editor-transient selection mask and never touches the asset.

#pragma once

#include "CoreMinimal.h"
#include "InkFoldEditorState.h"
#include "InkFoldTileSelection.h"

class FInkFoldStroke;
class UPaperTileLayer;
class UPaperTileMap;

/** Modifier keys at the moment of mouse-down. */
struct FInkFoldModifiers
{
	bool bShift = false;
	bool bAlt = false;
	bool bCtrl = false;
};

/** Cells a tool wants outlined while it is being dragged (e.g. a marquee rubber band). */
struct FInkFoldToolPreview
{
	TArray<FIntPoint> Cells;
	FLinearColor Color = FLinearColor::White;
};

struct FInkFoldToolContext
{
	UPaperTileMap* Map = nullptr;
	UPaperTileLayer* Layer = nullptr;
	FInkFoldStroke* Stroke = nullptr;       // valid (and open) only for tools that ModifiesMap()
	FInkFoldEditorState* State = nullptr;   // also holds the selection mask

	/** Snapshot taken at mouse-down. */
	FInkFoldModifiers PressModifiers;

	/** Resolved combine mode for selection tools: Ctrl = Intersect, Alt = Subtract, Shift = Add, else the toolbar choice. */
	EInkFoldSelectionOp SelectionOp = EInkFoldSelectionOp::Replace;

	/** Magic wand scope, from the toolbar. */
	bool bWandGlobal = false;

	/** Modifier keys as they are RIGHT NOW (refreshed on every move, key event and frame during a drag).
 *  Shape tools read these (Shift = constrain, Alt = from centre); selection tools use PressModifiers. */
	FInkFoldModifiers CurrentModifiers;

	/** Short on-screen message (HUD toast). Set by the mode; may be empty. */
	TFunction<void(const FText&)> Toast;
	void ShowToast(const FText& Text) const { if (Toast) { Toast(Text); } }
};

class IInkFoldTool
{
public:
	virtual ~IInkFoldTool() {}

	virtual EInkFoldTool GetToolType() const = 0;
	virtual FText GetDisplayName() const = 0;

	/** Name of the undo entry for one stroke of this tool. */
	virtual FText GetStrokeDescription() const = 0;

	/** False for tools that never write tiles (eyedropper, selection tools): no transaction is opened. */
	virtual bool ModifiesMap() const { return true; }

	/** True if the tool, or its commit, writes tiles. Default: ModifiesMap(). Move overrides it (its release writes tiles
	 *  although no stroke is open at press). A locked layer refuses every tool where this is true. */
	virtual bool WritesTiles() const { return ModifiesMap(); }

	/** True if the tool wants OnDrag/OnRelease after OnPress. Default: any tool that writes tiles. */
	virtual bool TracksDrag() const { return ModifiesMap(); }

	/** True if Shift/Alt/Ctrl at mouse-down are combine modes for this tool (selection tools),
	 *  so the mode must not hand those clicks to the camera. Ctrl+Alt together is still left to the editor. */
	virtual bool AllowsCombineModifiers() const { return false; }

	/** True if the tool cannot work without a brush (the user must pick tiles first). */
	virtual bool NeedsBrush() const { return false; }

	/** Size in cells of the hover outline. */
	virtual FIntPoint GetCursorSize(const FInkFoldEditorState& State) const { return FIntPoint(1, 1); }

	virtual void OnPress(FInkFoldToolContext& Context, FIntPoint Cell) = 0;
	virtual void OnDrag(FInkFoldToolContext& Context, FIntPoint Cell) {}

	/** Mouse released: commit. */
	virtual void OnRelease(FInkFoldToolContext& Context, FIntPoint Cell) {}

	/** Interaction cancelled (Esc): discard anything pending. Not called together with OnRelease. */
	virtual void OnCancel(FInkFoldToolContext& Context) {}

	/** Cells to outline while the interaction is active. Default: nothing. */
	virtual void GetPreview(const FInkFoldToolContext& Context, FInkFoldToolPreview& OutPreview) const {}
};

/** Creates the built-in tool for the given type. */
TUniquePtr<IInkFoldTool> InkFoldMakeTool(EInkFoldTool Type);

/** Selection tools (marquee, ellipse marquee, wand); defined in InkFoldSelectionTools.cpp. Returns null for other types. */
TUniquePtr<IInkFoldTool> InkFoldMakeSelectionTool(EInkFoldTool Type);

/** Shape tools (line, rectangle, oval); defined in InkFoldShapeTools.cpp. Returns null for other types. */
TUniquePtr<IInkFoldTool> InkFoldMakeShapeTool(EInkFoldTool Type);

/** Move tool; defined in InkFoldMoveTool.cpp. Returns null for other types. */
TUniquePtr<IInkFoldTool> InkFoldMakeMoveTool(EInkFoldTool Type);


