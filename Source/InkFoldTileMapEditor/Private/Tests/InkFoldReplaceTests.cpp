// InkFold. All Rights Reserved.
//
// Phase H1: automation tests for Find & Replace planning/applying and the editor-state slots.
// Run: Automation RunTests InkFold.Replace
// [U] until run: the undo-restores-cells check (transient fixture map assumed to record layer edits like the selection object does).
// Not covered (mode/UI glue, manual checklist): toasts, lock refusal, hidden-layer reason, the Toolbox buttons.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Editor.h"
#include "Editor/Transactor.h"
#include "InkFoldEditorState.h"
#include "InkFoldStroke.h"
#include "InkFoldTileReplace.h"
#include "InkFoldTileSelection.h"
#include "PaperTileLayer.h"
#include "PaperTileMap.h"
#include "PaperTileSet.h"
#include "UObject/Package.h"

namespace InkFoldReplaceTests
{
	struct FFixture
	{
		UPaperTileSet* Set = nullptr;
		UPaperTileMap* Map = nullptr;
		UPaperTileLayer* Layer = nullptr;

		FFixture(int32 W, int32 H)
		{
			Set = NewObject<UPaperTileSet>(GetTransientPackage());
			Map = NewObject<UPaperTileMap>(GetTransientPackage());
			Map->SetFlags(RF_Transactional);
			Map->MapWidth = W;
			Map->MapHeight = H;
			Layer = NewObject<UPaperTileLayer>(Map);
			Layer->DestructiveAllocateMap(W, H);
			Map->TileLayers.Add(Layer);
		}

		FPaperTileInfo Tile(int32 Index) const
		{
			FPaperTileInfo Info;
			Info.TileSet = Set;
			Info.PackedTileIndex = Index;
			return Info;
		}
	};

	/** Same sequence the mode uses: plan, then (only if Apply) one stroke with the selection as clip mask. */
	static int32 Replace(FFixture& F, const FInkFoldTileSelection* Clip, const FPaperTileInfo& From, const FPaperTileInfo& To, InkFoldReplace::EOutcome* OutOutcome = nullptr)
	{
		const InkFoldReplace::FPlan Plan = InkFoldReplace::PlanReplace(F.Layer, From, To, Clip);
		if (OutOutcome)
		{
			*OutOutcome = Plan.Outcome;
		}
		if (Plan.Outcome != InkFoldReplace::EOutcome::Apply)
		{
			return 0;
		}

		FInkFoldStroke Stroke;
		Stroke.Begin(F.Map, F.Layer, FText::FromString(TEXT("Test replace")));
		Stroke.SetClipMask(Clip);
		const int32 NumChanged = InkFoldReplace::ApplyPlan(Stroke, Plan, To);
		Stroke.End(true);
		return NumChanged;
	}
}

