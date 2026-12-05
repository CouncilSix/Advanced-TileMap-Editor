// InkFold. All Rights Reserved.
//
// H9e (replaces the H9 file whole). Changes versus H9:
//  - the seven selection/clipboard buttons are GONE (H9-5, hotkeys confirmed by the user): Select all, Deselect,
//    Invert, Clear tiles, Copy, Cut, Paste. The hotkeys, InkFoldKeys::Resolve and the mode functions are untouched;
//  - the tile palette and Tile tags are their own dockable tab "Tile Palette", Tile tags at the TOP (user-stated);
//  - the Toolbox holds only the tool buttons (they wrap) and the flip/rotate buttons;
//  - default layout: left column = Toolbox over Tile Palette (vertical split); layout id bumped to v3.

#include "InkFoldTileMapAssetEditor.h"
#include "InkFoldCommands.h"
#include "InkFoldEdMode.h"
#include "InkFoldStyle.h"
#include "InkFoldTileMapViewport.h"
#include "SInkFoldTilePalette.h"
#include "InkFoldTileMapDetails.h"
#include "InkFoldIconUi.h"
#include "InkFoldEditorSettings.h"
#include "InkFoldSettingsLogic.h"
#include "Engine/Texture2D.h"
#include "Widgets/Images/SImage.h"

#include "Editor.h"
#include "IDetailsView.h"
#include "PaperTileMap.h"
#include "PaperTileSet.h"
#include "PropertyEditorModule.h"
#include "Framework/Commands/UICommandList.h"
#include "Framework/Docking/TabManager.h"
#include "Framework/MultiBox/MultiBoxBuilder.h"
#include "Widgets/SBoxPanel.h"
#include "Modules/ModuleManager.h"
#include "Styling/AppStyle.h"
#include "Subsystems/AssetEditorSubsystem.h"
#include "Widgets/Docking/SDockTab.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SCheckBox.h"
#include "Widgets/Layout/SWrapBox.h"

#define LOCTEXT_NAMESPACE "InkFoldTileMapEditor"

namespace
{
	const FName InkFoldTileMapEditorAppName(TEXT("InkFoldTileMapEditorApp"));
	const FName InkFoldTileMapEditorFName(TEXT("InkFoldTileMapEditor"));

	const FName ViewportTabID(TEXT("InkFold_Viewport"));
	const FName ToolboxTabID(TEXT("InkFold_Toolbox"));
	const FName PaletteTabID(TEXT("InkFold_Palette"));
	const FName DetailsTabID(TEXT("InkFold_Details"));
	const FName ReplaceTabID(TEXT("InkFold_Replace"));
	const FName ViewAidsTabID(TEXT("InkFold_ViewAids"));
	const FName DoctorTabID(TEXT("InkFold_Doctor"));
}

//////////////////////////////////////////////////////////////////////////
// FInkFoldTileMapEditor

FInkFoldTileMapEditor::FInkFoldTileMapEditor()
	: TileMapBeingEdited(nullptr)
	, State(MakeShared<FInkFoldEditorState>())
{
	OnPropertyChangedHandle = FCoreUObjectDelegates::OnObjectPropertyChanged.AddRaw(this, &FInkFoldTileMapEditor::OnObjectPropertyChanged);
}

FInkFoldTileMapEditor::~FInkFoldTileMapEditor()
{
	SaveReferenceToSettings();

	FCoreUObjectDelegates::OnObjectPropertyChanged.Remove(OnPropertyChangedHandle);

	if (GEditor)
	{
		GEditor->UnregisterForUndo(this);
	}
}

void FInkFoldTileMapEditor::OpenForAsset(UPaperTileMap* TileMap)
{
	if (!TileMap || !GEditor)
	{
		return;
	}

	UAssetEditorSubsystem* Subsystem = GEditor->GetEditorSubsystem<UAssetEditorSubsystem>();

	// Already open in our editor: just focus it.
	if (IAssetEditorInstance* Existing = Subsystem->FindEditorForAsset(TileMap, /*bFocusIfOpen=*/ true))
	{
		if (Existing->GetEditorName() == InkFoldTileMapEditorFName)
		{
			return;
		}
	}

	TSharedRef<FInkFoldTileMapEditor> NewEditor = MakeShared<FInkFoldTileMapEditor>();
	NewEditor->InitInkFoldTileMapEditor(EToolkitMode::Standalone, TSharedPtr<IToolkitHost>(), TileMap);
}

