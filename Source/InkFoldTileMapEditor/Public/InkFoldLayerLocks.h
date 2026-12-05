// InkFold. All Rights Reserved.
//
// Phase G1 (decision G-1): which layers are LOCKED in this editor window.
//
// Pure data, no editor dependencies. Rules (all user-approved defaults):
//  - Editor-transient: never saved into the tile map asset (convention 5), one set per open window.
//  - NOT part of undo (it is a view toggle, like layer selection), so toggling never opens a transaction.
//  - Works on plain UPaperTileLayer and UInkFoldTileLayer alike (keyed by object identity, not by array index,
//    which is what crashed Epic's layer list, N15).
//  - FObjectKey is used instead of a raw/weak pointer: it is hashable, never dereferenced, and a dead layer's
//    key can never match a new object. A delete followed by Ctrl+Z brings back the SAME object, so its lock returns.
//
// [U] FObjectKey (UObject/ObjectKey.h) and its const UObject* constructor are recalled from memory, not
// from a supplied header. The build decides.

#pragma once

#include "CoreMinimal.h"
#include "UObject/ObjectKey.h"

class UPaperTileLayer;

class INKFOLDTILEMAPEDITOR_API FInkFoldLayerLocks
{
public:
	/** False for null. */
	bool IsLocked(const UPaperTileLayer* Layer) const;

	/** Returns true only if the state actually changed. Null is ignored (false). */
	bool SetLocked(const UPaperTileLayer* Layer, bool bLocked);

	/** Flips the state and returns the NEW state. Null returns false. */
	bool Toggle(const UPaperTileLayer* Layer);

	/** Forgets every lock (a different map was loaded into the window). */
	void Reset() { Keys.Reset(); }

private:
	TSet<FObjectKey> Keys;
};
