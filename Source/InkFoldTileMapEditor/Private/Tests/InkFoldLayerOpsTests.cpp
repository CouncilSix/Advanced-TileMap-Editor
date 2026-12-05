// InkFold. All Rights Reserved.
//
// Phase H7: automation tests for the layer shortcut planning and the key decisions for the new bindings.
// Put in Private/Tests/. Run: Automation RunTests InkFold.LayerOps   and   Automation RunTests InkFold.Keys
// Not covered (mode glue, manual checklist): the mode functions themselves (selection change, the one-step
// reorder transaction, the lock toggle) and the Details refresh they trigger.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "InkFoldKeyDispatch.h"
#include "InkFoldLayerOps.h"

namespace InkFoldLayerKeyTests
{
	static InkFoldKeys::FResult Press(const FKey& Key, EInputEvent Event, bool bCtrl, bool bShift, bool bAlt, const InkFoldKeys::FKeyState& State = InkFoldKeys::FKeyState())
	{
		InkFoldKeys::FKeyInput In;
		In.Key = Key;
		In.Event = Event;
		In.bCtrl = bCtrl;
		In.bShift = bShift;
		In.bAlt = bAlt;
		return InkFoldKeys::Resolve(In, State);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInkFoldLayerSelectPlanTest, "InkFold.LayerOps.SelectRelative",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FInkFoldLayerSelectPlanTest::RunTest(const FString& Parameters)
{
	using namespace InkFoldLayerOps;

	TestEqual(TEXT("one above"), PlanSelectRelative(5, 2, -1), 1);
	TestEqual(TEXT("one below"), PlanSelectRelative(5, 2, 1), 3);
	TestEqual(TEXT("top edge: nothing above"), PlanSelectRelative(5, 0, -1), (int32)INDEX_NONE);
	TestEqual(TEXT("bottom edge: nothing below"), PlanSelectRelative(5, 4, 1), (int32)INDEX_NONE);
	TestEqual(TEXT("no wrap-around"), PlanSelectRelative(5, 4, 1), (int32)INDEX_NONE);
	TestEqual(TEXT("zero delta: no change"), PlanSelectRelative(5, 2, 0), (int32)INDEX_NONE);
	TestEqual(TEXT("no layers"), PlanSelectRelative(0, 0, 1), (int32)INDEX_NONE);
	TestEqual(TEXT("single layer, down"), PlanSelectRelative(1, 0, 1), (int32)INDEX_NONE);
	TestEqual(TEXT("invalid selection selects the first layer"), PlanSelectRelative(5, INDEX_NONE, 1), 0);
	TestEqual(TEXT("selection past the end selects the first layer"), PlanSelectRelative(5, 9, -1), 0);
	TestEqual(TEXT("bigger step inside the range"), PlanSelectRelative(5, 1, 3), 4);
	TestEqual(TEXT("bigger step off the end"), PlanSelectRelative(5, 1, 4), (int32)INDEX_NONE);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInkFoldLayerMovePlanTest, "InkFold.LayerOps.Move",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FInkFoldLayerMovePlanTest::RunTest(const FString& Parameters)
{
	using namespace InkFoldLayerOps;

	{
		const FMovePlan Plan = PlanMove(4, 2, -1);
		TestTrue(TEXT("move up applies"), Plan.Outcome == EMoveOutcome::Apply);
		TestEqual(TEXT("up target"), Plan.Target, 1);
	}
	{
		const FMovePlan Plan = PlanMove(4, 2, 1);
		TestTrue(TEXT("move down applies"), Plan.Outcome == EMoveOutcome::Apply);
		TestEqual(TEXT("down target"), Plan.Target, 3);
	}
	TestTrue(TEXT("top layer cannot move up"), PlanMove(4, 0, -1).Outcome == EMoveOutcome::AtEdge);
	TestTrue(TEXT("bottom layer cannot move down"), PlanMove(4, 3, 1).Outcome == EMoveOutcome::AtEdge);
	TestTrue(TEXT("no layers"), PlanMove(0, 0, 1).Outcome == EMoveOutcome::NoLayer);
	TestTrue(TEXT("invalid selection"), PlanMove(4, INDEX_NONE, 1).Outcome == EMoveOutcome::NoLayer);
	TestTrue(TEXT("selection past the end"), PlanMove(4, 4, -1).Outcome == EMoveOutcome::NoLayer);
	TestTrue(TEXT("zero delta"), PlanMove(4, 2, 0).Outcome == EMoveOutcome::NoChange);
	TestEqual(TEXT("a refused plan has no target"), PlanMove(4, 0, -1).Target, (int32)INDEX_NONE);
	TestTrue(TEXT("single layer cannot move"), PlanMove(1, 0, 1).Outcome == EMoveOutcome::AtEdge);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInkFoldKeysLayersTest, "InkFold.Keys.Layers",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FInkFoldKeysLayersTest::RunTest(const FString& Parameters)
{
	using namespace InkFoldLayerKeyTests;
	using InkFoldKeys::EAction;
	using InkFoldKeys::FKeyState;

	struct FCase { FKey Key; bool bCtrl; EAction Expected; const TCHAR* Name; };
	const FCase Cases[] = {
		{ EKeys::RightBracket, false, EAction::SelectLayerAbove, TEXT("]") },
		{ EKeys::LeftBracket,  false, EAction::SelectLayerBelow, TEXT("[") },
		{ EKeys::RightBracket, true,  EAction::MoveLayerUp,      TEXT("Ctrl+]") },
		{ EKeys::LeftBracket,  true,  EAction::MoveLayerDown,    TEXT("Ctrl+[") },
		{ EKeys::K,            false, EAction::ToggleLayerLock,  TEXT("K") },
	};

	FKeyState Drag;
	Drag.bInteractionActive = true;
	FKeyState Floating;
	Floating.bFloatingPaste = true;
	FKeyState NoState;
	NoState.bHasState = false;

	for (const FCase& C : Cases)
	{
		const InkFoldKeys::FResult R = Press(C.Key, IE_Pressed, C.bCtrl, false, false);
		TestTrue(FString::Printf(TEXT("%s press acts"), C.Name), R.Action == C.Expected);
		TestTrue(FString::Printf(TEXT("%s press consumed"), C.Name), R.bConsume);

		// N35 net: release and repeat never act
		for (EInputEvent Event : { IE_Released, IE_Repeat })
		{
			TestTrue(FString::Printf(TEXT("%s non-press: none"), C.Name), Press(C.Key, Event, C.bCtrl, false, false).Action == EAction::None);
		}

		TestTrue(FString::Printf(TEXT("%s with Alt: none"), C.Name), Press(C.Key, IE_Pressed, C.bCtrl, false, true).Action == EAction::None);
		TestTrue(FString::Printf(TEXT("%s with Shift: none"), C.Name), Press(C.Key, IE_Pressed, C.bCtrl, true, false).Action == EAction::None);
		TestTrue(FString::Printf(TEXT("%s during a drag: none"), C.Name), Press(C.Key, IE_Pressed, C.bCtrl, false, false, Drag).Action == EAction::None);
		TestTrue(FString::Printf(TEXT("%s while a paste floats: none"), C.Name), Press(C.Key, IE_Pressed, C.bCtrl, false, false, Floating).Action == EAction::None);
		TestTrue(FString::Printf(TEXT("%s without state: none"), C.Name), Press(C.Key, IE_Pressed, C.bCtrl, false, false, NoState).Action == EAction::None);
	}

	// K with Ctrl is not the lock toggle
	TestTrue(TEXT("Ctrl+K: none"), Press(EKeys::K, IE_Pressed, true, false, false).Action == EAction::None);

	// The new keys must not have stolen an existing binding
	TestTrue(TEXT("B still selects Paint"), Press(EKeys::B, IE_Pressed, false, false, false).Action == EAction::SelectTool);
	TestTrue(TEXT("Z still rotates"), Press(EKeys::Z, IE_Pressed, false, false, false).Action == EAction::Transform);
	TestTrue(TEXT("Ctrl+V still pastes"), Press(EKeys::V, IE_Pressed, true, false, false).Action == EAction::BeginPaste);
	TestTrue(TEXT("Ctrl+Z still falls through to undo"), !Press(EKeys::Z, IE_Pressed, true, false, false).bConsume);

	// Brute-force N35 net for the new keys: a non-press event never acts, any modifier or state combination
	const FKey Keys[] = { EKeys::LeftBracket, EKeys::RightBracket, EKeys::K };
	for (const FKey& Key : Keys)
	{
		for (EInputEvent Event : { IE_Released, IE_Repeat })
		{
			for (int32 Bits = 0; Bits < 32; ++Bits)
			{
				FKeyState S;
				S.bInteractionActive = (Bits & 1) != 0;
				S.bFloatingPaste = (Bits & 2) != 0;
				S.bHasSelection = (Bits & 4) != 0;
				const bool bCtrl = (Bits & 8) != 0;
				const bool bShift = (Bits & 16) != 0;
				TestTrue(FString::Printf(TEXT("%s non-press never acts (bits %d)"), *Key.ToString(), Bits), Press(Key, Event, bCtrl, bShift, false, S).Action == EAction::None);
			}
		}
	}
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
