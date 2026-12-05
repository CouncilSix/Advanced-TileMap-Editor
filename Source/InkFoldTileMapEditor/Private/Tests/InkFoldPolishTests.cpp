// InkFold. All Rights Reserved.
//
// Phase H10: automation tests for the polish logic. Put in Private/Tests/.
// Run: Automation RunTests InkFold.Palette   and   Automation RunTests InkFold.Settings
// Not covered (UI glue, manual checklist): the tile preview drawing, the palette highlight on screen,
// the window restoring / saving the reference through the settings object, the .ini round trip.
// The saved-reference tests use a TRANSIENT settings object, never the user's real settings.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include <limits>

#include "InkFoldEditorSettings.h"
#include "InkFoldEditorState.h"
#include "InkFoldPaletteLogic.h"
#include "InkFoldSettingsLogic.h"
#include "PaperTileSet.h"
#include "UObject/Package.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInkFoldPaletteDeriveTest, "InkFold.Palette.DeriveSelection",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FInkFoldPaletteDeriveTest::RunTest(const FString& Parameters)
{
	using namespace InkFoldPalette;

	FIntPoint TopLeft = FIntPoint(-7, -7);
	FIntPoint Dims = FIntPoint(-7, -7);

	// A 4x3 sheet: cell (x,y) has index x + y*4. A 2x2 block at (1,1) holds 5,6,9,10.
	TestTrue(TEXT("2x2 block"), DeriveSelection(TArray<int32>{ 5, 6, 9, 10 }, 2, 2, 4, 3, TopLeft, Dims));
	TestEqual(TEXT("block top-left"), TopLeft, FIntPoint(1, 1));
	TestEqual(TEXT("block size"), Dims, FIntPoint(2, 2));

	TestTrue(TEXT("single tile (a Pick)"), DeriveSelection(TArray<int32>{ 7 }, 1, 1, 4, 3, TopLeft, Dims));
	TestEqual(TEXT("single top-left"), TopLeft, FIntPoint(3, 1));
	TestEqual(TEXT("single size"), Dims, FIntPoint(1, 1));

	TestTrue(TEXT("the whole sheet"), DeriveSelection(TArray<int32>{ 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11 }, 4, 3, 4, 3, TopLeft, Dims));
	TestEqual(TEXT("whole sheet top-left"), TopLeft, FIntPoint(0, 0));

	// Failures leave the outputs alone
	TopLeft = FIntPoint(-7, -7);
	Dims = FIntPoint(-7, -7);
	TestFalse(TEXT("not a rectangle of consecutive cells"), DeriveSelection(TArray<int32>{ 5, 6, 9, 11 }, 2, 2, 4, 3, TopLeft, Dims));
	TestFalse(TEXT("cells in the wrong order"), DeriveSelection(TArray<int32>{ 6, 5, 10, 9 }, 2, 2, 4, 3, TopLeft, Dims));
	TestFalse(TEXT("runs off the right edge"), DeriveSelection(TArray<int32>{ 3, 4, 7, 8 }, 2, 2, 4, 3, TopLeft, Dims));
	TestFalse(TEXT("runs off the bottom edge"), DeriveSelection(TArray<int32>{ 8, 9, 12, 13 }, 2, 2, 4, 3, TopLeft, Dims));
	TestFalse(TEXT("a gap (empty cell or other tile set)"), DeriveSelection(TArray<int32>{ 5, INDEX_NONE, 9, 10 }, 2, 2, 4, 3, TopLeft, Dims));
	TestFalse(TEXT("first cell empty"), DeriveSelection(TArray<int32>{ INDEX_NONE, 6, 9, 10 }, 2, 2, 4, 3, TopLeft, Dims));
	TestFalse(TEXT("first index outside the sheet"), DeriveSelection(TArray<int32>{ 12 }, 1, 1, 4, 3, TopLeft, Dims));
	TestFalse(TEXT("cell count does not match the size"), DeriveSelection(TArray<int32>{ 5, 6, 9 }, 2, 2, 4, 3, TopLeft, Dims));
	TestFalse(TEXT("zero width"), DeriveSelection(TArray<int32>(), 0, 2, 4, 3, TopLeft, Dims));
	TestFalse(TEXT("sheet with no tiles"), DeriveSelection(TArray<int32>{ 0 }, 1, 1, 0, 0, TopLeft, Dims));
	TestEqual(TEXT("outputs untouched on failure (top-left)"), TopLeft, FIntPoint(-7, -7));
	TestEqual(TEXT("outputs untouched on failure (size)"), Dims, FIntPoint(-7, -7));

	// The brush wrapper: a transient tile set has no sheet (zero tile counts), so nothing can match
	UPaperTileSet* Set = NewObject<UPaperTileSet>(GetTransientPackage());
	FInkFoldBrush Brush;
	TestFalse(TEXT("invalid brush"), DeriveSelectionForBrush(Brush, Set, TopLeft, Dims));
	FPaperTileInfo Tile;
	Tile.TileSet = Set;
	Tile.PackedTileIndex = 3;
	Brush.SetSingle(Tile);
	TestFalse(TEXT("tile set without a sheet"), DeriveSelectionForBrush(Brush, Set, TopLeft, Dims));
	TestFalse(TEXT("null tile set"), DeriveSelectionForBrush(Brush, nullptr, TopLeft, Dims));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInkFoldSanitizeReferenceTest, "InkFold.Settings.SanitizeReference",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FInkFoldSanitizeReferenceTest::RunTest(const FString& Parameters)
{
	using namespace InkFoldSettings;
	auto Near = [](float A, float B) { return FMath::IsNearlyEqual(A, B, 1e-4f); };
	const InkFoldReference::FSettings Defaults;
	const float NaN = std::numeric_limits<float>::quiet_NaN();
	const float Inf = std::numeric_limits<float>::infinity();

	{
		InkFoldReference::FSettings Good;
		Good.bVisible = false;
		Good.Opacity = 0.25f;
		Good.Scale = 2.0f;
		Good.OffsetX = 40.0f;
		Good.OffsetY = -12.0f;
		const InkFoldReference::FSettings Result = SanitizeReference(Good);
		TestFalse(TEXT("visible flag kept"), Result.bVisible);
		TestTrue(TEXT("opacity kept"), Near(Result.Opacity, 0.25f));
		TestTrue(TEXT("scale kept"), Near(Result.Scale, 2.0f));
		TestTrue(TEXT("offset X kept"), Near(Result.OffsetX, 40.0f));
		TestTrue(TEXT("offset Y kept"), Near(Result.OffsetY, -12.0f));
	}
	{
		InkFoldReference::FSettings Wild;
		Wild.Opacity = 9.0f;
		Wild.Scale = 1000.0f;
		Wild.OffsetX = 1.0e6f;
		Wild.OffsetY = -1.0e6f;
		const InkFoldReference::FSettings Result = SanitizeReference(Wild);
		TestTrue(TEXT("opacity clamps to 1"), Near(Result.Opacity, 1.0f));
		TestTrue(TEXT("scale clamps to the maximum"), Near(Result.Scale, InkFoldReference::MaxScale));
		TestTrue(TEXT("offset X clamps to the maximum"), Near(Result.OffsetX, InkFoldReference::MaxOffset));
		TestTrue(TEXT("offset Y clamps to the minimum"), Near(Result.OffsetY, -InkFoldReference::MaxOffset));
	}
	{
		InkFoldReference::FSettings Broken;
		Broken.Opacity = NaN;
		Broken.Scale = Inf;
		Broken.OffsetX = NaN;
		Broken.OffsetY = -Inf;
		const InkFoldReference::FSettings Result = SanitizeReference(Broken);
		TestTrue(TEXT("NaN opacity gives the default"), Near(Result.Opacity, Defaults.Opacity));
		TestTrue(TEXT("infinite scale gives the default"), Near(Result.Scale, Defaults.Scale));
		TestTrue(TEXT("NaN offset X gives the default"), Near(Result.OffsetX, Defaults.OffsetX));
		TestTrue(TEXT("infinite offset Y gives the default"), Near(Result.OffsetY, Defaults.OffsetY));
	}
	{
		InkFoldReference::FSettings TooSmall;
		TooSmall.Scale = 0.0f;
		TestTrue(TEXT("scale below the minimum clamps up"), Near(SanitizeReference(TooSmall).Scale, InkFoldReference::MinScale));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInkFoldSavedReferenceStoreTest, "InkFold.Settings.SavedReferences",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FInkFoldSavedReferenceStoreTest::RunTest(const FString& Parameters)
{
	// A transient settings object: the user's real preferences are never touched by this test.
	UInkFoldEditorSettings* Settings = NewObject<UInkFoldEditorSettings>(GetTransientPackage());
	Settings->SavedReferences.Reset();

	const FSoftObjectPath MapA(TEXT("/Game/Test/Map_A.Map_A"));
	const FSoftObjectPath MapB(TEXT("/Game/Test/Map_B.Map_B"));

	TestNull(TEXT("nothing remembered at first"), Settings->FindSavedReference(MapA));

	FInkFoldSavedReference EntryA;
	EntryA.MapPath = MapA;
	EntryA.Opacity = 0.3f;
	Settings->StoreSavedReference(EntryA);
	const FInkFoldSavedReference* Found = Settings->FindSavedReference(MapA);
	if (!TestNotNull(TEXT("entry found after store"), Found))
	{
		return true;
	}
	TestTrue(TEXT("opacity stored"), FMath::IsNearlyEqual(Found->Opacity, 0.3f));
	TestNull(TEXT("another map has nothing"), Settings->FindSavedReference(MapB));

	// Storing the same map again replaces it (still one entry)
	EntryA.Opacity = 0.9f;
	Settings->StoreSavedReference(EntryA);
	TestEqual(TEXT("still one entry"), Settings->SavedReferences.Num(), 1);
	TestTrue(TEXT("value replaced"), FMath::IsNearlyEqual(Settings->FindSavedReference(MapA)->Opacity, 0.9f));

	// Two maps are independent
	FInkFoldSavedReference EntryB;
	EntryB.MapPath = MapB;
	Settings->StoreSavedReference(EntryB);
	TestEqual(TEXT("two entries"), Settings->SavedReferences.Num(), 2);

	Settings->RemoveSavedReference(MapA);
	TestNull(TEXT("A forgotten"), Settings->FindSavedReference(MapA));
	TestNotNull(TEXT("B kept"), Settings->FindSavedReference(MapB));
	Settings->RemoveSavedReference(MapA);   // removing a missing entry is harmless
	TestEqual(TEXT("still one entry"), Settings->SavedReferences.Num(), 1);

	// The cap drops the OLDEST entries
	Settings->SavedReferences.Reset();
	const int32 Total = UInkFoldEditorSettings::MaxSavedReferences + 6;
	for (int32 Index = 0; Index < Total; ++Index)
	{
		FInkFoldSavedReference Entry;
		Entry.MapPath = FSoftObjectPath(FString::Printf(TEXT("/Game/Test/Cap_%d.Cap_%d"), Index, Index));
		Settings->StoreSavedReference(Entry);
	}
	TestEqual(TEXT("capped"), Settings->SavedReferences.Num(), UInkFoldEditorSettings::MaxSavedReferences);
	TestNull(TEXT("oldest dropped"), Settings->FindSavedReference(FSoftObjectPath(TEXT("/Game/Test/Cap_0.Cap_0"))));
	TestNotNull(TEXT("newest kept"), Settings->FindSavedReference(FSoftObjectPath(FString::Printf(TEXT("/Game/Test/Cap_%d.Cap_%d"), Total - 1, Total - 1))));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
