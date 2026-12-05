// InkFold. All Rights Reserved.
//
// Phase G2: automation tests for the lock POLICY (which tools write tiles) and the lock API on the editor state.
// Put in Private/Tests/. Run: Automation RunTests InkFold.Layers
// Not covered (mode glue, manual checklist only): the HUD reason, refusal of Clear/Cut/Paste/Transform/Nudge,
// the layer-list lock toggle and role badge.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "InkFoldEditorState.h"
#include "InkFoldTileTools.h"
#include "PaperTileLayer.h"
#include "UObject/Package.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInkFoldLockToolPolicyTest, "InkFold.Layers.LockToolPolicy",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FInkFoldLockToolPolicyTest::RunTest(const FString& Parameters)
{
	// Every tool must be classified here on purpose: a locked layer refuses the writers and allows the rest.
	// A NEW tool value falls into the default branch and fails this test, which is the reminder to decide.
	for (int32 Index = 0; Index < static_cast<int32>(EInkFoldTool::Count); ++Index)
	{
		const EInkFoldTool Type = static_cast<EInkFoldTool>(Index);
		const TUniquePtr<IInkFoldTool> Tool = InkFoldMakeTool(Type);
		if (!Tool.IsValid())
		{
			AddError(FString::Printf(TEXT("tool %d was not created"), Index));
			continue;
		}

		bool bExpectedWrites = false;
		bool bClassified = true;
		switch (Type)
		{
		case EInkFoldTool::Paint:
		case EInkFoldTool::Erase:
		case EInkFoldTool::Fill:
		case EInkFoldTool::Line:
		case EInkFoldTool::Rectangle:
		case EInkFoldTool::Ellipse:
		case EInkFoldTool::Move:           // Move has ModifiesMap()==false but its release writes tiles
			bExpectedWrites = true;
			break;
		case EInkFoldTool::EyeDropper:
		case EInkFoldTool::MarqueeRect:
		case EInkFoldTool::MarqueeEllipse:
		case EInkFoldTool::Wand:
			bExpectedWrites = false;
			break;
		default:
			bClassified = false;
			break;
		}

		TestTrue(FString::Printf(TEXT("tool %d is classified in this test"), Index), bClassified);
		TestEqual(FString::Printf(TEXT("tool %d WritesTiles"), Index), Tool->WritesTiles(), bExpectedWrites);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInkFoldStateLocksTest, "InkFold.Layers.StateLocks",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FInkFoldStateLocksTest::RunTest(const FString& Parameters)
{
	UPaperTileLayer* A = NewObject<UPaperTileLayer>(GetTransientPackage());
	UPaperTileLayer* B = NewObject<UPaperTileLayer>(GetTransientPackage());

	FInkFoldEditorState State;
	int32 NumNotifications = 0;
	State.OnLocksChanged.AddLambda([&NumNotifications]() { ++NumNotifications; });

	TestFalse(TEXT("unlocked by default"), State.IsLayerLocked(A));

	TestTrue(TEXT("toggle locks and returns the new state"), State.ToggleLayerLocked(A));
	TestTrue(TEXT("A locked"), State.IsLayerLocked(A));
	TestFalse(TEXT("B unaffected"), State.IsLayerLocked(B));
	TestEqual(TEXT("one notification"), NumNotifications, 1);

	TestFalse(TEXT("toggle again unlocks"), State.ToggleLayerLocked(A));
	TestFalse(TEXT("A unlocked"), State.IsLayerLocked(A));
	TestEqual(TEXT("two notifications"), NumNotifications, 2);

	TestFalse(TEXT("null layer is never locked"), State.IsLayerLocked(nullptr));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
