// InkFold. All Rights Reserved.

#include "InkFoldStroke.h"

#include "InkFoldTileSelection.h"
#include "PaperTileMap.h"

FInkFoldStroke::~FInkFoldStroke()
{
	// A stroke abandoned mid-way (editor closing, etc.) must not leave a half-open transaction.
	if (IsActive())
	{
		End(/*bCommit=*/ true);
	}
}

bool FInkFoldStroke::Begin(UPaperTileMap* InMap, UPaperTileLayer* InLayer, const FText& Description)
{
	if (IsActive() || !InMap || !InLayer)
	{
		return false;
	}

	Map = InMap;
	Layer = InLayer;
	ClipMask = nullptr;
	bModified = false;
	bDirty = false;

	Transaction = MakeUnique<FScopedTransaction>(Description);
	InLayer->SetFlags(RF_Transactional);
	return true;
}

bool FInkFoldStroke::SetCell(int32 X, int32 Y, const FPaperTileInfo& NewValue)
{
	UPaperTileLayer* L = Layer.Get();
	if (!IsActive() || !L || !L->InBounds(X, Y))
	{
		return false;
	}

	// Edits only touch the selection while one exists.
	if (ClipMask && !ClipMask->IsEmpty() && !ClipMask->Contains(X, Y))
	{
		return false;
	}

	if (L->GetCell(X, Y) == NewValue)
	{
		return false;
	}

	if (!bModified)
	{
		L->Modify();   // snapshot once per stroke, not per cell
		bModified = true;
	}

	L->SetCell(X, Y, NewValue);
	bDirty = true;
	return true;
}

bool FInkFoldStroke::ConsumeDirty()
{
	const bool bWasDirty = bDirty;
	bDirty = false;
	return bWasDirty;
}

bool FInkFoldStroke::End(bool bCommit)
{
	if (!IsActive())
	{
		return false;
	}

	bool bCommitted = false;
	if (bModified)
	{
		// Cancel() does not roll back changes already made (V: Esc test), so an interrupted stroke
		// with edits is kept as one normal undo step rather than orphaned with no undo entry.
		if (UPaperTileMap* M = Map.Get()) { M->PostEditChange(); }
		bCommitted = true;
	}
	else if (Transaction.IsValid())
	{
		Transaction->Cancel();   // nothing changed: no empty undo step
	}

	Transaction.Reset();
	ClipMask = nullptr;
	bModified = false;
	bDirty = false;
	return bCommitted;
}
