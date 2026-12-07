// InkFold. All Rights Reserved.
//
// The InkFold tile map editing mode (legacy FEdMode, decided in the Phase C review), registered under
// its own ID and activated by the InkFold editor window. Owns viewport input and the active
// interaction; tools do the editing (see InkFoldTileTools.h). Independent of Epic's FEdModeTileMap.

#pragma once

#include "CoreMinimal.h"
#include "EdMode.h"
#include "InkFoldEditorState.h"
#include "InkFoldSelectionOverlay.h"
#include "InkFoldStroke.h"
#include "InkFoldTileTools.h"
#include "InkFoldTileEdit.h"
#include "InkFoldCollisionOverlay.h"

class FEditorViewportClient;
class UPaperTileMap;
class UPaperTileMapComponent;

class FInkFoldEdMode : public FEdMode
{
public:
	static const FEditorModeID ModeID;

	/** Registers the mode with the registry if it is not registered yet. Safe to call repeatedly. */
	static void EnsureRegistered();

	/** Unregisters the mode if it is registered. */
	static void Unregister();

	FInkFoldEdMode();
	virtual ~FInkFoldEdMode();

	/** Called by the editor window right after the mode is activated. */
	void SetEditorState(TSharedPtr<FInkFoldEditorState> InState);

	// Selection actions (toolbar buttons and Ctrl+D / Ctrl+A / Ctrl+Shift+I all end up here)
	void DeselectAll();
	void SelectAllTiles();
	void InvertSelection();

	/** H4: selects the cells of the active layer whose tile carries Tag, combined with the selection by the toolbar op. One undo step. */
	void SelectByTagOnActiveLayer(FName Tag);

	/** H1: replaces every "Find" tile on the active layer with the "Replace with" tile (clipped to the selection) as ONE undo step. */
	void ReplaceTileOnActiveLayer();

	/** H2b: zooms the view to fit the whole map / the selected tiles. View-only: no transaction. */
	void FrameMap(FEditorViewportClient* ViewportClient);

	void FrameSelection(FEditorViewportClient* ViewportClient);

	/** Empties the selected tiles on the active layer in one undo step (Delete / Backspace / toolbar). */
	void ClearSelectedTiles();

	/** Copies the selected tiles of the active layer into the clipboard (Ctrl+C / toolbar). */
	void CopySelection();

	/** Copies, then erases the selected tiles in one undo step and drops the selection (Ctrl+X / toolbar). */
	void CutSelection();

	/** Called by the editor window after undo/redo: ends any interaction in flight and re-validates the mask. */
	void OnUndoRedo();

	// F3: floating paste. Ctrl+V / Paste button starts it; a click places it (one undo step), Esc or a tool change cancels.
	void BeginFloatingPaste();

	/**
	 * F4: flip/rotate. While a paste is floating it transforms the floating copy (nothing is written);
	 * otherwise it transforms the selected tiles of the active layer in place as ONE undo step.
	 */
	void TransformActive(EInkFoldTransform Transform);

	/** F5a: moves the selected tiles of the active layer (and the selection) by Delta tiles as ONE undo step. */
	void NudgeSelection(FIntPoint Delta);

	/** H7: selects the layer above (Delta -1) or below (+1) the selected one. A UI choice: no transaction. */
	void SelectLayerRelative(int32 Delta);

	/** H7: moves the selected layer one step up (-1, toward the front) or down (+1) as ONE undo step. */
	void MoveActiveLayer(int32 Delta);

	/** H7: toggles the lock of the selected layer (a view toggle: no undo entry). */
	void ToggleActiveLayerLock();

	void CancelFloatingPaste();
	bool IsFloatingPaste() const { return bFloatingPaste; }

	// FGCObject (FEdMode): the floating region holds tile set pointers in a plain struct (convention 17).
	virtual void AddReferencedObjects(FReferenceCollector& Collector) override;

	// FEdMode interface
	virtual bool UsesToolkits() const override { return false; }
	virtual void Exit() override;
	virtual bool MouseMove(FEditorViewportClient* ViewportClient, FViewport* Viewport, int32 X, int32 Y) override;
	virtual bool CapturedMouseMove(FEditorViewportClient* ViewportClient, FViewport* Viewport, int32 InMouseX, int32 InMouseY) override;
	virtual bool MouseLeave(FEditorViewportClient* ViewportClient, FViewport* Viewport) override;
	virtual bool InputKey(FEditorViewportClient* ViewportClient, FViewport* Viewport, FKey Key, EInputEvent Event) override;
	virtual void Render(const FSceneView* View, FViewport* Viewport, FPrimitiveDrawInterface* PDI) override;
	virtual void DrawHUD(FEditorViewportClient* ViewportClient, FViewport* Viewport, const FSceneView* View, FCanvas* Canvas) override;
	virtual bool AllowWidgetMove() override { return false; }
	virtual bool ShouldDrawWidget() const override { return false; }
	virtual bool UsesTransformWidget() const override { return false; }

private:
	IInkFoldTool* GetActiveTool() const;