void FInkFoldTileMapEditor::InitInkFoldTileMapEditor(const EToolkitMode::Type Mode, const TSharedPtr<IToolkitHost>& InitToolkitHost, UPaperTileMap* InitTileMap)
{
	// Same pattern as FTileMapEditor::InitTileMapEditor (supplied 5.7 source). Closes Epic's editor
	// on this asset if one is open, so there is a single editor per asset.
	GEditor->GetEditorSubsystem<UAssetEditorSubsystem>()->CloseOtherEditors(InitTileMap, this);
	TileMapBeingEdited = InitTileMap;

	// The viewport must exist before InitAssetEditor: CreateEditorModeManager() below takes its mode manager.
	ViewportPtr = SNew(SInkFoldTileMapViewport, SharedThis(this));

	// Start from the tile set the map remembers (Epic stores the last selected one on the asset).
	State->SetActiveTileSet(InitTileMap->SelectedTileSet.LoadSynchronous());

	// H10: remembered reference image for this map. The state is not bound to the window yet, so this notifies nobody.
	MapPath = FSoftObjectPath(InitTileMap);
	RestoreReferenceFromSettings();

	FInkFoldStyle::Reload();   // H8: icon set / files are re-read for every new window
	FInkFoldCommands::Register();
	BindCommands();

	ToolboxPtr = SNew(SBorder)
		.BorderImage(FAppStyle::GetBrush("ToolPanel.GroupBorder"))
		.Padding(4.0f)
		[
			BuildToolbox()
		];

	// H9e: id bumped to v3 so a saved v2 layout (no Palette tab) cannot hide the new tab.
	const TSharedRef<FTabManager::FLayout> StandaloneDefaultLayout = FTabManager::NewLayout("Standalone_InkFoldTileMapEditor_Layout_v3")
		->AddArea
		(
			FTabManager::NewPrimaryArea()
			->SetOrientation(Orient_Vertical)
			->Split
			(
				FTabManager::NewSplitter()
				->SetOrientation(Orient_Horizontal)
				->SetSizeCoefficient(0.9f)
				->Split
				(
					FTabManager::NewSplitter()
					->SetOrientation(Orient_Vertical)
					->SetSizeCoefficient(0.2f)
					->Split
					(
						FTabManager::NewStack()
						->SetSizeCoefficient(0.3f)
						->SetHideTabWell(true)
						->AddTab(ToolboxTabID, ETabState::OpenedTab)
					)
					->Split
					(
						FTabManager::NewStack()
						->SetSizeCoefficient(0.7f)
						->AddTab(PaletteTabID, ETabState::OpenedTab)
					)
				)
				->Split
				(
					FTabManager::NewStack()
					->SetSizeCoefficient(0.55f)
					->SetHideTabWell(true)
					->AddTab(ViewportTabID, ETabState::OpenedTab)
				)
				->Split
				(
					FTabManager::NewStack()
					->SetSizeCoefficient(0.25f)
					->AddTab(DetailsTabID, ETabState::OpenedTab)
					->AddTab(ReplaceTabID, ETabState::OpenedTab)
					->AddTab(ViewAidsTabID, ETabState::OpenedTab)
					->AddTab(DoctorTabID, ETabState::OpenedTab)
				)
			)
		);

	InitAssetEditor(Mode, InitToolkitHost, InkFoldTileMapEditorAppName, StandaloneDefaultLayout,
		/*bCreateDefaultStandaloneMenu=*/ true, /*bCreateDefaultToolbar=*/ true, InitTileMap);

	// Activate the InkFold editing mode and give it the shared state (tool, tile set, brush).
	ViewportPtr->ActivateEditMode();
	if (FInkFoldEdMode* InkFoldMode = ViewportPtr->GetInkFoldMode())
	{
		InkFoldMode->SetEditorState(State);
	}

	State->OnChanged.AddSP(this, &FInkFoldTileMapEditor::OnEditorStateChanged);

	// H7: the mode reorders / reselects layers from the keyboard; the layer list and the render must follow.
	State->OnLayersChangedByMode.AddSP(this, &FInkFoldTileMapEditor::OnLayersEdited);
	State->OnLayersChangedByMode.AddSP(this, &FInkFoldTileMapEditor::RequestDetailsRefresh);
	GEditor->RegisterForUndo(this);

	RegenerateMenusAndToolbars();
}

