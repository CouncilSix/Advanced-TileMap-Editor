// InkFold. All Rights Reserved.
//
// Phase H3 UI: the tool options bar. One strip above the viewport (inside the Viewport tab) that shows only the
// options of the ACTIVE tool. Member of FInkFoldTileMapEditor in its own file.
//
// H8 (replaces the H3 file whole): the combine toggles show icons (OpReplace/OpAdd/OpSubtract/OpIntersect) and the
// single "Filled" toggle became two buttons, Filled and Outline, whose icons follow the active tool (RectFilled /
// RectOutline for Rectangle, OvalFilled / OvalOutline for Oval; user-stated: four icons). Every icon falls back to
// the old text label when it has no source (convention 34). State is unchanged: SelectionOp, bWandGlobal,
// bShapeFilled in FInkFoldEditorState; Filled sets it true, Outline sets it false. No transaction, no key binding.
//
// What each tool shows is decided by the pure, tested InkFoldToolOptions::GetOptionGroups (decision H3-5).
// The bar is built ONCE; groups show or hide through Visibility lambdas (H3-4; conventions 13 and 14).
// Every toggle is non-focusable (convention 13).

#include "InkFoldTileMapAssetEditor.h"

#include "InkFoldIconUi.h"
#include "InkFoldIcons.h"
#include "InkFoldToolOptions.h"

#include "Styling/AppStyle.h"
#include "Widgets/Input/SCheckBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "InkFoldH3Panels"

