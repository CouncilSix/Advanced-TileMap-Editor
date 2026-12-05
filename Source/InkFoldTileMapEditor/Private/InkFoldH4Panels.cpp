// InkFold. All Rights Reserved.
//
// Phase H4 UI: the collapsed "Tile tags" area of the Toolbox. Member of FInkFoldTileMapEditor in its own file
// (same arrangement as InkFoldH1Panels.cpp / InkFoldH2Panels.cpp / InkFoldH3Panels.cpp).
//
// What it does (decisions H4-1..H4-6):
//  - Set / Clear a tag on the tiles of the current BRUSH (palette picks or a Pick (I) from the map). The tag is the
//    stock per-tile UserDataName of the TILE SET asset: one FScopedTransaction, TileSet->Modify(), no PostEditChange.
//    The plan is made BEFORE the transaction opens, so a no-op leaves no undo entry (convention 20).
//    Layer locks do not apply: this edits the tile set, not a layer.
//  - Select by tag: asks the mode (FInkFoldEdMode::SelectByTagOnActiveLayer), which refuses on a hidden layer and
//    makes ONE undo step through EditSelection.
// The tag text, the status line and everything else here is panel-local UI state: nothing is saved with the map.
// Buttons are non-focusable (convention 13); the text box needs keyboard focus by nature, and the viewport takes
// focus back on the next click in it.

#include "InkFoldTileMapAssetEditor.h"

#include "InkFoldEdMode.h"
#include "InkFoldTileMapViewport.h"
#include "InkFoldTileTags.h"

#include "PaperTileSet.h"
#include "ScopedTransaction.h"
#include "Styling/AppStyle.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Layout/SExpandableArea.h"
#include "Widgets/Layout/SWrapBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "InkFoldH4Panels"

TSharedRef<SWidget> FInkFoldTileMapEditor::BuildH4Panels()
{
	TSharedRef<FInkFoldEditorState> S = State.ToSharedRef();
	TSharedRef<FString> TagText = MakeShared<FString>();
	TSharedRef<FText> Status = MakeShared<FText>(FText::GetEmpty());

	auto MakeButton = [](const FText& Label, const FText& Tip, TFunction<void()> Action, TFunction<bool()> IsEnabled) -> TSharedRef<SWidget>
		{
			return SNew(SButton)
				.Text(Label)
				.ToolTipText(Tip)
				.ContentPadding(FMargin(6.0f, 1.0f))
				.IsFocusable(false)
				.IsEnabled_Lambda([IsEnabled]() { return !IsEnabled || IsEnabled(); })
				.OnClicked_Lambda([Action]()
					{
						Action();
						return FReply::Handled();
					});
		};

	auto BrushHasTile = [S]()
		{
			for (const FPaperTileInfo& Cell : S->GetBrush().Cells)
			{
				if (Cell.IsValid())
				{
					return true;
				}
			}
			return false;
		};

	auto FirstBrushTag = [S]() -> FName
		{
			for (const FPaperTileInfo& Cell : S->GetBrush().Cells)
			{
				if (Cell.IsValid())
				{
					return InkFoldTileTags::GetTileTag(Cell);
				}
			}
			return FName();
		};

	// Set (Tag) or clear (NAME_None) the tag on every tile of the brush. One transaction, planned first.
	auto ApplyToBrush = [S, Status](FName Tag)
		{
			TMap<UPaperTileSet*, TArray<int32>> BySet;
			for (const FPaperTileInfo& Cell : S->GetBrush().Cells)
			{
				if (Cell.IsValid())
				{
					BySet.FindOrAdd(Cell.TileSet.Get()).Add(Cell.GetTileIndex());
				}
			}
			if (BySet.IsEmpty())
			{
				*Status = LOCTEXT("TagNoBrush", "Pick tiles in the palette (or Pick a tile on the map) first.");
				return;
			}

			struct FEntry
			{
				UPaperTileSet* TileSet = nullptr;
				InkFoldTileTags::FSetTagPlan Plan;
			};
			TArray<FEntry> Entries;
			bool bAnyChange = false;
			bool bAnyUsable = false;
			for (const TPair<UPaperTileSet*, TArray<int32>>& Pair : BySet)
			{
				FEntry Entry;
				Entry.TileSet = Pair.Key;
				Entry.Plan = InkFoldTileTags::PlanSetTagForSet(Pair.Key, Pair.Value, Tag);
				bAnyChange |= (Entry.Plan.Outcome == InkFoldTileTags::ESetTagOutcome::Apply);
				bAnyUsable |= (Entry.Plan.Outcome != InkFoldTileTags::ESetTagOutcome::NoTiles);
				Entries.Add(MoveTemp(Entry));
			}

			if (!bAnyUsable)
			{
				*Status = LOCTEXT("TagNoUsable", "These tiles have no metadata slot (tile set has no tile sheet?).");
				return;
			}
			if (!bAnyChange)
			{
				*Status = LOCTEXT("TagNoChange", "Nothing changed: the tiles already have that tag.");
				return;
			}

			int32 NumWritten = 0;
			{
				const FScopedTransaction Transaction(Tag.IsNone() ? LOCTEXT("ClearTagUndo", "InkFold Clear Tile Tag") : LOCTEXT("SetTagUndo", "InkFold Set Tile Tag"));
				for (const FEntry& Entry : Entries)
				{
					NumWritten += InkFoldTileTags::ApplyTag(Entry.TileSet, Entry.Plan, Tag);
				}
			}

			S->OnChanged.Broadcast();   // H8c: lets the palette repaint its tag markers (no map change, no undo)

			*Status = Tag.IsNone()
				? FText::Format(LOCTEXT("TagCleared", "Tag cleared on {0} tile(s) of the tile set."), FText::AsNumber(NumWritten))
				: FText::Format(LOCTEXT("TagSetDone", "Tag '{0}' set on {1} tile(s) of the tile set."), FText::FromName(Tag), FText::AsNumber(NumWritten));
		};

	TSharedRef<SWidget> Body =
		SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(2.0f)
		[
			SNew(STextBlock)
				.AutoWrapText(true)
				.Text(LOCTEXT("TagsHelp", "A tag is the tile's User Data Name in the tile set asset (one tag per tile; flip flags are ignored). Set Tag and Clear Tag act on the tiles of the current brush and edit the TILE SET (one undo step, the tile set is marked modified). Copy Tag puts the current tag in the box. Select Tag selects matching tiles on the active layer."))
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(2.0f)
		[
			SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.0f, 0.0f, 4.0f, 0.0f)
				[
					SNew(STextBlock)
						.Font(FCoreStyle::GetDefaultFontStyle("Bold", 9))
						.Text(LOCTEXT("CurrentTagLabel", "Current Tag:"))
				]
				+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
				[
					SNew(STextBlock)
						.Text_Lambda([FirstBrushTag]()
							{
								const FName CurrentTag = FirstBrushTag();
								return CurrentTag.IsNone() ? LOCTEXT("NoTagText", "(none)") : FText::FromName(CurrentTag);
							})
				]
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(2.0f)
		[
			SNew(SEditableTextBox)
				.HintText(LOCTEXT("TagHint", "tag name"))
				.ToolTipText(LOCTEXT("TagBoxTip", "The tag to set, or to select by. Spaces at the ends are trimmed; the text is not case-sensitive."))
				.Text_Lambda([TagText]() { return FText::FromString(*TagText); })
				.OnTextChanged_Lambda([TagText](const FText& NewText) { *TagText = NewText.ToString(); })
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 2.0f)
		[
			SNew(SWrapBox).UseAllottedSize(true)
				+ SWrapBox::Slot().Padding(2.0f)
				[
					MakeButton(LOCTEXT("TagSet", "Set Tag"),
						LOCTEXT("TagSetTip", "Write the tag into every tile of the current brush. One undo step; edits the tile set asset."),
						[TagText, Status, ApplyToBrush]()
						{
							const FName Tag = InkFoldTileTags::NormalizeTag(*TagText);
							if (Tag.IsNone())
							{
								*Status = LOCTEXT("TagTypeFirst", "Type a tag first (use Clear to remove tags).");
								return;
							}
							ApplyToBrush(Tag);
						},
						BrushHasTile)
				]
				+ SWrapBox::Slot().Padding(2.0f)
				[
					MakeButton(LOCTEXT("TagClear", "Clear Tag"),
						LOCTEXT("TagClearTip", "Remove the tag from every tile of the current brush. One undo step; edits the tile set asset."),
						[ApplyToBrush]() { ApplyToBrush(FName()); },
						BrushHasTile)
				]
				+ SWrapBox::Slot().Padding(2.0f)
				[
					MakeButton(LOCTEXT("TagUse", "Copy Tag"),
						LOCTEXT("TagUseTip", "Copy the first brush tile's tag into the box (to select by it)."),
						[TagText, FirstBrushTag]()
						{
							const FName Tag = FirstBrushTag();
							*TagText = Tag.IsNone() ? FString() : Tag.ToString();
						},
						BrushHasTile)
				]
				+ SWrapBox::Slot().Padding(2.0f)
				[
					MakeButton(LOCTEXT("TagSelect", "Select Tag"),
						LOCTEXT("TagSelectTip", "Select the tiles of the active layer that carry the tag. Combines with the selection by the Replace/Add/Subtract/Intersect choice in the options bar (switch to a selection tool to change it). One undo step."),
						[this, TagText]()
						{
							if (ViewportPtr.IsValid())
							{
								if (FInkFoldEdMode* InkMode = ViewportPtr->GetInkFoldMode())
								{
									InkMode->SelectByTagOnActiveLayer(InkFoldTileTags::NormalizeTag(*TagText));
								}
							}
						},
						[TagText]() { return !InkFoldTileTags::NormalizeTag(*TagText).IsNone(); })
				]
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(2.0f)
		[
			SNew(STextBlock)
				.AutoWrapText(true)
				.ColorAndOpacity(FSlateColor::UseSubduedForeground())
				.Text_Lambda([Status]() { return *Status; })
		];

	return SNew(SExpandableArea)
		.InitiallyCollapsed(true)
		.AreaTitle(LOCTEXT("TagsArea", "Tile tags"))
		.BodyContent()
		[
			Body
		];
}

#undef LOCTEXT_NAMESPACE