void FInkFoldTileMapEditor::BindCommands()
{
	const FInkFoldCommands& Commands = FInkFoldCommands::Get();
	const TSharedRef<FUICommandList>& CommandList = GetToolkitCommands();

	CommandList->MapAction(Commands.SelectPaintTool,
		FExecuteAction::CreateSP(this, &FInkFoldTileMapEditor::SelectTool, EInkFoldTool::Paint),
		FCanExecuteAction(),
		FIsActionChecked::CreateSP(this, &FInkFoldTileMapEditor::IsToolSelected, EInkFoldTool::Paint));

	CommandList->MapAction(Commands.SelectEraseTool,
		FExecuteAction::CreateSP(this, &FInkFoldTileMapEditor::SelectTool, EInkFoldTool::Erase),
		FCanExecuteAction(),
		FIsActionChecked::CreateSP(this, &FInkFoldTileMapEditor::IsToolSelected, EInkFoldTool::Erase));

	CommandList->MapAction(Commands.SelectFillTool,
		FExecuteAction::CreateSP(this, &FInkFoldTileMapEditor::SelectTool, EInkFoldTool::Fill),
		FCanExecuteAction(),
		FIsActionChecked::CreateSP(this, &FInkFoldTileMapEditor::IsToolSelected, EInkFoldTool::Fill));

	CommandList->MapAction(Commands.SelectEyeDropperTool,
		FExecuteAction::CreateSP(this, &FInkFoldTileMapEditor::SelectTool, EInkFoldTool::EyeDropper),
		FCanExecuteAction(),
		FIsActionChecked::CreateSP(this, &FInkFoldTileMapEditor::IsToolSelected, EInkFoldTool::EyeDropper));

	CommandList->MapAction(Commands.SelectMarqueeRectTool,
		FExecuteAction::CreateSP(this, &FInkFoldTileMapEditor::SelectTool, EInkFoldTool::MarqueeRect),
		FCanExecuteAction(),
		FIsActionChecked::CreateSP(this, &FInkFoldTileMapEditor::IsToolSelected, EInkFoldTool::MarqueeRect));

	CommandList->MapAction(Commands.SelectMarqueeEllipseTool,
		FExecuteAction::CreateSP(this, &FInkFoldTileMapEditor::SelectTool, EInkFoldTool::MarqueeEllipse),
		FCanExecuteAction(),
		FIsActionChecked::CreateSP(this, &FInkFoldTileMapEditor::IsToolSelected, EInkFoldTool::MarqueeEllipse));

	CommandList->MapAction(Commands.SelectWandTool,
		FExecuteAction::CreateSP(this, &FInkFoldTileMapEditor::SelectTool, EInkFoldTool::Wand),
		FCanExecuteAction(),
		FIsActionChecked::CreateSP(this, &FInkFoldTileMapEditor::IsToolSelected, EInkFoldTool::Wand));

	CommandList->MapAction(Commands.SelectMoveTool,
		FExecuteAction::CreateSP(this, &FInkFoldTileMapEditor::SelectTool, EInkFoldTool::Move),
		FCanExecuteAction(),
		FIsActionChecked::CreateSP(this, &FInkFoldTileMapEditor::IsToolSelected, EInkFoldTool::Move));

	CommandList->MapAction(Commands.SelectLineTool,
		FExecuteAction::CreateSP(this, &FInkFoldTileMapEditor::SelectTool, EInkFoldTool::Line),
		FCanExecuteAction(),
		FIsActionChecked::CreateSP(this, &FInkFoldTileMapEditor::IsToolSelected, EInkFoldTool::Line));

	CommandList->MapAction(Commands.SelectRectangleTool,
		FExecuteAction::CreateSP(this, &FInkFoldTileMapEditor::SelectTool, EInkFoldTool::Rectangle),
		FCanExecuteAction(),
		FIsActionChecked::CreateSP(this, &FInkFoldTileMapEditor::IsToolSelected, EInkFoldTool::Rectangle));

	CommandList->MapAction(Commands.SelectOvalTool,
		FExecuteAction::CreateSP(this, &FInkFoldTileMapEditor::SelectTool, EInkFoldTool::Ellipse),
		FCanExecuteAction(),
		FIsActionChecked::CreateSP(this, &FInkFoldTileMapEditor::IsToolSelected, EInkFoldTool::Ellipse));
}

