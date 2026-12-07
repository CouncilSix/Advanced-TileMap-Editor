// InkFold. All Rights Reserved.
//
// Editor-transient state shared by the editing mode (viewport input) and the UI (palette, toolbar).
// Never serialised into an asset. The selection is transient but UNDOABLE (decision D3-REVISED):
// it lives in a transacted UObject (see InkFoldSelectionState.h).

#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "UObject/UObjectGlobals.h"
#include "UObject/StrongObjectPtr.h"

#include "PaperTileLayer.h"   // FPaperTileInfo
#include "PaperTileSet.h"
#include "InkFoldSelectionState.h"
#include "InkFoldTileSelection.h"
#include "InkFoldTileRegion.h"
#include "InkFoldLayerLocks.h"
#include "InkFoldLayerLook.h"
#include "InkFoldViewAids.h"
#include "Engine/Texture2D.h"

/**
 * Add new tools BEFORE Count. The mode creates one tool instance per value below Count and indexes
 * its tool array by this enum, so every value must be handled by InkFoldMakeTool.
 */
enum class EInkFoldTool : uint8
{
	Paint,
	Erase,
	Fill,
	EyeDropper,
	MarqueeRect,
	MarqueeEllipse,
	Wand,
	Line,
	Rectangle,
	Ellipse,
	Move,

	Count
};

/** The "ink": a rectangle of tiles, row-major. Empty cells are skipped when painting. */
struct FInkFoldBrush
{
	int32 Width = 0;
	int32 Height = 0;
	TArray<FPaperTileInfo> Cells;

	bool IsValid() const { return Width > 0 && Height > 0 && Cells.Num() == Width * Height; }
	const FPaperTileInfo& Get(int32 X, int32 Y) const { return Cells[Y * Width + X]; }

	void SetSingle(const FPaperTileInfo& Info);

	/** Brush from a rectangle of tiles in a tile set (tile-set tile coordinates, not pixels). */
	static FInkFoldBrush FromTileSet(UPaperTileSet* TileSet, FIntPoint TopLeft, FIntPoint Dimensions);
};

class FInkFoldEditorState
{
public:
	FInkFoldEditorState();
	~FInkFoldEditorState();

	FInkFoldEditorState(const FInkFoldEditorState&) = delete;
	FInkFoldEditorState& operator=(const FInkFoldEditorState&) = delete;

	EInkFoldTool GetActiveTool() const { return ActiveTool; }
	void SetActiveTool(EInkFoldTool NewTool)
	{
		if (ActiveTool != NewTool)
		{
			ActiveTool = NewTool;
			OnChanged.Broadcast();
		}
	}

	UPaperTileSet* GetActiveTileSet() const { return ActiveTileSet.Get(); }
	void SetActiveTileSet(UPaperTileSet* TileSet)
	{
		ActiveTileSet = TileSet;
		OnChanged.Broadcast();
	}

	const FInkFoldBrush& GetBrush() const { return Brush; }
	void SetBrush(const FInkFoldBrush& NewBrush)
	{
		Brush = NewBrush;
		OnChanged.Broadcast();
	}

	//////////////////////////////////////////////////////////////////////////
	// Selection. One map-level mask, independent of the active layer (decision D1).
	// Transient (never saved) but undoable (D3-REVISED / D7).

	const FInkFoldTileSelection& GetSelection() const { return SelectionObject->Selection; }

	int32 GetSelectionRevision() const { return SelectionRevision; }

	/**
	 * THE way to change the selection. Runs Mutator on a copy; if the result is identical nothing
	 * happens (no undo entry, no notification) and false is returned. Otherwise the change is made
	 * inside an FScopedTransaction named UndoText: if the caller already has a transaction open
	 * (e.g. Cut), the change joins it and stays ONE undo step.
	 */
	bool EditSelection(const FText& UndoText, TFunctionRef<void(FInkFoldTileSelection&)> Mutator);

	/** Deselect (its own undo step unless nested). Returns true if something was selected. */
	bool ClearSelection();

	/**
	 * Resets the mask if it no longer matches the map grid (map resized, different map). Returns true if it reset.
	 * Deliberately NOT a transaction: it is a consistency guard, not a user action.
	 */
	bool EnsureSelectionMatches(int32 MapWidth, int32 MapHeight);

	/** How a new selection combines with the existing one when no modifier key overrides it (toolbar choice). */
	EInkFoldSelectionOp GetSelectionOp() const { return SelectionOp; }
	void SetSelectionOp(EInkFoldSelectionOp NewOp)
	{
		if (SelectionOp != NewOp)
		{
			SelectionOp = NewOp;
			OnChanged.Broadcast();
		}
	}

