// InkFold. All Rights Reserved.

#include "InkFoldLayerList.h"

#include "InkFoldIconUi.h"
#include "InkFoldStyle.h"

#include "Editor.h"
#include "Engine/Engine.h"                       // UEngine::CopyPropertiesForUnrelatedObjects
#include "Framework/Application/SlateApplication.h"
#include "Framework/MultiBox/MultiBoxBuilder.h"
#include "InkFoldTileLayer.h"
#include "InkFoldTileLayerRole.h"
#include "InkFoldEditorState.h"
#include "InkFoldLayerLook.h"
#include "InkFoldEditorSettings.h"
#include "InkFoldSettingsLogic.h"
#include "InkFoldTileLayer.h"
#include "Widgets/Input/SCheckBox.h"
#include "PaperTileMap.h"
#include "ScopedTransaction.h"
#include "Styling/AppStyle.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SLeafWidget.h"
#include "Widgets/Text/SInlineEditableTextBlock.h"
#include "Widgets/Text/STextBlock.h"
#include "Widgets/Views/STableRow.h"
#include "Rendering/DrawElements.h"

#define LOCTEXT_NAMESPACE "InkFoldLayerList"

namespace
{
	// Height of the list area. Static so it survives Details rebuilds (a layer selection change
	// rebuilds the panel). Editor-only, never serialized. A settings entry can replace this later.
	float GInkFoldLayerListHeight = 180.0f;
	constexpr float MinListHeight = InkFoldSettings::MinLayerListHeight;
	constexpr float MaxListHeight = InkFoldSettings::MaxLayerListHeight;

	FText RoleLabel(const UPaperTileLayer* Layer)
	{
		if (const UInkFoldTileLayer* Typed = Cast<UInkFoldTileLayer>(Layer))
		{
			if (const UEnum* RoleEnum = StaticEnum<EInkFoldTileLayerRole>())
			{
				return RoleEnum->GetDisplayNameTextByValue(static_cast<int64>(Typed->LayerRole));
			}
		}
		return LOCTEXT("PlainLayerLabel", "plain");
	}

	FText MakeUniqueCopyName(const UPaperTileMap* Map, const FString& Base)
	{
		auto NameExists = [Map](const FString& Name)
		{
			for (const UPaperTileLayer* Layer : Map->TileLayers)
			{
				if (Layer && Layer->LayerName.ToString().Equals(Name, ESearchCase::IgnoreCase))
				{
					return true;
				}
			}
			return false;
		};

		FString Candidate = Base + TEXT(" copy");
		int32 Counter = 2;
		while (NameExists(Candidate))
		{
			Candidate = FString::Printf(TEXT("%s copy %d"), *Base, Counter++);
		}
		return FText::FromString(Candidate);
	}

	//////////////////////////////////////////////////////////////////////////
	// Resize grip under the list

	DECLARE_DELEGATE_OneParam(FOnGripDragged, float /*DeltaY*/);

	class SInkFoldListResizeGrip : public SLeafWidget
	{
	public:
		SLATE_BEGIN_ARGS(SInkFoldListResizeGrip) {}
			SLATE_EVENT(FOnGripDragged, OnDragged)
			SLATE_EVENT(FSimpleDelegate, OnDragEnded)
		SLATE_END_ARGS()

		void Construct(const FArguments& InArgs)
		{
			OnDragged = InArgs._OnDragged;
			OnDragEnded = InArgs._OnDragEnded;
		}

		virtual FVector2D ComputeDesiredSize(float LayoutScaleMultiplier) const override
		{
			return FVector2D(100.0f, 10.0f);
		}

		virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override
		{
			const FSlateBrush* White = FAppStyle::GetBrush("WhiteBrush");
			const FVector2f Size = AllottedGeometry.GetLocalSize();
			const FVector2f GripSize(40.0f, 2.0f);
			const FVector2f Position((Size.X - GripSize.X) * 0.5f, (Size.Y - GripSize.Y) * 0.5f);

			FSlateDrawElement::MakeBox(OutDrawElements, LayerId,
				AllottedGeometry.ToPaintGeometry(GripSize, FSlateLayoutTransform(Position)),
				White, ESlateDrawEffect::None, FLinearColor(1.0f, 1.0f, 1.0f, bDragging ? 0.6f : 0.25f));
			return LayerId + 1;
		}