TSharedRef<SWidget> FInkFoldTileMapEditor::BuildToolbox()
{
	const FInkFoldCommands& Commands = FInkFoldCommands::Get();

	auto MakeAction = [this](const FText& Label, const FText& Tip, TFunction<void(FInkFoldEdMode&)> Action) -> TSharedRef<SWidget>
		{
			return SNew(SButton)
				.Text(Label)
				.ToolTipText(Tip)
				.ContentPadding(FMargin(6.0f, 1.0f))
				.IsFocusable(false)
				.OnClicked_Lambda([this, Action]()
					{
						if (ViewportPtr.IsValid())
						{
							if (FInkFoldEdMode* Mode = ViewportPtr->GetInkFoldMode())
							{
								Action(*Mode);
							}
						}
						return FReply::Handled();
					});
		};

	auto MakeIconAction = [this, MakeAction](const TCHAR* IconId, const FText& Label, const FText& Tip, TFunction<void(FInkFoldEdMode&)> Action) -> TSharedRef<SWidget>
		{
			const FSlateBrush* IconBrush = FInkFoldStyle::GetIconBrush(IconId);
			if (!IconBrush)
			{
				return MakeAction(Label, Tip, Action);
			}
			return SNew(SButton)
				.ToolTipText(Tip)
				.ContentPadding(FMargin(4.0f, 2.0f))
				.IsFocusable(false)
				.OnClicked_Lambda([this, Action]()
					{
						if (ViewportPtr.IsValid())
						{
							if (FInkFoldEdMode* ModeInstance = ViewportPtr->GetInkFoldMode())
							{
								Action(*ModeInstance);
							}
						}
						return FReply::Handled();
					})
				[
					SNew(SImage).Image(IconBrush)
				];
		};

	//////////////////////////////////////////////////////////////////////////
	// Tool buttons that wrap (H9-4). Same actions as the commands (SelectTool / IsToolSelected), so command
	// bindings, hotkeys and InkFoldKeys::Resolve are untouched. Non-focusable (convention 13).

	struct FToolButtonSpec
	{
		TSharedPtr<FUICommandInfo> Command;
		EInkFoldTool Tool;
		const TCHAR* IconId;
		FText Label;
		bool bGroupStart;
	};

	const FToolButtonSpec ToolSpecs[] = {
		{ Commands.SelectPaintTool,          EInkFoldTool::Paint,          TEXT("Paint"),          NSLOCTEXT("InkFoldToolbox", "ToolPaint", "Paint"),     false },
		{ Commands.SelectEraseTool,          EInkFoldTool::Erase,          TEXT("Erase"),          NSLOCTEXT("InkFoldToolbox", "ToolErase", "Erase"),     false },
		{ Commands.SelectFillTool,           EInkFoldTool::Fill,           TEXT("Fill"),           NSLOCTEXT("InkFoldToolbox", "ToolFill", "Fill"),       false },
		{ Commands.SelectEyeDropperTool,     EInkFoldTool::EyeDropper,     TEXT("Pick"),           NSLOCTEXT("InkFoldToolbox", "ToolPick", "Pick"),       false },
		{ Commands.SelectMarqueeRectTool,    EInkFoldTool::MarqueeRect,    TEXT("MarqueeRect"),    NSLOCTEXT("InkFoldToolbox", "ToolMarquee", "Marquee"), true },
		{ Commands.SelectMarqueeEllipseTool, EInkFoldTool::MarqueeEllipse, TEXT("MarqueeEllipse"), NSLOCTEXT("InkFoldToolbox", "ToolEllipse", "Ellipse"), false },
		{ Commands.SelectWandTool,           EInkFoldTool::Wand,           TEXT("Wand"),           NSLOCTEXT("InkFoldToolbox", "ToolWand", "Wand"),       false },
		{ Commands.SelectMoveTool,           EInkFoldTool::Move,           TEXT("Move"),           NSLOCTEXT("InkFoldToolbox", "ToolMove", "Move"),       false },
		{ Commands.SelectLineTool,           EInkFoldTool::Line,           TEXT("Line"),           NSLOCTEXT("InkFoldToolbox", "ToolLine", "Line"),       true },
		{ Commands.SelectRectangleTool,      EInkFoldTool::Rectangle,      TEXT("Rectangle"),      NSLOCTEXT("InkFoldToolbox", "ToolRect", "Rect"),       false },
		{ Commands.SelectOvalTool,           EInkFoldTool::Ellipse,        TEXT("Oval"),           NSLOCTEXT("InkFoldToolbox", "ToolOval", "Oval"),       false },
	};

	TSharedRef<SWrapBox> ToolBox = SNew(SWrapBox).UseAllottedSize(true);
	for (const FToolButtonSpec& Spec : ToolSpecs)
	{
		// 32 px brush (the @2x file when it exists, else the 1x file); text label when the icon has no source (convention 34).
		TSharedRef<SWidget> Content = SNew(STextBlock).Text(Spec.Label);
		if (const FSlateBrush* ToolIcon = FInkFoldStyle::GetLargeIconBrush(Spec.IconId))
		{
			Content = SNew(SImage).Image(ToolIcon);
		}

		const EInkFoldTool ButtonTool = Spec.Tool;
		ToolBox->AddSlot()
			.Padding(Spec.bGroupStart ? FMargin(10.0f, 2.0f, 2.0f, 2.0f) : FMargin(2.0f))
			[
				SNew(SCheckBox)
				.Style(FAppStyle::Get(), "ToggleButtonCheckbox")
				.IsFocusable(false)
				.ToolTipText(Spec.Command->GetDescription())
				.Padding(FMargin(3.0f))
				.IsChecked_Lambda([this, ButtonTool]() { return IsToolSelected(ButtonTool) ? ECheckBoxState::Checked : ECheckBoxState::Unchecked; })
				.OnCheckStateChanged_Lambda([this, ButtonTool](ECheckBoxState) { SelectTool(ButtonTool); })
				[
					Content
				]
			];
	}

	return SNew(SScrollBox)
		+ SScrollBox::Slot()
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 4.0f)
			[
				ToolBox
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 4.0f)
			[
				SNew(SWrapBox).UseAllottedSize(true)
					+ SWrapBox::Slot().Padding(2.0f)
					[
						MakeIconAction(TEXT("FlipH"), NSLOCTEXT("InkFoldToolbox", "FlipH", "Flip H"),
							NSLOCTEXT("InkFoldToolbox", "FlipHTip", "Flip the floating paste, or the selected tiles, horizontally (Shift+H)"),
							[](FInkFoldEdMode& M) { M.TransformActive(EInkFoldTransform::FlipHorizontal); })
					]
					+ SWrapBox::Slot().Padding(2.0f)
					[
						MakeIconAction(TEXT("FlipV"), NSLOCTEXT("InkFoldToolbox", "FlipV", "Flip V"),
							NSLOCTEXT("InkFoldToolbox", "FlipVTip", "Flip the floating paste, or the selected tiles, vertically (Shift+V)"),
							[](FInkFoldEdMode& M) { M.TransformActive(EInkFoldTransform::FlipVertical); })
					]
					+ SWrapBox::Slot().Padding(2.0f)
					[
						MakeIconAction(TEXT("RotateCW"), NSLOCTEXT("InkFoldToolbox", "RotCW", "Rot CW"),
							NSLOCTEXT("InkFoldToolbox", "RotCWTip", "Rotate the floating paste, or the selected tiles, clockwise (Z)"),
							[](FInkFoldEdMode& M) { M.TransformActive(EInkFoldTransform::RotateCW); })
					]
					+ SWrapBox::Slot().Padding(2.0f)
					[
						MakeIconAction(TEXT("RotateCCW"), NSLOCTEXT("InkFoldToolbox", "RotCCW", "Rot CCW"),
							NSLOCTEXT("InkFoldToolbox", "RotCCWTip", "Rotate the floating paste, or the selected tiles, counter-clockwise (Shift+Z)"),
							[](FInkFoldEdMode& M) { M.TransformActive(EInkFoldTransform::RotateCCW); })
					]
			]
		];
}

