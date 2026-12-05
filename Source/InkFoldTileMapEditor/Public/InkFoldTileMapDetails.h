// InkFold. All Rights Reserved.
//
// Details customization for UPaperTileMap used by the InkFold editor window. Registered on the
// window's own details view as an instanced layout, which replaces Epic's tile map customization
// (and with it Epic's STileLayerList) for that view only. Epic's editor and the Level Editor
// Details panel are untouched.
//
// G2: also carries the editor state so the layer list can show and toggle per-window layer locks.

#pragma once

#include "CoreMinimal.h"
#include "IDetailCustomization.h"
#include "InkFoldEditorState.h"

class IDetailLayoutBuilder;

class FInkFoldTileMapDetails : public IDetailCustomization
{
public:
	static TSharedRef<IDetailCustomization> MakeInstance(FSimpleDelegate InOnLayersChanged, FSimpleDelegate InOnSelectedLayerChanged, TSharedPtr<FInkFoldEditorState> InState);

	FInkFoldTileMapDetails(FSimpleDelegate InOnLayersChanged, FSimpleDelegate InOnSelectedLayerChanged, TSharedPtr<FInkFoldEditorState> InState)
		: OnLayersChanged(InOnLayersChanged)
		, OnSelectedLayerChanged(InOnSelectedLayerChanged)
		, EditorState(InState)
	{
	}

	// IDetailCustomization
	virtual void CustomizeDetails(IDetailLayoutBuilder& DetailLayout) override;

private:
	FSimpleDelegate OnLayersChanged;
	FSimpleDelegate OnSelectedLayerChanged;
	TSharedPtr<FInkFoldEditorState> EditorState;
};