TSharedRef<SWidget> FInkFoldTileMapEditor::BuildToolOptionsBar()
{
	TSharedRef<FInkFoldEditorState> S = State.ToSharedRef();

	// Content is any widget (icon or text), so the same toggle serves every option.
	auto MakeToggle = [](TSharedRef<SWidget> Content, const FText& Tip, TFunction<bool()> IsOn, TFunction<void()> OnFlip) -> TSharedRef<SWidget>
		{
			return SNew(SCheckBox)
				.Style(FAppStyle::Get(), "ToggleButtonCheckbox")
				.IsFocusable(false)
				.ToolTipText(Tip)
				.Padding(FMargin(6.0f, 2.0f))
				.IsChecked_Lambda([IsOn]() { return IsOn() ? ECheckBoxState::Checked : ECheckBoxState::Unchecked; })
				.OnCheckStateChanged_Lambda([OnFlip](ECheckBoxState) { OnFlip(); })
				[
					Content
				];
		};

	auto MakeOpToggle = [S, MakeToggle](EInkFoldSelectionOp Op, const TCHAR* IconId, const FText& Label, const FText& Tip) -> TSharedRef<SWidget>
		{
			return MakeToggle(InkFoldIconUi::MakeIconOrText(IconId, Label), Tip,
				[S, Op]() { return S->GetSelectionOp() == Op; },
				[S, Op]() { S->SetSelectionOp(Op); });
		};

	// Wraps content so it is visible only while the active tool uses the given option group.
	auto MakeGroup = [S](uint8 Group, TSharedRef<SWidget> Content) -> TSharedRef<SWidget>
		{
			return SNew(SBox)
				.Visibility_Lambda([S, Group]()
					{
						return InkFoldToolOptions::HasGroup(InkFoldToolOptions::GetOptionGroups(S->GetActiveTool()), Group)
							? EVisibility::Visible : EVisibility::Collapsed;
					})
				[
					Content
				];
		};

	TSharedRef<SWidget> CombineBody =
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().Padding(2.0f)
		[
			MakeOpToggle(EInkFoldSelectionOp::Replace, TEXT("OpReplace"), LOCTEXT("OpReplace", "Replace"), LOCTEXT("OpReplaceTip", "New selection replaces the old one"))
		]
		+ SHorizontalBox::Slot().AutoWidth().Padding(2.0f)
		[
			MakeOpToggle(EInkFoldSelectionOp::Add, TEXT("OpAdd"), LOCTEXT("OpAdd", "Add"), LOCTEXT("OpAddTip", "Add to the selection (hold Shift)"))
		]
		+ SHorizontalBox::Slot().AutoWidth().Padding(2.0f)
		[
			MakeOpToggle(EInkFoldSelectionOp::Subtract, TEXT("OpSubtract"), LOCTEXT("OpSub", "Subtract"), LOCTEXT("OpSubTip", "Remove from the selection (hold Alt)"))
		]
		+ SHorizontalBox::Slot().AutoWidth().Padding(2.0f)
		[
			MakeOpToggle(EInkFoldSelectionOp::Intersect, TEXT("OpIntersect"), LOCTEXT("OpInt", "Intersect"), LOCTEXT("OpIntTip", "Keep only the overlap (hold Ctrl)"))
		];

	TSharedRef<SWidget> WandBody =
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().Padding(8.0f, 2.0f, 2.0f, 2.0f)
		[
			MakeToggle(SNew(STextBlock).Text(LOCTEXT("WandGlobal", "Wand: global")),
				LOCTEXT("WandGlobalTip", "Magic wand selects every matching tile on the layer, not just connected ones"),
				[S]() { return S->IsWandGlobal(); },
				[S]() { S->SetWandGlobal(!S->IsWandGlobal()); })
		];

	// The shape icons follow the active tool (Oval = ellipse tool, anything else = rectangle).
	auto ShapeIdFor = [S](bool bFilled) -> const TCHAR*
		{
			return InkFoldIcons::ShapeIconId(S->GetActiveTool() == EInkFoldTool::Ellipse, bFilled);
		};
	const TArray<const TCHAR*> ShapeIds = { TEXT("RectFilled"), TEXT("RectOutline"), TEXT("OvalFilled"), TEXT("OvalOutline") };

	TSharedRef<SWidget> ShapeBody =
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().Padding(2.0f)
		[
			MakeToggle(InkFoldIconUi::MakeDynamicIcon(ShapeIds, [ShapeIdFor]() { return ShapeIdFor(true); }, LOCTEXT("ShapeFilled", "Filled")),
				LOCTEXT("ShapeFilledTip", "Rectangle and Oval fill their area. (Line is unaffected.)"),
				[S]() { return S->IsShapeFilled(); },
				[S]() { S->SetShapeFilled(true); })
		]
		+ SHorizontalBox::Slot().AutoWidth().Padding(2.0f)
		[
			MakeToggle(InkFoldIconUi::MakeDynamicIcon(ShapeIds, [ShapeIdFor]() { return ShapeIdFor(false); }, LOCTEXT("ShapeOutline", "Outline")),
				LOCTEXT("ShapeOutlineTip", "Rectangle and Oval draw only their outline. (Line is unaffected.)"),
				[S]() { return !S->IsShapeFilled(); },
				[S]() { S->SetShapeFilled(false); })
		];

	// Tools with no controls show their hint instead.
	TSharedRef<SWidget> HintBody =
		SNew(SBox)
		.Visibility_Lambda([S]()
			{
				return InkFoldToolOptions::GetOptionGroups(S->GetActiveTool()) == InkFoldToolOptions::NoGroups
					? EVisibility::Visible : EVisibility::Collapsed;
			})
		[
			SNew(STextBlock)
				.AutoWrapText(true)
				.ColorAndOpacity(FSlateColor::UseSubduedForeground())
				.Text_Lambda([S]() { return InkFoldToolOptions::GetHint(S->GetActiveTool()); })
		];

	// MinDesiredHeight keeps the strip the same height whichever tool is active, so the viewport does not jump.
	return SNew(SBorder)
		.BorderImage(FAppStyle::GetBrush("ToolPanel.GroupBorder"))
		.Padding(FMargin(6.0f, 2.0f))
		[
			SNew(SBox)
			.MinDesiredHeight(30.0f)
			.VAlign(VAlign_Center)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
				[
					MakeGroup(InkFoldToolOptions::CombineOps, CombineBody)
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
				[
					MakeGroup(InkFoldToolOptions::WandScope, WandBody)
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
				[
					MakeGroup(InkFoldToolOptions::ShapeFill, ShapeBody)
				]
				+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center).Padding(2.0f, 0.0f)
				[
					HintBody
				]
			]
		];
}

#undef LOCTEXT_NAMESPACE