void FInkFoldTileMapEditor::RestoreReferenceFromSettings()
{
	if (MapPath.IsNull() || !State.IsValid())
	{
		return;
	}

	const UInkFoldEditorSettings* Settings = GetDefault<UInkFoldEditorSettings>();
	const FInkFoldSavedReference* Saved = Settings->FindSavedReference(MapPath);
	if (!Saved)
	{
		return;
	}

	UTexture2D* ReferenceTexture = Saved->Texture.LoadSynchronous();
	if (!ReferenceTexture)
	{
		return;   // the texture was deleted or moved: nothing to restore, and no message (it is only a convenience)
	}

	InkFoldReference::FSettings Raw;
	Raw.bVisible = Saved->bVisible;
	Raw.Opacity = Saved->Opacity;
	Raw.Scale = Saved->Scale;
	Raw.OffsetX = Saved->OffsetX;
	Raw.OffsetY = Saved->OffsetY;
	const InkFoldReference::FSettings Clean = InkFoldSettings::SanitizeReference(Raw);

	State->SetReferenceTexture(ReferenceTexture);
	State->SetReferenceVisible(Clean.bVisible);
	State->SetReferenceOpacity(Clean.Opacity);
	State->SetReferenceScale(Clean.Scale);
	State->SetReferenceOffset(Clean.OffsetX, Clean.OffsetY);
}

void FInkFoldTileMapEditor::SaveReferenceToSettings()
{
	// Runs from the destructor, possibly very late in editor shutdown: stay defensive.
	if (!UObjectInitialized() || MapPath.IsNull() || !State.IsValid())
	{
		return;
	}

	UInkFoldEditorSettings* Settings = GetMutableDefault<UInkFoldEditorSettings>();
	if (!Settings)
	{
		return;
	}

	UTexture2D* ReferenceTexture = State->GetReferenceTexture();
	if (!ReferenceTexture)
	{
		Settings->RemoveSavedReference(MapPath);   // no reference: forget any old one
	}
	else
	{
		const InkFoldReference::FSettings& Current = State->GetReferenceSettings();

		FInkFoldSavedReference Entry;
		Entry.MapPath = MapPath;
		Entry.Texture = TSoftObjectPtr<UTexture2D>(FSoftObjectPath(ReferenceTexture));
		Entry.bVisible = Current.bVisible;
		Entry.Opacity = Current.Opacity;
		Entry.Scale = Current.Scale;
		Entry.OffsetX = Current.OffsetX;
		Entry.OffsetY = Current.OffsetY;
		Settings->StoreSavedReference(Entry);
	}

	Settings->SaveConfig();
}

