// InkFold. All Rights Reserved.

#include "InkFoldEditorState.h"

#include "InkFoldEditorSettings.h"
#include "InkFoldSettingsLogic.h"
#include "ScopedTransaction.h"
#include "UObject/Package.h"

#define LOCTEXT_NAMESPACE "InkFoldEditorState"

void FInkFoldBrush::SetSingle(const FPaperTileInfo& Info)
{
	Width = 1;
	Height = 1;
	Cells.SetNum(1);
	Cells[0] = Info;
}

FInkFoldBrush FInkFoldBrush::FromTileSet(UPaperTileSet* TileSet, FIntPoint TopLeft, FIntPoint Dimensions)
{
	FInkFoldBrush Out;
	if (!TileSet || Dimensions.X <= 0 || Dimensions.Y <= 0)
	{
		return Out;
	}

	const int32 CountX = TileSet->GetTileCountX();
	const int32 CountY = TileSet->GetTileCountY();

	Out.Width = Dimensions.X;
	Out.Height = Dimensions.Y;
	Out.Cells.SetNum(Out.Width * Out.Height);

	for (int32 Y = 0; Y < Out.Height; ++Y)
	{
		for (int32 X = 0; X < Out.Width; ++X)
		{
			const int32 SourceX = TopLeft.X + X;
			const int32 SourceY = TopLeft.Y + Y;

			FPaperTileInfo Info;
			if (SourceX >= 0 && SourceY >= 0 && SourceX < CountX && SourceY < CountY)
			{
				Info.TileSet = TileSet;
				Info.PackedTileIndex = SourceX + SourceY * CountX;
			}
			Out.Cells[Y * Out.Width + X] = Info;
		}
	}
	return Out;
}

//////////////////////////////////////////////////////////////////////////
// FInkFoldEditorState: undoable selection

FInkFoldEditorState::FInkFoldEditorState()
{
	// Transient package + RF_Transient: never saved, never dirties an asset. RF_Transactional: the
	// transaction system records it (D7.0 spike). The strong pointer keeps it alive across GC.
	SelectionObject.Reset(NewObject<UInkFoldSelectionState>(
		GetTransientPackage(), NAME_None, RF_Transient | RF_Transactional));

	SelectionRestoredHandle = SelectionObject->OnRestoredByUndo.AddRaw(this, &FInkFoldEditorState::HandleSelectionRestored);

	// H5: per-user defaults from Editor Preferences, validated by the pure sanitizer. Read once, at window open.
	const UInkFoldEditorSettings* PreferenceDefaults = GetDefault<UInkFoldEditorSettings>();
	DimSettings = InkFoldSettings::SanitizeDim(PreferenceDefaults->bDimOtherLayers, PreferenceDefaults->NonSelectedBrightness, PreferenceDefaults->LockedBrightness);
	GuideSpacing = InkFoldSettings::SanitizeGuideSpacing(PreferenceDefaults->DefaultGuideSpacing);
}

FInkFoldEditorState::~FInkFoldEditorState()
{
	if (SelectionObject.IsValid())
	{
		SelectionObject->OnRestoredByUndo.Remove(SelectionRestoredHandle);
	}
}

bool FInkFoldEditorState::EditSelection(const FText& UndoText, TFunctionRef<void(FInkFoldTileSelection&)> Mutator)
{
	UInkFoldSelectionState* Owner = SelectionObject.Get();

	// Work on a copy so a no-op never opens a transaction (no empty undo entries).
	FInkFoldTileSelection Candidate = Owner->Selection;
	Mutator(Candidate);
	if (Candidate == Owner->Selection)
	{
		return false;
	}

	{
		// If a transaction is already open (Cut, future Paste/Move) this joins it: ONE undo step.
		const FScopedTransaction Transaction(UndoText);
		Owner->Modify(/*bAlwaysMarkDirty=*/ false);   // the owner is transient: no package to dirty
		Owner->Selection = MoveTemp(Candidate);
	}

	NotifySelectionChanged();
	return true;
}

bool FInkFoldEditorState::ClearSelection()
{
	return EditSelection(LOCTEXT("DeselectUndo", "InkFold Deselect"),
		[](FInkFoldTileSelection& Selection) { Selection.Clear(); });
}

bool FInkFoldEditorState::EnsureSelectionMatches(int32 MapWidth, int32 MapHeight)
{
	UInkFoldSelectionState* Owner = SelectionObject.Get();
	if (Owner->Selection.IsCompatibleWith(MapWidth, MapHeight))
	{
		return false;
	}

	// Not transacted on purpose (a guard, not a user action). It only runs when the mask is already
	// meaningless for the current map.
	Owner->Selection.Reset(MapWidth, MapHeight);
	NotifySelectionChanged();
	return true;
}

void FInkFoldEditorState::NotifySelectionChanged()
{
	++SelectionRevision;
	OnSelectionChanged.Broadcast();
}

void FInkFoldEditorState::HandleSelectionRestored()
{
	// Undo/redo replaced the mask: rebuild the overlay cache and HUD.
	NotifySelectionChanged();
}

#undef LOCTEXT_NAMESPACE