	UPaperTileMapComponent* FindRenderComponent() const;

	/** The tile map being edited, or null. Unlike ResolveTarget this ignores layer visibility (selection works on any layer state). */
	UPaperTileMap* FindMap() const;

	/** Resolves the component/map/layer being edited. Returns false (with a reason) if painting is not possible. */
	bool ResolveTarget(UPaperTileMapComponent*& OutComponent, UPaperTileMap*& OutMap, UPaperTileLayer*& OutLayer, FText* OutReason = nullptr) const;

	/** Empty if the active tool can be used right now, otherwise why not (shown in the HUD). */
	FText GetBlockingReason() const;

	/** Casts the cursor ray onto the selected layer's plane. Out-of-bounds cells are allowed. */
	void UpdateHover(FEditorViewportClient* ViewportClient);

	/** Builds the context handed to tools: target, stroke, state, and the modifier snapshot taken at press. */
	FInkFoldToolContext MakeContext(UPaperTileMap* Map, UPaperTileLayer* Layer);

	static FInkFoldModifiers ReadModifiers(FViewport* Viewport);
	static EInkFoldSelectionOp ResolveSelectionOp(const FInkFoldModifiers& Modifiers, EInkFoldSelectionOp ToolbarOp);

	/** True for keys that must never bubble up from the viewport (see InputKey). */
	static bool IsReservedKey(const FKey& Key, bool bCtrl, bool bShift, bool bAlt);

	/** Short on-screen message (HUD), e.g. "Nothing to clear". */
	void ShowToast(const FText& Text);

	/** G2: if the layer is locked, shows the reason and returns true (the caller must then do nothing). */
	bool RejectIfLocked(const UPaperTileLayer* Layer);

	bool BeginInteraction(FEditorViewportClient* ViewportClient, FViewport* Viewport);
	void EndInteraction(bool bCommit);
	bool HandleMove(FEditorViewportClient* ViewportClient, FViewport* Viewport);
	void RefreshRender(bool bForce = false);

	/** H2b: fits the view to a tile rectangle (Min inclusive, Max exclusive) of the tile map. */
	void FrameTileRect(FEditorViewportClient* ViewportClient, const FIntRect& Rect);

	/** H2c: draws the reference image (canvas layer, called from DrawHUD). */
	void DrawReferenceImage(const FSceneView* View, FCanvas* Canvas);

	/** H11: draws the collision overlay of the selected layer (canvas layer, called from DrawHUD). */
	void DrawCollisionOverlay(const FSceneView* View, FCanvas* Canvas);

	/** H11: counts a tile change (the overlay cache is rebuilt on its next draw). Returns bChanged unchanged. */
	bool NoteTileChange(bool bChanged)
	{
		if (bChanged)
		{
			++CollisionRevision;
		}
		return bChanged;
	}

	TSharedPtr<FInkFoldEditorState> EditorState;
	TArray<TUniquePtr<IInkFoldTool>> Tools;   // indexed by EInkFoldTool, size == EInkFoldTool::Count
	FInkFoldStroke Stroke;                    // open only while a ModifiesMap() tool is mid-interaction
	FInkFoldSelectionOverlay SelectionOverlay;

	// H11 collision overlay cache. Rebuilt when the layer, its Collides flag, its size or CollisionRevision changes.
	TArray<InkFoldCollision::FRun> CollisionRuns;
	TWeakObjectPtr<UPaperTileLayer> CollisionCacheLayer;
	FIntPoint CollisionCacheSize = FIntPoint::ZeroValue;
	int32 CollisionCacheRevision = -1;
	int32 CollisionRevision = 0;
	bool bCollisionCacheCollides = false;

	FText ToastText;
	double ToastExpiryTime = 0.0;

	// True from mouse-down until mouse-up/cancel for tools that TracksDrag().
	bool bInteractionActive = false;
	FIntPoint LastDragCell = FIntPoint::ZeroValue;

	// Snapshot taken at mouse-down, reused for every context during the interaction.
	FInkFoldModifiers PressModifiers;
	// Modifier keys right now (refreshed on moves, key events and while rendering a drag).
	FInkFoldModifiers LiveModifiers;
	EInkFoldSelectionOp PressSelectionOp = EInkFoldSelectionOp::Replace;

	void CommitFloatingPaste();

	// F3 floating paste: a COPY of the clipboard (F4 transforms will act on this copy, never the clipboard).
	bool bFloatingPaste = false;
	FInkFoldTileRegion FloatingRegion;
	EInkFoldTool FloatingTool = EInkFoldTool::Paint;   // switching tool cancels the paste

	// Hover (valid only while the cursor is over the selected layer's plane)
	bool bHoverValid = false;
	FIntPoint HoverCell = FIntPoint::ZeroValue;
	int32 HoverLayerIndex = 0;
};