using namespace InkFoldReplaceTests;

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInkFoldReplaceExactTest, "InkFold.Replace.Exact",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FInkFoldReplaceExactTest::RunTest(const FString& Parameters)
{
	using InkFoldReplace::EOutcome;

	FFixture F(5, 1);
	FPaperTileInfo Flipped = F.Tile(1);
	Flipped.ToggleFlag(EPaperTileFlags::FlipHorizontal);
	F.Layer->SetCell(0, 0, F.Tile(1));
	F.Layer->SetCell(1, 0, Flipped);       // same index, different flags: NOT a match (exact rule)
	F.Layer->SetCell(2, 0, F.Tile(2));
	F.Layer->SetCell(4, 0, F.Tile(1));

	const InkFoldReplace::FPlan Plan = InkFoldReplace::PlanReplace(F.Layer, F.Tile(1), F.Tile(9), nullptr);
	TestTrue(TEXT("apply"), Plan.Outcome == EOutcome::Apply);
	TestEqual(TEXT("two exact matches"), Plan.Cells.Num(), 2);
	TestEqual(TEXT("first in row-major order"), Plan.Cells[0], FIntPoint(0, 0));
	TestEqual(TEXT("second"), Plan.Cells[1], FIntPoint(4, 0));

	TestEqual(TEXT("two cells written"), Replace(F, nullptr, F.Tile(1), F.Tile(9)), 2);
	TestEqual(TEXT("(0,0) = 9"), F.Layer->GetCell(0, 0), F.Tile(9));
	TestEqual(TEXT("flipped tile untouched"), F.Layer->GetCell(1, 0), Flipped);
	TestEqual(TEXT("other tile untouched"), F.Layer->GetCell(2, 0), F.Tile(2));
	TestFalse(TEXT("empty cell untouched"), F.Layer->GetCell(3, 0).IsValid());
	TestEqual(TEXT("(4,0) = 9"), F.Layer->GetCell(4, 0), F.Tile(9));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInkFoldReplaceGuardsTest, "InkFold.Replace.Guards",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FInkFoldReplaceGuardsTest::RunTest(const FString& Parameters)
{
	using InkFoldReplace::EOutcome;

	FFixture F(5, 1);
	F.Layer->SetCell(0, 0, F.Tile(1));

	TestTrue(TEXT("empty Find: NoSource"), InkFoldReplace::PlanReplace(F.Layer, FPaperTileInfo(), F.Tile(2), nullptr).Outcome == EOutcome::NoSource);

	FPaperTileInfo Garbage;               // index set but no tile set: not a valid tile
	Garbage.PackedTileIndex = 4;
	TestTrue(TEXT("invalid Find: NoSource"), InkFoldReplace::PlanReplace(F.Layer, Garbage, F.Tile(2), nullptr).Outcome == EOutcome::NoSource);

	TestTrue(TEXT("Find == Replace: SameTile"), InkFoldReplace::PlanReplace(F.Layer, F.Tile(1), F.Tile(1), nullptr).Outcome == EOutcome::SameTile);
	TestTrue(TEXT("Find absent: NoMatch"), InkFoldReplace::PlanReplace(F.Layer, F.Tile(7), F.Tile(2), nullptr).Outcome == EOutcome::NoMatch);
	TestTrue(TEXT("null layer: NoMatch"), InkFoldReplace::PlanReplace(nullptr, F.Tile(1), F.Tile(2), nullptr).Outcome == EOutcome::NoMatch);

	FInkFoldTileSelection Stale(3, 3);
	Stale.SelectAll();
	TestTrue(TEXT("non-empty clip of another size: StaleClip"), InkFoldReplace::PlanReplace(F.Layer, F.Tile(1), F.Tile(2), &Stale).Outcome == EOutcome::StaleClip);

	const FInkFoldTileSelection EmptyOther(2, 2);
	TestTrue(TEXT("empty clip is no clip, whatever its size"), InkFoldReplace::PlanReplace(F.Layer, F.Tile(1), F.Tile(2), &EmptyOther).Outcome == EOutcome::Apply);

	// Nothing above wrote anything
	TestEqual(TEXT("layer unchanged"), F.Layer->GetCell(0, 0), F.Tile(1));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInkFoldReplaceClipTest, "InkFold.Replace.Clip",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FInkFoldReplaceClipTest::RunTest(const FString& Parameters)
{
	FFixture F(4, 1);
	for (int32 X = 0; X < 4; ++X)
	{
		F.Layer->SetCell(X, 0, F.Tile(1));
	}

	FInkFoldTileSelection Clip(4, 1);
	Clip.ApplyRect(FIntPoint(1, 0), FIntPoint(2, 0), EInkFoldSelectionOp::Replace);

	TestEqual(TEXT("only selected cells change"), Replace(F, &Clip, F.Tile(1), F.Tile(5)), 2);
	TestEqual(TEXT("(0,0) outside the clip"), F.Layer->GetCell(0, 0), F.Tile(1));
	TestEqual(TEXT("(1,0) replaced"), F.Layer->GetCell(1, 0), F.Tile(5));
	TestEqual(TEXT("(2,0) replaced"), F.Layer->GetCell(2, 0), F.Tile(5));
	TestEqual(TEXT("(3,0) outside the clip"), F.Layer->GetCell(3, 0), F.Tile(1));

	// A selection with no Find tile inside it: NoMatch even though the layer has the tile elsewhere
	FInkFoldTileSelection Elsewhere(4, 1);
	Elsewhere.ApplyRect(FIntPoint(1, 0), FIntPoint(2, 0), EInkFoldSelectionOp::Replace);
	TestTrue(TEXT("no Find tile inside the clip: NoMatch"),
		InkFoldReplace::PlanReplace(F.Layer, F.Tile(1), F.Tile(6), &Elsewhere).Outcome == InkFoldReplace::EOutcome::NoMatch);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInkFoldReplaceTargetsTest, "InkFold.Replace.Targets",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FInkFoldReplaceTargetsTest::RunTest(const FString& Parameters)
{
	// Replace with empty removes the tile; an invalid "To" counts as empty
	{
		FFixture F(3, 1);
		F.Layer->SetCell(0, 0, F.Tile(1));
		F.Layer->SetCell(2, 0, F.Tile(1));
		FPaperTileInfo Garbage;
		Garbage.PackedTileIndex = 3;   // no tile set: invalid, normalised to empty
		TestEqual(TEXT("two cleared"), Replace(F, nullptr, F.Tile(1), Garbage), 2);
		TestFalse(TEXT("(0,0) empty"), F.Layer->GetCell(0, 0).IsValid());
		TestFalse(TEXT("(2,0) empty"), F.Layer->GetCell(2, 0).IsValid());
		TestEqual(TEXT("empty cells are exactly the default value"), F.Layer->GetCell(0, 0), FPaperTileInfo());
	}

	// Flip flags of the Replace tile are kept as given
	{
		FFixture F(2, 1);
		F.Layer->SetCell(0, 0, F.Tile(1));
		FPaperTileInfo To = F.Tile(4);
		To.ToggleFlag(EPaperTileFlags::FlipVertical);
		Replace(F, nullptr, F.Tile(1), To);
		TestEqual(TEXT("replacement keeps its flags"), F.Layer->GetCell(0, 0), To);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInkFoldReplaceUndoTest, "InkFold.Replace.Undo",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FInkFoldReplaceUndoTest::RunTest(const FString& Parameters)
{
	if (!GEditor || !GEditor->Trans)
	{
		AddError(TEXT("No editor transaction buffer"));
		return false;
	}

	FFixture F(4, 1);
	F.Layer->SetCell(0, 0, F.Tile(1));
	F.Layer->SetCell(3, 0, F.Tile(1));

	// A replace that cannot match opens no transaction
	const int32 Q0 = GEditor->Trans->GetQueueLength();
	Replace(F, nullptr, F.Tile(7), F.Tile(8));
	TestEqual(TEXT("no-match leaves no undo entry"), GEditor->Trans->GetQueueLength(), Q0);

	// A real replace is ONE entry for any number of cells
	TestEqual(TEXT("two cells"), Replace(F, nullptr, F.Tile(1), F.Tile(2)), 2);
	TestEqual(TEXT("one undo entry"), GEditor->Trans->GetQueueLength(), Q0 + 1);

	GEditor->UndoTransaction();
	TestEqual(TEXT("undo restores (0,0) [U until run]"), F.Layer->GetCell(0, 0), F.Tile(1));
	TestEqual(TEXT("undo restores (3,0) [U until run]"), F.Layer->GetCell(3, 0), F.Tile(1));

	// Leave the editor undo queue exactly as we found it: a step left in the "undone" state would be
	// dropped by the NEXT transaction of any other test, shifting its queue-length arithmetic (see N49).
	GEditor->RedoTransaction();
	TestEqual(TEXT("redo re-applies (0,0)"), F.Layer->GetCell(0, 0), F.Tile(2));
	TestEqual(TEXT("redo re-applies (3,0)"), F.Layer->GetCell(3, 0), F.Tile(2));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInkFoldReplaceStateTest, "InkFold.Replace.State",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FInkFoldReplaceStateTest::RunTest(const FString& Parameters)
{
	UPaperTileSet* Set = NewObject<UPaperTileSet>(GetTransientPackage());
	FPaperTileInfo Tile;
	Tile.TileSet = Set;
	Tile.PackedTileIndex = 3;

	FInkFoldEditorState State;
	int32 NumNotifications = 0;
	State.OnChanged.AddLambda([&NumNotifications]() { ++NumNotifications; });

	TestFalse(TEXT("Find starts empty"), State.GetReplaceFrom().IsValid());
	TestFalse(TEXT("Replace-with starts empty"), State.GetReplaceTo().IsValid());

	State.SetReplaceFrom(Tile);
	TestEqual(TEXT("Find stored"), State.GetReplaceFrom(), Tile);
	TestEqual(TEXT("one notification"), NumNotifications, 1);

	FPaperTileInfo Garbage;
	Garbage.PackedTileIndex = 9;
	State.SetReplaceTo(Garbage);
	TestEqual(TEXT("invalid value stored as the default empty cell"), State.GetReplaceTo(), FPaperTileInfo());
	TestEqual(TEXT("two notifications"), NumNotifications, 2);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