void FInkFoldTileMapEditor::SelectTool(EInkFoldTool Tool)
{
	State->SetActiveTool(Tool);
}

bool FInkFoldTileMapEditor::IsToolSelected(EInkFoldTool Tool) const
{
	return State->GetActiveTool() == Tool;
}

void FInkFoldTileMapEditor::OnEditorStateChanged()
{
	// Same behaviour as Epic's toolkit: remember the chosen tile set on the asset (no transaction, no dirtying).
	if (TileMapBeingEdited && State->GetActiveTileSet() && TileMapBeingEdited->SelectedTileSet.Get() != State->GetActiveTileSet())
	{
		TileMapBeingEdited->SelectedTileSet = State->GetActiveTileSet();
	}
}

void FInkFoldTileMapEditor::PostUndo(bool bSuccess)
{
	if (ViewportPtr.IsValid())
	{
		ViewportPtr->RefreshRender();
		if (FInkFoldEdMode* InkFoldMode = ViewportPtr->GetInkFoldMode())
		{
			InkFoldMode->OnUndoRedo();   // D7: end any interaction, re-validate the selection mask
		}
	}
}

void FInkFoldTileMapEditor::PostRedo(bool bSuccess)
{
	PostUndo(bSuccess);
}

void FInkFoldTileMapEditor::CreateEditorModeManager()
{
	check(ViewportPtr.IsValid());
	TSharedPtr<FEditorViewportClient> ViewportClient = ViewportPtr->GetViewportClient();
	check(ViewportClient.IsValid());
	PRAGMA_DISABLE_DEPRECATION_WARNINGS
	ViewportClient->TakeOwnershipOfModeManager(EditorModeManager);
	PRAGMA_ENABLE_DEPRECATION_WARNINGS
}

void FInkFoldTileMapEditor::RegisterTabSpawners(const TSharedRef<FTabManager>& InTabManager)
{
	WorkspaceMenuCategory = InTabManager->AddLocalWorkspaceMenuCategory(LOCTEXT("WorkspaceMenu_InkFoldTileMapEditor", "InkFold Tile Map Editor"));
	TSharedRef<FWorkspaceItem> Category = WorkspaceMenuCategory.ToSharedRef();

	FAssetEditorToolkit::RegisterTabSpawners(InTabManager);

	// Icons come from our style (own files, engine brushes as fallback); they are not in the replaceable icon set.
	InTabManager->RegisterTabSpawner(ViewportTabID, FOnSpawnTab::CreateSP(this, &FInkFoldTileMapEditor::SpawnTab_Viewport))
		.SetDisplayName(LOCTEXT("ViewportTab", "Viewport"))
		.SetGroup(Category)
		.SetIcon(FInkFoldStyle::GetTabIcon(TEXT("Viewport")));

	InTabManager->RegisterTabSpawner(ToolboxTabID, FOnSpawnTab::CreateSP(this, &FInkFoldTileMapEditor::SpawnTab_Toolbox))
		.SetDisplayName(LOCTEXT("ToolboxTab", "Toolbox"))
		.SetGroup(Category)
		.SetIcon(FInkFoldStyle::GetTabIcon(TEXT("Toolbox")));

	InTabManager->RegisterTabSpawner(PaletteTabID, FOnSpawnTab::CreateSP(this, &FInkFoldTileMapEditor::SpawnTab_Palette))
		.SetDisplayName(LOCTEXT("PaletteTab", "Tile Palette"))
		.SetGroup(Category)
		.SetIcon(FInkFoldStyle::GetTabIcon(TEXT("Palette")));

	InTabManager->RegisterTabSpawner(DetailsTabID, FOnSpawnTab::CreateSP(this, &FInkFoldTileMapEditor::SpawnTab_Details))
		.SetDisplayName(LOCTEXT("DetailsTab", "Details"))
		.SetGroup(Category)
		.SetIcon(FInkFoldStyle::GetTabIcon(TEXT("Details")));

	InTabManager->RegisterTabSpawner(ReplaceTabID, FOnSpawnTab::CreateSP(this, &FInkFoldTileMapEditor::SpawnTab_Replace))
		.SetDisplayName(LOCTEXT("ReplaceTab", "Find & Replace"))
		.SetGroup(Category)
		.SetIcon(FInkFoldStyle::GetTabIcon(TEXT("Replace")));

	InTabManager->RegisterTabSpawner(ViewAidsTabID, FOnSpawnTab::CreateSP(this, &FInkFoldTileMapEditor::SpawnTab_ViewAids))
		.SetDisplayName(LOCTEXT("ViewAidsTab", "View aids"))
		.SetGroup(Category)
		.SetIcon(FInkFoldStyle::GetTabIcon(TEXT("ViewAids")));

	InTabManager->RegisterTabSpawner(DoctorTabID, FOnSpawnTab::CreateSP(this, &FInkFoldTileMapEditor::SpawnTab_Doctor))
		.SetDisplayName(LOCTEXT("DoctorTab", "Map Doctor"))
		.SetGroup(Category)
		.SetIcon(FInkFoldStyle::GetTabIcon(TEXT("Doctor")));
}

