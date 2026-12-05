// InkFold. All Rights Reserved.
//
// One user stroke (press -> drag -> release) = one undo step.
//
// Begin() opens a single FScopedTransaction. SetCell() writes straight into the layer (so the user
// sees the result while dragging) and calls Layer->Modify() once, on the first real change.
// End(true) calls PostEditChange() once; End(false) or a stroke that changed nothing cancels the
// transaction, so no empty undo step is ever created.
//
// Phase D5: an optional clip mask (the editor selection). When set and non-empty, SetCell() ignores
// cells outside it, so Paint, Erase and Fill all respect the selection without knowing about it.

#pragma once

#include "CoreMinimal.h"
#include "PaperTileLayer.h"
#include "ScopedTransaction.h"

class FInkFoldTileSelection;
class UPaperTileMap;

class FInkFoldStroke
{
public:
	FInkFoldStroke() = default;
	~FInkFoldStroke();

	bool Begin(UPaperTileMap* InMap, UPaperTileLayer* InLayer, const FText& Description);
	bool IsActive() const { return Transaction.IsValid(); }

	/** Restricts writes to the selection for the rest of this stroke. Null (or an empty mask) = no clipping.
	 *  The mask must outlive the stroke; it is dropped by End(). */
	void SetClipMask(const FInkFoldTileSelection* InClipMask) { ClipMask = InClipMask; }

	/** Writes the cell if it is in bounds, inside the clip mask (if any) and different. Returns true if it changed. */
	bool SetCell(int32 X, int32 Y, const FPaperTileInfo& NewValue);

	/** True (once) if cells changed since the last call; the caller refreshes the render state. */
	bool ConsumeDirty();

	bool HasChanges() const { return bModified; }

	/** Commits (PostEditChange once) or cancels. Returns true if a change was committed. */
	bool End(bool bCommit);

private:
	TUniquePtr<FScopedTransaction> Transaction;
	TWeakObjectPtr<UPaperTileMap> Map;
	TWeakObjectPtr<UPaperTileLayer> Layer;
	const FInkFoldTileSelection* ClipMask = nullptr;
	bool bModified = false;
	bool bDirty = false;
};
