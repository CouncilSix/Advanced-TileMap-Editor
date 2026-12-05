// InkFold. All Rights Reserved.
//
// Phase H4: automation tests for the tile tag logic. Put in Private/Tests/. Run: Automation RunTests InkFold.Tags
// Not covered (needs a tile sheet texture or UI, manual checklist): ApplyTag writing into a real tile set and its undo,
// the "Tile tags" panel, the HUD tag, the Select by tag button glue.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "InkFoldTileTags.h"
#include "PaperTileLayer.h"
#include "PaperTileSet.h"
#include "UObject/Package.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInkFoldTagNormalizeTest, "InkFold.Tags.Normalize",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FInkFoldTagNormalizeTest::RunTest(const FString& Parameters)
{
	using namespace InkFoldTileTags;

	TestTrue(TEXT("trimmed"), NormalizeTag(TEXT("  door \t")) == FName(TEXT("door")));
	TestTrue(TEXT("empty = no tag"), NormalizeTag(TEXT("")).IsNone());
	TestTrue(TEXT("blank = no tag"), NormalizeTag(TEXT("   \t ")).IsNone());
	TestTrue(TEXT("inner spaces kept"), NormalizeTag(TEXT("  big door ")) == FName(TEXT("big door")));
	TestTrue(TEXT("case-insensitive (FName)"), NormalizeTag(TEXT("Door")) == NormalizeTag(TEXT("dOOr")));

	const FString Long = FString::ChrN(MaxTagLength + 30, TEXT('a'));
	TestEqual(TEXT("over-long tag is cut"), NormalizeTag(Long).ToString().Len(), MaxTagLength);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInkFoldTagPlanSetTest, "InkFold.Tags.PlanSetTag",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FInkFoldTagPlanSetTest::RunTest(const FString& Parameters)
{
	using namespace InkFoldTileTags;

	// 6 tiles; only tile 1 carries "a"
	const FName A(TEXT("a"));
	auto Current = [A](int32 Index) -> FName { return Index == 1 ? A : FName(); };
	const int32 Count = 6;

	{
		const FSetTagPlan Plan = PlanSetTag({ 0, 1, 2 }, Count, A, Current);
		TestTrue(TEXT("apply"), Plan.Outcome == ESetTagOutcome::Apply);
		TestTrue(TEXT("only tiles that change (0 and 2)"), Plan.TileIndices == TArray<int32>({ 0, 2 }));
	}
	{
		const FSetTagPlan Plan = PlanSetTag({ 1 }, Count, A, Current);
		TestTrue(TEXT("already tagged: no change"), Plan.Outcome == ESetTagOutcome::NoChange);
		TestEqual(TEXT("nothing planned"), Plan.TileIndices.Num(), 0);
	}
	{
		const FSetTagPlan Plan = PlanSetTag({ -1, 6, 99 }, Count, A, Current);
		TestTrue(TEXT("every index out of range: no tiles"), Plan.Outcome == ESetTagOutcome::NoTiles);
	}
	TestTrue(TEXT("empty list: no tiles"), PlanSetTag({}, Count, A, Current).Outcome == ESetTagOutcome::NoTiles);
	TestTrue(TEXT("zero tiles in the set: no tiles"), PlanSetTag({ 0 }, 0, A, Current).Outcome == ESetTagOutcome::NoTiles);
	{
		const FSetTagPlan Plan = PlanSetTag({ 2, 2, 3, 2 }, Count, A, Current);
		TestTrue(TEXT("duplicates collapse, order kept"), Plan.TileIndices == TArray<int32>({ 2, 3 }));
	}
	{
		// Clearing (NAME_None): only the tagged tile changes
		const FSetTagPlan Plan = PlanSetTag({ 1, 2 }, Count, FName(), Current);
		TestTrue(TEXT("clear applies"), Plan.Outcome == ESetTagOutcome::Apply);
		TestTrue(TEXT("clear touches only tile 1"), Plan.TileIndices == TArray<int32>({ 1 }));
		TestTrue(TEXT("clearing untagged tiles: no change"), PlanSetTag({ 0, 2 }, Count, FName(), Current).Outcome == ESetTagOutcome::NoChange);
	}
	{
		// Out-of-range indices next to usable ones are skipped, not fatal
		const FSetTagPlan Plan = PlanSetTag({ 9, 0 }, Count, A, Current);
		TestTrue(TEXT("mixed: apply"), Plan.Outcome == ESetTagOutcome::Apply);
		TestTrue(TEXT("mixed: only the usable index"), Plan.TileIndices == TArray<int32>({ 0 }));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInkFoldTagSelectTest, "InkFold.Tags.PlanSelectByTag",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FInkFoldTagSelectTest::RunTest(const FString& Parameters)
{
	using namespace InkFoldTileTags;

	UPaperTileSet* Set = NewObject<UPaperTileSet>(GetTransientPackage());
	const FName Wall(TEXT("wall"));

	auto MakeTile = [Set](int32 Index) { FPaperTileInfo I; I.TileSet = Set; I.PackedTileIndex = Index; return I; };

	// 3x2 grid.   t1 t2 t1(flipped)
	//             .  t1 .
	FPaperTileInfo Grid[6];
	Grid[0] = MakeTile(1);
	Grid[1] = MakeTile(2);
	Grid[2] = MakeTile(1);
	Grid[2].ToggleFlag(EPaperTileFlags::FlipHorizontal);
	Grid[4] = MakeTile(1);

	auto GetCell = [&Grid](int32 X, int32 Y) { return Grid[Y * 3 + X]; };
	auto GetTag = [Wall](const FPaperTileInfo& Info) -> FName { return Info.GetTileIndex() == 1 ? Wall : FName(); };

	{
		const FSelectByTagPlan Plan = PlanSelectByTag(3, 2, GetCell, GetTag, Wall);
		TestTrue(TEXT("apply"), Plan.Outcome == ESelectByTagOutcome::Apply);
		TestEqual(TEXT("three cells (flip flags ignored)"), Plan.Cells.Num(), 3);
		if (Plan.Cells.Num() == 3)
		{
			TestEqual(TEXT("row-major first"), Plan.Cells[0], FIntPoint(0, 0));
			TestEqual(TEXT("row-major second (flipped tile)"), Plan.Cells[1], FIntPoint(2, 0));
			TestEqual(TEXT("row-major third"), Plan.Cells[2], FIntPoint(1, 1));
		}
	}
	TestTrue(TEXT("no tag: NoTag"), PlanSelectByTag(3, 2, GetCell, GetTag, FName()).Outcome == ESelectByTagOutcome::NoTag);
	TestTrue(TEXT("unknown tag: NoMatch"), PlanSelectByTag(3, 2, GetCell, GetTag, FName(TEXT("nope"))).Outcome == ESelectByTagOutcome::NoMatch);

	// Empty cells never match, whatever the tag lookup says
	auto AlwaysWall = [Wall](const FPaperTileInfo&) -> FName { return Wall; };
	TestEqual(TEXT("empty cells never match"), PlanSelectByTag(3, 2, GetCell, AlwaysWall, Wall).Cells.Num(), 4);
	TestTrue(TEXT("empty grid: NoMatch"), PlanSelectByTag(0, 0, GetCell, GetTag, Wall).Outcome == ESelectByTagOutcome::NoMatch);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInkFoldTileTagLookupTest, "InkFold.Tags.TileTag",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FInkFoldTileTagLookupTest::RunTest(const FString& Parameters)
{
	using namespace InkFoldTileTags;

	TestTrue(TEXT("empty cell: no tag"), GetTileTag(FPaperTileInfo()).IsNone());

	// A transient tile set has no sheet and no per-tile data: no tag, no crash [I: GetTileUserData returns NAME_None without metadata]
	UPaperTileSet* Set = NewObject<UPaperTileSet>(GetTransientPackage());
	FPaperTileInfo Tile;
	Tile.TileSet = Set;
	Tile.PackedTileIndex = 3;
	TestTrue(TEXT("tile without metadata: no tag"), GetTileTag(Tile).IsNone());
	Tile.ToggleFlag(EPaperTileFlags::FlipVertical);
	TestTrue(TEXT("flip flags do not break the lookup"), GetTileTag(Tile).IsNone());

	// PlanSetTagForSet drops indices that have no metadata slot
	TestTrue(TEXT("no metadata: no usable tiles"), PlanSetTagForSet(Set, { 0, 1, 2 }, FName(TEXT("x"))).Outcome == ESetTagOutcome::NoTiles);
	TestTrue(TEXT("null tile set: no tiles"), PlanSetTagForSet(nullptr, { 0 }, FName(TEXT("x"))).Outcome == ESetTagOutcome::NoTiles);
	TestEqual(TEXT("ApplyTag on a no-op plan writes nothing"), ApplyTag(Set, FSetTagPlan(), FName(TEXT("x"))), 0);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
