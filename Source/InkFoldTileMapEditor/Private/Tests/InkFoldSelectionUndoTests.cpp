// InkFold. All Rights Reserved.
//
// D7: selection serialisation round-trip and undoable-selection behaviour.
// Run: Automation RunTests InkFold.Selection

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Editor.h"
#include "Editor/Transactor.h"
#include "InkFoldEditorState.h"
#include "InkFoldTileSelection.h"
#include "ScopedTransaction.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInkFoldSelectionSerializeTest, "InkFold.Selection.Serialize",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
	bool FInkFoldSelectionSerializeTest::RunTest(const FString& Parameters)
{
	FInkFoldTileSelection A(6, 5);
	A.ApplyRect(FIntPoint(1, 1), FIntPoint(3, 2), EInkFoldSelectionOp::Replace);
	A.Apply({ FIntPoint(5, 4) }, EInkFoldSelectionOp::Add);

	TArray<uint8> Bytes;
	{
		FMemoryWriter Writer(Bytes);
		A.Serialize(Writer);
	}

	FInkFoldTileSelection B;
	{
		FMemoryReader Reader(Bytes);
		B.Serialize(Reader);
	}

	TestTrue(TEXT("round trip equal"), A == B);
	TestEqual(TEXT("width"), B.GetWidth(), 6);
	TestEqual(TEXT("height"), B.GetHeight(), 5);
	TestEqual(TEXT("count recomputed on load"), B.Num(), A.Num());
	TestTrue(TEXT("a cell survived"), B.Contains(5, 4));

	// Equality is sensitive to bits and to size
	FInkFoldTileSelection C = B;
	C.Invert();
	TestFalse(TEXT("inverted != original"), A == C);
	TestFalse(TEXT("different size !="), FInkFoldTileSelection(6, 5) == FInkFoldTileSelection(5, 6));
	TestTrue(TEXT("two empties same size =="), FInkFoldTileSelection(3, 3) == FInkFoldTileSelection(3, 3));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInkFoldSelectionUndoTest, "InkFold.Selection.UndoRedo",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
	bool FInkFoldSelectionUndoTest::RunTest(const FString& Parameters)
{
	if (!GEditor || !GEditor->Trans)
	{
		AddError(TEXT("No editor transaction buffer"));
		return false;
	}

	FInkFoldEditorState State;
	State.EnsureSelectionMatches(4, 4);
	const FText Desc = FText::FromString(TEXT("Test select"));

	// One edit = one entry; undo empties; redo restores; revision moves on undo/redo (PostEditUndo path)
	const int32 Q0 = GEditor->Trans->GetQueueLength();
	TestTrue(TEXT("edit reports a change"),
		State.EditSelection(Desc, [](FInkFoldTileSelection& S) { S.ApplyRect(FIntPoint(0, 0), FIntPoint(1, 1), EInkFoldSelectionOp::Replace); }));
	TestEqual(TEXT("one undo entry"), GEditor->Trans->GetQueueLength(), Q0 + 1);
	TestEqual(TEXT("4 selected"), State.GetSelection().Num(), 4);

	int32 Revision = State.GetSelectionRevision();
	GEditor->UndoTransaction();
	TestTrue(TEXT("undo emptied the selection"), State.GetSelection().IsEmpty());
	TestTrue(TEXT("revision bumped by undo (overlay refresh)"), State.GetSelectionRevision() > Revision);

	Revision = State.GetSelectionRevision();
	GEditor->RedoTransaction();
	TestEqual(TEXT("redo restored 4"), State.GetSelection().Num(), 4);
	TestTrue(TEXT("revision bumped by redo"), State.GetSelectionRevision() > Revision);

	// A change that alters nothing is a non-event: no entry, returns false
	const int32 Q1 = GEditor->Trans->GetQueueLength();
	TestFalse(TEXT("identical edit is a no-op"),
		State.EditSelection(Desc, [](FInkFoldTileSelection& S) { S.ApplyRect(FIntPoint(0, 0), FIntPoint(1, 1), EInkFoldSelectionOp::Replace); }));
	TestEqual(TEXT("no entry for a no-op"), GEditor->Trans->GetQueueLength(), Q1);

	// Nested inside an outer transaction (Cut-style): ONE entry, one undo restores everything
	const int32 Q2 = GEditor->Trans->GetQueueLength();
	{
		const FScopedTransaction Outer(FText::FromString(TEXT("Test outer")));
		State.EditSelection(Desc, [](FInkFoldTileSelection& S) { S.ApplyRect(FIntPoint(3, 3), FIntPoint(3, 3), EInkFoldSelectionOp::Add); });
		TestTrue(TEXT("clear reports a change"), State.ClearSelection());
	}
	TestEqual(TEXT("nested edits = one entry"), GEditor->Trans->GetQueueLength(), Q2 + 1);
	TestTrue(TEXT("cleared"), State.GetSelection().IsEmpty());
	GEditor->UndoTransaction();
	TestEqual(TEXT("one undo restores the pre-outer selection"), State.GetSelection().Num(), 4);
	TestFalse(TEXT("(3,3) not selected after undo"), State.GetSelection().Contains(3, 3));

	// ClearSelection on an empty selection: no entry
	State.ClearSelection();
	const int32 Q3 = GEditor->Trans->GetQueueLength();
	TestFalse(TEXT("deselect when nothing selected is a no-op"), State.ClearSelection());
	TestEqual(TEXT("no entry"), GEditor->Trans->GetQueueLength(), Q3);

	// The mask guard resets without a transaction
	const int32 Q4 = GEditor->Trans->GetQueueLength();
	TestTrue(TEXT("map resized -> mask reset"), State.EnsureSelectionMatches(8, 8));
	TestEqual(TEXT("reset made no undo entry"), GEditor->Trans->GetQueueLength(), Q4);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS