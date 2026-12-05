// InkFold. All Rights Reserved.
//
// Phase H1 UI: the "Find & Replace tile" and "Map Doctor" panels (tabs since H9). Members of FInkFoldTileMapEditor
// in their own file so the large asset-editor file only needs one-line patches.
//
// H10 (replaces the H9 file whole; the Map Doctor half is unchanged): Find & Replace shows TILE PREVIEWS instead of
// text only. Two rows show the current Find and Replace-with tiles (preview + the old text, which also names flip
// flags because the preview does not draw them). The "Find = brush" / "With = brush" buttons show a live preview of
// the brush tile they would capture. Behaviour and undo are unchanged: Replace still goes through
// FInkFoldEdMode::ReplaceTileOnActiveLayer (one stroke = one undo step, refuses locked layers).
// Buttons are non-focusable (convention 13). The Doctor never modifies the map; clicking a row only selects that layer.

#include "InkFoldTileMapAssetEditor.h"

#include "InkFoldEdMode.h"
#include "InkFoldMapDoctor.h"
#include "InkFoldTileMapViewport.h"
#include "SInkFoldTilePreview.h"

#include "PaperTileLayer.h"
#include "PaperTileMap.h"
#include "PaperTileSet.h"
#include "Styling/AppStyle.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SExpandableArea.h"
#include "Widgets/Layout/SWrapBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"
#include "Widgets/Views/SListView.h"
#include "Widgets/Views/STableRow.h"

#define LOCTEXT_NAMESPACE "InkFoldH1Panels"

namespace
{
	using FDoctorItem = TSharedPtr<FInkFoldDoctorIssue>;

	FText DescribeTile(const FPaperTileInfo& TileInfo)
	{
		if (!TileInfo.IsValid())
		{
			return LOCTEXT("EmptyTile", "(empty)");
		}

		FString Flags;
		if (TileInfo.HasFlag(EPaperTileFlags::FlipHorizontal)) { Flags += TEXT("H"); }
		if (TileInfo.HasFlag(EPaperTileFlags::FlipVertical))   { Flags += TEXT("V"); }
		if (TileInfo.HasFlag(EPaperTileFlags::FlipDiagonal))   { Flags += TEXT("D"); }
		const FString Suffix = Flags.IsEmpty() ? FString() : FString::Printf(TEXT(" (flip %s)"), *Flags);

		return FText::FromString(FString::Printf(TEXT("%s #%d%s"), *TileInfo.TileSet->GetName(), TileInfo.GetTileIndex(), *Suffix));
	}

	bool FirstBrushTile(const FInkFoldBrush& Brush, FPaperTileInfo& Out)
	{
		for (const FPaperTileInfo& Cell : Brush.Cells)
		{
			if (Cell.IsValid())
			{
				Out = Cell;
				return true;
			}
		}
		return false;
	}

	FLinearColor SeverityColor(EInkFoldDoctorSeverity Severity)
	{
		switch (Severity)
		{
		case EInkFoldDoctorSeverity::Error:   return FLinearColor(1.0f, 0.35f, 0.3f);
		case EInkFoldDoctorSeverity::Warning: return FLinearColor(1.0f, 0.8f, 0.3f);
		default:                              return FLinearColor(0.55f, 0.55f, 0.6f);
		}
	}
}