	/** Magic wand: false = contiguous (default), true = every matching cell on the layer. */
	bool IsWandGlobal() const { return bWandGlobal; }
	void SetWandGlobal(bool bGlobal)
	{
		if (bWandGlobal != bGlobal)
		{
			bWandGlobal = bGlobal;
			OnChanged.Broadcast();
		}
	}

	/** Shape tools: true = Rectangle/Oval write every cell, false = outline only. */
	bool IsShapeFilled() const { return bShapeFilled; }
	void SetShapeFilled(bool bFilled)
	{
		if (bShapeFilled != bFilled)
		{
			bShapeFilled = bFilled;
			OnChanged.Broadcast();
		}
	}

	//////////////////////////////////////////////////////////////////////////
	// Clipboard (Phase F). In memory only, never saved, not part of undo.

	bool HasClipboard() const { return !Clipboard.IsEmpty(); }
	const FInkFoldTileRegion& GetClipboard() const { return Clipboard; }
	void SetClipboard(FInkFoldTileRegion&& NewClipboard) { Clipboard = MoveTemp(NewClipboard); }

	/** Keeps tile sets referenced by the clipboard and the brush alive across garbage collection.
	 *  (The selection object is held by a TStrongObjectPtr and needs no reporting.) */
	void AddReferencedObjects(FReferenceCollector& Collector)
	{
		Clipboard.AddReferencedObjects(Collector);
		Collector.AddReferencedObject(ReplaceFrom.TileSet);
		Collector.AddReferencedObject(ReplaceTo.TileSet);
		for (FPaperTileInfo& Cell : Brush.Cells)
		{
			Collector.AddReferencedObject(Cell.TileSet);
		}
	}

	//////////////////////////////////////////////////////////////////////////
	// Layer locks (Phase G, decision G-1). Transient, per window, never saved, not undoable (a view toggle).

	bool IsLayerLocked(const UPaperTileLayer* Layer) const { return Locks.IsLocked(Layer); }

	/** Flips the lock and returns the NEW state. No transaction. */
	bool ToggleLayerLocked(const UPaperTileLayer* Layer)
	{
		const bool bNowLocked = Locks.Toggle(Layer);
		OnLocksChanged.Broadcast();
		return bNowLocked;
	}

	//////////////////////////////////////////////////////////////////////////
	// Dim other layers (Phase G, decision G-3). A view option: transient, per window, never saved.

	const InkFoldLayerLook::FDimSettings& GetDimSettings() const { return DimSettings; }
	bool IsDimEnabled() const { return DimSettings.bEnabled; }
	void SetDimEnabled(bool bEnabled)
	{
		if (DimSettings.bEnabled != bEnabled)
		{
			DimSettings.bEnabled = bEnabled;
			OnChanged.Broadcast();
		}
	}

	//////////////////////////////////////////////////////////////////////////
	// Find & Replace tile (Phase H1). An invalid tile is stored as the default empty cell.

	const FPaperTileInfo& GetReplaceFrom() const { return ReplaceFrom; }
	const FPaperTileInfo& GetReplaceTo() const { return ReplaceTo; }
	void SetReplaceFrom(const FPaperTileInfo& Info)
	{
		ReplaceFrom = Info.IsValid() ? Info : FPaperTileInfo();
		OnChanged.Broadcast();
	}
	void SetReplaceTo(const FPaperTileInfo& Info)
	{
		ReplaceTo = Info.IsValid() ? Info : FPaperTileInfo();
		OnChanged.Broadcast();
	}

	//////////////////////////////////////////////////////////////////////////
	// H2 view aids: chunk guides, reference image. VIEW-ONLY: transient, per window, never saved (convention 26).
	// Setters clamp, and only notify when the value really changed.

	bool IsGuidesEnabled() const { return bGuidesEnabled; }
	void SetGuidesEnabled(bool bEnabled)
	{
		if (bGuidesEnabled != bEnabled)
		{
			bGuidesEnabled = bEnabled;
			OnChanged.Broadcast();
		}
	}

	int32 GetGuideSpacing() const { return GuideSpacing; }
	void SetGuideSpacing(int32 NewSpacing)
	{
		const int32 Clamped = InkFoldGuides::ClampSpacing(NewSpacing);
		if (GuideSpacing != Clamped)
		{
			GuideSpacing = Clamped;
			OnChanged.Broadcast();
		}
	}

