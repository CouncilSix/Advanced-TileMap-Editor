// InkFold. All Rights Reserved.
//
// F6: automation tests for the pure key dispatcher. This is the regression net for N35
// (single-shot key actions firing on release/repeat or with the wrong modifiers).
// Run: Automation RunTests InkFold.Keys

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "InkFoldKeyDispatch.h"

namespace InkFoldKeyTests
{
	using namespace InkFoldKeys;

	static FResult Run(const FKey& Key, EInputEvent Event, bool bCtrl, bool bShift, bool bAlt, const FKeyState& State = FKeyState())
	{
		FKeyInput In;
		In.Key = Key;
		In.Event = Event;
		In.bCtrl = bCtrl;
		In.bShift = bShift;
		In.bAlt = bAlt;
		return Resolve(In, State);
	}

	static FKeyState WithSelection()
	{
		FKeyState S;
		S.bHasSelection = true;
		return S;
	}
	static FKeyState Dragging()
	{
		FKeyState S;
		S.bInteractionActive = true;
		return S;
	}
	static FKeyState Floating()
	{
		FKeyState S;
		S.bFloatingPaste = true;
		S.bHasSelection = true;
		return S;
	}
}

using namespace InkFoldKeyTests;

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInkFoldKeysCtrlActionsTest, "InkFold.Keys.CtrlActions",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FInkFoldKeysCtrlActionsTest::RunTest(const FString& Parameters)
{
	struct FCase { FKey Key; bool bShift; EAction Expected; const TCHAR* Name; };
	const FCase Cases[] = {
		{ EKeys::V, false, EAction::BeginPaste,       TEXT("Ctrl+V") },
		{ EKeys::D, false, EAction::DeselectAll,      TEXT("Ctrl+D") },
		{ EKeys::A, false, EAction::SelectAll,        TEXT("Ctrl+A") },
		{ EKeys::I, true,  EAction::InvertSelection,  TEXT("Ctrl+Shift+I") },
		{ EKeys::C, false, EAction::CopySelection,    TEXT("Ctrl+C") },
		{ EKeys::X, false, EAction::CutSelection,     TEXT("Ctrl+X") },
	};

	for (const FCase& C : Cases)
	{
		const FResult Press = Run(C.Key, IE_Pressed, true, C.bShift, false);
		TestTrue(FString::Printf(TEXT("%s press acts"), C.Name), Press.Action == C.Expected);
		TestTrue(FString::Printf(TEXT("%s press consumed"), C.Name), Press.bConsume);

		// N35: release and repeat must never act, but are still swallowed
		for (EInputEvent Event : { IE_Released, IE_Repeat })
		{
			const FResult Other = Run(C.Key, Event, true, C.bShift, false);
			TestTrue(FString::Printf(TEXT("%s non-press does not act"), C.Name), Other.Action == EAction::None);
			TestTrue(FString::Printf(TEXT("%s non-press swallowed"), C.Name), Other.bConsume);
		}

		// Alt anywhere: no action, not swallowed (the editor keeps Ctrl+Alt gestures)
		const FResult WithAlt = Run(C.Key, IE_Pressed, true, C.bShift, true);
		TestTrue(FString::Printf(TEXT("%s with Alt: no action"), C.Name), WithAlt.Action == EAction::None);
		TestFalse(FString::Printf(TEXT("%s with Alt: not swallowed"), C.Name), WithAlt.bConsume);

		// No editor state: nothing acts
		FKeyState NoState;
		NoState.bHasState = false;
		TestTrue(FString::Printf(TEXT("%s without state: no action"), C.Name), Run(C.Key, IE_Pressed, true, C.bShift, false, NoState).Action == EAction::None);
	}

	// Ctrl+I without Shift is not an action and not reserved
	const FResult CtrlI = Run(EKeys::I, IE_Pressed, true, false, false);
	TestTrue(TEXT("Ctrl+I no action"), CtrlI.Action == EAction::None);
	TestFalse(TEXT("Ctrl+I falls through"), CtrlI.bConsume);

	// Ctrl+W / F2 are reserved with no action
	TestTrue(TEXT("Ctrl+W swallowed"), Run(EKeys::W, IE_Pressed, true, false, false).bConsume);
	TestTrue(TEXT("Ctrl+W no action"), Run(EKeys::W, IE_Pressed, true, false, false).Action == EAction::None);
	TestTrue(TEXT("F2 swallowed"), Run(EKeys::F2, IE_Pressed, false, false, false).bConsume);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInkFoldKeysClearTest, "InkFold.Keys.DeleteBackspace",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FInkFoldKeysClearTest::RunTest(const FString& Parameters)
{
	for (const FKey& Key : { EKeys::Delete, EKeys::BackSpace })
	{
		const FResult Press = Run(Key, IE_Pressed, false, false, false);
		TestTrue(TEXT("press clears"), Press.Action == EAction::ClearSelectedTiles);
		TestTrue(TEXT("press consumed"), Press.bConsume);

		for (EInputEvent Event : { IE_Released, IE_Repeat })
		{
			const FResult Other = Run(Key, Event, false, false, false);
			TestTrue(TEXT("non-press does not clear (N35)"), Other.Action == EAction::None);
			TestTrue(TEXT("non-press swallowed"), Other.bConsume);
		}

		TestTrue(TEXT("while dragging: no clear"), Run(Key, IE_Pressed, false, false, false, Dragging()).Action == EAction::None);
		TestTrue(TEXT("while dragging: still swallowed"), Run(Key, IE_Pressed, false, false, false, Dragging()).bConsume);
		TestTrue(TEXT("while floating: no clear"), Run(Key, IE_Pressed, false, false, false, Floating()).Action == EAction::None);
		TestTrue(TEXT("with Ctrl: no clear"), Run(Key, IE_Pressed, true, false, false).Action == EAction::None);
		TestTrue(TEXT("with Ctrl: still swallowed"), Run(Key, IE_Pressed, true, false, false).bConsume);
		TestFalse(TEXT("with Alt: not swallowed"), Run(Key, IE_Pressed, false, false, true).bConsume);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInkFoldKeysTransformTest, "InkFold.Keys.Transform",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FInkFoldKeysTransformTest::RunTest(const FString& Parameters)
{
	{
		const FResult R = Run(EKeys::H, IE_Pressed, false, true, false);
		TestTrue(TEXT("Shift+H flips horizontally"), R.Action == EAction::Transform && R.Transform == EInkFoldTransform::FlipHorizontal);
		TestTrue(TEXT("consumed"), R.bConsume);
	}
	{
		const FResult R = Run(EKeys::V, IE_Pressed, false, true, false);
		TestTrue(TEXT("Shift+V flips vertically (not the Move tool)"), R.Action == EAction::Transform && R.Transform == EInkFoldTransform::FlipVertical);
	}
	TestTrue(TEXT("Z rotates CW"), Run(EKeys::Z, IE_Pressed, false, false, false).Transform == EInkFoldTransform::RotateCW);
	TestTrue(TEXT("Shift+Z rotates CCW"), Run(EKeys::Z, IE_Pressed, false, true, false).Transform == EInkFoldTransform::RotateCCW);
	TestTrue(TEXT("Z acts"), Run(EKeys::Z, IE_Pressed, false, false, false).Action == EAction::Transform);

	// N35: the exact failure: release/repeat must NOT transform
	for (EInputEvent Event : { IE_Released, IE_Repeat })
	{
		TestTrue(TEXT("Shift+H non-press: none"), Run(EKeys::H, Event, false, true, false).Action == EAction::None);
		TestTrue(TEXT("Shift+V non-press: none"), Run(EKeys::V, Event, false, true, false).Action == EAction::None);
		TestTrue(TEXT("Z non-press: none"), Run(EKeys::Z, Event, false, false, false).Action == EAction::None);
		TestTrue(TEXT("Shift+Z non-press: none"), Run(EKeys::Z, Event, false, true, false).Action == EAction::None);
	}

	// N35: Ctrl+Z must stay undo: no action, not swallowed (unless a drag is active)
	const FResult CtrlZ = Run(EKeys::Z, IE_Pressed, true, false, false);
	TestTrue(TEXT("Ctrl+Z: no transform"), CtrlZ.Action == EAction::None);
	TestFalse(TEXT("Ctrl+Z: falls through to undo"), CtrlZ.bConsume);
	TestFalse(TEXT("Ctrl+Y: falls through to redo"), Run(EKeys::Y, IE_Pressed, true, false, false).bConsume);
	TestTrue(TEXT("Ctrl+Z during a drag is swallowed"), Run(EKeys::Z, IE_Pressed, true, false, false, Dragging()).bConsume);
	TestTrue(TEXT("Ctrl+Y during a drag is swallowed"), Run(EKeys::Y, IE_Pressed, true, false, false, Dragging()).bConsume);
	TestTrue(TEXT("Ctrl+Z during a drag: no action"), Run(EKeys::Z, IE_Pressed, true, false, false, Dragging()).Action == EAction::None);

	// Alt blocks; drag blocks; floating allows (it transforms the floating copy)
	TestTrue(TEXT("Alt+Z: none"), Run(EKeys::Z, IE_Pressed, false, false, true).Action == EAction::None);
	TestTrue(TEXT("Z during a drag: none"), Run(EKeys::Z, IE_Pressed, false, false, false, Dragging()).Action == EAction::None);
	TestTrue(TEXT("Z while floating: transforms"), Run(EKeys::Z, IE_Pressed, false, false, false, Floating()).Action == EAction::Transform);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInkFoldKeysNudgeTest, "InkFold.Keys.Nudge",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FInkFoldKeysNudgeTest::RunTest(const FString& Parameters)
{
	struct FCase { FKey Key; FIntPoint Delta; };
	const FCase Cases[] = {
		{ EKeys::Left,  FIntPoint(-1, 0) },
		{ EKeys::Right, FIntPoint(1, 0) },
		{ EKeys::Up,    FIntPoint(0, -1) },
		{ EKeys::Down,  FIntPoint(0, 1) },
	};

	for (const FCase& C : Cases)
	{
		const FResult Press = Run(C.Key, IE_Pressed, false, false, false, WithSelection());
		TestTrue(TEXT("press nudges"), Press.Action == EAction::Nudge);
		TestTrue(TEXT("delta"), Press.NudgeDelta == C.Delta);
		TestTrue(TEXT("consumed"), Press.bConsume);

		for (EInputEvent Event : { IE_Released, IE_Repeat })
		{
			const FResult Other = Run(C.Key, Event, false, false, false, WithSelection());
			TestTrue(TEXT("held key does not repeat the move"), Other.Action == EAction::None);
			TestTrue(TEXT("but is swallowed (camera must not move)"), Other.bConsume);
		}

		// Falls through (camera) with nothing selected, with any modifier, during a drag, while floating
		TestFalse(TEXT("no selection: falls through"), Run(C.Key, IE_Pressed, false, false, false).bConsume);
		TestFalse(TEXT("Shift: falls through"), Run(C.Key, IE_Pressed, false, true, false, WithSelection()).bConsume);
		TestFalse(TEXT("Ctrl: falls through"), Run(C.Key, IE_Pressed, true, false, false, WithSelection()).bConsume);
		TestFalse(TEXT("Alt: falls through"), Run(C.Key, IE_Pressed, false, false, true, WithSelection()).bConsume);
		FKeyState Drag = Dragging();
		Drag.bHasSelection = true;
		TestFalse(TEXT("dragging: falls through"), Run(C.Key, IE_Pressed, false, false, false, Drag).bConsume);
		TestFalse(TEXT("floating: falls through"), Run(C.Key, IE_Pressed, false, false, false, Floating()).bConsume);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInkFoldKeysEscTest, "InkFold.Keys.Escape",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FInkFoldKeysEscTest::RunTest(const FString& Parameters)
{
	TestTrue(TEXT("floating: cancels the paste"), Run(EKeys::Escape, IE_Pressed, false, false, false, Floating()).Action == EAction::CancelPaste);

	FKeyState DragAndSel = Dragging();
	DragAndSel.bHasSelection = true;
	TestTrue(TEXT("drag: cancels the interaction (not deselect)"), Run(EKeys::Escape, IE_Pressed, false, false, false, DragAndSel).Action == EAction::CancelInteraction);

	TestTrue(TEXT("selection only: deselects"), Run(EKeys::Escape, IE_Pressed, false, false, false, WithSelection()).Action == EAction::ClearSelectionOnEsc);
	TestTrue(TEXT("deselect consumed"), Run(EKeys::Escape, IE_Pressed, false, false, false, WithSelection()).bConsume);

	const FResult Nothing = Run(EKeys::Escape, IE_Pressed, false, false, false);
	TestTrue(TEXT("nothing to cancel: no action"), Nothing.Action == EAction::None);
	TestFalse(TEXT("nothing to cancel: falls through"), Nothing.bConsume);

	TestTrue(TEXT("release does not act"), Run(EKeys::Escape, IE_Released, false, false, false, WithSelection()).Action == EAction::None);
	TestFalse(TEXT("release not consumed"), Run(EKeys::Escape, IE_Released, false, false, false, WithSelection()).bConsume);
	TestTrue(TEXT("repeat does not act"), Run(EKeys::Escape, IE_Repeat, false, false, false, WithSelection()).Action == EAction::None);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInkFoldKeysToolHotkeysTest, "InkFold.Keys.ToolHotkeys",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FInkFoldKeysToolHotkeysTest::RunTest(const FString& Parameters)
{
	struct FCase { FKey Key; bool bShift; EInkFoldTool Tool; const TCHAR* Name; };
	const FCase Cases[] = {
		{ EKeys::B, false, EInkFoldTool::Paint,          TEXT("B") },
		{ EKeys::E, false, EInkFoldTool::Erase,          TEXT("E") },
		{ EKeys::G, false, EInkFoldTool::Fill,           TEXT("G") },
		{ EKeys::I, false, EInkFoldTool::EyeDropper,     TEXT("I") },
		{ EKeys::M, false, EInkFoldTool::MarqueeRect,    TEXT("M") },
		{ EKeys::M, true,  EInkFoldTool::MarqueeEllipse, TEXT("Shift+M") },
		{ EKeys::W, false, EInkFoldTool::Wand,           TEXT("W") },
		{ EKeys::L, false, EInkFoldTool::Line,           TEXT("L") },
		{ EKeys::U, false, EInkFoldTool::Rectangle,      TEXT("U") },
		{ EKeys::U, true,  EInkFoldTool::Ellipse,        TEXT("Shift+U") },
		{ EKeys::V, false, EInkFoldTool::Move,           TEXT("V") },
	};

	for (const FCase& C : Cases)
	{
		const FResult Press = Run(C.Key, IE_Pressed, false, C.bShift, false);
		TestTrue(FString::Printf(TEXT("%s selects the tool"), C.Name), Press.Action == EAction::SelectTool && Press.Tool == C.Tool);
		TestTrue(FString::Printf(TEXT("%s consumed"), C.Name), Press.bConsume);

		for (EInputEvent Event : { IE_Released, IE_Repeat })
		{
			TestTrue(FString::Printf(TEXT("%s non-press: none (N35)"), C.Name), Run(C.Key, Event, false, C.bShift, false).Action == EAction::None);
		}
		TestTrue(FString::Printf(TEXT("%s with Ctrl: none"), C.Name), Run(C.Key, IE_Pressed, true, C.bShift, false).Action != EAction::SelectTool);
		TestTrue(FString::Printf(TEXT("%s with Alt: none"), C.Name), Run(C.Key, IE_Pressed, false, C.bShift, true).Action == EAction::None);
		TestTrue(FString::Printf(TEXT("%s during a drag: none"), C.Name), Run(C.Key, IE_Pressed, false, C.bShift, false, Dragging()).Action == EAction::None);
		FKeyState NoState;
		NoState.bHasState = false;
		TestTrue(FString::Printf(TEXT("%s without state: none"), C.Name), Run(C.Key, IE_Pressed, false, C.bShift, false, NoState).Action == EAction::None);
	}

	// Pre-F6 behaviour kept on purpose: only M and U read Shift
	TestTrue(TEXT("Shift+B still selects Paint"), Run(EKeys::B, IE_Pressed, false, true, false).Tool == EInkFoldTool::Paint);

	// Unbound keys fall through
	const FResult Q = Run(EKeys::Q, IE_Pressed, false, false, false);
	TestTrue(TEXT("unbound key: none"), Q.Action == EAction::None);
	TestFalse(TEXT("unbound key: falls through"), Q.bConsume);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInkFoldKeysFloatingTest, "InkFold.Keys.FloatingPaste",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FInkFoldKeysFloatingTest::RunTest(const FString& Parameters)
{
	// While a paste floats, selection/clipboard shortcuts are ignored but still swallowed
	for (const FKey& Key : { EKeys::D, EKeys::A, EKeys::C, EKeys::X })
	{
		const FResult R = Run(Key, IE_Pressed, true, false, false, Floating());
		TestTrue(TEXT("floating: Ctrl+key ignored"), R.Action == EAction::None);
		TestTrue(TEXT("floating: Ctrl+key swallowed"), R.bConsume);
	}
	TestTrue(TEXT("floating: Ctrl+Shift+I ignored"), Run(EKeys::I, IE_Pressed, true, true, false, Floating()).Action == EAction::None);

	// Ctrl+V is still dispatched (the mode ignores it when already floating)
	TestTrue(TEXT("floating: Ctrl+V dispatched"), Run(EKeys::V, IE_Pressed, true, false, false, Floating()).Action == EAction::BeginPaste);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInkFoldKeysDragTest, "InkFold.Keys.DuringDrag",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FInkFoldKeysDragTest::RunTest(const FString& Parameters)
{
	// While a drag is in progress, nothing but Esc may act
	const FKey Keys[] = { EKeys::D, EKeys::A, EKeys::C, EKeys::X, EKeys::V, EKeys::I, EKeys::H, EKeys::Z, EKeys::B, EKeys::Left, EKeys::Delete };
	for (const FKey& Key : Keys)
	{
		for (bool bCtrl : { false, true })
		{
			for (bool bShift : { false, true })
			{
				FKeyState S = Dragging();
				S.bHasSelection = true;
				const FResult R = Run(Key, IE_Pressed, bCtrl, bShift, false, S);
				TestTrue(TEXT("no action during a drag"), R.Action == EAction::None);
			}
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInkFoldKeysNoActionOnReleaseSweepTest, "InkFold.Keys.NoActionOnRelease",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FInkFoldKeysNoActionOnReleaseSweepTest::RunTest(const FString& Parameters)
{
	// Brute-force N35 net: for every key we care about, every modifier combination and every state
	// combination, a non-press event NEVER produces an action.
	const FKey Keys[] = {
		EKeys::A, EKeys::B, EKeys::C, EKeys::D, EKeys::E, EKeys::G, EKeys::H, EKeys::I, EKeys::L, EKeys::M,
		EKeys::U, EKeys::V, EKeys::W, EKeys::X, EKeys::Y, EKeys::Z, EKeys::Escape, EKeys::Delete, EKeys::BackSpace,
		EKeys::Left, EKeys::Right, EKeys::Up, EKeys::Down };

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
				const FResult R = Run(Key, Event, bCtrl, bShift, false, S);
				TestTrue(FString::Printf(TEXT("%s non-press never acts (bits %d)"), *Key.ToString(), Bits), R.Action == EAction::None);
			}
		}
	}
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
