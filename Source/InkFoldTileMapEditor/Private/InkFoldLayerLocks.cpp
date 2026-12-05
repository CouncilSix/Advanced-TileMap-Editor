// InkFold. All Rights Reserved.

#include "InkFoldLayerLocks.h"

#include "PaperTileLayer.h"

bool FInkFoldLayerLocks::IsLocked(const UPaperTileLayer* Layer) const
{
	return Layer && Keys.Contains(FObjectKey(Layer));
}

bool FInkFoldLayerLocks::SetLocked(const UPaperTileLayer* Layer, bool bLocked)
{
	if (!Layer)
	{
		return false;
	}

	const FObjectKey Key(Layer);
	if (Keys.Contains(Key) == bLocked)
	{
		return false;   // already in the requested state: not a change
	}

	if (bLocked)
	{
		Keys.Add(Key);
	}
	else
	{
		Keys.Remove(Key);
	}
	return true;
}

bool FInkFoldLayerLocks::Toggle(const UPaperTileLayer* Layer)
{
	if (!Layer)
	{
		return false;
	}
	SetLocked(Layer, !IsLocked(Layer));
	return IsLocked(Layer);
}