TSharedRef<SWidget> FInkFoldTileMapEditor::BuildReplacePanel()
{
	TSharedRef<FInkFoldEditorState> S = State.ToSharedRef();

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

	// H10: a button whose content is a caption plus a live preview of the first tile of the current brush
	// (the tile the button would capture).
	auto MakePreviewButton = [S](const FText& Caption, const FText& Tip, TFunction<void()> Action, TFunction<bool()> IsEnabled) -> TSharedRef<SWidget>
		{
			return SNew(SButton)
				.ToolTipText(Tip)
				.ContentPadding(FMargin(6.0f, 1.0f))
				.IsFocusable(false)
				.IsEnabled_Lambda([IsEnabled]() { return !IsEnabled || IsEnabled(); })
				.OnClicked_Lambda([Action]()
					{
						Action();
						return FReply::Handled();
					})
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.0f, 0.0f, 4.0f, 0.0f)
					[
						SNew(STextBlock).Text(Caption)
					]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
					[
						SNew(SInkFoldTilePreview, S, TFunction<FPaperTileInfo()>([S]()
							{
								FPaperTileInfo BrushTile;
								FirstBrushTile(S->GetBrush(), BrushTile);
								return BrushTile;
							}))
							.PreviewSize(24.0f)
					]
				];
		};

	// H10: caption + preview + description of one tile slot.
	auto MakeTileRow = [S](const FText& Caption, TFunction<FPaperTileInfo()> GetSlotTile) -> TSharedRef<SWidget>
		{
			return SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(2.0f, 2.0f, 6.0f, 2.0f)
				[
					SNew(SBox).WidthOverride(84.0f)
					[
						SNew(STextBlock).Text(Caption)
					]
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(2.0f)
				[
					SNew(SInkFoldTilePreview, S, GetSlotTile)
				]
				+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center).Padding(6.0f, 2.0f)
				[
					SNew(STextBlock)
						.AutoWrapText(true)
						.Text_Lambda([GetSlotTile]() { return DescribeTile(GetSlotTile()); })
				];
		};

	auto BrushHasTile = [S]()
		{
			FPaperTileInfo Ignored;
			return FirstBrushTile(S->GetBrush(), Ignored);
		};

	//////////////////////////////////////////////////////////////////////////
	// Find & Replace tile

	TSharedRef<SWidget> ReplaceBody =
		SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(2.0f)
		[
			SNew(STextBlock)
				.AutoWrapText(true)
				.Text(LOCTEXT("ReplaceHelp", "Pick a tile (I) or choose palette tiles, then press a Set button (it shows the brush tile it will capture). Replace works on the active layer and is clipped to the selection."))
		]
		+ SVerticalBox::Slot().AutoHeight()
		[
			MakeTileRow(LOCTEXT("FindRowLabel", "Find:"), [S]() { return S->GetReplaceFrom(); })
		]
		+ SVerticalBox::Slot().AutoHeight()
		[
			MakeTileRow(LOCTEXT("WithRowLabel", "Replace with:"), [S]() { return S->GetReplaceTo(); })
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 2.0f)
		[
			SNew(SWrapBox).UseAllottedSize(true)
				+ SWrapBox::Slot().Padding(2.0f)
				[
					MakePreviewButton(LOCTEXT("FindFromBrush", "Find ="),
						LOCTEXT("FindFromBrushTip", "Use the first tile of the current brush (shown) as the tile to find. Pick (I) a tile from the map first to find it exactly, flip flags included."),
						[S]()
						{
							FPaperTileInfo BrushTile;
							if (FirstBrushTile(S->GetBrush(), BrushTile)) { S->SetReplaceFrom(BrushTile); }
						},
						BrushHasTile)
				]
				+ SWrapBox::Slot().Padding(2.0f)
				[
					MakePreviewButton(LOCTEXT("WithFromBrush", "With ="),
						LOCTEXT("WithFromBrushTip", "Use the first tile of the current brush (shown) as the replacement."),
						[S]()
						{
							FPaperTileInfo BrushTile;
							if (FirstBrushTile(S->GetBrush(), BrushTile)) { S->SetReplaceTo(BrushTile); }
						},
						BrushHasTile)
				]
				+ SWrapBox::Slot().Padding(2.0f)
				[
					MakeButton(LOCTEXT("WithEmpty", "With = empty"),
						LOCTEXT("WithEmptyTip", "Replace with nothing: removes the found tile from the layer."),
						[S]() { S->SetReplaceTo(FPaperTileInfo()); },
						nullptr)
				]
				+ SWrapBox::Slot().Padding(2.0f)
				[
					MakeButton(LOCTEXT("ReplaceNow", "Replace on layer"),
						LOCTEXT("ReplaceNowTip", "Replace every Find tile on the active layer (only inside the selection, if there is one). One undo step. Refused on a locked layer."),
						[this]()
						{
							if (ViewportPtr.IsValid())
							{
								if (FInkFoldEdMode* InkMode = ViewportPtr->GetInkFoldMode())
								{
									InkMode->ReplaceTileOnActiveLayer();
								}
							}
						},
						[S]() { return S->GetReplaceFrom().IsValid(); })
				]
		];

	return ReplaceBody;
}

	//////////////////////////////////////////////////////////////////////////
	// Map Doctor (unchanged since H9)

TSharedRef<SWidget> FInkFoldTileMapEditor::BuildDoctorPanel()
{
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

	SAssignNew(DoctorList, SListView<FDoctorItem>)
		.SelectionMode(ESelectionMode::Single)
		.ListItemsSource(&DoctorItems)
		.OnGenerateRow_Lambda([](FDoctorItem Item, const TSharedRef<STableViewBase>& Owner) -> TSharedRef<ITableRow>
			{
				TSharedRef<STableRow<FDoctorItem>> Row = SNew(STableRow<FDoctorItem>, Owner);
				Row->SetContent(
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(2.0f, 2.0f, 4.0f, 2.0f)
					[
						SNew(SBox).WidthOverride(8.0f).HeightOverride(8.0f)
						[
							SNew(SImage)
								.Image(FAppStyle::GetBrush("WhiteBrush"))
								.ColorAndOpacity(FSlateColor(SeverityColor(Item->Severity)))
						]
					]
					+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center).Padding(0.0f, 2.0f)
					[
						SNew(STextBlock).AutoWrapText(true).Text(InkFoldDoctor::Describe(*Item))
					]);
				return Row;
			})
		.OnSelectionChanged_Lambda([this](FDoctorItem Item, ESelectInfo::Type SelectInfo)
			{
				if (Item.IsValid() && SelectInfo != ESelectInfo::Direct)
				{
					SelectLayerFromDoctor(Item->LayerIndex);
				}
			});

	TSharedRef<SWidget> DoctorBody =
		SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(2.0f)
		[
			SNew(STextBlock)
				.AutoWrapText(true)
				.Text(LOCTEXT("DoctorHelp", "Checks the map for problems. It never changes the map. Results are a snapshot: run it again after fixing something. Click a row to select its layer."))
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(2.0f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.0f, 0.0f, 6.0f, 0.0f)
			[
				MakeButton(LOCTEXT("RunDoctor", "Run Map Doctor"),
					LOCTEXT("RunDoctorTip", "Scan this tile map and list the problems found (also written to the Output Log)."),
					[this]() { RunMapDoctor(); },
					nullptr)
			]
			+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
			[
				SNew(STextBlock).AutoWrapText(true).Text_Lambda([this]()
					{
						return DoctorSummary.IsEmpty() ? LOCTEXT("DoctorNotRun", "Not run yet.") : DoctorSummary;
					})
			]
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(2.0f)
		[
			SNew(SBox).HeightOverride(160.0f)
			[
				DoctorList.ToSharedRef()
			]
		];

		return DoctorBody;
}

void FInkFoldTileMapEditor::RunMapDoctor()
{
	DoctorItems.Reset();

	if (!TileMapBeingEdited)
	{
		return;
	}

	const TArray<FInkFoldDoctorIssue> Issues = InkFoldDoctor::Run(TileMapBeingEdited);

	int32 NumErrors = 0;
	int32 NumWarnings = 0;
	int32 NumNotes = 0;
	for (const FInkFoldDoctorIssue& Issue : Issues)
	{
		DoctorItems.Add(MakeShared<FInkFoldDoctorIssue>(Issue));

		const FString Line = FString::Printf(TEXT("[InkFoldTileMapEditor] Map Doctor: %s"), *InkFoldDoctor::Describe(Issue).ToString());
		switch (Issue.Severity)
		{
		case EInkFoldDoctorSeverity::Error:
			++NumErrors;
			UE_LOG(LogTemp, Warning, TEXT("%s"), *Line);
			break;
		case EInkFoldDoctorSeverity::Warning:
			++NumWarnings;
			UE_LOG(LogTemp, Warning, TEXT("%s"), *Line);
			break;
		default:
			++NumNotes;
			UE_LOG(LogTemp, Display, TEXT("%s"), *Line);
			break;
		}
	}

	DoctorSummary = Issues.IsEmpty()
		? LOCTEXT("DoctorClean", "No problems found.")
		: FText::Format(LOCTEXT("DoctorSummary", "{0} error(s), {1} warning(s), {2} note(s)"),
			FText::AsNumber(NumErrors), FText::AsNumber(NumWarnings), FText::AsNumber(NumNotes));

	UE_LOG(LogTemp, Display, TEXT("[InkFoldTileMapEditor] Map Doctor on '%s': %d error(s), %d warning(s), %d note(s)."),
		*TileMapBeingEdited->GetName(), NumErrors, NumWarnings, NumNotes);

	if (DoctorList.IsValid())
	{
		DoctorList->RequestListRefresh();
	}
}

void FInkFoldTileMapEditor::SelectLayerFromDoctor(int32 LayerIndex)
{
	if (!TileMapBeingEdited || !TileMapBeingEdited->TileLayers.IsValidIndex(LayerIndex) || TileMapBeingEdited->SelectedLayerIndex == LayerIndex)
	{
		return;
	}

	// Selection is a UI choice, not an edit: no transaction (same as the layer list). The Details panel
	// rebuilds (deferred, convention 14) so the list shows the new selection; the dim follows on the next tick.
	TileMapBeingEdited->SelectedLayerIndex = LayerIndex;
	RequestDetailsRefresh();
}

#undef LOCTEXT_NAMESPACE
