// InkFold. All Rights Reserved.
//
// Phase H2 UI: one collapsed "View aids" area in the Toolbox with the chunk guides (H2a), the frame
// buttons (H2b) and the reference image controls (H2c). Members of FInkFoldTileMapEditor, in their own
// file so the large asset-editor file needs only one-line patches (same arrangement as InkFoldH1Panels.cpp).
//
// Everything here is VIEW-ONLY state held in FInkFoldEditorState (convention 26): nothing is saved into the
// tile map, nothing opens a transaction, nothing touches undo.
// Buttons and toggles are non-focusable (convention 13). The spin boxes need keyboard focus to type a value;
// that is expected, and the viewport takes focus back on the next click in it.

#include "InkFoldTileMapAssetEditor.h"

#include "AssetRegistry/AssetData.h"
#include "Engine/Texture2D.h"
#include "InkFoldEdMode.h"
#include "InkFoldTileMapViewport.h"
#include "InkFoldViewAids.h"
#include "PaperTileMap.h"
#include "PropertyCustomizationHelpers.h"   // SObjectPropertyEntryBox
#include "Styling/AppStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SCheckBox.h"
#include "Widgets/Input/SSpinBox.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SExpandableArea.h"
#include "Widgets/Layout/SWrapBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "InkFoldH2Panels"