	const InkFoldReference::FSettings& GetReferenceSettings() const { return ReferenceSettings; }
	UTexture2D* GetReferenceTexture() const { return ReferenceTexture.Get(); }
	void SetReferenceTexture(UTexture2D* NewTexture)
	{
		if (ReferenceTexture.Get() != NewTexture)
		{
			ReferenceTexture.Reset(NewTexture);   // strong pointer: the texture stays alive while it is the reference
			OnChanged.Broadcast();
		}
	}
	void SetReferenceVisible(bool bVisible)
	{
		if (ReferenceSettings.bVisible != bVisible)
		{
			ReferenceSettings.bVisible = bVisible;
			OnChanged.Broadcast();
		}
	}
	void SetReferenceOpacity(float NewOpacity)
	{
		const float Clamped = InkFoldReference::ClampOpacity(NewOpacity);
		if (!FMath::IsNearlyEqual(ReferenceSettings.Opacity, Clamped))
		{
			ReferenceSettings.Opacity = Clamped;
			OnChanged.Broadcast();
		}
	}
	void SetReferenceScale(float NewScale)
	{
		const float Clamped = InkFoldReference::ClampScale(NewScale);
		if (!FMath::IsNearlyEqual(ReferenceSettings.Scale, Clamped))
		{
			ReferenceSettings.Scale = Clamped;
			OnChanged.Broadcast();
		}
	}
	void SetReferenceOffset(float NewX, float NewY)
	{
		NewX = FMath::Clamp(NewX, -InkFoldReference::MaxOffset, InkFoldReference::MaxOffset);
		NewY = FMath::Clamp(NewY, -InkFoldReference::MaxOffset, InkFoldReference::MaxOffset);
		if (!FMath::IsNearlyEqual(ReferenceSettings.OffsetX, NewX) ||
			!FMath::IsNearlyEqual(ReferenceSettings.OffsetY, NewY))
		{
			ReferenceSettings.OffsetX = NewX;
			ReferenceSettings.OffsetY = NewY;
			OnChanged.Broadcast();
		}
	}

	//////////////////////////////////////////////////////////////////////////
		// H11 collision overlay: highlights tiles with collision shapes on the selected layer. VIEW-ONLY (convention 26).

	bool IsCollisionOverlayEnabled() const { return bCollisionOverlayEnabled; }
	void SetCollisionOverlayEnabled(bool bEnabled)
	{
		if (bCollisionOverlayEnabled != bEnabled)
		{
			bCollisionOverlayEnabled = bEnabled;
			OnChanged.Broadcast();
		}
	}

	/** Fires after a lock changed. */
	FSimpleMulticastDelegate OnLocksChanged;

	/** H7: fired by the editing mode after it changed the layer order or the selected layer (layer list / Details must refresh). */
	FSimpleMulticastDelegate OnLayersChangedByMode;

	/** Fires after any change to tool, tile set, brush or selection options. */
	FSimpleMulticastDelegate OnChanged;

	/** Fires after the selection mask changes, including by undo/redo (overlay cache rebuild, HUD). */
	FSimpleMulticastDelegate OnSelectionChanged;

private:
	void NotifySelectionChanged();
	void HandleSelectionRestored();

	TStrongObjectPtr<UInkFoldSelectionState> SelectionObject;
	FDelegateHandle SelectionRestoredHandle;
	int32 SelectionRevision = 0;

	EInkFoldTool ActiveTool = EInkFoldTool::Paint;
	TWeakObjectPtr<UPaperTileSet> ActiveTileSet;
	FInkFoldBrush Brush;

	EInkFoldSelectionOp SelectionOp = EInkFoldSelectionOp::Replace;
	bool bWandGlobal = false;
	bool bShapeFilled = true;
	FInkFoldTileRegion Clipboard;
	FInkFoldLayerLocks Locks;

	// H1: Find & Replace tile slots. Transient, never saved. Plain structs holding a TObjectPtr: reported to GC (convention 17).
	FPaperTileInfo ReplaceFrom;
	FPaperTileInfo ReplaceTo;

	InkFoldLayerLook::FDimSettings DimSettings;

	// H2 view aids (transient, never saved)
	bool bGuidesEnabled = false;
	bool bCollisionOverlayEnabled = false;
	int32 GuideSpacing = InkFoldGuides::DefaultSpacing;
	InkFoldReference::FSettings ReferenceSettings;
	TStrongObjectPtr<UTexture2D> ReferenceTexture;
};