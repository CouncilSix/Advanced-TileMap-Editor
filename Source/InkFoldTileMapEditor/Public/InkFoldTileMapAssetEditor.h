// InkFold. All Rights Reserved.
//
// The InkFold Tile Map editor window: a standalone FAssetEditorToolkit for UPaperTileMap assets,
// opened from the Content Browser ("Edit with InkFold"). Additive only: Epic's FTileMapEditor is
// left untouched and still opens from a normal double-click.
//
// H9: header toolbar gone; Find & Replace, View aids and Map Doctor are their own dockable tabs.
// H9e (replaces the H9 file whole): the tile palette and Tile tags are their own tab too (SpawnTab_Palette, Tile
// tags at the TOP of it); the Toolbox holds only the tool buttons and the flip/rotate buttons.

#pragma once

#include "CoreMinimal.h"
#include "EditorUndoClient.h"
#include "InkFoldEditorState.h"
#include "InkFoldMapDoctor.h"
#include "Toolkits/AssetEditorToolkit.h"
#include "UObject/GCObject.h"
#include "UObject/SoftObjectPath.h"

template <typename ItemType> class SListView;

class FSpawnTabArgs;
class IDetailsView;
class SBorder;
class SDockTab;
class SInkFoldTileMapViewport;
class UPaperTileMap;
struct FPropertyChangedEvent;
class FUICommandList;

class FInkFoldTileMapEditor : public FAssetEditorToolkit, public FGCObject, public FEditorUndoClient
{
public:
	FInkFoldTileMapEditor();
	virtual ~FInkFoldTileMapEditor();

	/** Opens (or focuses) the InkFold editor for this tile map. Closes any other editor on the same asset. */
	static void OpenForAsset(UPaperTileMap* TileMap);

	void InitInkFoldTileMapEditor(const EToolkitMode::Type Mode, const TSharedPtr<IToolkitHost>& InitToolkitHost, UPaperTileMap* InitTileMap);

	UPaperTileMap* GetTileMapBeingEdited() const { return TileMapBeingEdited; }

	/** The window's shared state (tool, brush, selection, locks, dim). Used by the viewport's preview component. */
	TSharedPtr<FInkFoldEditorState> GetEditorState() const { return State; }

	// IToolkit interface
	virtual void RegisterTabSpawners(const TSharedRef<FTabManager>& TabManager) override;
	virtual void UnregisterTabSpawners(const TSharedRef<FTabManager>& TabManager) override;

	// FAssetEditorToolkit interface
	virtual FName GetToolkitFName() const override;
	virtual FText GetBaseToolkitName() const override;
	virtual FText GetToolkitName() const override;
	virtual FText GetToolkitToolTipText() const override;
	virtual FLinearColor GetWorldCentricTabColorScale() const override;
	virtual FString GetWorldCentricTabPrefix() const override;

	// FGCObject interface
	virtual void AddReferencedObjects(FReferenceCollector& Collector) override;
	virtual FString GetReferencerName() const override { return TEXT("FInkFoldTileMapEditor"); }

	// FEditorUndoClient interface: tile edits are undone on the layer objects, so rebuild the render state.
	virtual void PostUndo(bool bSuccess) override;
	virtual void PostRedo(bool bSuccess) override;

protected:
	virtual void CreateEditorModeManager() override;

	void BindCommands();
	TSharedRef<SWidget> BuildToolbox();

	// Phase H1 panels, split in H9 (implemented in InkFoldH1Panels.cpp)
	TSharedRef<SWidget> BuildReplacePanel();
	TSharedRef<SWidget> BuildDoctorPanel();

	// Phase H2 (implemented in InkFoldH2Panels.cpp): the body of the View aids tab
	TSharedRef<SWidget> BuildH2Panels();

	// Phase H3 (implemented in InkFoldH3Panels.cpp)
	TSharedRef<SWidget> BuildToolOptionsBar();

	// Phase H4 (implemented in InkFoldH4Panels.cpp): "Tile tags", at the top of the Palette tab
	TSharedRef<SWidget> BuildH4Panels();
	void RunMapDoctor();
	void SelectLayerFromDoctor(int32 LayerIndex);
	void SelectTool(EInkFoldTool Tool);
	bool IsToolSelected(EInkFoldTool Tool) const;

	void OnEditorStateChanged();

	/** H10: the reference image is remembered per tile map in the user's config (never in the asset). */
	void RestoreReferenceFromSettings();
	void SaveReferenceToSettings();

	TSharedRef<SDockTab> SpawnTab_Viewport(const FSpawnTabArgs& Args);
	TSharedRef<SDockTab> SpawnTab_Toolbox(const FSpawnTabArgs& Args);
	TSharedRef<SDockTab> SpawnTab_Palette(const FSpawnTabArgs& Args);
	TSharedRef<SDockTab> SpawnTab_Details(const FSpawnTabArgs& Args);
	TSharedRef<SDockTab> SpawnTab_Replace(const FSpawnTabArgs& Args);
	TSharedRef<SDockTab> SpawnTab_ViewAids(const FSpawnTabArgs& Args);
	TSharedRef<SDockTab> SpawnTab_Doctor(const FSpawnTabArgs& Args);

	/** Refreshes the Details panel when the tile map's layer array changes (e.g. after Ensure Default Layers). */
	void OnObjectPropertyChanged(UObject* ObjectBeingModified, FPropertyChangedEvent& PropertyChangedEvent);

	void RequestDetailsRefresh();
	void OnLayersEdited();

protected:
	TObjectPtr<UPaperTileMap> TileMapBeingEdited;
	TSharedPtr<SInkFoldTileMapViewport> ViewportPtr;
	TSharedPtr<SBorder> ToolboxPtr;
	TSharedPtr<IDetailsView> DetailsView;

	// H1: Map Doctor snapshot (transient UI state, never saved). Lives here, not in the tab, so it survives closing the tab.
	TArray<TSharedPtr<FInkFoldDoctorIssue>> DoctorItems;
	TSharedPtr<SListView<TSharedPtr<FInkFoldDoctorIssue>>> DoctorList;
	FText DoctorSummary;

	// Tool, tile set and brush shared with the editing mode and the palette.
	TSharedPtr<FInkFoldEditorState> State;

	FDelegateHandle OnPropertyChangedHandle;

	// H10: the edited map's asset path, kept as a plain path so saving at shutdown never dereferences the map.
	FSoftObjectPath MapPath;
};
