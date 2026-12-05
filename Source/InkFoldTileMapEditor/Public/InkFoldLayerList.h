// InkFold. All Rights Reserved.
//
// InkFold's own tile layer list, used instead of Epic's STileLayerList (not exported, and its rows
// index the layer array by a stored integer, which is what crashed after layer changes).
//
// Design rules:
//  - Rows hold the layer by weak pointer, never by array index.
//  - No keyboard command bindings at all: nothing here can be triggered from the viewport.
//    Every operation is a toolbar button or a context-menu entry.
//  - One FScopedTransaction per operation.
//  - Resizable: drag the grip under the list to show more (or fewer) layers.

#pragma once

#include "CoreMinimal.h"
#include "EditorUndoClient.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/Views/SListView.h"

class FInkFoldEditorState;
class FMenuBuilder;
class ITableRow;
class SBox;
class SInlineEditableTextBlock;
class STableViewBase;
class UPaperTileLayer;
class UPaperTileMap;
enum class EInkFoldTileLayerRole : uint8;

struct FInkFoldLayerEntry
{
	TWeakObjectPtr<UPaperTileLayer> Layer;
	TWeakPtr<SInlineEditableTextBlock> NameWidget;
};

class SInkFoldLayerList : public SCompoundWidget, public FEditorUndoClient
{
public:
	SLATE_BEGIN_ARGS(SInkFoldLayerList) {}
		/** Fired after any change that affects what the viewport draws (visibility, add/remove/reorder, role). */
		SLATE_EVENT(FSimpleDelegate, OnLayersChanged)
		/** Fired when the selected layer changes or the layer set changes (Details should refresh). */
		SLATE_EVENT(FSimpleDelegate, OnSelectedLayerChanged)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs, UPaperTileMap* InTileMap, TSharedPtr<FInkFoldEditorState> InState);
	virtual ~SInkFoldLayerList();

	// FEditorUndoClient
	virtual void PostUndo(bool bSuccess) override;
	virtual void PostRedo(bool bSuccess) override;

private:
	using FEntryPtr = TSharedPtr<FInkFoldLayerEntry>;

	// Rows / list
	TSharedRef<ITableRow> OnGenerateRow(FEntryPtr Item, const TSharedRef<STableViewBase>& OwnerTable);
	void OnSelectionChanged(FEntryPtr Item, ESelectInfo::Type SelectInfo);
	TSharedPtr<SWidget> BuildContextMenu();
	void FillRoleMenu(FMenuBuilder& MenuBuilder);

	void RebuildItems();
	void RestoreSelection();

	// Row callbacks
	FReply OnToggleVisibility(FEntryPtr Item);
	void OnNameCommitted(const FText& NewText, ETextCommit::Type CommitType, FEntryPtr Item);

	// Operations (each is one undo step)
	void AddLayer(bool bAbove);
	void DuplicateSelectedLayer();
	void DeleteSelectedLayer();
	void MoveSelectedLayer(int32 Delta);
	void BeginRenameSelectedLayer();

	EActiveTimerReturnType OnBeginRenameDeferred(double InCurrentTime, float InDeltaTime);

	void SetSelectedLayerRole(EInkFoldTileLayerRole NewRole);

	int32 GetSelectedIndex(UPaperTileMap* Map) const;
	void AfterStructuralChange();

private:
	TWeakObjectPtr<UPaperTileMap> TileMap;
	TSharedPtr<FInkFoldEditorState> State;
	TArray<FEntryPtr> Items;
	TSharedPtr<SListView<FEntryPtr>> ListView;
	TSharedPtr<SBox> ListBox;

	FSimpleDelegate OnLayersChanged;
	FSimpleDelegate OnSelectedLayerChanged;

	bool bSuppressSelectionEvents = false;
};