		virtual FReply OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override
		{
			if (MouseEvent.GetEffectingButton() == EKeys::LeftMouseButton)
			{
				bDragging = true;
				return FReply::Handled().CaptureMouse(SharedThis(this));
			}
			return FReply::Unhandled();
		}

		virtual FReply OnMouseButtonUp(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override
		{
			if (bDragging && MouseEvent.GetEffectingButton() == EKeys::LeftMouseButton)
			{
				bDragging = false;
				OnDragEnded.ExecuteIfBound();
				return FReply::Handled().ReleaseMouseCapture();
			}
			return FReply::Unhandled();
		}

		virtual FReply OnMouseMove(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override
		{
			if (bDragging && HasMouseCapture())
			{
				OnDragged.ExecuteIfBound(static_cast<float>(MouseEvent.GetCursorDelta().Y));
				return FReply::Handled();
			}
			return FReply::Unhandled();
		}

	private:
		FOnGripDragged OnDragged;
		FSimpleDelegate OnDragEnded;

		bool bDragging = false;
	};
}

//////////////////////////////////////////////////////////////////////////
// SInkFoldLayerList

void SInkFoldLayerList::Construct(const FArguments& InArgs, UPaperTileMap* InTileMap, TSharedPtr<FInkFoldEditorState> InState)
{
	TileMap = InTileMap;
	State = InState;
	OnLayersChanged = InArgs._OnLayersChanged;
	OnSelectedLayerChanged = InArgs._OnSelectedLayerChanged;

	// H5: the list height comes from the preference (kept current while dragging, saved when the drag ends).
	GInkFoldLayerListHeight = InkFoldSettings::SanitizeListHeight(GetDefault<UInkFoldEditorSettings>()->LayerListHeight);

	// Toolbar button helper: plain text buttons (no dependency on icon styles).
	auto MakeButton = [](const FText& Label, const FText& Tooltip, TFunction<void()> Action) -> TSharedRef<SWidget>
	{
		return SNew(SButton)
			.Text(Label)
			.ToolTipText(Tooltip)
			.ContentPadding(FMargin(6.0f, 1.0f))
			.IsFocusable(false)   // keep keyboard focus where it was; rename needs to give it to the text box
			.OnClicked_Lambda([Action]()
			{
				Action();
				return FReply::Handled();
			});
	};

	// H8a: icon button when the icon has a source, otherwise the plain text button above.
	auto MakeIconButton = [MakeButton](const TCHAR* IconId, const FText& Label, const FText& Tooltip, TFunction<void()> Action) -> TSharedRef<SWidget>
		{
			const FSlateBrush* IconBrush = FInkFoldStyle::GetIconBrush(IconId);
			if (!IconBrush)
			{
				return MakeButton(Label, Tooltip, Action);
			}
			return SNew(SButton)
				.ToolTipText(Tooltip)
				.ContentPadding(FMargin(3.0f, 2.0f))
				.IsFocusable(false)
				.OnClicked_Lambda([Action]()
					{
						Action();
						return FReply::Handled();
					})
				[
					SNew(SImage).Image(IconBrush)
				];
		};

	// H9-6: the Dim toggle (moved here from the Toolbox). One icon, DimLayers; the pressed look shows on/off.
	auto MakeDimToggle = [DimState = InState](TFunction<void()> OnFlip) -> TSharedRef<SWidget>
		{
			return SNew(SCheckBox)
				.Style(FAppStyle::Get(), "ToggleButtonCheckbox")
				.IsFocusable(false)
				.ToolTipText(LOCTEXT("DimTip", "Show layers other than the selected one darker, and locked layers darker still (strengths: Editor Preferences > Plugins > InkFold Tile Map Editor). A view option: it never changes the map and is not saved."))
				.Padding(FMargin(3.0f, 2.0f))
				.IsChecked_Lambda([DimState]() { return (DimState.IsValid() && DimState->IsDimEnabled()) ? ECheckBoxState::Checked : ECheckBoxState::Unchecked; })
				.OnCheckStateChanged_Lambda([OnFlip](ECheckBoxState) { OnFlip(); })
				[
					InkFoldIconUi::MakeIconOrText(TEXT("DimLayers"), LOCTEXT("DimLabel", "Dim"))
				];
		};

	SAssignNew(ListView, SListView<FEntryPtr>)
		.SelectionMode(ESelectionMode::Single)
		.ClearSelectionOnClick(false)
		.ListItemsSource(&Items)
		.OnGenerateRow(this, &SInkFoldLayerList::OnGenerateRow)
		.OnSelectionChanged(this, &SInkFoldLayerList::OnSelectionChanged)
		.OnContextMenuOpening(this, &SInkFoldLayerList::BuildContextMenu);

	ChildSlot
	[
		SNew(SVerticalBox)

		+ SVerticalBox::Slot()
		.AutoHeight()
		.Padding(0.0f, 0.0f, 0.0f, 2.0f)
		[
			SNew(SHorizontalBox)

			+ SHorizontalBox::Slot().AutoWidth().Padding(0.0f, 0.0f, 2.0f, 0.0f)
			[
				MakeIconButton(TEXT("LayerAdd"), LOCTEXT("AddLabel", "Add"), LOCTEXT("AddTip", "Add a new layer above the selected one"), [this]() { AddLayer(/*bAbove=*/ true); })
			]

			+ SHorizontalBox::Slot().AutoWidth().Padding(0.0f, 0.0f, 2.0f, 0.0f)
			[
				MakeIconButton(TEXT("LayerDuplicate"), LOCTEXT("DuplicateLabel", "Duplicate"), LOCTEXT("DuplicateTip", "Duplicate the selected layer (the copy has no role)"), [this]() { DuplicateSelectedLayer(); })
			]

			+ SHorizontalBox::Slot().AutoWidth().Padding(0.0f, 0.0f, 2.0f, 0.0f)
			[
				MakeIconButton(TEXT("LayerDelete"), LOCTEXT("DeleteLabel", "Delete"), LOCTEXT("DeleteTip", "Delete the selected layer (Ctrl+Z undoes it)"), [this]() { DeleteSelectedLayer(); })
			]

			+ SHorizontalBox::Slot().AutoWidth().Padding(0.0f, 0.0f, 2.0f, 0.0f)
			[
				MakeIconButton(TEXT("LayerUp"), LOCTEXT("UpLabel", "Up"), LOCTEXT("UpTip", "Move the selected layer up (toward the front). Shortcut in the viewport: Ctrl+]"), [this]() { MoveSelectedLayer(-1); })
			]

			+ SHorizontalBox::Slot().AutoWidth().Padding(0.0f, 0.0f, 2.0f, 0.0f)
			[
				MakeIconButton(TEXT("LayerDown"), LOCTEXT("DownLabel", "Down"), LOCTEXT("DownTip", "Move the selected layer down (toward the back). Shortcut in the viewport: Ctrl+["), [this]() { MoveSelectedLayer(+1); })
			]

			+ SHorizontalBox::Slot().AutoWidth()
			[
				MakeIconButton(TEXT("LayerRename"), LOCTEXT("RenameLabel", "Rename"), LOCTEXT("RenameTip", "Rename the selected layer"), [this]()
				{
					// Deferred so the button click finishes before the text box asks for keyboard focus.
						RegisterActiveTimer(0.05f, FWidgetActiveTimerDelegate::CreateSP(this, &SInkFoldLayerList::OnBeginRenameDeferred));
					})
			]

			+ SHorizontalBox::Slot().AutoWidth().Padding(6.0f, 0.0f, 0.0f, 0.0f)
			[
				MakeDimToggle([DimTarget = State]()
					{
						if (DimTarget.IsValid())
						{
							DimTarget->SetDimEnabled(!DimTarget->IsDimEnabled());
						}
					})
			]
		]

		+ SVerticalBox::Slot()
		.AutoHeight()
		[
			SAssignNew(ListBox, SBox)
			.HeightOverride(GInkFoldLayerListHeight)
			[
				ListView.ToSharedRef()
			]
		]

		+ SVerticalBox::Slot()
		.AutoHeight()
		[
			SNew(SInkFoldListResizeGrip)
			.Cursor(EMouseCursor::ResizeUpDown)
			.ToolTipText(LOCTEXT("GripTip", "Drag to show more or fewer layers"))
				.OnDragEnded_Lambda([]()
					{
						GetMutableDefault<UInkFoldEditorSettings>()->SaveConfig();
					})
				.OnDragged_Lambda([this](float DeltaY)
			{
						GInkFoldLayerListHeight = FMath::Clamp(GInkFoldLayerListHeight + DeltaY, MinListHeight, MaxListHeight);
						GetMutableDefault<UInkFoldEditorSettings>()->LayerListHeight = GInkFoldLayerListHeight;
				if (ListBox.IsValid())
				{
					ListBox->SetHeightOverride(GInkFoldLayerListHeight);
				}
			})
		]
	];

	RebuildItems();

	if (GEditor)
	{
		GEditor->RegisterForUndo(this);
	}
}

SInkFoldLayerList::~SInkFoldLayerList()
{
	if (GEditor)
	{
		GEditor->UnregisterForUndo(this);
	}
}

void SInkFoldLayerList::PostUndo(bool bSuccess)
{
	RebuildItems();
	OnLayersChanged.ExecuteIfBound();
	OnSelectedLayerChanged.ExecuteIfBound();
}

void SInkFoldLayerList::PostRedo(bool bSuccess)
{
	PostUndo(bSuccess);
}

//////////////////////////////////////////////////////////////////////////
// List plumbing

void SInkFoldLayerList::RebuildItems()
{
	Items.Reset();

	if (UPaperTileMap* Map = TileMap.Get())
	{
		for (UPaperTileLayer* Layer : Map->TileLayers)
		{
			if (Layer)
			{
				FEntryPtr Entry = MakeShared<FInkFoldLayerEntry>();
				Entry->Layer = Layer;
				Items.Add(Entry);
			}
		}
	}

	if (ListView.IsValid())
	{
		ListView->RequestListRefresh();
	}
	RestoreSelection();
}

void SInkFoldLayerList::RestoreSelection()
{
	UPaperTileMap* Map = TileMap.Get();
	if (!ListView.IsValid() || !Map)
	{
		return;
	}

	Map->ValidateSelectedLayerIndex();
	const UPaperTileLayer* Selected = Map->TileLayers.IsValidIndex(Map->SelectedLayerIndex)
		? Map->TileLayers[Map->SelectedLayerIndex].Get() : nullptr;

	bSuppressSelectionEvents = true;
	ListView->ClearSelection();
	for (const FEntryPtr& Entry : Items)
	{
		if (Selected && Entry->Layer.Get() == Selected)
		{
			ListView->SetSelection(Entry, ESelectInfo::Direct);
			ListView->RequestScrollIntoView(Entry);
			break;
		}
	}
	bSuppressSelectionEvents = false;
}

void SInkFoldLayerList::OnSelectionChanged(FEntryPtr Item, ESelectInfo::Type SelectInfo)
{
	UPaperTileMap* Map = TileMap.Get();
	if (bSuppressSelectionEvents || SelectInfo == ESelectInfo::Direct || !Item.IsValid() || !Map)
	{
		return;
	}

	const int32 Index = Map->TileLayers.IndexOfByKey(Item->Layer.Get());
	if (Index == INDEX_NONE || Index == Map->SelectedLayerIndex)
	{
		return;
	}

	// Selection is a UI choice, not an edit: no transaction (same as the stock editor).
	Map->SelectedLayerIndex = Index;
	OnSelectedLayerChanged.ExecuteIfBound();
}

TSharedRef<ITableRow> SInkFoldLayerList::OnGenerateRow(FEntryPtr Item, const TSharedRef<STableViewBase>& OwnerTable)
{
	const FSlateBrush* EyeOpen = FInkFoldStyle::GetIconBrushOr(TEXT("LayerVisible"), FAppStyle::GetBrush("Icons.Visible"));
	const FSlateBrush* EyeClosed = FInkFoldStyle::GetIconBrushOr(TEXT("LayerHidden"), FAppStyle::GetBrush("Icons.Hidden"));
	const FSlateBrush* White = FAppStyle::GetBrush("WhiteBrush");

	// Copied into the lambdas below: the row must not depend on this widget's members.
	TSharedPtr<FInkFoldEditorState> RowState = State;

	TSharedRef<STableRow<FEntryPtr>> Row = SNew(STableRow<FEntryPtr>, OwnerTable);

	TSharedPtr<SInlineEditableTextBlock> NameBlock;

	Row->SetContent(
		SNew(SHorizontalBox)

		+ SHorizontalBox::Slot()
		.AutoWidth()
		.VAlign(VAlign_Center)
		[
			SNew(SButton)
				.ButtonStyle(FAppStyle::Get(), "NoBorder")
				.ContentPadding(FMargin(4.0f, 2.0f))
				.ToolTipText(LOCTEXT("ToggleVisibilityTip", "Show or hide this layer in the editor"))
				.OnClicked(this, &SInkFoldLayerList::OnToggleVisibility, Item)
				[
					SNew(SImage)
						.Image_Lambda([Item, EyeOpen, EyeClosed]() -> const FSlateBrush*
							{
								const UPaperTileLayer* Layer = Item->Layer.Get();
								return (Layer && Layer->ShouldRenderInEditor()) ? EyeOpen : EyeClosed;
							})
						.ColorAndOpacity(FSlateColor::UseForeground())
				]
		]

	+ SHorizontalBox::Slot()
		.FillWidth(1.0f)
		.VAlign(VAlign_Center)
		.Padding(4.0f, 2.0f)
		[
			SAssignNew(NameBlock, SInlineEditableTextBlock)
				.Text_Lambda([Item]()
					{
						const UPaperTileLayer* Layer = Item->Layer.Get();
						if (!Layer)
						{
							return FText::GetEmpty();
						}
						return Layer->LayerName.IsEmpty() ? LOCTEXT("UnnamedLayer", "(unnamed)") : Layer->LayerName;
					})
				.OnTextCommitted(this, &SInkFoldLayerList::OnNameCommitted, Item)
				.IsSelected(FIsSelected::CreateSP(Row, &STableRow<FEntryPtr>::IsSelectedExclusively))
		]

	// G2: lock toggle. Editor-transient, per window, not undoable; non-focusable like the other toggles (convention 13).
	+ SHorizontalBox::Slot()
		.AutoWidth()
		.VAlign(VAlign_Center)
		.Padding(2.0f, 2.0f)
		[
			SNew(SCheckBox)
				.Style(FAppStyle::Get(), "ToggleButtonCheckbox")
				.IsFocusable(false)
				.ToolTipText(LOCTEXT("LockTip", "Lock this layer: tools and actions that write tiles refuse it. Selecting, Pick and Copy still work. Not saved with the map."))
				.Padding(FMargin(4.0f, 1.0f))
				.IsChecked_Lambda([Item, RowState]()
					{
						const UPaperTileLayer* Layer = Item->Layer.Get();
						return (RowState.IsValid() && RowState->IsLayerLocked(Layer)) ? ECheckBoxState::Checked : ECheckBoxState::Unchecked;
					})
				.OnCheckStateChanged_Lambda([Item, RowState](ECheckBoxState)
					{
						const UPaperTileLayer* Layer = Item->Layer.Get();
						if (Layer && RowState.IsValid())
						{
							RowState->ToggleLayerLocked(Layer);
						}
					})
				[
					InkFoldIconUi::MakeStateIcon(TEXT("LayerLocked"), TEXT("LayerUnlocked"), LOCTEXT("LockLabel", "Lock"),
						[Item, RowState]()
						{
							const UPaperTileLayer* LockLayer = Item->Layer.Get();
							return RowState.IsValid() && RowState->IsLayerLocked(LockLayer);
						})
				]
		]

	// G5: role badge, a small square in the role's colour (plain layers are neutral grey).
	+ SHorizontalBox::Slot()
		.AutoWidth()
		.VAlign(VAlign_Center)
		.Padding(4.0f, 2.0f, 0.0f, 2.0f)
		[
			SNew(SBox)
				.WidthOverride(8.0f)
				.HeightOverride(8.0f)
				[
					SNew(SImage)
						.Image(White)
						.ColorAndOpacity_Lambda([Item]()
							{
								const UInkFoldTileLayer* Typed = Cast<UInkFoldTileLayer>(Item->Layer.Get());
								return FSlateColor(InkFoldLayerLook::RoleTagColor(Typed ? Typed->LayerRole : EInkFoldTileLayerRole::None));
							})
				]
		]

	+ SHorizontalBox::Slot()
		.AutoWidth()
		.VAlign(VAlign_Center)
		.Padding(4.0f, 2.0f)
		[
			SNew(STextBlock)
				.ColorAndOpacity(FSlateColor::UseSubduedForeground())
				.Text_Lambda([Item]() { return RoleLabel(Item->Layer.Get()); })
		]
		);

	Item->NameWidget = NameBlock;
	return Row;
}

FReply SInkFoldLayerList::OnToggleVisibility(FEntryPtr Item)
{
	if (UPaperTileLayer* Layer = Item.IsValid() ? Item->Layer.Get() : nullptr)
	{
		const FScopedTransaction Transaction(LOCTEXT("ToggleVisibilityTransaction", "Toggle Layer Visibility"));
		Layer->SetFlags(RF_Transactional);
		Layer->Modify();
		Layer->SetShouldRenderInEditor(!Layer->ShouldRenderInEditor());
		Layer->PostEditChange();
		OnLayersChanged.ExecuteIfBound();
	}
	return FReply::Handled();
}

void SInkFoldLayerList::OnNameCommitted(const FText& NewText, ETextCommit::Type CommitType, FEntryPtr Item)
{
	UPaperTileLayer* Layer = Item.IsValid() ? Item->Layer.Get() : nullptr;
	if (!Layer || Layer->LayerName.EqualTo(NewText))
	{
		return;
	}

	const FScopedTransaction Transaction(LOCTEXT("RenameLayerTransaction", "Rename Layer"));
	Layer->SetFlags(RF_Transactional);
	Layer->Modify();
	Layer->LayerName = NewText;
}

//////////////////////////////////////////////////////////////////////////
// Context menu

TSharedPtr<SWidget> SInkFoldLayerList::BuildContextMenu()
{
	FMenuBuilder Menu(/*bInShouldCloseWindowAfterMenuSelection=*/ true, nullptr);

	Menu.BeginSection("InkFoldLayerOps", LOCTEXT("LayerActionsHeader", "Layer actions"));
	{
		Menu.AddMenuEntry(LOCTEXT("MenuAddAbove", "Add layer above"), FText::GetEmpty(), FSlateIcon(),
			FUIAction(FExecuteAction::CreateSP(this, &SInkFoldLayerList::AddLayer, true)));
		Menu.AddMenuEntry(LOCTEXT("MenuAddBelow", "Add layer below"), FText::GetEmpty(), FSlateIcon(),
			FUIAction(FExecuteAction::CreateSP(this, &SInkFoldLayerList::AddLayer, false)));
		Menu.AddMenuEntry(LOCTEXT("MenuDuplicate", "Duplicate"), FText::GetEmpty(), FSlateIcon(),
			FUIAction(FExecuteAction::CreateSP(this, &SInkFoldLayerList::DuplicateSelectedLayer)));
		Menu.AddMenuEntry(LOCTEXT("MenuRename", "Rename"), FText::GetEmpty(), FSlateIcon(),
			FUIAction(FExecuteAction::CreateSP(this, &SInkFoldLayerList::BeginRenameSelectedLayer)));
		Menu.AddMenuEntry(LOCTEXT("MenuDelete", "Delete"), FText::GetEmpty(), FSlateIcon(),
			FUIAction(FExecuteAction::CreateSP(this, &SInkFoldLayerList::DeleteSelectedLayer)));
	}
	Menu.EndSection();

	Menu.BeginSection("InkFoldLayerOrder", LOCTEXT("LayerOrderHeader", "Order"));
	{
		Menu.AddMenuEntry(LOCTEXT("MenuMoveUp", "Move up"), FText::GetEmpty(), FSlateIcon(),
			FUIAction(FExecuteAction::CreateSP(this, &SInkFoldLayerList::MoveSelectedLayer, -1)));
		Menu.AddMenuEntry(LOCTEXT("MenuMoveDown", "Move down"), FText::GetEmpty(), FSlateIcon(),
			FUIAction(FExecuteAction::CreateSP(this, &SInkFoldLayerList::MoveSelectedLayer, +1)));
	}
	Menu.EndSection();

	Menu.AddSubMenu(
		LOCTEXT("MenuSetRole", "Set role"),
		LOCTEXT("MenuSetRoleTip", "Assign a layer role. A plain layer is converted to the InkFold layer type, keeping its tiles."),
		FNewMenuDelegate::CreateSP(this, &SInkFoldLayerList::FillRoleMenu));

	return Menu.MakeWidget();
}

void SInkFoldLayerList::FillRoleMenu(FMenuBuilder& MenuBuilder)
{
	const UEnum* RoleEnum = StaticEnum<EInkFoldTileLayerRole>();
	if (!RoleEnum)
	{
		return;
	}

	// NumEnums() includes the auto-generated _MAX entry.
	for (int32 Index = 0; Index < RoleEnum->NumEnums() - 1; ++Index)
	{
		const EInkFoldTileLayerRole Role = static_cast<EInkFoldTileLayerRole>(RoleEnum->GetValueByIndex(Index));
		MenuBuilder.AddMenuEntry(
			RoleEnum->GetDisplayNameTextByIndex(Index), FText::GetEmpty(), FSlateIcon(),
			FUIAction(FExecuteAction::CreateSP(this, &SInkFoldLayerList::SetSelectedLayerRole, Role)));
	}
}

//////////////////////////////////////////////////////////////////////////
// Operations

int32 SInkFoldLayerList::GetSelectedIndex(UPaperTileMap* Map) const
{
	if (!Map)
	{
		return INDEX_NONE;
	}
	Map->ValidateSelectedLayerIndex();
	return Map->TileLayers.IsValidIndex(Map->SelectedLayerIndex) ? Map->SelectedLayerIndex : INDEX_NONE;
}

void SInkFoldLayerList::AfterStructuralChange()
{
	if (UPaperTileMap* Map = TileMap.Get())
	{
		Map->PostEditChange();
	}
	RebuildItems();
	OnLayersChanged.ExecuteIfBound();
	OnSelectedLayerChanged.ExecuteIfBound();
}

void SInkFoldLayerList::AddLayer(bool bAbove)
{
	UPaperTileMap* Map = TileMap.Get();
	if (!Map)
	{
		return;
	}

	const FScopedTransaction Transaction(LOCTEXT("AddLayerTransaction", "Add Layer"));
	Map->SetFlags(RF_Transactional);
	Map->Modify();

	const int32 Selected = GetSelectedIndex(Map);
	const int32 InsertIndex = (Selected == INDEX_NONE) ? 0 : (bAbove ? Selected : Selected + 1);

	// New layers are the InkFold type (role None = unclassified until the user assigns one).
	UInkFoldTileLayer* NewLayer = NewObject<UInkFoldTileLayer>(Map, NAME_None, RF_Transactional);
	NewLayer->LayerName = UPaperTileMap::GenerateNewLayerName(Map);
	NewLayer->DestructiveAllocateMap(Map->MapWidth, Map->MapHeight);

	Map->TileLayers.Insert(NewLayer, InsertIndex);
	Map->SelectedLayerIndex = InsertIndex;

	AfterStructuralChange();
}

void SInkFoldLayerList::DuplicateSelectedLayer()
{
	UPaperTileMap* Map = TileMap.Get();
	const int32 Selected = GetSelectedIndex(Map);
	if (Selected == INDEX_NONE || !Map->TileLayers[Selected])
	{
		return;
	}

	const FScopedTransaction Transaction(LOCTEXT("DuplicateLayerTransaction", "Duplicate Layer"));
	Map->SetFlags(RF_Transactional);
	Map->Modify();

	UPaperTileLayer* Source = Map->TileLayers[Selected];
	UPaperTileLayer* Copy = DuplicateObject<UPaperTileLayer>(Source, Map);
	Copy->SetFlags(RF_Transactional);
	Copy->LayerName = MakeUniqueCopyName(Map, Source->LayerName.ToString());

	// Two layers with the same role would make role lookups ambiguous, so the copy starts unclassified.
	if (UInkFoldTileLayer* TypedCopy = Cast<UInkFoldTileLayer>(Copy))
	{
		TypedCopy->LayerRole = EInkFoldTileLayerRole::None;
	}

	Map->TileLayers.Insert(Copy, Selected);
	Map->SelectedLayerIndex = Selected;

	AfterStructuralChange();
}

void SInkFoldLayerList::DeleteSelectedLayer()
{
	UPaperTileMap* Map = TileMap.Get();
	const int32 Selected = GetSelectedIndex(Map);
	if (Selected == INDEX_NONE)
	{
		return;
	}

	const FScopedTransaction Transaction(LOCTEXT("DeleteLayerTransaction", "Delete Layer"));
	Map->SetFlags(RF_Transactional);
	Map->Modify();

	Map->TileLayers.RemoveAt(Selected);
	Map->SelectedLayerIndex = (Map->TileLayers.Num() > 0) ? FMath::Clamp(Selected, 0, Map->TileLayers.Num() - 1) : 0;

	AfterStructuralChange();
}

void SInkFoldLayerList::MoveSelectedLayer(int32 Delta)
{
	UPaperTileMap* Map = TileMap.Get();
	const int32 Selected = GetSelectedIndex(Map);
	const int32 Target = Selected + Delta;
	if (Selected == INDEX_NONE || !Map->TileLayers.IsValidIndex(Target))
	{
		return;
	}

	const FScopedTransaction Transaction(LOCTEXT("MoveLayerTransaction", "Reorder Layer"));
	Map->SetFlags(RF_Transactional);
	Map->Modify();

	Map->TileLayers.Swap(Selected, Target);
	Map->SelectedLayerIndex = Target;

	AfterStructuralChange();
}

void SInkFoldLayerList::BeginRenameSelectedLayer()
{
	UPaperTileMap* Map = TileMap.Get();
	const int32 Selected = GetSelectedIndex(Map);
	if (Selected == INDEX_NONE)
	{
		return;
	}

	const UPaperTileLayer* Layer = Map->TileLayers[Selected];
	for (const FEntryPtr& Entry : Items)
	{
		if (Entry->Layer.Get() == Layer)
		{
			if (TSharedPtr<SInlineEditableTextBlock> NameBlock = Entry->NameWidget.Pin())
			{
				// The list must hold keyboard focus before the text box asks for it
				// (V: the Rename button only worked once this was added).
				FSlateApplication::Get().SetKeyboardFocus(ListView, EFocusCause::SetDirectly);
				NameBlock->EnterEditingMode();
			}
			return;
		}
	}
}

EActiveTimerReturnType SInkFoldLayerList::OnBeginRenameDeferred(double InCurrentTime, float InDeltaTime)
{
	BeginRenameSelectedLayer();
	return EActiveTimerReturnType::Stop;
}

void SInkFoldLayerList::SetSelectedLayerRole(EInkFoldTileLayerRole NewRole)
{
	UPaperTileMap* Map = TileMap.Get();
	const int32 Selected = GetSelectedIndex(Map);
	if (Selected == INDEX_NONE || !Map->TileLayers[Selected])
	{
		return;
	}

	const FScopedTransaction Transaction(LOCTEXT("SetRoleTransaction", "Set Layer Role"));
	Map->SetFlags(RF_Transactional);
	Map->Modify();

	UPaperTileLayer* Layer = Map->TileLayers[Selected];
	UInkFoldTileLayer* Typed = Cast<UInkFoldTileLayer>(Layer);

	if (!Typed)
	{
		// A layer's class cannot change after construction, so swap in a typed layer in place.
		// [U] CopyPropertiesForUnrelatedObjects carries the tile data and settings across
		// (same call the Ensure Default Layers conversion uses, which passed its V1 test).
		Typed = NewObject<UInkFoldTileLayer>(Map, NAME_None, RF_Transactional);

		UEngine::FCopyPropertiesForUnrelatedObjectsParams CopyParams;
		CopyParams.bDoDelta = false;
		UEngine::CopyPropertiesForUnrelatedObjects(Layer, Typed, CopyParams);

		Map->TileLayers[Selected] = Typed;
	}
	else
	{
		Typed->SetFlags(RF_Transactional);
		Typed->Modify();
	}

	Typed->LayerRole = NewRole;

	AfterStructuralChange();
}

#undef LOCTEXT_NAMESPACE
