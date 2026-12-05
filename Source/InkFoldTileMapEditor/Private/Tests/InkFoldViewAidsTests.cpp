// InkFold. All Rights Reserved.
//
// Phase H2: automation tests for the view-aid logic (guides, framing, reference placement), the new
// Home / F key decisions, and the editor-state setters. Put in Private/Tests/.
// Run: Automation RunTests InkFold.View   and   Automation RunTests InkFold.Keys
// Not covered (rendering / mode glue, manual checklist): guide lines on screen, camera framing, the reference image.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "InkFoldEditorState.h"
#include "InkFoldKeyDispatch.h"
#include "InkFoldTileSelection.h"
#include "InkFoldViewAids.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInkFoldGuidesTest, "InkFold.View.Guides",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FInkFoldGuidesTest::RunTest(const FString& Parameters)
{
	using namespace InkFoldGuides;

	TestEqual(TEXT("clamp low"), ClampSpacing(0), 1);
	TestEqual(TEXT("clamp negative"), ClampSpacing(-5), 1);
	TestEqual(TEXT("clamp high"), ClampSpacing(5000), 1024);
	TestEqual(TEXT("in range kept"), ClampSpacing(16), 16);

	const TArray<int32> A = LinePositions(100, 16);
	TestEqual(TEXT("100 / 16: 0..96 = 7 lines"), A.Num(), 7);
	TestEqual(TEXT("first is 0"), A[0], 0);
	TestEqual(TEXT("last is 96"), A.Last(), 96);

	const TArray<int32> B = LinePositions(32, 16);
	TestEqual(TEXT("far edge included when it is a multiple"), B.Num(), 3);
	TestEqual(TEXT("last is 32"), B.Last(), 32);

	TestEqual(TEXT("extent 0: nothing"), LinePositions(0, 16).Num(), 0);
	TestEqual(TEXT("negative extent: nothing"), LinePositions(-4, 16).Num(), 0);
	TestEqual(TEXT("spacing 1 on extent 5: 6 lines"), LinePositions(5, 1).Num(), 6);
	TestEqual(TEXT("spacing 0 is clamped to 1"), LinePositions(5, 0).Num(), 6);
	TestEqual(TEXT("spacing larger than the map: only the 0 line"), LinePositions(10, 64).Num(), 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInkFoldFrameRectTest, "InkFold.View.Frame",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FInkFoldFrameRectTest::RunTest(const FString& Parameters)
{
	using namespace InkFoldFrame;

	const FIntRect Map = RectForMap(10, 8);
	TestEqual(TEXT("map min"), Map.Min, FIntPoint(0, 0));
	TestEqual(TEXT("map max"), Map.Max, FIntPoint(10, 8));
	TestEqual(TEXT("negative size is clamped"), RectForMap(-3, 4).Max, FIntPoint(0, 4));

	FInkFoldTileSelection Selection(10, 8);
	FIntRect Rect;
	TestFalse(TEXT("empty selection: no rect"), RectForSelection(Selection, 10, 8, Rect));

	Selection.ApplyRect(FIntPoint(2, 3), FIntPoint(4, 5), EInkFoldSelectionOp::Replace);
	TestTrue(TEXT("selection rect"), RectForSelection(Selection, 10, 8, Rect));
	TestEqual(TEXT("selection min"), Rect.Min, FIntPoint(2, 3));
	TestEqual(TEXT("selection max (exclusive)"), Rect.Max, FIntPoint(5, 6));

	TestFalse(TEXT("stale mask (map resized): no rect"), RectForSelection(Selection, 12, 8, Rect));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInkFoldReferenceMathTest, "InkFold.View.Reference",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FInkFoldReferenceMathTest::RunTest(const FString& Parameters)
{
	using namespace InkFoldReference;
	auto Near = [](float A, float B) { return FMath::IsNearlyEqual(A, B, 1e-4f); };

	TestTrue(TEXT("opacity clamps high"), Near(ClampOpacity(3.0f), 1.0f));
	TestTrue(TEXT("opacity clamps low"), Near(ClampOpacity(-1.0f), 0.0f));
	TestTrue(TEXT("scale clamps low"), Near(ClampScale(0.0f), MinScale));
	TestTrue(TEXT("scale clamps high"), Near(ClampScale(1000.0f), MaxScale));

	// 64x32 image, 16x16 tiles, offset (32,16) pixels, scale 2 -> x=2, y=1 tiles, 8x4 tiles
	const FTileRect R = ComputeTileRect(64, 32, 16, 16, 32.0f, 16.0f, 2.0f);
	TestTrue(TEXT("x"), Near(R.X, 2.0f));
	TestTrue(TEXT("y"), Near(R.Y, 1.0f));
	TestTrue(TEXT("width"), Near(R.Width, 8.0f));
	TestTrue(TEXT("height"), Near(R.Height, 4.0f));

	// Non-square tiles
	const FTileRect NS = ComputeTileRect(32, 32, 32, 16, 0.0f, 0.0f, 1.0f);
	TestTrue(TEXT("non-square width"), Near(NS.Width, 1.0f));
	TestTrue(TEXT("non-square height"), Near(NS.Height, 2.0f));

	// A zero tile size must not divide by zero
	const FTileRect Z = ComputeTileRect(10, 10, 0, 0, 0.0f, 0.0f, 1.0f);
	TestTrue(TEXT("zero tile size treated as 1"), Near(Z.Width, 10.0f) && Near(Z.Height, 10.0f));

	TestTrue(TEXT("fit: width limits"), Near(FitScale(100, 50, 200, 200), 2.0f));
	TestTrue(TEXT("fit: height limits"), Near(FitScale(50, 100, 200, 200), 2.0f));
	TestTrue(TEXT("fit: shrink"), Near(FitScale(400, 200, 200, 200), 0.5f));
	TestTrue(TEXT("fit: invalid sizes give 1"), Near(FitScale(0, 50, 200, 200), 1.0f) && Near(FitScale(10, 10, 0, 0), 1.0f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInkFoldViewStateTest, "InkFold.View.State",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FInkFoldViewStateTest::RunTest(const FString& Parameters)
{
	FInkFoldEditorState State;
	int32 NumNotifications = 0;
	State.OnChanged.AddLambda([&NumNotifications]() { ++NumNotifications; });

	TestFalse(TEXT("guides off by default"), State.IsGuidesEnabled());
	TestEqual(TEXT("default spacing"), State.GetGuideSpacing(), 16);

	State.SetGuidesEnabled(true);
	TestTrue(TEXT("guides on"), State.IsGuidesEnabled());
	TestEqual(TEXT("one notification"), NumNotifications, 1);
	State.SetGuidesEnabled(true);
	TestEqual(TEXT("same value: no notification"), NumNotifications, 1);

	State.SetGuideSpacing(0);
	TestEqual(TEXT("spacing clamped"), State.GetGuideSpacing(), 1);
	TestEqual(TEXT("two notifications"), NumNotifications, 2);
	State.SetGuideSpacing(-9);
	TestEqual(TEXT("clamped to the same value: no notification"), NumNotifications, 2);

	TestTrue(TEXT("reference visible by default"), State.GetReferenceSettings().bVisible);
	TestTrue(TEXT("default opacity 0.5"), FMath::IsNearlyEqual(State.GetReferenceSettings().Opacity, 0.5f));
	TestTrue(TEXT("no texture by default"), State.GetReferenceTexture() == nullptr);

	State.SetReferenceOpacity(7.0f);
	TestTrue(TEXT("opacity clamped"), FMath::IsNearlyEqual(State.GetReferenceSettings().Opacity, 1.0f));
	State.SetReferenceScale(0.0f);
	TestTrue(TEXT("scale clamped"), FMath::IsNearlyEqual(State.GetReferenceSettings().Scale, InkFoldReference::MinScale));
	State.SetReferenceOffset(5.0f, -3.0f);
	TestTrue(TEXT("offset stored"), FMath::IsNearlyEqual(State.GetReferenceSettings().OffsetX, 5.0f) && FMath::IsNearlyEqual(State.GetReferenceSettings().OffsetY, -3.0f));

	const int32 Before = NumNotifications;
	State.SetReferenceOffset(5.0f, -3.0f);
	State.SetReferenceTexture(nullptr);
	TestEqual(TEXT("unchanged offset / texture: no notification"), NumNotifications, Before);

	State.SetReferenceOffset(5000.0f, -5000.0f);
	TestTrue(TEXT("offset X clamped to +max"), FMath::IsNearlyEqual(State.GetReferenceSettings().OffsetX, InkFoldReference::MaxOffset));
	TestTrue(TEXT("offset Y clamped to -max"), FMath::IsNearlyEqual(State.GetReferenceSettings().OffsetY, -InkFoldReference::MaxOffset));
	State.SetReferenceScale(50.0f);
	TestTrue(TEXT("scale clamped to 5"), FMath::IsNearlyEqual(State.GetReferenceSettings().Scale, InkFoldReference::MaxScale));
	return true;
}

namespace InkFoldViewKeyTests
{
	using namespace InkFoldKeys;

	static FResult RunKey(const FKey& Key, EInputEvent Event, bool bCtrl, bool bShift, bool bAlt, const FKeyState& State = FKeyState())
	{
		FKeyInput In;
		In.Key = Key;
		In.Event = Event;
		In.bCtrl = bCtrl;
		In.bShift = bShift;
		In.bAlt = bAlt;
		return Resolve(In, State);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInkFoldKeysFrameTest, "InkFold.Keys.Frame",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FInkFoldKeysFrameTest::RunTest(const FString& Parameters)
{
	using namespace InkFoldViewKeyTests;
	using InkFoldKeys::EAction;
	using InkFoldKeys::FKeyState;

	struct FCase { FKey Key; EAction Expected; const TCHAR* Name; };
	const FCase Cases[] = {
		{ EKeys::Home, EAction::FrameMap,       TEXT("Home") },
		{ EKeys::F,    EAction::FrameSelection, TEXT("F") },
	};

	for (const FCase& C : Cases)
	{
		const InkFoldKeys::FResult Press = RunKey(C.Key, IE_Pressed, false, false, false);
		TestTrue(FString::Printf(TEXT("%s press acts"), C.Name), Press.Action == C.Expected);
		TestTrue(FString::Printf(TEXT("%s press consumed"), C.Name), Press.bConsume);

		// N35 net: release and repeat never act
		for (EInputEvent Event : { IE_Released, IE_Repeat })
		{
			TestTrue(FString::Printf(TEXT("%s non-press: none"), C.Name), RunKey(C.Key, Event, false, false, false).Action == EAction::None);
		}

		TestTrue(FString::Printf(TEXT("%s with Shift: none"), C.Name), RunKey(C.Key, IE_Pressed, false, true, false).Action == EAction::None);
		TestTrue(FString::Printf(TEXT("%s with Ctrl: none"), C.Name), RunKey(C.Key, IE_Pressed, true, false, false).Action == EAction::None);
		TestTrue(FString::Printf(TEXT("%s with Alt: none"), C.Name), RunKey(C.Key, IE_Pressed, false, false, true).Action == EAction::None);

		FKeyState Drag;
		Drag.bInteractionActive = true;
		TestTrue(FString::Printf(TEXT("%s during a drag: none"), C.Name), RunKey(C.Key, IE_Pressed, false, false, false, Drag).Action == EAction::None);

		FKeyState NoState;
		NoState.bHasState = false;
		TestTrue(FString::Printf(TEXT("%s without state: none"), C.Name), RunKey(C.Key, IE_Pressed, false, false, false, NoState).Action == EAction::None);

		// Framing the camera is harmless while a paste floats
		FKeyState Floating;
		Floating.bFloatingPaste = true;
		TestTrue(FString::Printf(TEXT("%s while floating: acts"), C.Name), RunKey(C.Key, IE_Pressed, false, false, false, Floating).Action == C.Expected);
	}

	// The new keys must not have stolen an existing binding
	TestTrue(TEXT("B still selects Paint"), RunKey(EKeys::B, IE_Pressed, false, false, false).Action == EAction::SelectTool);
	TestTrue(TEXT("Z still rotates"), RunKey(EKeys::Z, IE_Pressed, false, false, false).Action == EAction::Transform);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