TSharedRef<SWidget> FInkFoldTileMapEditor::BuildH2Panels()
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

	auto MakeToggle = [](const FText& Label, const FText& Tip, TFunction<bool()> IsOn, TFunction<void()> OnFlip) -> TSharedRef<SWidget>
		{
			return SNew(SCheckBox)
				.Style(FAppStyle::Get(), "ToggleButtonCheckbox")
				.IsFocusable(false)
				.ToolTipText(Tip)
				.Padding(FMargin(6.0f, 2.0f))
				.IsChecked_Lambda([IsOn]() { return IsOn() ? ECheckBoxState::Checked : ECheckBoxState::Unchecked; })
				.OnCheckStateChanged_Lambda([OnFlip](ECheckBoxState) { OnFlip(); })
				[
					SNew(STextBlock).Text(Label)
				];
		};

	auto MakeFloatSpin = [](const FText& Label, const FText& Tip, float Min, float Max, float Step, TFunction<float()> Get, TFunction<void(float)> Set) -> TSharedRef<SWidget>
		{
			return SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center).Padding(2.0f)
				[
					SNew(STextBlock).Text(Label).ToolTipText(Tip)
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(2.0f)
				[
					SNew(SBox).WidthOverride(90.0f)
					[
						SNew(SSpinBox<float>)
							.MinValue(Min)
							.MaxValue(Max)
							.Delta(Step)
							.ToolTipText(Tip)
							.Value_Lambda([Get]() { return Get(); })
							.OnValueChanged_Lambda([Set](float NewValue) { Set(NewValue); })
					]
				];
		};

	//////////////////////////////////////////////////////////////////////////
	// H2a: chunk guides

	TSharedRef<SWidget> GuidesBody =
		SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(2.0f)
		[
			SNew(STextBlock)
				.AutoWrapText(true)
				.Text(LOCTEXT("GuidesHelp", "Draws a line every N tiles over the map (a view aid: not saved with the map). Handy for chunk and room boundaries."))
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(2.0f)
		[
			MakeToggle(LOCTEXT("GuidesToggle", "Show guides"),
				LOCTEXT("GuidesToggleTip", "Show or hide the chunk guide lines. They are drawn on the selected layer's plane and disappear while that layer is hidden."),
				[S]() { return S->IsGuidesEnabled(); },
				[S]() { S->SetGuidesEnabled(!S->IsGuidesEnabled()); })
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(2.0f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center).Padding(2.0f)
			[
				SNew(STextBlock).Text(LOCTEXT("GuideSpacing", "Every N tiles")).ToolTipText(LOCTEXT("GuideSpacingTip", "Distance between guide lines, in tiles (1 to 1024)."))
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(2.0f)
			[
				SNew(SBox).WidthOverride(90.0f)
				[
					SNew(SSpinBox<int32>)
						.MinValue(InkFoldGuides::MinSpacing)
						.MaxValue(InkFoldGuides::MaxSpacing)
						.Value_Lambda([S]() { return S->GetGuideSpacing(); })
						.OnValueChanged_Lambda([S](int32 NewValue) { S->SetGuideSpacing(NewValue); })
				]
			]
		];

	//////////////////////////////////////////////////////////////////////////
	// collision overlay toggle, added under the guides toggle (same area)
	//////////////////////////////////////////////////////////////////////////

	GuidesBody = SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()
		[
			GuidesBody
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(2.0f)
		[
			MakeToggle(LOCTEXT("CollisionToggle", "Show collision"),
				LOCTEXT("CollisionToggleTip", "Highlight the tiles of the SELECTED layer that have collision shapes in their tile set. Only shows while that layer has Collides turned on and is visible. A view aid: not saved with the map."),
				[S]() { return S->IsCollisionOverlayEnabled(); },
				[S]() { S->SetCollisionOverlayEnabled(!S->IsCollisionOverlayEnabled()); })
		];

	//////////////////////////////////////////////////////////////////////////
	// framing

	auto FrameMapAction = [this]()
		{
			if (ViewportPtr.IsValid())
			{
				if (FInkFoldEdMode* InkMode = ViewportPtr->GetInkFoldMode())
				{
					InkMode->FrameMap(ViewportPtr->GetViewportClient().Get());
				}
			}
		};
	auto FrameSelectionAction = [this]()
		{
			if (ViewportPtr.IsValid())
			{
				if (FInkFoldEdMode* InkMode = ViewportPtr->GetInkFoldMode())
				{
					InkMode->FrameSelection(ViewportPtr->GetViewportClient().Get());
				}
			}
		};

	TSharedRef<SWidget> FrameBody =
		SNew(SWrapBox).UseAllottedSize(true)
		+ SWrapBox::Slot().Padding(2.0f)
		[
			MakeButton(LOCTEXT("FrameMap", "Frame map"),
				LOCTEXT("FrameMapTip", "Zoom the view to fit the whole map (Home)."),
				FrameMapAction, nullptr)
		]
		+ SWrapBox::Slot().Padding(2.0f)
		[
			MakeButton(LOCTEXT("FrameSelection", "Frame selection"),
				LOCTEXT("FrameSelectionTip", "Zoom the view to fit the selected tiles (F). Needs a selection."),
				FrameSelectionAction,
				[S]() { return !S->GetSelection().IsEmpty(); })
		];

	//////////////////////////////////////////////////////////////////////////
	// H2c: reference image

	TSharedRef<SWidget> ReferenceBody =
		SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(2.0f)
		[
			SNew(STextBlock)
				.AutoWrapText(true)
				.Text(LOCTEXT("ReferenceHelp", "Shows a texture over the map at an adjustable opacity, for tracing or lining things up. It is drawn on top of the tiles (lower the opacity to see them) and is not saved with the map. Offset is in map pixels from the top-left corner; scale 1 = one image pixel per map pixel."))
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(2.0f)
		[
			SNew(SObjectPropertyEntryBox)
				.AllowedClass(UTexture2D::StaticClass())
				.ObjectPath_Lambda([S]()
					{
						const UTexture2D* Texture = S->GetReferenceTexture();
						return Texture ? Texture->GetPathName() : FString();
					})
				.OnObjectChanged_Lambda([S](const FAssetData& AssetData)
					{
						S->SetReferenceTexture(Cast<UTexture2D>(AssetData.GetAsset()));
					})
				.DisplayThumbnail(false)
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(2.0f)
		[
			SNew(SWrapBox).UseAllottedSize(true)
			+ SWrapBox::Slot().Padding(2.0f)
			[
				MakeToggle(LOCTEXT("ReferenceVisible", "Show reference"),
					LOCTEXT("ReferenceVisibleTip", "Show or hide the reference image without forgetting it."),
					[S]() { return S->GetReferenceSettings().bVisible; },
					[S]() { S->SetReferenceVisible(!S->GetReferenceSettings().bVisible); })
			]
			+ SWrapBox::Slot().Padding(2.0f)
			[
				MakeButton(LOCTEXT("ReferenceFit", "Fit to map"),
					LOCTEXT("ReferenceFitTip", "Scale the image so it fits inside the map and put it at the top-left corner."),
					[this, S]()
					{
						const UTexture2D* Texture = S->GetReferenceTexture();
						if (!Texture || !TileMapBeingEdited)
						{
							return;
						}
						const FIntPoint Size = Texture->GetImportedSize();
						const int32 MapPixelWidth = TileMapBeingEdited->MapWidth * TileMapBeingEdited->TileWidth;
						const int32 MapPixelHeight = TileMapBeingEdited->MapHeight * TileMapBeingEdited->TileHeight;
						S->SetReferenceScale(InkFoldReference::FitScale(Size.X, Size.Y, MapPixelWidth, MapPixelHeight));
						S->SetReferenceOffset(0.0f, 0.0f);
					},
					[S]() { return S->GetReferenceTexture() != nullptr; })
			]
			+ SWrapBox::Slot().Padding(2.0f)
			[
				MakeButton(LOCTEXT("ReferenceClear", "Clear"),
					LOCTEXT("ReferenceClearTip", "Forget the reference image."),
					[S]() { S->SetReferenceTexture(nullptr); },
					[S]() { return S->GetReferenceTexture() != nullptr; })
			]
		]
		+ SVerticalBox::Slot().AutoHeight()
		[
			MakeFloatSpin(LOCTEXT("ReferenceOpacity", "Opacity"), LOCTEXT("ReferenceOpacityTip", "0 = invisible, 1 = solid."),
				0.0f, 1.0f, 0.05f,
				[S]() { return S->GetReferenceSettings().Opacity; },
				[S](float V) { S->SetReferenceOpacity(V); })
		]
		+ SVerticalBox::Slot().AutoHeight()
		[
			MakeFloatSpin(LOCTEXT("ReferenceScale", "Scale"), LOCTEXT("ReferenceScaleTip", "1 = one image pixel per map pixel."),
				InkFoldReference::MinScale, InkFoldReference::MaxScale, 0.05f,
				[S]() { return S->GetReferenceSettings().Scale; },
				[S](float V) { S->SetReferenceScale(V); })
		]
		+ SVerticalBox::Slot().AutoHeight()
		[
			MakeFloatSpin(LOCTEXT("ReferenceOffsetX", "Offset X"), LOCTEXT("ReferenceOffsetXTip", "Map pixels from the left edge."),
				-InkFoldReference::MaxOffset, InkFoldReference::MaxOffset, 1.0f,
				[S]() { return S->GetReferenceSettings().OffsetX; },
				[S](float V) { S->SetReferenceOffset(V, S->GetReferenceSettings().OffsetY); })
		]
		+ SVerticalBox::Slot().AutoHeight()
		[
			MakeFloatSpin(LOCTEXT("ReferenceOffsetY", "Offset Y"), LOCTEXT("ReferenceOffsetYTip", "Map pixels from the top edge."),
				-InkFoldReference::MaxOffset, InkFoldReference::MaxOffset, 1.0f,
				[S]() { return S->GetReferenceSettings().OffsetY; },
				[S](float V) { S->SetReferenceOffset(S->GetReferenceSettings().OffsetX, V); })
		];

	return SNew(SExpandableArea)
		.InitiallyCollapsed(false)
		.AreaTitle(LOCTEXT("ViewAidsArea", "View Aids (guides, frame, reference)"))
		.BodyContent()
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 2.0f)
			[
				SNew(SExpandableArea)
					.InitiallyCollapsed(false)
					.AreaTitle(LOCTEXT("GuidesArea", "Guides and collision"))
					.BodyContent()
					[
						GuidesBody
					]
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 2.0f)
			[
				SNew(SExpandableArea)
					.InitiallyCollapsed(false)
					.AreaTitle(LOCTEXT("FrameArea", "Frame"))
					.BodyContent()
					[
						FrameBody
					]
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 2.0f)
			[
				SNew(SExpandableArea)
					.InitiallyCollapsed(false)
					.AreaTitle(LOCTEXT("ReferenceArea", "Reference image"))
					.BodyContent()
					[
						ReferenceBody
					]
			]
		];
}

#undef LOCTEXT_NAMESPACE
