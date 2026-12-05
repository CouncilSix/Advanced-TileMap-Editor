// InkFold. All Rights Reserved.
//
// Phase H3: automation tests for the tool options bar logic. Put in Private/Tests/.
// Run: Automation RunTests InkFold.Tools
// Not covered (UI glue, manual checklist): the bar's layout, group show/hide on tool change, toggle behaviour.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "InkFoldEditorState.h"
#include "InkFoldToolOptions.h"
#include "InkFoldTileTools.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInkFoldToolOptionGroupsTest, "InkFold.Tools.OptionGroups",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FInkFoldToolOptionGroupsTest::RunTest(const FString& Parameters)
{
	using namespace InkFoldToolOptions;

	// Every tool is classified here on purpose. A NEW EInkFoldTool value lands in the default branch and fails,
	// which is the reminder to decide what the options bar shows for it.
	for (int32 Index = 0; Index < static_cast<int32>(EInkFoldTool::Count); ++Index)
	{
		const EInkFoldTool Type = static_cast<EInkFoldTool>(Index);

		uint8 Expected = NoGroups;
		bool bClassified = true;
		switch (Type)
		{
		case EInkFoldTool::Paint:
		case EInkFoldTool::Erase:
		case EInkFoldTool::Fill:
		case EInkFoldTool::EyeDropper:
		case EInkFoldTool::Line:
		case EInkFoldTool::Move:
			Expected = NoGroups;
			break;
		case EInkFoldTool::MarqueeRect:
		case EInkFoldTool::MarqueeEllipse:
			Expected = CombineOps;
			break;
		case EInkFoldTool::Wand:
			Expected = CombineOps | WandScope;
			break;
		case EInkFoldTool::Rectangle:
		case EInkFoldTool::Ellipse:
			Expected = ShapeFill;
			break;
		default:
			bClassified = false;
			break;
		}

		TestTrue(FString::Printf(TEXT("tool %d is classified in this test"), Index), bClassified);
		const uint8 Actual = GetOptionGroups(Type);
		TestEqual(FString::Printf(TEXT("tool %d option groups"), Index), static_cast<int32>(Actual), static_cast<int32>(Expected));

		// Cross-check against the real tool: the combine buttons are shown exactly for the tools whose
		// Shift/Alt/Ctrl at press are combine modes.
		const TUniquePtr<IInkFoldTool> Tool = InkFoldMakeTool(Type);
		if (!Tool.IsValid())
		{
			AddError(FString::Printf(TEXT("tool %d was not created"), Index));
			continue;
		}
		TestEqual(FString::Printf(TEXT("tool %d: CombineOps group == AllowsCombineModifiers()"), Index),
			HasGroup(Actual, CombineOps), Tool->AllowsCombineModifiers());
	}

	// Only the Wand has the scope toggle; only the two area shapes have the fill toggle (Line is unaffected)
	TestTrue(TEXT("Wand has WandScope"), HasGroup(GetOptionGroups(EInkFoldTool::Wand), WandScope));
	TestFalse(TEXT("Marquee has no WandScope"), HasGroup(GetOptionGroups(EInkFoldTool::MarqueeRect), WandScope));
	TestFalse(TEXT("Line has no ShapeFill"), HasGroup(GetOptionGroups(EInkFoldTool::Line), ShapeFill));

	// HasGroup basics
	TestFalse(TEXT("no groups has nothing"), HasGroup(NoGroups, CombineOps));
	TestTrue(TEXT("combined mask has both"), HasGroup(CombineOps | WandScope, WandScope) && HasGroup(CombineOps | WandScope, CombineOps));
	TestFalse(TEXT("combined mask lacks the third"), HasGroup(CombineOps | WandScope, ShapeFill));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInkFoldToolHintsTest, "InkFold.Tools.Hints",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FInkFoldToolHintsTest::RunTest(const FString& Parameters)
{
	for (int32 Index = 0; Index < static_cast<int32>(EInkFoldTool::Count); ++Index)
	{
		TestFalse(FString::Printf(TEXT("tool %d has a hint"), Index),
			InkFoldToolOptions::GetHint(static_cast<EInkFoldTool>(Index)).IsEmpty());
	}
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
