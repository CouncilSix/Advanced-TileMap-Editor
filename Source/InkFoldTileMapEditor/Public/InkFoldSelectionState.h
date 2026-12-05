// InkFold. All Rights Reserved.
//
// D7: the undoable home of the editor selection. A transient, transactional UObject that holds the
// mask as a plain value member. The transaction system snapshots it through Serialize() (verified by
// the D7.0 spike), so Ctrl+Z / Ctrl+Y walk selection changes in order with tile edits. It is created
// with RF_Transient in the transient package: it is never saved and never dirties any asset package.

#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "InkFoldTileSelection.h"
#include "InkFoldSelectionState.generated.h"

UCLASS(Transient)
class UInkFoldSelectionState : public UObject
{
	GENERATED_BODY()

public:
	/** The mask. Mutate only through FInkFoldEditorState::EditSelection so Modify() and notification happen. */
	FInkFoldTileSelection Selection;

	/** Fired after undo or redo restored a previous mask (the state bumps its revision from this). */
	FSimpleMulticastDelegate OnRestoredByUndo;

	virtual void Serialize(FArchive& Ar) override
	{
		Super::Serialize(Ar);
		if (Ar.IsTransacting())
		{
			Selection.Serialize(Ar);
		}
	}

#if WITH_EDITOR
	virtual void PostEditUndo() override
	{
		Super::PostEditUndo();
		OnRestoredByUndo.Broadcast();
	}
#endif
};