void FInkFoldTileMapEditor::UnregisterTabSpawners(const TSharedRef<FTabManager>& InTabManager)
{
	FAssetEditorToolkit::UnregisterTabSpawners(InTabManager);

	InTabManager->UnregisterTabSpawner(ViewportTabID);
	InTabManager->UnregisterTabSpawner(ToolboxTabID);
	InTabManager->UnregisterTabSpawner(PaletteTabID);
	InTabManager->UnregisterTabSpawner(DetailsTabID);
	InTabManager->UnregisterTabSpawner(ReplaceTabID);
	InTabManager->UnregisterTabSpawner(ViewAidsTabID);
	InTabManager->UnregisterTabSpawner(DoctorTabID);
}

TSharedRef<SDockTab> FInkFoldTileMapEditor::SpawnTab_Viewport(const FSpawnTabArgs& Args)
{
	// H3: the tool options bar sits above the viewport; the viewport (with its corner text overlay) fills the rest.
	return SNew(SDockTab)
		.Label(LOCTEXT("ViewportTab_Title", "Viewport"))
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()
			[
				BuildToolOptionsBar()
			]
			+ SVerticalBox::Slot().FillHeight(1.0f)
			[
				SNew(SOverlay)
				+ SOverlay::Slot()
				[
					ViewportPtr.ToSharedRef()
				]
				+ SOverlay::Slot()
					.Padding(10)
					.VAlign(VAlign_Bottom)
					.HAlign(HAlign_Right)
					[
						SNew(STextBlock)
						.Visibility(EVisibility::HitTestInvisible)
						.TextStyle(FAppStyle::Get(), "Graph.CornerText")
						.Text(LOCTEXT("ShellCornerText", "InkFold (shell)"))
					]
			]
		];
}

TSharedRef<SDockTab> FInkFoldTileMapEditor::SpawnTab_Toolbox(const FSpawnTabArgs& Args)
{
	return SNew(SDockTab)
		.Label(LOCTEXT("ToolboxTab_Title", "Toolbox"))
		[
			ToolboxPtr.ToSharedRef()
		];
}

TSharedRef<SDockTab> FInkFoldTileMapEditor::SpawnTab_Palette(const FSpawnTabArgs& Args)
{
	// H9e: Tile tags at the TOP (a collapsible area that only takes the room it needs), the palette fills the rest,
	// so resizing the tab never strands the tags at the bottom. The palette is rebuilt each time the tab is spawned;
	// the brush and tile set live in the editor state, so closing and reopening the tab keeps them.
	return SNew(SDockTab)
		.Label(LOCTEXT("PaletteTab_Title", "Tile Palette"))
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().Padding(4.0f, 4.0f, 4.0f, 0.0f)
			[
				BuildH4Panels()
			]
			+ SVerticalBox::Slot().FillHeight(1.0f).Padding(4.0f)
			[
				SNew(SInkFoldTilePalette, State.ToSharedRef())
			]
		];
}

TSharedRef<SDockTab> FInkFoldTileMapEditor::SpawnTab_Details(const FSpawnTabArgs& Args)
{
	FPropertyEditorModule& PropertyModule = FModuleManager::LoadModuleChecked<FPropertyEditorModule>("PropertyEditor");

	FDetailsViewArgs DetailsArgs;
	DetailsArgs.bAllowSearch = true;
	DetailsArgs.NameAreaSettings = FDetailsViewArgs::HideNameArea;
	DetailsArgs.bHideSelectionTip = true;

	DetailsArgs.HostTabManager = GetTabManager();

	DetailsView = PropertyModule.CreateDetailView(DetailsArgs);

	DetailsView->RegisterInstancedCustomPropertyLayout(
		UPaperTileMap::StaticClass(),
		FOnGetDetailCustomizationInstance::CreateStatic(&FInkFoldTileMapDetails::MakeInstance,
			FSimpleDelegate::CreateSP(this, &FInkFoldTileMapEditor::OnLayersEdited),
			FSimpleDelegate::CreateSP(this, &FInkFoldTileMapEditor::RequestDetailsRefresh),
			State));

	// Our instanced layout above replaces Epic's tile map customization for this view (V).
	DetailsView->SetObject(TileMapBeingEdited);

	return SNew(SDockTab)
		.Label(LOCTEXT("DetailsTab_Title", "Details"))
		[
			DetailsView.ToSharedRef()
		];
}

// The panels below are tabs (H9-2). Their content is rebuilt each time the tab is spawned; the state they show
// lives in the editor members, so closing and reopening a tab loses nothing (Map Doctor: DoctorItems / DoctorSummary).

TSharedRef<SDockTab> FInkFoldTileMapEditor::SpawnTab_Replace(const FSpawnTabArgs& Args)
{
	return SNew(SDockTab)
		.Label(LOCTEXT("ReplaceTab_Title", "Find & Replace"))
		[
			SNew(SScrollBox)
			+ SScrollBox::Slot().Padding(4.0f)
			[
				BuildReplacePanel()
			]
		];
}

TSharedRef<SDockTab> FInkFoldTileMapEditor::SpawnTab_ViewAids(const FSpawnTabArgs& Args)
{
	return SNew(SDockTab)
		.Label(LOCTEXT("ViewAidsTab_Title", "View aids"))
		[
			SNew(SScrollBox)
			+ SScrollBox::Slot().Padding(4.0f)
			[
				BuildH2Panels()
			]
		];
}

TSharedRef<SDockTab> FInkFoldTileMapEditor::SpawnTab_Doctor(const FSpawnTabArgs& Args)
{
	return SNew(SDockTab)
		.Label(LOCTEXT("DoctorTab_Title", "Map Doctor"))
		[
			SNew(SScrollBox)
			+ SScrollBox::Slot().Padding(4.0f)
			[
				BuildDoctorPanel()
			]
		];
}

void FInkFoldTileMapEditor::OnObjectPropertyChanged(UObject* ObjectBeingModified, FPropertyChangedEvent& PropertyChangedEvent)
{
	// Only react to an explicit TileLayers change; PostEditChange() alone (null property) fires constantly
	// while painting and must not rebuild the panel.
	if (ObjectBeingModified == TileMapBeingEdited && DetailsView.IsValid()
		&& PropertyChangedEvent.Property
		&& PropertyChangedEvent.Property->GetFName() == GET_MEMBER_NAME_CHECKED(UPaperTileMap, TileLayers))
	{
		RequestDetailsRefresh();
	}
}

void FInkFoldTileMapEditor::RequestDetailsRefresh()
{
	// Deferred: a refresh rebuilds the list widget, which must not happen inside its own callback.
	TWeakPtr<IDetailsView> WeakView = DetailsView;
	FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([WeakView](float)
		{
			if (TSharedPtr<IDetailsView> View = WeakView.Pin())
			{
				View->ForceRefresh();
			}
			return false;
		}));
}

void FInkFoldTileMapEditor::OnLayersEdited()
{
	if (ViewportPtr.IsValid())
	{
		ViewportPtr->RefreshRender();
	}
}

FName FInkFoldTileMapEditor::GetToolkitFName() const
{
	return InkFoldTileMapEditorFName;
}

FText FInkFoldTileMapEditor::GetBaseToolkitName() const
{
	return LOCTEXT("InkFoldTileMapEditorAppLabelBase", "InkFold Tile Map Editor");
}

FText FInkFoldTileMapEditor::GetToolkitName() const
{
	const bool bDirtyState = TileMapBeingEdited->GetOutermost()->IsDirty();

	FFormatNamedArguments Args;
	Args.Add(TEXT("TileMapName"), FText::FromString(TileMapBeingEdited->GetName()));
	Args.Add(TEXT("DirtyState"), bDirtyState ? FText::FromString(TEXT("*")) : FText::GetEmpty());
	return FText::Format(LOCTEXT("InkFoldTileMapEditorAppLabel", "{TileMapName}{DirtyState}"), Args);
}

FText FInkFoldTileMapEditor::GetToolkitToolTipText() const
{
	return GetToolTipTextForObject(TileMapBeingEdited);
}

FString FInkFoldTileMapEditor::GetWorldCentricTabPrefix() const
{
	return TEXT("InkFoldTileMapEditor");
}

FLinearColor FInkFoldTileMapEditor::GetWorldCentricTabColorScale() const
{
	return FLinearColor::White;
}

void FInkFoldTileMapEditor::AddReferencedObjects(FReferenceCollector& Collector)
{
	Collector.AddReferencedObject(TileMapBeingEdited);

	if (State.IsValid())
	{
		State->AddReferencedObjects(Collector);
	}
}

#undef LOCTEXT_NAMESPACE
